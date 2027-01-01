#!/usr/bin/env python3
"""Looks at what is in the repository, not at whether it works:

  - nothing that comes from a ROM or a player: no ROM, save, save state or dump, nothing of
    src/gen/, no big binary
  - no conflict marks of a merge
  - links between the .md files lead to a file, and to a heading that is there
  - VERSION, TERRA_RANDO_VERSION and framework_pins.txt say the same as the rest

Usage: scripts/check_tree.py        needs git, no ROM
"""
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
FORBIDDEN = {".sfc", ".smc", ".fig", ".swc", ".srm", ".sav", ".bin", ".dmp", ".exe", ".dll", ".zip", ".7z"}
FORBIDDEN_FOLDERS = ("src/gen/", "bugs/", "saves/", "seeds/", "logs/", "testplan/")
LARGEST = 512 * 1024        # the largest source file has a third of it


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout


def files():
    """Tracked files without the submodules, which are folders here."""
    return [name for name in git("ls-files", "-z").split("\0") if name and (ROOT / name).is_file()]


def check_file(name):
    path = ROOT / name
    data = path.read_bytes()
    if path.suffix.lower() in FORBIDDEN or name.startswith(FORBIDDEN_FOLDERS) or name == "recomp/funcs.h":
        yield f"{name}: must not be in the repository, it may hold data of the game or of a player"
    elif len(data) > LARGEST:
        yield f"{name}: {len(data) // 1024} KB, is that really a source file?"
    for number, line in enumerate(data.splitlines(), 1):
        if re.match(rb"(<{7}|>{7}) ", line):
            yield f"{name}:{number}: a merge was not finished"


def anchors(path):
    """What GitHub makes of the headings."""
    text = re.sub(r"```.*?```", "", path.read_text(encoding="utf-8"), flags=re.S)
    return {re.sub(r"[^\w\- ]", "", h.lower()).strip().replace(" ", "-") for h in re.findall(r"^#+ (.+)$", text, re.M)}


def check_links(name):
    text = re.sub(r"```.*?```|`[^`\n]*`", "", (ROOT / name).read_text(encoding="utf-8"), flags=re.S)
    for link in re.findall(r"\]\(([^)\s]+)\)", text):
        if re.match(r"[a-z]+:", link):
            continue
        file, _, heading = link.partition("#")
        to = (ROOT / name).parent / file if file else ROOT / name
        if not to.resolve().is_relative_to(ROOT):
            continue        # a page of GitHub, like ../../releases
        if not to.exists():
            yield f"{name}: {link} leads nowhere"
        elif heading and to.suffix == ".md" and heading not in anchors(to):
            yield f"{name}: {link}, there is no such heading"


def check_versions():
    version = (ROOT / "VERSION").read_text().strip()
    header = (ROOT / "src/terra_rando.h").read_text(encoding="utf-8")
    found = re.search(r"#define TERRA_RANDO_VERSION (\d+)", header)
    if not re.fullmatch(r"0\.\d+\.\d+", version):
        yield f"VERSION: {version!r} is not 0.<n>.<m>"
    elif not found or found[1] != version.split(".")[1]:
        yield f"VERSION is {version}, TERRA_RANDO_VERSION is {found[1] if found else 'missing'}"


def check_pins():
    pins = dict(line.split("=", 1) for line in (ROOT / "framework_pins.txt").read_text().split())
    for name in ("snesrecomp", "recomp-ui"):
        entry = git("ls-files", "-s", "--", name).split()
        if len(entry) < 2 or entry[1] != pins.get(name):
            yield f"framework_pins.txt: {name} is not the commit of the submodule"


def main():
    names = files()
    errors = [error for name in names for error in check_file(name)]
    errors += [error for name in names if name.endswith(".md") for error in check_links(name)]
    errors += [*check_versions(), *check_pins()]
    if errors:
        sys.exit("\n".join(errors))
    print(f"{len(names)} files, nothing that does not belong there")


if __name__ == "__main__":
    main()
