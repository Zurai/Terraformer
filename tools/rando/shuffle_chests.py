#!/usr/bin/env python3
"""Write a seed file that shuffles the contents of Terranigma's chests.

No logic yet: the contents of all chests and of a few safe NPC gifts are
permuted at random. By default key items
(chest type $08: keys, quest items) stay in their vanilla chests so the
game stays beatable; --include-key-items shuffles them too and can softlock.

The seed file is read by the chest hook (src/terra_chest.c) from the game's
working directory (seed.txt, or the path in TERRA_SEED):

    chest <flag> <item>      both hex; flag = chest flag from the chest list
    gift  <site> <item>      site = ROM address of the COP $54/$60 byte

Usage:
  shuffle_chests.py ROM [--seed N] [--out seed.txt] [--include-key-items]
"""

import argparse
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "re"))
from chests import Rom, chests, item_label  # noqa: E402

KEY_ITEM_TYPE = 0x08

# Script gifts (COP $54/$60) that are safe to shuffle without logic:
# equipment handed out once, not a story requirement, no second variant.
# Site = ROM address of the COP byte. See the vault note
# "Terranigma Item-Quellen". Not yet confirmed in game one by one.
SAFE_GIFTS = {
    0xC8C9C8: 0xBF,  # ElleCape
    0xC98429: 0x0D,  # Bone Pin
    0xCC806F: 0x0F,  # WaterPin
    0xCFA6E8: 0x0E,  # Horn Pin
    0xD68324: 0x0B,  # GrassPin
    0xD894A3: 0x0C,  # Wind Pin
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--seed", type=int, default=None)
    ap.add_argument("--out", default="seed.txt")
    ap.add_argument("--include-key-items", action="store_true")
    ap.add_argument("--no-gifts", action="store_true",
                    help="leave NPC/script gifts vanilla")
    args = ap.parse_args()

    seed = args.seed if args.seed is not None else random.SystemRandom().randrange(1 << 31)
    rom = Rom(args.rom)

    # One location per chest flag (some chests appear on two map variants).
    # Flag 0 marks unsaved pickups (the logs on map 722): leave them alone.
    locations = {}
    for c in chests(rom):
        if c["flag"] == 0 or c["flag"] in locations:
            continue
        if c["type"] & 0x40:
            continue  # two contents depending on a flag; none in the EU ROM
        locations[c["flag"]] = c

    pool = [dict(c, kind="chest") for c in locations.values()
            if args.include_key_items or c["type"] != KEY_ITEM_TYPE]
    if not args.no_gifts:
        for site, item in SAFE_GIFTS.items():
            o = site & 0x3FFFFF
            if rom.d[o:o + 3] != bytes([0x02, rom.d[o + 1], item]) or rom.d[o + 1] not in (0x54, 0x60):
                sys.exit(f"gift site ${site:06X} does not hold item ${item:02X}: wrong ROM?")
            pool.append(dict(kind="gift", site=site, item=item))
    # Gifts always add to the inventory, so money may only land in chests.
    gifts = [p for p in pool if p["kind"] == "gift"]
    items = [p["item"] for p in pool]
    rng = random.Random(seed)
    for _ in range(1000):
        rng.shuffle(items)
        if all(not (items[pool.index(g)] & 0x8000) for g in gifts):
            break
    else:
        sys.exit("could not place gifts without money")

    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Terranigma Randomizer seed\n")
        f.write(f"# seed {seed}\n")
        f.write(f"# mode: chest shuffle, key items "
                f"{'shuffled' if args.include_key_items else 'vanilla'}, no logic\n")
        f.write(f"# {len(pool) - len(gifts)} chests, {len(gifts)} gifts\n\n")
        placed = list(zip(pool, items))
        for c, item in sorted((p for p in placed if p[0]["kind"] == "chest"),
                              key=lambda p: (p[0]["map"], p[0]["flag"])):
            f.write(f"chest {c['flag']:03X} {item:04X}"
                    f"   # map {c['map']} ({c['x']},{c['y']}): "
                    f"{item_label(rom, c['item'])} -> {item_label(rom, item)}\n")
        if gifts:
            f.write("\n")
        for g, item in sorted((p for p in placed if p[0]["kind"] == "gift"),
                              key=lambda p: p[0]["site"]):
            f.write(f"gift {g['site']:06X} {item:04X}"
                    f"   # {item_label(rom, g['item'])} -> {item_label(rom, item)}\n")

    print(f"seed {seed}: {len(pool) - len(gifts)} chests, {len(gifts)} gifts -> {args.out}",
          file=sys.stderr)


if __name__ == "__main__":
    main()
