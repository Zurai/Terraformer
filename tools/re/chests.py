#!/usr/bin/env python3
"""Dump every chest from the per-map chest lists in a Terranigma (EU) ROM.

Layout (see the vault note "Terranigma Truhen und Inventar"):
  pointer table $99:D859, one word per map (index = map * 2), each word a
  pointer into bank $99 to that map's chest list; $E105 is the shared empty
  list. A list is a run of entries ended by $FF:

    type & $C0 == $00   7 bytes  x y type item flag
    type & $80          9 bytes  x y type cond item flag
                        (chest only exists once story flag `cond` is set)
    type & $40         11 bytes  x y type cond item_unset item_set flag
                        (content depends on story flag `cond`)

  The opened flag of a chest is flag + $500 in the flag bitfield at $7E:06C0.
  Items with bit 15 set are not inventory items (money, presumably).

Usage: chests.py ROM [--csv out.csv] [--md out.md]
"""

import argparse
import csv
import sys

PTR_TABLE = 0x99D859
EMPTY_LIST = 0xE105
NAME_TABLE = 0xD281A4


def rom_off(addr24):
    return addr24 & 0x3FFFFF


class Rom:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.d = f.read()

    def b(self, a):
        return self.d[rom_off(a)]

    def w(self, a):
        o = rom_off(a)
        return self.d[o] | (self.d[o + 1] << 8)


# Text encoding: letters and digits are ASCII - 32, $20 is a space, plus a
# few punctuation codes; $63-$6C are the digits 0-9. E5 xx / E6 xx insert
# word xx from one of two dictionaries (word pointers into bank $D2, each
# word ends with $D4): $D2:C793 and $D2:D2BB.
DICT_TABLES = {0xE5: 0xD2C793, 0xE6: 0xD2D2BB}
PUNCT = {0x20: " ", 0x6D: "!", 0x6E: ",", 0x76: "'", 0x7C: "-", 0x7F: "."}


def decode_text(rom, addr24, limit=60, depth=0):
    """Decode a $D4-terminated text string (item names, dictionary words)."""
    d = rom.d
    o = rom_off(addr24)
    out = []
    while len(out) < limit:
        c = d[o]
        if c in (0xD4, 0x00):
            break
        if c == 0xC9:           # formatting code + one argument byte
            o += 2
            continue
        if c in DICT_TABLES and depth == 0:
            word = rom.w(DICT_TABLES[c] + 2 * d[o + 1])
            out.append(decode_text(rom, 0xD20000 | word, limit, depth + 1))
            o += 2
            continue
        if c >= 0xC0:           # other control code + argument
            out.append("?")
            o += 2
            continue
        if c in PUNCT:
            out.append(PUNCT[c])
        elif 0x63 <= c <= 0x6C:
            out.append(chr(ord("0") + c - 0x63))
        elif 0x20 < c + 32 < 0x7F:
            out.append(chr(c + 32))
        else:
            out.append("?")
        o += 1
    return "".join(out)


def decode_name(rom, item):
    """Item name from the pointer table at $D2:81A4."""
    if item & 0x8000 or item >= 0x200:
        return ""
    return " ".join(decode_text(rom, 0xD20000 | rom.w(NAME_TABLE + 2 * item)).split())


def map_count(rom):
    """The pointer table runs up to the first list it points at."""
    ptrs = [rom.w(PTR_TABLE + 2 * i) for i in range(0x400)]
    first_list = min(p for p in ptrs if p >= 0x8000)
    return (first_list - (PTR_TABLE & 0xFFFF)) // 2


def chests(rom):
    for m in range(map_count(rom)):
        ptr = rom.w(PTR_TABLE + 2 * m)
        if ptr == EMPTY_LIST:
            continue
        a = 0x990000 | ptr
        for idx in range(64):
            if rom.b(a) == 0xFF:
                break
            x, y, typ = rom.b(a), rom.b(a + 1), rom.b(a + 2)
            c = dict(map=m, list=ptr, index=idx, x=x, y=y, type=typ,
                     cond=None, item=None, item_alt=None, flag=None)
            if typ & 0x80:
                c.update(cond=rom.w(a + 3), item=rom.w(a + 5), flag=rom.w(a + 7))
                a += 9
            elif typ & 0x40:
                c.update(cond=rom.w(a + 3), item=rom.w(a + 5),
                         item_alt=rom.w(a + 7), flag=rom.w(a + 9))
                a += 11
            else:
                c.update(item=rom.w(a + 3), flag=rom.w(a + 5))
                a += 7
            yield c


def item_label(rom, item):
    if item is None:
        return ""
    if item & 0x8000:
        return f"Geld? (${item & 0x7FFF:X})"
    name = decode_name(rom, item)
    return f"${item:02X} {name}" if name else f"${item:02X}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--csv")
    ap.add_argument("--md")
    args = ap.parse_args()
    rom = Rom(args.rom)
    rows = list(chests(rom))

    if args.csv:
        with open(args.csv, "w", newline="", encoding="utf-8") as f:
            wr = csv.writer(f)
            wr.writerow(["map", "list", "index", "x", "y", "type", "cond",
                         "item", "item_name", "item_alt", "item_alt_name",
                         "flag", "opened_flag"])
            for c in rows:
                wr.writerow([
                    c["map"], f"{c['list']:04X}", c["index"], c["x"], c["y"],
                    f"{c['type']:02X}",
                    "" if c["cond"] is None else f"{c['cond']:04X}",
                    f"{c['item']:04X}", item_label(rom, c["item"]),
                    "" if c["item_alt"] is None else f"{c['item_alt']:04X}",
                    item_label(rom, c["item_alt"]),
                    f"{c['flag']:04X}", f"{c['flag'] + 0x500:04X}"])

    flags = {}
    for c in rows:
        flags.setdefault(c["flag"], []).append(c["map"])
    print(f"maps={map_count(rom)} entries={len(rows)} "
          f"unique_flags={len(flags)}", file=sys.stderr)

    out = open(args.md, "w", encoding="utf-8") if args.md else sys.stdout
    print("| Map | X,Y | Typ | Inhalt | Flag |", file=out)
    print("|---|---|---|---|---|", file=out)
    for c in rows:
        content = item_label(rom, c["item"])
        if c["type"] & 0x80:
            content += f" (erst ab Flag ${c['cond']:X})"
        if c["type"] & 0x40:
            content += (f" / ab Flag ${c['cond']:X}: "
                        f"{item_label(rom, c['item_alt'])}")
        others = [m for m in flags[c["flag"]] if m != c["map"]]
        dup = f" (auch Map {', '.join(map(str, others))})" if others else ""
        print(f"| {c['map']} | {c['x']},{c['y']} | {c['type']:02X} | "
              f"{content} | ${c['flag']:X}{dup} |", file=out)
    if args.md:
        out.close()


if __name__ == "__main__":
    main()
