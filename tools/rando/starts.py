#!/usr/bin/env python3
"""Where a new game can begin: every entrance of the two world maps.

Each entrance gives two starts, both exactly as the game's own exits arrive:
  inside   the first map behind it (a town, the first room of a dungeon,
           the foot of a tower)
  outside  in front of it, on the Underworld or the overworld
The Ra Tree is entered from Lumina and added by hand.

Where an entrance leads to different maps as the story goes on (conditional
exits, see tools/re/exits.py), the one for a new game counts.

Usage: starts.py ROM     list them
"""

import collections
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "re"))
import exits as X  # noqa: E402
import worldmap as W  # noqa: E402

OVERWORLD, UNDERWORLD = 2, 3
CRYSTA = 10
RA_TREE, LUMINA = 300, 70

# No start, after a new game at every one of them (2026-12-15).
SKIP = {
    295: "the portal room",
    298: "secret room", 299: "secret room",
    540: "Mermaid Tower: no way off the rocks without the boat",
    551: "Lab: its entrance lies in a lake",
}
SKIP_INSIDE = {
    73: "maze: Ark cannot turn back",
    83: "Safarium: begins in the middle of a scene",
    156: "Loire Castle: Ark stands on the guard, who blocks the way out",
}
SKIP_OUTSIDE = {
    938: "harbour: Ark walks straight into the town", 939: "the same",
}

# owner: the map behind the entrance
# region: 0 the Underworld, 1-5 the continent of that tower, None Antarctica
Start = collections.namedtuple("Start", "name inside owner map x y dir b490 out_map out_x out_y region")


def first_visit(alternatives):
    """The alternative of a conditional exit that a new game takes."""
    for e in alternatives:
        if e["flag"] is None or e["flag"] == 0 or e["inverse"]:
            return e
    return alternatives[0]   # still closed in a new game


def by_tile(exits):
    groups = collections.OrderedDict()
    for e in exits:
        groups.setdefault((e["x"], e["y"]), []).append(e)
    return list(groups.values())


def region_at(continent, tx, ty):
    """Some entrances stand on a tile that counts as water: look around."""
    for r in range(4):
        for y in range(ty - r, ty + r + 1):
            for x in range(tx - r, tx + r + 1):
                if continent[y * 256 + x % 256]:
                    return continent[y * 256 + x % 256]
    return None


def starts(rom_path):
    rom = X.Rom(rom_path)
    names = X.load_names(os.path.join(HERE, "..", "..", "data", "maps.txt"))
    way_out = {}
    for m in range(X.MAP_COUNT):
        if m in (OVERWORLD, UNDERWORLD, 5):
            continue
        for alternatives in by_tile(X.exits(rom, m, 64)):
            e = first_visit(alternatives)
            if e["dest"] in (OVERWORLD, UNDERWORLD):
                way_out.setdefault(m, e)
    tiles = [(e["x"], e["y"]) for e in X.exits(rom, OVERWORLD)
             if names.get(e["dest"], "").startswith("Island NNW of Australia")]
    continent = W.continents(W.load_world(rom.d), tiles)

    out, seen = [], set()

    def add(enter, world, leave):
        m = enter["dest"]
        if m in seen or m in SKIP:
            return
        seen.add(m)
        name = names.get(m, f"Map {m}").replace(" (auto)", "").replace(" - Entrance", "")
        region = 0
        if world == OVERWORLD:
            region = region_at(continent, leave["ax"] // 16, leave["ay"] // 16)
        place = (world, leave["ax"], leave["ay"])
        if m not in SKIP_INSIDE:
            # 118: not on the post of the pen, see kChicken in terra_rando_start.cpp
            out.append(Start(name, True, m, m, 0xA0 if m == 118 else enter["ax"], enter["ay"], enter["dir"],
                             enter["b490"], *place, region))
        if m != RA_TREE and m not in SKIP_OUTSIDE:
            out.append(Start(name, False, m, world, leave["ax"], leave["ay"], leave["dir"],
                             leave["b490"], *place, region))

    for world in (UNDERWORLD, OVERWORLD):
        # The overworld has 23 more, where no game was started yet.
        for alternatives in by_tile(X.exits(rom, world, 64)):
            e = first_visit(alternatives)
            if e["dest"] in way_out:     # else Ark could not leave in a new game
                add(e, world, way_out[e["dest"]])
    tree = next(e for e in X.exits(rom, LUMINA) if e["dest"] == RA_TREE)
    add(tree, OVERWORLD, way_out[LUMINA])
    count = collections.Counter(name for name, _ in {(s.name, s.owner) for s in out})
    return [s._replace(name=f"{s.name} ({s.owner})") if count[s.name] > 1 else s for s in out]


MU = 717


def mu(rom_path):
    """Mu, which only the story raises: a start by chance may be there, but it
    is no start to choose. Such a seed has Mu, and the ship in one of its two
    chests."""
    rom = X.Rom(rom_path)
    enter = next(e for e in X.exits(rom, OVERWORLD) if e["dest"] == MU)
    leave = next(e for e in X.exits(rom, MU) if e["dest"] == OVERWORLD)
    return Start("Mu", True, MU, MU, enter["ax"], enter["ay"], enter["dir"], enter["b490"],
                 OVERWORLD, leave["ax"], leave["ay"], 0)


def label(s):
    if s.inside:
        return s.name
    return f"{'Underworld' if s.out_map == UNDERWORLD else 'Overworld'}, outside {s.name}"


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    for s in starts(sys.argv[1]):
        print(f"{s.map:5} {s.x:5} {s.y:5} {s.dir} {s.b490:02X}  region {s.region}  {label(s)}")


if __name__ == "__main__":
    main()
