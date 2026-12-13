#!/usr/bin/env python3
"""Small linear 65816 disassembler for reverse engineering Terranigma.

Uses the decoder from the snesrecomp submodule. Tracks M/X through REP/SEP
(linear only, no control-flow analysis), so check widths after branches.

Usage:
  python tools/re/disasm.py <rom> <addr24 hex> [count] [--m 0|1] [--x 0|1]
  python tools/re/disasm.py <rom> --vectors
  python tools/re/disasm.py <rom> --hex <addr24 hex> [bytes]
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "snesrecomp", "recompiler"))

import snes65816 as s  # noqa: E402

MODE_FMT = {
    "IMM": "#${v}", "ABS": "${w:04X}", "ABS_X": "${w:04X},x", "ABS_Y": "${w:04X},y",
    "LONG": "${l:06X}", "LONG_X": "${l:06X},x", "DP": "${b:02X}", "DP_X": "${b:02X},x",
    "DP_Y": "${b:02X},y", "INDIR": "(${w:04X})", "INDIR_X": "(${w:04X},x)",
    "INDIR_Y": "(${b:02X}),y", "INDIR_LY": "[${b:02X}],y", "INDIR_L": "[${b:02X}]",
    "INDIR_DPX": "(${b:02X},x)", "DP_INDIR": "(${b:02X})", "STK": "${b:02X},s",
    "STK_IY": "(${b:02X},s),y", "REL": "${w:04X}", "REL16": "${w:04X}",
}


def mode_name(mode):
    for name in dir(s):
        if name.isupper() and getattr(s, name) == mode and name in MODE_FMT:
            return name
    return None


def fmt_operand(insn):
    name = mode_name(insn.mode)
    if name is None:
        return ""
    v = insn.operand
    if name == "IMM":
        return "#$%0*X" % ((insn.length - 1) * 2, v)
    if name in ("MVN", "MVP"):
        return ""
    return MODE_FMT[name].format(v=v, w=v & 0xFFFF, l=v & 0xFFFFFF, b=v & 0xFF)


def rom_offset(addr24):
    return s.rom_offset((addr24 >> 16) & 0xFF, addr24 & 0xFFFF)


def disasm(rom, addr24, count, m, x):
    bank = (addr24 >> 16) & 0xFF
    pc = addr24 & 0xFFFF
    for _ in range(count):
        off = rom_offset((bank << 16) | pc)
        insn = s.decode_insn(rom, off, pc, bank, m, x)
        if insn is None:
            print(f"${bank:02X}:{pc:04X}  {rom[off]:02X}           ???")
            return
        raw = " ".join(f"{b:02X}" for b in rom[off:off + insn.length])
        flags = f"m{m}x{x}"
        print(f"${bank:02X}:{pc:04X}  {raw:<12} {flags}  {insn.mnem.upper():<4} {fmt_operand(insn)}")
        if insn.mnem.lower() == "rep":
            if insn.operand & 0x20: m = 0
            if insn.operand & 0x10: x = 0
        elif insn.mnem.lower() == "sep":
            if insn.operand & 0x20: m = 1
            if insn.operand & 0x10: x = 1
        pc = (pc + insn.length) & 0xFFFF


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("addr", nargs="?")
    ap.add_argument("count", nargs="?", type=int, default=24)
    ap.add_argument("--m", type=int, default=1)
    ap.add_argument("--x", type=int, default=1)
    ap.add_argument("--vectors", action="store_true")
    ap.add_argument("--hex", action="store_true")
    a = ap.parse_args()
    rom = s.load_rom(a.rom)
    s.set_rom_mapping(s.detect_rom_mapping(rom))
    if a.vectors:
        base = rom_offset(0x00FFE0)
        names = ["-", "-", "COP", "BRK", "ABORT", "NMI", "-", "IRQ",
                 "-", "-", "COP(e)", "-", "ABORT(e)", "NMI(e)", "RESET(e)", "IRQ/BRK(e)"]
        for i, n in enumerate(names):
            v = rom[base + 2 * i] | (rom[base + 2 * i + 1] << 8)
            print(f"${0xFFE0 + 2 * i:04X}  {n:<10} ${v:04X}")
        return
    addr = int(a.addr, 16)
    if a.hex:
        off = rom_offset(addr)
        n = a.count
        for i in range(0, n, 16):
            print(f"${(addr + i) >> 16:02X}:{(addr + i) & 0xFFFF:04X}  " +
                  " ".join(f"{b:02X}" for b in rom[off + i:off + min(i + 16, n)]))
        return
    disasm(rom, addr, a.count, a.m, a.x)


if __name__ == "__main__":
    main()
