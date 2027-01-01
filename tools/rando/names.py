#!/usr/bin/env python3
"""Take over names of checks that were changed in the game.

  names.py check_names.txt ...        shows what would change
  names.py --write check_names.txt    changes src/terra_places.c

The game writes check_names.txt next to itself when a check is renamed in the
location tracker or under "Exclude checks". Each line is

  <kind><key> TAB <name> TAB <area> - <built-in name>

A shop has one line, that of its first ware; its wares keep their ", ware N".
A check that has another built-in name by now than the file says was changed in
the source since. Such a name is only taken over with --force.
"""
import pathlib
import re
import sys

SOURCE = pathlib.Path(__file__).resolve().parents[2] / "src" / "terra_places.c"
ROW = re.compile(r"""^(    \{'(\w)', 0x([0-9A-F]+), "([^"\\]*)", ")((?:[^"\\]|\\.)*)("\},.*)$""")
WARE = re.compile(r"^(.*), ware (\d+)$")
LONGEST = 63        # TERRA_PLACE_TITLE - 1, bytes


def plain(text):
    return re.sub(r"\\(.)", r"\1", text)


def quoted(text):
    return text.replace("\\", "\\\\").replace('"', '\\"')


def title(name):
    """The name without the number of the ware."""
    ware = WARE.match(name)
    return ware[1] if ware else name


def read(path):
    """-> [(kind, key, name, what it was)]"""
    out = []
    for n, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        part = [p.strip() for p in line.split("\t")]
        at = re.fullmatch(r"([a-z])([0-9A-Fa-f]+)", part[0])
        if not at or len(part) < 2 or not part[1]:
            sys.exit(f"{path}:{n}: cannot read this line")
        if len(part[1].encode()) > LONGEST or not part[1].isprintable():
            sys.exit(f"{path}:{n}: name too long or with odd characters")
        out.append((at[1], int(at[2], 16), part[1], part[2] if len(part) > 2 else None))
    return out


def main():
    args = sys.argv[1:]
    write, force = "--write" in args, "--force" in args
    files = [pathlib.Path(a) for a in args if a not in ("--write", "--force")]
    if not files or any(str(f).startswith("--") for f in files):
        sys.exit(__doc__)
    text = SOURCE.read_bytes().decode("utf-8")
    end = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(end)
    rows = {}       # (kind, key) -> line, area, name
    for i, line in enumerate(lines):
        row = ROW.match(line)
        if row:
            rows[row[2], int(row[3], 16)] = i, row[4], plain(row[5])
    new, skipped = {}, 0
    for path in files:
        for kind, key, name, was in read(path):
            where = f"{kind}{key:X}"
            if (kind, key) not in rows:
                print(f"{where}: no such check, skipped")
                skipped += 1
                continue
            _, area, old = rows[kind, key]
            if title(old) == name:
                continue
            if was is not None and was != f"{area} - {title(old)}" and not force:
                print(f'{where}: is "{area} - {title(old)}" by now, not "{was}"; "{name}" skipped')
                skipped += 1
                continue
            print(f"{where}: {area} - {title(old)}  ->  {name}")
            ware = WARE.match(old)
            if kind != "s" or not ware:
                new[kind, key] = name
                continue
            # All wares of the shop, they follow each other.
            for k, (_, a, n) in rows.items():
                w = WARE.match(n)
                if k[0] == "s" and a == area and w and w[1] == ware[1]:
                    new[k] = f"{name}, ware {w[2]}"
    seen = {}
    for at, (_, area, old) in rows.items():
        name = new.get(at, old)
        if (area, name) in seen and (at in new or seen[area, name] in new):
            print(f'note: "{area} - {name}" is there twice')
        seen[area, name] = at
    for at, name in new.items():
        i = rows[at][0]
        lines[i] = ROW.sub(lambda m, name=name: m[1] + quoted(name) + m[6], lines[i])
    if write and new:
        SOURCE.write_bytes(end.join(lines).encode("utf-8"))
    print(f"{len(new)} rows {'changed' if write else 'to change'}, {skipped} skipped"
          + ("" if write or not new else "; --write changes them"))


if __name__ == "__main__":
    main()
