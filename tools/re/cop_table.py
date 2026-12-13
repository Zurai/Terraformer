#!/usr/bin/env python3
"""Dump Terranigma's COP script command table.

The COP vector ($00:800F -> $80:8378) reads the byte after COP as a command
index and jumps through a 256-entry word table at $80:83B2. Arguments follow
inline; each handler returns through a shared epilogue that skips its
argument bytes ("LDA $36 / ... / STA $02,s / RTI").

For every command this prints the handler address and the argument length
inferred from the first epilogue the handler reaches in a short linear scan
(following JMP/BRA/BRL into the same bank). "?" means not found within the
scan limit.

Usage: python tools/re/cop_table.py <rom> [--csv out.csv]
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "snesrecomp", "recompiler"))

import snes65816 as s  # noqa: E402

TABLE_BANK = 0x80
TABLE_ADDR = 0x83B2
SCAN_LIMIT = 160


def off(bank, addr):
    return s.rom_offset(bank, addr)


def find_epilogues(rom, bank, start, end):
    """Map epilogue PC -> argument byte count.

    Pattern: A5 36, then INC A (1A) * n  or  18 69 nn 00 (CLC/ADC #n),
    then 83 02 (STA $02,s), 40 (RTI).
    """
    epi = {}
    pc = start
    while pc < end:
        o = off(bank, pc)
        if rom[o] == 0xA5 and rom[o + 1] == 0x36:
            p = o + 2
            n = 0
            while rom[p] == 0x1A:
                n += 1
                p += 1
            if n == 0 and rom[p] == 0x18 and rom[p + 1] == 0x69:
                n = rom[p + 2] | (rom[p + 3] << 8)
                p += 4
            if rom[p] == 0x83 and rom[p + 1] == 0x02 and rom[p + 2] == 0x40:
                epi[pc] = n
        pc += 1
    return epi


def scan_handler(rom, bank, pc, epilogues):
    """Follow the handler linearly. Arguments consumed = epilogue skip plus
    every `INC $36` (E6 36) on the way, since handlers that read arguments
    themselves advance the pointer that way."""
    m, x = 0, 0  # the dispatcher runs with REP #$20 and X from the caller
    seen = set()
    steps = 0
    incs = 0
    while steps < SCAN_LIMIT:
        if pc in epilogues:
            return epilogues[pc] + incs, pc
        if pc in seen:
            return None, pc
        seen.add(pc)
        if pc < 0x8000:
            return None, pc
        try:
            insn = s.decode_insn(rom, off(bank, pc), pc, bank, m, x)
        except AssertionError:
            return None, pc
        if insn is None:
            return None, pc
        if insn.opcode == 0xE6 and insn.operand == 0x36:
            incs += 1
        mn = insn.mnem.lower()
        if mn == "rep":
            if insn.operand & 0x20: m = 0
            if insn.operand & 0x10: x = 0
        elif mn == "sep":
            if insn.operand & 0x20: m = 1
            if insn.operand & 0x10: x = 1
        if mn in ("jmp", "bra", "brl") and insn.length in (2, 3) and \
                (insn.opcode in (0x4C, 0x80, 0x82)):
            pc = insn.operand & 0xFFFF
        elif mn in ("rti", "rts", "rtl"):
            return ("own-" + mn), pc
        else:
            pc = (pc + insn.length) & 0xFFFF
        steps += 1
    return None, pc


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--csv")
    a = ap.parse_args()
    rom = s.load_rom(a.rom)
    s.set_rom_mapping(s.detect_rom_mapping(rom))

    handlers = []
    for i in range(256):
        o = off(TABLE_BANK, TABLE_ADDR + 2 * i)
        handlers.append(rom[o] | (rom[o + 1] << 8))
    lo = min(handlers + [0x8390])
    hi = max(handlers) + 0x200
    epilogues = find_epilogues(rom, TABLE_BANK, 0x8380, min(hi, 0xFFF0))

    print("Epilogues:", ", ".join(f"${pc:04X}=+{n}" for pc, n in sorted(epilogues.items())))
    rows = []
    for i, h in enumerate(handlers):
        n, end = scan_handler(rom, TABLE_BANK, h, epilogues)
        rows.append((i, h, n, end))
        args = "?" if n is None else str(n)
        print(f"COP #${i:02X}  handler $80:{h:04X}  args {args:>7}  (exit ${end:04X})")
    if a.csv:
        with open(a.csv, "w", encoding="utf-8") as f:
            f.write("cop,handler,args,exit\n")
            for i, h, n, end in rows:
                f.write(f"{i:02X},80{h:04X},{'' if n is None else n},{end:04X}\n")


if __name__ == "__main__":
    main()
