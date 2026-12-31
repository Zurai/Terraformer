#!/usr/bin/env python3
"""Ark's attacks for the preview on the Cosmetics page: src/terra_look_moves.inc.

  ark_moves.py ROM thrust=DIR flurry=DIR dash=DIR spin=DIR dive=DIR > src/terra_look_moves.inc

Each DIR has the scene dumps (script command "dump", SNESRECOMP_DUMP_DIR) of one attack to the
right, a dump per frame. Written are the frames, where their tiles lie in the ROM and where they
go, counted from the spot on the ground that Ark stands on. No pictures: those come from the
player's ROM.
"""
import glob
import json
import os
import sys

SIZES = {0: (8, 16), 1: (8, 32), 2: (8, 64), 3: (16, 32), 4: (16, 64), 5: (32, 64)}
REST = 24       # frames of standing after an attack


def tiles_of(rom, known, path):
    """[(x, y, big, palette, flip x, flip y, place in the ROM)] and the frame's number."""
    oam, vram, ram = (open(f"{path}.{part}.bin", "rb").read() for part in ("oam", "vram", "wram"))
    regs, info = (json.load(open(f"{path}.{part}.json")) for part in ("regs", "info"))
    left = (ram[0x966] | ram[0x967] << 8) - regs["hscroll"][1]
    top = (ram[0x968] | ram[0x969] << 8) - regs["vscroll"][1]
    small, large = SIZES[regs["obsel"] >> 5]
    out = []
    for i in range(128):
        x, y, tile, attr = oam[4 * i:4 * i + 4]
        high = oam[512 + i // 4] >> 2 * (i % 4)
        palette, size = attr >> 1 & 7, large if high & 2 else small
        x -= (high & 1) << 8
        y -= 256 if y >= 240 else 0
        if palette > 1 or 224 <= y or abs(x - left) > 64 or abs(y - top) > 64:
            continue
        at = (regs["obsel"] & 7) * 0x4000 + (tile | (attr & 1) << 8) * 32
        at += ((regs["obsel"] >> 3 & 3) * 0x2000) * (attr & 1)
        n = size // 8
        places = []
        for ty in range(n):
            for tx in range(n):
                q = (at & ~0x1FF | at + tx * 32 & 0x1FF) + ty * 0x200 & 0xFFFF
                chars = vram[q:q + 32]
                if chars not in known:
                    known[chars] = rom.find(chars) if any(chars) else None
                    if known[chars] == -1:
                        sys.exit(f"{path}: tile at VRAM {q:04X} is not in the ROM")
                places.append(known[chars])
        for k, place in enumerate(places):
            if place is None:
                continue
            tx, ty = k % n, k // n
            fx, fy = attr >> 6 & 1, attr >> 7
            out.append((x - left + 8 * (n - 1 - tx if fx else tx), y + 1 - top + 8 * (n - 1 - ty if fy else ty),
                        palette, fx, fy, place))
    return out, info["frame"]


def main():
    rom, known = open(sys.argv[1], "rb").read(), {}
    sprites, frames, moves, box = [], [], [], [0, 0, 0, 0]
    for arg in sys.argv[2:]:
        name, folder = arg.split("=", 1)
        shots = [tiles_of(rom, known, f[:-8]) for f in glob.glob(os.path.join(folder, "*.oam.bin"))]
        shots.sort(key=lambda s: s[1])
        stand = shots[-1][0]
        while len(shots) > 1 and shots[-2][0] == stand:
            shots.pop()
        while len(shots) > 1 and shots[0][0] == stand:
            shots.pop(0)
        first = len(frames)
        for i, (tiles, number) in enumerate(shots):
            ticks = shots[i + 1][1] - number if i + 1 < len(shots) else REST
            if len(frames) > first and frames[-1][3] == tiles:
                frames[-1][2] += ticks
                continue
            same = next((f for f in frames if f[3] == tiles), None)
            frames.append([same[0] if same else len(sprites), len(tiles), ticks, tiles])
            if not same:
                sprites += tiles
            for t in tiles:
                box = [min(box[0], t[0]), min(box[1], t[1]), max(box[2], t[0] + 8), max(box[3], t[1] + 8)]
        moves.append((name, first, len(frames) - first))
    print("/* Written by tools/re/ark_moves.py: where Ark's attacks lie in the ROM. The tiles")
    print(f" * reach from x {box[0]} to {box[2]} and y {box[1]} to {box[3]}. */")
    print("static const MoveTile kMoveTile[] = {      /* x, y, palette | mirrored | upside down, place */")
    line = "   "
    for x, y, palette, fx, fy, place in sprites:
        item = f" {{{x}, {y}, {palette | fx << 1 | fy << 2}, 0x{place:06X}}},"
        if len(line) + len(item) > 110:
            print(line)
            line = "   "
        line += item
    print(line + "\n};\nstatic const MoveFrame kMoveFrame[] = {     /* first tile, how many, for how long */")
    line = "   "
    for start, count, ticks, _ in frames:
        item = f" {{{start}, {count}, {ticks}}},"
        if len(line) + len(item) > 110:
            print(line)
            line = "   "
        line += item
    print(line + "\n};\nstatic const MoveFrames kMove[TERRA_MOVES] = {     /* first frame, how many */")
    for name, start, count in moves:
        print(f"    {{{start}, {count}}},   /* {name} */")
    print("};")


main()
