#!/usr/bin/env python3
"""Where Ark can walk on the overworld, and where the portal comes out.

On both world maps a tile below $A0 can be walked on ($80:C471); water,
mountains and lake shores are above. The Underworld is one piece: Crysta, the
five towers and the portal all reach each other on foot. The overworld is
about twenty pieces. The vanilla portal cave stands in one of them (the north
of South America), so a game that begins anywhere else needs the ship, which
lands at the jetties (sail()), or a way down of its own (portal_tile()).

Usage: world.py ROM     list every overworld start: can it reach the sea, and
                        the tile for a portal of its own
"""

import collections
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "re"))
import exits as X  # noqa: E402
import worldmap as W  # noqa: E402

SOLID = 0xA0
MOUNTAIN = {0xC3, 0xC4, 0xC5, 0xC9, 0xCB, 0xCC, 0xCD, 0xD3, 0xD4, 0xD5, 0xD6, 0xD8, 0xD9,
            0xE0, 0xE1, 0xE8, 0xE9}
PLAIN = {0x00, 0x03, 0x0B, 0x1A, 0x1B, 0x22, 0x23, 0x2C, 0x2D, 0x31, 0x35, 0x39, 0x60}
FOREST = {0x28, 0x29, 0x2A, 0x2B, 0x34, 0x38, 0x3A, 0x02}
CAVE = (208, 141)          # the vanilla portal cave; Ark walks out to the south
DOCK_TABLE = 0x99FAF3      # where the ship lands, 14 bytes each ($C4:FA52)

# The jetties the randomizer adds (src/terra_rando_world.cpp): x, y, ship lies north.
NEW_DOCKS = [(215, 133, True), (199, 132, False), (192, 126, False), (201, 107, False),
             (216, 60, False), (32, 100, False), (73, 112, False), (87, 116, False),
             (63, 123, False)]
NO_ICEBERG = (215, 61)


# The bridge at Colorado, built from the east: the tiles beside it.
BANK_EAST, BANK_WEST = (195, 107), (191, 107)
# Guiana, by vine and ledges between South and North America: in front of it.
GUIANA_EAST, GUIANA_WEST = (205, 132), (202, 132)
GREENLAND = (216, 60, False)     # with "greenland_jetty" only
# The gulls between South America and Greenland: where Ark comes out (maps 1046, 1048).
GULL_SOUTH, GULL_GREENLAND = (209, 166), (225, 43)
TOWER_SEA = (253, 159)      # the ship sails right into the Mermaid Tower, from the south


class Overworld:
    def __init__(self, rom_path):
        rom = X.Rom(rom_path)
        self.tiles = W.load_world(rom.d)
        self.doors = set()      # tiles that lead somewhere: no way across
        self.taken = set()      # these and their neighbours
        exits = [e for e in X.exits(rom, 2) if e["dest"] != 5]      # 5: the runways
        for e in exits:
            for y in range(e["y"] - 1, e["y"] + e["h"] + 1):
                for x in range(e["x"] - 1, e["x"] + e["w"] + 1):
                    self.taken.add((x % 256, y))
                    if 0 <= x - e["x"] < e["w"] and 0 <= y - e["y"] < e["h"]:
                        self.doors.add((x % 256, y))
        self.door_tiles = collections.defaultdict(set)      # by the map behind
        for e in exits:
            self.door_tiles[e["dest"]] |= {((e["x"] + i) % 256, e["y"] + j)
                                           for i in range(e["w"]) for j in range(e["h"])}
        self.docks = set()      # the game's own, north: where the ship lies
        a = DOCK_TABLE
        while rom.b(a) != 0xFF:
            x, y = rom.b(a), rom.b(a + 1)
            if rom.w(a + 4) == 0x400 and not rom.w(a + 6) and self.tiles[y * 256 + x] not in (0xAA, 0xAB):
                self.docks.add((x, y, False))
            a += 14
        self.passes = self.find_passes(rom)
        self.runways = self.find_runways(rom)
        names = X.load_names(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                          "..", "..", "data", "maps.txt"))
        # As tools/re/worldmap.py --mask: these two islands are Australia's.
        self.continent = W.continents(self.tiles, [
            (e["x"], e["y"]) for e in X.exits(rom, 2)
            if names.get(e["dest"], "").startswith("Island NNW of Australia")])

    @staticmethod
    def find_runways(rom):
        """Tiles $90-$9F, where A starts the airplane ($C4:E28D), among the
        swaps of conditions $09 and $0F (see find_passes)."""
        out = set()
        for row in range(1, 257):
            a = rom.w(0x9A0000 + 2 * row)
            while a and rom.w(0x9A0000 + a) != 0xFFFF:
                if rom.w(0x9A0000 + a) == 2 and rom.w(0x9A0000 + a + 2) in (0x09, 0x0F):
                    for i in range(rom.w(0x9A0000 + a + 6) + 1):
                        if 0x90 <= rom.b(0x9A0000 + rom.w(0x9A0000 + a + 4) + i) < 0xA0:
                            out.add((rom.b(0x9A0000 + a + 8) + i, row - 1))
                a += 10
        return out

    @staticmethod
    def find_passes(rom):
        """Tiles that Ark can walk on once the humans are back: the swaps of
        condition 0. One pointer per row at $9A:0000, entries map, condition,
        tiles, count - 1, x, y (low bits, the row says which)."""
        tiles, out = W.load_world(rom.d), set()
        for row in range(1, 257):
            a = rom.w(0x9A0000 + 2 * row)
            if not a:
                continue
            a += 0x9A0000
            while rom.w(a) != 0xFFFF:
                if rom.w(a) == 2 and rom.w(a + 2) == 0:
                    for i in range(rom.w(a + 6) + 1):
                        x, y = rom.b(a + 8) + i, row - 1
                        assert y % 64 == rom.b(a + 9) % 64
                        if tiles[y * 256 + x] >= SOLID > rom.b(0x9A0000 + rom.w(a + 4) + i):
                            out.add((x, y))
                a += 10
        return out

    def walkable(self, x, y):
        return 0 <= y < 256 and self.tiles[y * 256 + x % 256] < SOLID

    def ship_sails(self):
        """Tiles of the open sea ($80:C47F: $A0-$BF), from off Liotto. The game puts no
        iceberg beside the jetty of Greenland (src/terra_world.c, Rebuild)."""
        seen, queue = {(224, 160)}, [(224, 160)]
        while queue:
            x, y = queue.pop()
            for n in (((x + 1) % 256, y), ((x - 1) % 256, y), (x, y + 1), (x, y - 1)):
                if n not in seen and 0 <= n[1] < 256 and (n == NO_ICEBERG or
                                                          0xA0 <= self.tiles[n[1] * 256 + n[0]] < 0xC0):
                    seen.add(n)
                    queue.append(n)
        return seen

    def travel(self, start, present, docks, humans=False, plane=False, bridge=False, vine=False, gull=False):
        """Tiles Ark gets to; present: continents that are there; docks: the
        jetties, empty without the ship; humans: the passes are open; plane:
        he flies from one airfield to another; bridge: it stands at Colorado
        once he has been on its east bank; vine: it grows in Guiana;
        gull: it flies between South America and Greenland."""
        runways = self.runways if plane else set()
        land = {(x, y) for x, y, _ in docks}

        def dry(x, y):
            return self.continent[y * 256 + x] in present

        seen, queue = {start}, collections.deque([start])
        while queue:
            x, y = queue.popleft()
            near = {(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)}
            if (x, y) in land:
                seen.add(TOWER_SEA)
            for n in near | (land if (x, y) in land else set()) | (runways if (x, y) in runways else set()) | \
                    ({BANK_WEST} if bridge and (x, y) == BANK_EAST else set()) | \
                    ({GUIANA_EAST, GUIANA_WEST} if vine and (x, y) in (GUIANA_EAST, GUIANA_WEST) else set()) | \
                    ({GULL_SOUTH, GULL_GREENLAND} if gull and (x, y) in (GULL_SOUTH, GULL_GREENLAND) else set()):
                n = (n[0] % 256, n[1])
                if n not in seen and 0 <= n[1] < 256 and dry(*n) and n not in self.doors and \
                        (n in land or n in runways or self.walkable(*n) or humans and n in self.passes):
                    seen.add(n)
                    queue.append(n)
        return seen

    def at_door(self, seen, m):
        """Ark stands in front of an entrance to map m."""
        return any(n in seen for x, y in self.door_tiles[m]
                   for n in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))

    def walk(self, x, y, without=None):
        """Tiles in reach on foot -> steps."""
        steps, queue = {(x, y): 0}, collections.deque([(x, y)])
        while queue:
            x, y = queue.popleft()
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                n = (nx % 256, ny)
                if n not in steps and n != without and n not in self.doors and self.walkable(*n):
                    steps[n] = steps[x, y] + 1
                    queue.append(n)
        return steps

    def portal_tile(self, x, y):
        """Tile for the cave mouth near (x, y): best in a mountain, else on
        open ground where it blocks no way. None: no room."""
        steps = self.walk(x, y)
        here = self.continent[y * 256 + x]
        spots = []
        for (sx, sy), n in steps.items():
            cx, cy = sx, sy - 1                 # Ark walks out to the south
            if not 2 <= n <= 24 or cy < 0 or (cx, cy) in self.taken or (sx, sy) in self.taken:
                continue
            tile = self.tiles[cy * 256 + cx]
            if here and self.continent[cy * 256 + cx] != here:
                continue                        # would sink with its continent
            if tile in MOUNTAIN:
                spots.append((n, cx, cy, False))
            elif (cx, cy) in steps:
                cost = n + (8 if tile in PLAIN else 16 if tile in FOREST else 99)
                spots.append((cost + (0 if abs(cx - x) >= 2 else 200), cx, cy, True))
        least = None
        for cost, cx, cy, ground in sorted(spots):
            lost = len(steps) - 1 - len(self.walk(x, y, (cx, cy))) if ground else 0
            if lost == 0 and cost < 200:
                return cx, cy
            if least is None or lost < least[0]:
                least = (lost, cx, cy)
        return least and least[1:]              # tiny islands: what cuts off least


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    import starts as S
    world = Overworld(sys.argv[1])
    for s in S.starts(sys.argv[1]):
        if s.out_map == 2:
            at = (s.out_x // 16, s.out_y // 16)
            spot = world.portal_tile(*at)
            docks = world.docks | set(NEW_DOCKS)
            sea = CAVE[0] in {x for x, y in world.travel(at, set(range(6)), docks) if y == CAVE[1] + 1}
            print(f"{S.label(s):50} {at} {'coast' if sea else 'inland'} -> {spot} "
                  f"{'mountain' if spot and world.tiles[spot[1] * 256 + spot[0]] in MOUNTAIN else ''}")


if __name__ == "__main__":
    main()
