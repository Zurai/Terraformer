#!/usr/bin/env python3
"""Change notes: one file per feature in changes/, joined at a release.

  changelog.py check [--base build-21]   are the notes well formed? With --base:
                                         does this branch bring one along?
  changelog.py preview                   the notes of the coming release
  changelog.py release [--date Y-M-D]    moves them to the top of CHANGELOG.md and
                                         writes dist/release-notes-<VERSION>.md

The format of a note is in changes/README.md.
"""

import argparse
import datetime
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CHANGES = ROOT / "changes"
CHANGELOG = ROOT / "CHANGELOG.md"
SECTIONS = ["Seeds", "Game", "Menus and trackers", "Fixes", "Experimental", "Not tested yet"]

# What a run that was started with the last release does. The worst one counts.
RUNS = {
    "continue": "Runs from the last version go on: copy `saves\\` and `seeds\\` into the new folder.",
    "restart": "**Start a new seed with this version.** Finish a run of the last version with the old one.",
    "unchecked": "Nobody has checked yet whether runs from the last version go on.",
}

FOOTER = """
**You need your own ROM of Terranigma (Europe), English version** (CRC32 `974523ff`). No ROM is included.

1. Download the zip below and unpack it into a new folder
2. Start `Terraformer.exe` (SmartScreen: *More info*, then *Run anyway*)
3. **Browse For ROM**, then **Play**
4. New save slot, **New Seed**, or **Enter Seed** for a code you were given

To keep your settings, copy `rom.cfg`, `config.ini`, `keybinds.ini` and `randomizer.ini` into the new folder.
"""


def notes():
    return sorted(p for p in CHANGES.glob("*.md") if p.name != "README.md")


def parse(path):
    """-> (runs, {section: [item, ...]}, [error, ...])"""
    runs, section, items, errors = None, None, {}, []
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        def bad(what, number=number):
            errors.append(f"{path.relative_to(ROOT).as_posix()}:{number}: {what}")
        if not line.strip():
            continue
        if match := re.fullmatch(r"runs:\s*(\S+)\s*", line):
            runs = match[1]
            if runs not in RUNS:
                bad(f"runs is one of {', '.join(RUNS)}")
        elif line.startswith("## "):
            section = line[3:].strip()
            if section not in SECTIONS:
                bad(f"the sections are {', '.join(SECTIONS)}")
        elif line.startswith("- ") and section:
            items.setdefault(section, []).append(line.rstrip())
        elif line.startswith("  ") and section and items.get(section):
            items[section][-1] += "\n" + line.rstrip()
        else:
            bad("neither a section nor an item")
    name = path.relative_to(ROOT).as_posix()
    if runs is None:
        errors.append(f"{name}: no line 'runs: ...'")
    if not items:
        errors.append(f"{name}: says nothing")
    return runs, items, errors


def collect():
    """-> (worst runs, the text of all notes, [error, ...])"""
    order = list(RUNS)
    worst, merged, errors = "continue", {}, []
    for path in notes():
        runs, items, bad = parse(path)
        errors += bad
        if runs in RUNS:
            worst = max(worst, runs, key=order.index)
        for section, lines in items.items():
            merged.setdefault(section, []).extend(lines)
    parts = [RUNS[worst]]
    for section in SECTIONS:
        if section in merged:
            parts.append(f"### {section}\n\n" + "\n".join(merged[section]))
    return worst, "\n\n".join(parts) + "\n", errors


def brings_note(base):
    out = subprocess.run(["git", "diff", "--name-only", "--diff-filter=AMR", f"{base}...HEAD", "--", "changes"],
                         cwd=ROOT, capture_output=True, text=True, check=True).stdout.split()
    return any(name.endswith(".md") and name != "changes/README.md" for name in out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check").add_argument("--base")
    commands.add_parser("preview")
    commands.add_parser("release").add_argument("--date", default=datetime.date.today().isoformat())
    args = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")

    worst, text, errors = collect()
    if args.command == "check" and args.base and not brings_note(args.base):
        errors.append(f"no change note: nothing new in changes/ since {args.base}")
    if args.command == "release":
        if not notes():
            errors.append("no change notes, nothing to release")
        if worst == "unchecked":
            errors.append("a note says 'runs: unchecked': check that before the release")
    if errors:
        sys.exit("\n".join(errors))
    if args.command == "check":
        print(f"{len(notes())} change notes, runs: {worst}")
        return
    if args.command == "preview":
        print(text, end="")
        return

    version = (ROOT / "VERSION").read_text().strip()
    old = CHANGELOG.read_text(encoding="utf-8")
    if f"\n## {version} " in old:
        sys.exit(f"CHANGELOG.md already has {version}")
    head, mark, rest = old.partition("\n## ")
    CHANGELOG.write_text(f"{head.rstrip()}\n\n## {version} ({args.date})\n\n{text}{mark}{rest}",
                         encoding="utf-8", newline="\n")
    out = ROOT / "dist" / f"release-notes-{version}.md"
    out.parent.mkdir(exist_ok=True)
    out.write_text(text + FOOTER, encoding="utf-8", newline="\n")
    for path in notes():
        path.unlink()
    print(f"CHANGELOG.md has {version}, release text: {out.relative_to(ROOT).as_posix()}")


if __name__ == "__main__":
    main()
