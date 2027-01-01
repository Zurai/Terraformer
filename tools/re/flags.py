#!/usr/bin/env python3
"""Where the scripts of the game use which flag: writes docs/flags.md.

Goes through the objects of every map (script.py) and follows their scripts, with the actors
they start and the subroutines they call. What a map's list of objects asks for counts as well.
Names come from data/flags.txt, those of our own flags too. Code of the engine is not looked at,
so a flag without a place is not necessarily an unused one.

Usage:
  flags.py ROM                 writes docs/flags.md
  flags.py ROM --flag 1B8      every script command that names it, with address and map
"""
import argparse
import collections
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))

import script  # noqa: E402

MAPS = 0x480            # of them the tables at $82:8000 and $83:8000 know
SET, CLEAR, ASK = "set", "cleared", "asked"
# Commands with a long pointer to code that runs as well, and where in the parameters it is.
RUNS = {cop: 0 for cop in (*script.SPAWN_COPS, 0x06, 0xC0, 0xDF, 0xE6, 0xE7, 0xE8, 0xE9)} | {0x65: 2}
OURS = ((0x3D0, 0x3FE), (0x5F7, 0x5F8), (0x600, 0x840))
SHOWN = 4               # maps per cell


def is_script(address):
    """In a bank with scripts of the game, as $88 or $C8, and not in RAM."""
    return 0x84 <= (address >> 16 & 0x3F | 0x80) <= 0x98 and address >= 0x840000 and address & 0xFFFF >= 0x8000


class Found:
    def __init__(self, rom):
        self.rom, self.cops = rom, script.Cops(rom)
        self.code = {}          # address: ([(flag, what, address)], [called])
        self.used = collections.defaultdict(lambda: collections.defaultdict(set))   # flag: what: {(map, address)}

    def part(self, start):
        """What one script names, and what else it runs."""
        if start in self.code:
            return self.code[start]
        rom, uses, calls = self.rom, [], []
        self.code[start] = uses, calls
        for at in script.walk(rom, self.cops, start, 1500):
            byte = rom.b(at)
            if byte in (0x22, 0x5C):    # JSL, JML
                to = rom.w(at + 1) | rom.b(at + 3) << 16
                if is_script(to):
                    calls.append(to)
            if byte != 0x02:
                continue
            cop, word = rom.b(at + 1), rom.w(at + 2)
            if cop == 0x07:
                uses.append((word & 0xFFF, SET if word & 0x8000 else CLEAR, at))
            elif cop in (0x05, 0x08, 0x48):
                uses.append((word & 0xFFF, ASK, at))
            elif cop in (0x09, 0x47):
                uses += [(w & 0xFFF, ASK, at) for w in script.flag_list(rom, at + 2)[0]]
            elif cop in RUNS:
                to = rom.w(at + 2 + RUNS[cop]) | rom.b(at + 4 + RUNS[cop]) << 16
                if is_script(to):
                    calls.append(to)
        return uses, calls

    def map(self, number):
        rom, work = self.rom, []
        for o in script.objects(rom, number):
            if o["kind"] == "branch":
                for word in script.flag_list(rom, o["at"] + 1)[0]:
                    self.used[word & 0xFFF][ASK].add((number, o["at"]))
            elif o.get("script", 0) >= 0x800000 and o["script"] != script.PLAYER_SCRIPT:
                work.append(o["script"] + (3 if o["kind"] == "FB" else 5))
                if o["kind"].startswith("actor") and o["arg"] & 0xC0 == 0xC0:   # what it leaves behind
                    for n in range(10, 14):
                        to = rom.w(o["at"] + n) | rom.b(o["at"] + n + 2) << 16
                        if is_script(to):
                            work.append(to + 5)
        seen = set()
        while work:
            start = work.pop()
            if start in seen:
                continue
            seen.add(start)
            uses, calls = self.part(start)
            for flag, what, at in uses:
                self.used[flag][what].add((number, at))
            work += calls


def table(path):
    """data/flags.txt and data/maps.txt: number, then the other columns."""
    rows = [line.split("\t") for line in path.read_text(encoding="utf-8").splitlines() if line and line[0] != "#"]
    return {row[0]: row[1:] for row in rows}


def places(maps, names):
    """The maps, those with the same name once."""
    out = []
    for number in sorted(maps):
        name = names.get(str(number), [""])[0].replace("(auto)", "").strip() or f"map {number}"
        if not any(name == other for other, _ in out):
            out.append((name, number))
    text = ", ".join(f"{name} ({number})" for name, number in out[:SHOWN])
    return text + (f" and {len(out) - SHOWN} more" if len(out) > SHOWN else "")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("rom")
    ap.add_argument("--flag")
    a = ap.parse_args()
    rom = script.Rom(a.rom)
    script.s.set_rom_mapping(script.s.detect_rom_mapping(rom.d))
    found = Found(rom)
    for number in range(MAPS):
        found.map(number)
    maps = table(ROOT / "data/maps.txt")
    if a.flag:
        for what, where in found.used[int(a.flag, 16)].items():
            for at in sorted({at for _, at in where}):
                on = places({m for m, x in where if x == at}, maps)
                print(f"{what:8} ${at >> 16:02X}:{at & 0xFFFF:04X}  {on}")
        return
    write(found.used, {int(k, 16): v for k, v in table(ROOT / "data/flags.txt").items()}, maps)


RANGES = (
    (0x000, 0x0FF, "Story", "001 to 00C are used over again by many scenes, for the steps within one."),
    (0x100, 0x1FF, "Underworld, dungeons and scenes", ""),
    (0x200, 0x33F, "Towns and quests", ""),
    (0x3D0, 0x3FF, "Ours", "Set by the randomizer. 3E8 to 3FB: gifts 1 to 20 were received."),
    (0x400, 0x4FF, "Overworld", "What the overworld looks like, and where its entrances lead."),
    (0x500, 0x5FF, "Chests", "500 + the number of the chest: it was opened. The save editor lists them by map, "
     "`tools/re/chests.py` has them all. Here only what scripts ask for, and ours."),
    (0x600, 0x7FF, "Shops, and ours", "600 + n: ware n of the seed was sold. 740 + n: shop n was opened. 7A0 on: given by the save "
     "editor. 7C0 + n: event n was paid. 7D0 on: gifts from the 21st on. 7F0 on: kept when the pack was full. "
     "**707 to 713 are the game's as well**, see [known limits](architecture.md#known-limits)."),
    (0x900, 0x9FF, "Crystals", "900 + the number of the crystal: it was taken."),
)


def write(used, names, maps):
    out = ["# Flags", "",
           "<!-- Written by tools/re/flags.py from data/flags.txt and a ROM. Change the names there, not here. -->", "",
           "What each flag of a save means, for the save editor (*Dev Tools > Save editor > Flags*), the dev switch",
           "`TERRA_SET_FLAGS`, seeds and scripts. All numbers are hex. How flags are stored, and which are free:",
           "[memory-map.md](memory-map.md#flags).", "",
           "- **Name**: from `data/flags.txt`, which the save editor shows as well. None: nobody has found out yet",
           "- **Set**, **Asked**: the maps whose scripts do that, with their numbers. Read from the ROM and not played; a",
           "  place can be missing, e.g. if the engine itself does it or the number is put together at run time",
           "- Found out what one does? Right-click it in the save editor or add a line to `data/flags.txt`, then run",
           "  `python tools/re/flags.py ROM`. `--flag 1B8` shows every command that uses one", ""]
    for first, last, title, text in RANGES:
        rows = [f for f in range(first, last + 1) if f in used or f in names]
        out += [f"## {title} ({first:03X}-{last:03X})", ""] + ([text, ""] if text else [])
        out += ["| Flag | Address | Name | Set | Asked |", "|---|---|---|---|---|"]
        for f in rows:
            where = {what: {m for m, _ in found} for what, found in used.get(f, {}).items()}
            name = ": ".join(names[f]) if f in names else ""
            cleared = f"; cleared: {places(where[CLEAR], maps)}" if CLEAR in where and SET not in where else ""
            out.append(f"| {f:03X} | `$7E:{0x6C0 + f // 8:04X}` bit {f & 7} | {name} | "
                       f"{places(where.get(SET, ()), maps)}{cleared} | {places(where.get(ASK, ()), maps)} |")
        out.append("")
    (ROOT / "docs/flags.md").write_text("\n".join(out).rstrip() + "\n", encoding="utf-8")
    print(f"docs/flags.md: {len(set(used) | set(names))} flags, {len(names)} with a name")


if __name__ == "__main__":
    main()
