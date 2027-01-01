#!/usr/bin/env python3
"""Render the Terranigma (EU) overworld and split it into continents.

The overworld (map 2 on foot, map 5 in flight) is 256 x 256 tiles of 16 px,
one byte per tile, stored raw in the ROM:

  rows   0-127  $D9:0000-$D9:7FFF
  rows 128-255  $DB:8000-$DB:FFFF

The game streams 64 rows at a time into the ring buffer $7E:A000-$DFFF
(buffer row = world row mod 64). Deep ocean is tile $AA/$AB; the thin
lines around the coasts are other water tiles (WATER below).

Each tower revives one continent (sign texts at $D2:B8xx, "On this day,
... was resurrected" at $D2:DExx):
  1 Eurasia, 2 South America, 3 Africa, 4 North America, 5 Australia

Continents come from a flood fill of the land, with two cuts where the real
continents touch (Sinai between Eurasia and Africa, Panama between the
Americas); islands take the nearest continent. Antarctica has no tower and
gets 0.

Usage: worldmap.py ROM [--png world.png] [--mask continents.bin]
                       [--maps maps.txt]   (labels the town entrances)
The mask is 65536 bytes, row by row: 0 none, 1-5 the tower number.
"""

import argparse
import collections
import sys

NORTH = 0x190000          # file offsets of the two halves
SOUTH = 0x1B8000
WATER = {0xAA, 0xAB, 0xA6, 0xA7, 0xAE, 0xAF, 0xC6, 0xC7, 0xCE, 0xCF} | set(range(0xB2, 0xC0))
NAMES = {1: "Eurasia", 2: "South America", 3: "Africa", 4: "North America", 5: "Australia"}
COLORS = {0: (30, 60, 170), 1: (220, 180, 90), 2: (90, 200, 110), 3: (230, 120, 60),
          4: (170, 120, 220), 5: (230, 220, 80)}


def load_world(rom):
    return rom[NORTH:NORTH + 0x8000] + rom[SOUTH:SOUTH + 0x8000]


def land_components(world):
    """8-connected land components, wrapping east-west. Returns labels, cells."""
    land = [v not in WATER for v in world]
    label = [0] * 65536
    comps = {}
    for start in range(65536):
        if not land[start] or label[start]:
            continue
        n = len(comps) + 1
        label[start] = n
        stack, cells = [start], []
        while stack:
            c = stack.pop()
            cells.append(c)
            x, y = c % 256, c // 256
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    if not 0 <= y + dy < 256:
                        continue
                    t = (y + dy) * 256 + (x + dx) % 256
                    if land[t] and not label[t]:
                        label[t] = n
                        stack.append(t)
        comps[n] = cells
    return label, comps


def is_africa(x, y):
    """South of the Mediterranean and west of the Red Sea. From row 121 on the
    Horn of Africa touches Arabia: in rows 121-123 the mouth of the Red Sea is at
    x 61 and Arabia's tip east of it, from row 124 on there is only the Horn.
    Seed files from before "world 2" have x 72 in rows 121-123 too
    (src/terra_rando_world.cpp IsAfrica)."""
    if y >= 124:
        return x < 72
    if y >= 121:
        return x < 62
    if y >= 117:
        return x < 61
    if y >= 106:
        return x < 56 + (y - 106) * 3 // 10
    return y >= 101 and x < 56 and not (x < 35 and y <= 102)    # but Spain


def continents(world, extra_aus=()):
    """Per-tile continent number (0 = water or Antarctica)."""
    label, comps = land_components(world)
    by_size = sorted(comps, key=lambda k: -len(comps[k]))
    eurafrica, americas = by_size[0], by_size[1]
    australia = next(k for k in by_size if 165 * 256 + 110 in comps[k])
    antarctica = next(k for k in comps if min(c // 256 for c in comps[k]) >= 210)
    seed = [0] * 65536
    for c in comps[eurafrica]:
        seed[c] = 3 if is_africa(c % 256, c // 256) else 1
    for c in comps[americas]:
        x, y = c % 256, c // 256
        seed[c] = 2 if (y >= 127 or (y >= 125 and x >= 193)) else 4
    for c in comps[australia]:
        seed[c] = 5
    for x, y in extra_aus:       # islands named after Australia
        for c in comps.get(label[y * 256 + x], ()):
            seed[c] = 5
    # every other tile takes the nearest seeded continent
    dist = [s != 0 for s in seed]
    queue = collections.deque(i for i in range(65536) if seed[i])
    while queue:
        i = queue.popleft()
        x, y = i % 256, i // 256
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if not 0 <= y + dy < 256:
                continue
            j = (y + dy) * 256 + (x + dx) % 256
            if not dist[j]:
                dist[j] = True
                seed[j] = seed[i]
                queue.append(j)
    # and an island goes with most of its own
    for k, tiles in comps.items():
        if k not in (eurafrica, americas):
            count = [sum(seed[c] == n for c in tiles) for n in range(6)]
            for c in tiles:
                seed[c] = count.index(max(count))
    return [seed[i] if label[i] and label[i] != antarctica else 0 for i in range(65536)]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("rom")
    ap.add_argument("--png", help="write a picture of the continents")
    ap.add_argument("--mask", help="write the 64 KB continent mask")
    ap.add_argument("--maps", help="maps.txt, to label the town entrances")
    args = ap.parse_args()
    with open(args.rom, "rb") as f:
        rom = f.read()
    world = load_world(rom)

    entrances = []
    if args.maps:
        sys.path.insert(0, __file__.rsplit("/", 1)[0].rsplit("\\", 1)[0])
        import exits as X
        r = X.Rom(args.rom)
        names = X.load_names(args.maps)
        for e in X.exits(r, 2):
            entrances.append((e["x"], e["y"], names.get(e["dest"], str(e["dest"])).split(" - ")[0]))
    extra = [(x, y) for x, y, n in entrances if n.startswith("Island NNW of Australia")]
    mask = continents(world, extra)

    count = collections.Counter(mask)
    for k in range(1, 6):
        towns = sorted({n for x, y, n in entrances if mask[y * 256 + x] == k})
        print(f"{k} {NAMES[k]:14} {count[k]:5d} tiles  {', '.join(towns)}")
    if args.mask:
        with open(args.mask, "wb") as f:
            f.write(bytes(mask))
    if args.png:
        from PIL import Image, ImageDraw
        img = Image.new("RGB", (256, 256))
        for i, v in enumerate(mask):
            land = world[i] not in WATER
            img.putpixel((i % 256, i // 256), COLORS[v] if v or not land else (240, 240, 240))
        img = img.resize((768, 768), Image.NEAREST)
        draw = ImageDraw.Draw(img)
        for k in range(1, 6):
            draw.rectangle([8, 8 + (k - 1) * 18, 22, 22 + (k - 1) * 18], fill=COLORS[k])
            draw.text((28, 9 + (k - 1) * 18), f"Tower {k}: {NAMES[k]}", fill=(255, 255, 255))
        for x, y, _ in entrances:
            draw.rectangle([x * 3 - 2, y * 3 - 2, x * 3 + 2, y * 3 + 2], outline=(255, 255, 255))
        img.save(args.png)


if __name__ == "__main__":
    sys.exit(main())
