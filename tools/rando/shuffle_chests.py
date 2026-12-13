#!/usr/bin/env python3
"""Write a seed file that shuffles the contents of Terranigma's chests.

No logic yet: chest contents are permuted at random. By default key items
(chest type $08: keys, quest items) stay in their vanilla chests so the
game stays beatable; --include-key-items shuffles them too and can softlock.

The seed file is read by the chest hook (src/terra_chest.c) from the game's
working directory (seed.txt, or the path in TERRA_SEED):

    chest <flag> <item>      both hex; flag = chest flag from the chest list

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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--seed", type=int, default=None)
    ap.add_argument("--out", default="seed.txt")
    ap.add_argument("--include-key-items", action="store_true")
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

    pool = [c for c in locations.values()
            if args.include_key_items or c["type"] != KEY_ITEM_TYPE]
    items = [c["item"] for c in pool]
    rng = random.Random(seed)
    rng.shuffle(items)

    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("# Terranigma Randomizer seed\n")
        f.write(f"# seed {seed}\n")
        f.write(f"# mode: chest shuffle, key items "
                f"{'shuffled' if args.include_key_items else 'vanilla'}, no logic\n")
        f.write(f"# {len(pool)} chests\n\n")
        for c, item in sorted(zip(pool, items), key=lambda p: (p[0]["map"], p[0]["flag"])):
            f.write(f"chest {c['flag']:03X} {item:04X}"
                    f"   # map {c['map']} ({c['x']},{c['y']}): "
                    f"{item_label(rom, c['item'])} -> {item_label(rom, item)}\n")

    print(f"seed {seed}: {len(pool)} chests -> {args.out}", file=sys.stderr)


if __name__ == "__main__":
    main()
