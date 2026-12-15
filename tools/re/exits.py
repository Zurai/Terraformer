#!/usr/bin/env python3
"""Dump the map exit graph of a Terranigma (EU) ROM.

Layout (see the vault note "Terranigma Maps"):
  pointer table $81:8000, one word per map (index = map * 2), each word a
  pointer into bank $81 to that map's exit list (0 = none). Entries are 12
  bytes, the list ends with $FF. The engine checks them at $CD:87AA:

    +0  x, +1 y      trigger rectangle corner, in 16 px tiles
    +2  w, +3 h      rectangle size, in tiles
    +4  map (word)   destination map; negative = special exit ($CD:8911)
    +6  dir          -> $0484 (facing on arrival)
    +7  b490         -> $0490
    +8  x (word)     -> $0492, arrival position in pixels
    +10 y (word)     -> $0494

  A destination >= $8000 is a conditional exit ($CD:8911): a pointer into
  bank $81 to 10-byte alternatives (flag word, map word, dir, b490, x word,
  y word), ended by $FFFF. The first alternative whose flag is set wins
  (flag 0 = always); if the exit's dir byte has bit 7 set, the first whose
  flag is NOT set wins instead.

  The map count is the chest pointer table's (1110 maps).

--suggest prints "<map>\t<area> (auto)" for unnamed maps: the area of the
nearest named map reachable through exits (not through the world maps 2 and
5), at most 8 exits away. A first guess to confirm in game.

Usage: exits.py ROM [--maps maps.txt] [--map N] [--suggest]
"""

import argparse
import collections
import sys

EXIT_TABLE = 0x818000
MAP_COUNT = 1110


class Rom:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.d = f.read()

    def b(self, a):
        return self.d[a & 0x3FFFFF]

    def w(self, a):
        o = a & 0x3FFFFF
        return self.d[o] | (self.d[o + 1] << 8)


def exits(rom, m, most=256):     # the overworld has 87
    ptr = rom.w(EXIT_TABLE + 2 * m)
    if ptr < 0x8000:
        return []
    a = 0x810000 | ptr
    out = []
    for _ in range(most):
        if rom.b(a) == 0xFF:
            break
        e = dict(src=m, x=rom.b(a), y=rom.b(a + 1), w=rom.b(a + 2), h=rom.b(a + 3),
                 dest=rom.w(a + 4), dir=rom.b(a + 6), b490=rom.b(a + 7),
                 ax=rom.w(a + 8), ay=rom.w(a + 10), flag=None)
        a += 12
        if e["dest"] < 0x8000:
            out.append(e)
            continue
        c = 0x810000 | e["dest"]
        inverse = bool(e["dir"] & 0x80)
        for _ in range(32):
            flag = rom.w(c)
            if flag == 0xFFFF:
                break
            alt = dict(e, dest=rom.w(c + 2), dir=rom.b(c + 4), b490=rom.b(c + 5),
                       ax=rom.w(c + 6), ay=rom.w(c + 8), flag=flag, inverse=inverse)
            out.append(alt)
            c += 10
            if flag == 0:
                break
    return out


def load_names(path):
    names = {}
    if not path:
        return names
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or "\t" not in line:
                continue
            k, v = line.rstrip("\r\n").split("\t", 1)
            names[int(k)] = v
    return names


def area_of(name):
    for tag in (" (?)", " (??)", " (auto)"):
        name = name.replace(tag, "")
    return name.split(" - ")[0].strip()


def suggest(all_exits, names, max_hops=8):
    """Multi-source BFS from the named maps over exit links."""
    adj = collections.defaultdict(set)
    for e in all_exits:
        a, b = e["src"], e["dest"]
        if b >= 0x8000 or a in (2, 5) or b in (2, 5):
            continue
        adj[a].add(b)
        adj[b].add(a)
    area = {m: area_of(n) for m, n in names.items() if m not in (0, 1, 2, 5)}
    dist = {m: 0 for m in area}
    queue = collections.deque(sorted(area))
    while queue:
        m = queue.popleft()
        if dist[m] >= max_hops:
            continue
        for n in sorted(adj[m]):
            if n not in dist:
                dist[n] = dist[m] + 1
                area[n] = area[m]
                queue.append(n)
    return {m: a for m, a in area.items() if m not in names}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("rom")
    ap.add_argument("--maps", help="maps.txt with names")
    ap.add_argument("--map", type=int, help="only this map")
    ap.add_argument("--suggest", action="store_true", help="area guesses for unnamed maps")
    args = ap.parse_args()
    rom = Rom(args.rom)
    names = load_names(args.maps)
    all_exits = [e for m in range(MAP_COUNT) for e in exits(rom, m)]
    if args.suggest:
        for m, area in sorted(suggest(all_exits, names).items()):
            print(f"{m}\t{area} (auto)")
        return
    if args.map is not None:
        for e in all_exits:
            if args.map in (e["src"], e["dest"]):
                print(e)
        return
    srcs = {e["src"] for e in all_exits}
    dests = {e["dest"] for e in all_exits if e["dest"] < 0x8000}
    print(f"{len(all_exits)} exits, {len(srcs)} maps with exits, {len(dests)} maps entered by an exit")
    special = [e for e in all_exits if e["dest"] >= 0x8000]
    print(f"{len(special)} special exits (dest >= $8000)")
    named = set(names)
    print("named maps reached by exits:", len(named & dests), "of", len(named))


if __name__ == "__main__":
    sys.exit(main())
