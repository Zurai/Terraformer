#!/usr/bin/env python3
"""List every item ID of a Terranigma (EU) ROM with its name and category.

Names come from the pointer table at $D2:81A4 (decoded by chests.py, with
both dictionaries). IDs whose name is only a number ("Item 27", "151") or
empty are placeholders and left out unless --all is given.

Categories follow the ID ranges seen in the inventory code ($8D:9732 maps
an ID to its inventory page) and the item names:
  $01-$0A ring (magic)    $0B-$0F pin (magic)    $10-$1A consumable
  $30-$5E key/quest item  $7A-$7F special        $80-$9F weapon
  $A0-$BF armor           $C0-$C3 drink

Usage: items.py ROM [--md out.md] [--all]
"""

import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chests import Rom, decode_name  # noqa: E402

CATEGORIES = [
    (0x01, 0x0A, "Ring (Magie)"),
    (0x0B, 0x0F, "Pin (Magie)"),
    (0x10, 0x1A, "Verbrauchsitem"),
    (0x30, 0x5E, "Key-/Quest-Item"),
    (0x7A, 0x7F, "Spezial"),
    (0x80, 0x9F, "Waffe"),
    (0xA0, 0xBF, "Rüstung"),
    (0xC0, 0xC3, "Drink"),
]


def category(item):
    for lo, hi, name in CATEGORIES:
        if lo <= item <= hi:
            return name
    return "?"


def is_placeholder(name):
    return not name or re.fullmatch(r"(Item )?\d+|\?+", name) is not None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--md")
    ap.add_argument("--all", action="store_true")
    args = ap.parse_args()
    rom = Rom(args.rom)

    out = open(args.md, "w", encoding="utf-8") if args.md else sys.stdout
    print("| ID | Name | Kategorie |", file=out)
    print("|---|---|---|", file=out)
    count = 0
    for item in range(0x100):
        name = decode_name(rom, item)
        if item == 0 or (is_placeholder(name) and not args.all):
            continue
        count += 1
        print(f"| `${item:02X}` | {name} | {category(item)} |", file=out)
    if args.md:
        out.close()
    print(f"{count} items", file=sys.stderr)


if __name__ == "__main__":
    main()
