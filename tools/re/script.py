#!/usr/bin/env python3
"""List a map's objects and disassemble their event scripts.

Object lists: pointer tables $82:8000 / $83:8000 (one of them is set), one
word per map, read at $C0:F3F1. Two header bytes, then records:

  00-7F  x y arg script(3) sprite(3)   10 bytes, an actor
  FA     flag(2)... list(2)            continue at list if the flags match, a
                                       chain like COP 09
  FB     arg script(3)?                5 bytes
         arg >= C0: six more bytes, a script(3) and a word
  FC     1 byte before an object: to the front of the list
  FD     x y arg script(3)             7 bytes, actor without sprite
  FE     arg script(3)                 5 bytes, actor without position
  FF     end

A script starts with a 5 byte header (arg, two words; 3 bytes for FB and FE
objects), then code: 65816
instructions with COP commands. Parameter lengths and jump
operands of every COP are derived from its handler (bank $80, table
$80:83B2) by following all paths through it. Where a handler defies that,
OVERRIDE below has the length by hand.

Usage:
  script.py ROM --map N [--full]       objects, with --full their scripts
  script.py ROM --at C89B85 [--max N]  script from one address (code, so
                                       skip the 5 header bytes yourself)
  script.py ROM --flag 025             every COP that names this flag
  script.py ROM --cops                 derived parameter table
"""

import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "..", "snesrecomp", "recompiler"))

import snes65816 as s  # noqa: E402
from chests import DICT_TABLES, PUNCT, Rom, decode_name, decode_text  # noqa: E402
from disasm import fmt_operand, mode_name  # noqa: E402

PLAYER_SCRIPT = 0x84A129   # Ark himself, on every map: not shown by --full
# Commands that start another actor: their pointer is no jump of this script.
SPAWN_COPS = set(range(0x99, 0xA7)) | set(range(0xA9, 0xAE)) | set(range(0xC7, 0xCC))
COP_TABLE = 0x8083B2
SKIPS = {0x8390: 2, 0x8397: 4, 0x83A0: 5, 0x83A9: 8}
FLAG_COPS = {0x05, 0x07, 0x08, 0x09, 0x47, 0x48}
ITEM_COPS = {0x54, 0x55, 0x56, 0x57, 0x58, 0x60}
OVERRIDE = {0x06: 3, 0x1A: 3, 0x39: 3, 0x3A: 3, 0x41: 6, 0x42: 6, 0x55: 3}
JUMPS = {0x21: [0], 0x41: [4], 0x42: [4], 0x55: [1]}

# Flag commands (carry of $80:BBA6 = flag set):
#   05 f     wait until f is set          05 8000|f  wait until f is clear
#   07 f     clear f                      07 8000|f  set f
#   08 f p   go to p if f is NOT set      08 8000|f  go to p if f is set
#   09 f.. p flags chained left to right, the operator in the word before:
#            bit 12 XOR, bit 13 AND, bit 14 OR. Go to p if true; with bit 15
#            on the last word, if false
#   47 f..   same chain: remove the actor if true (bit 15: if false)
#   21 p     p runs when Ark talks to / examines the actor
#   48 f     actor exists only while f is set at load (bit 15: not set)


def insn_at(rom, addr, m, x):
    bank, pc = addr >> 16, addr & 0xFFFF
    return s.decode_insn(rom.d, addr & 0x3FFFFF, pc, bank, m, x)


def analyse_handler(rom, cop):
    """-> (set of lengths after which the script goes on, jump operand
    offsets, long jump offsets, yields)."""
    start = 0x800000 | rom.w(COP_TABLE + 2 * cop)
    lengths, jumps, yields = set(), set(), False
    seen = set()
    # state: pc, m, x, bytes consumed, what A holds
    work = [(start, 0, 0, 0, None)]
    while work and len(seen) < 3000:
        st = work.pop()
        if st in seen:
            continue
        seen.add(st)
        pc, m, x, n, a = st
        if (pc & 0xFFFF) in SKIPS:
            lengths.add(n + SKIPS[pc & 0xFFFF])
            continue
        i = insn_at(rom, pc, m, x)
        if i is None:
            continue
        op, mode, v = i.mnem.lower(), mode_name(i.mode), i.operand
        nxt = (pc & 0xFF0000) | ((pc + i.length) & 0xFFFF)
        if op in ("rti", "rtl", "rts"):
            continue
        if op == "rep":
            m, x = (0 if v & 0x20 else m), (0 if v & 0x10 else x)
        elif op == "sep":
            m, x = (1 if v & 0x20 else m), (1 if v & 0x10 else x)
        elif op == "inc" and mode == "DP" and (v & 0xFF) == 0x36:
            n += 1
        elif op == "lda" and mode == "DP" and (v & 0xFF) == 0x36:
            a = ("ptr", n)
        elif op == "lda" and mode == "INDIR_L" and (v & 0xFF) == 0x36:
            a = ("word", n)
        elif op == "inc" and mode is None and a and a[0] == "ptr":
            a = ("ptr", a[1] + 1)
        elif op == "dec" and mode is None and a and a[0] == "ptr":
            a = ("ptr", a[1] - 1)
        elif op == "adc" and mode == "IMM" and a and a[0] == "ptr":
            a = ("ptr", a[1] + v)
        elif op == "sta":
            to_stack = mode == "STK" and (v & 0xFF) == 2
            to_actor = mode in ("ABS_X", "ABS_Y", "DP_X") and (v & 0xFFFF) == 0x0A
            if a and (to_stack or to_actor):
                yields |= to_actor
                (lengths if a[0] == "ptr" else jumps).add(a[1])
        elif op in ("lda", "pla", "txa", "tya", "and", "ora", "eor", "sbc", "asl", "lsr",
                    "rol", "ror", "tdc", "tsc", "xba", "adc", "inc", "dec") and \
                not (mode in ("ABS", "ABS_X", "DP", "DP_X") and op in ("inc", "dec")):
            a = None
        if op in ("bra", "brl", "jmp"):
            if mode in ("REL", "REL16", "ABS"):
                work.append(((pc & 0xFF0000) | (v & 0xFFFF), m, x, n, a))
            continue
        if mode == "REL":
            work.append(((pc & 0xFF0000) | (v & 0xFFFF), m, x, n, a))
        work.append((nxt, m, x, n, a))
    return lengths, jumps, yields


class Cops:
    def __init__(self, rom):
        self.rom, self.cache = rom, {}

    def get(self, c):
        if c not in self.cache:
            lengths, jumps, yields = analyse_handler(self.rom, c)
            lengths = {n for n in lengths if n >= 0}
            # A jump operand is part of the parameters: never continue inside it.
            length = OVERRIDE.get(c, max(lengths) if lengths else
                                  (max(jumps) + 2 if jumps else 0))
            self.cache[c] = (length, sorted(jumps), yields, bool(lengths))
        return self.cache[c]


def flag_list(rom, addr):
    """COP 09 / 47: a chain of flag words, bit 12-14 = more follow."""
    out, n = [], 0
    while n < 16:
        w = rom.w(addr + n)
        out.append(w)
        n += 2
        if not w & 0x7000:
            break
    return out, n


def dialog(rom, addr, limit=160):
    """Text box string: stops at the box end ($D3) or string end ($D4)."""
    out, o = "", addr & 0x3FFFFF
    d = rom.d
    while len(out) < limit:
        c = d[o]
        if c in (0xD3, 0xD4, 0xCA):
            break
        if c in DICT_TABLES:
            out += decode_text(rom, 0xD20000 | rom.w(DICT_TABLES[c] + 2 * d[o + 1]), 60, 1)
            o += 2
        elif c == 0xCF:
            out += " / "
            o += 1
        elif c >= 0xC0:
            out += f"<{c:02X}>"
            o += 1
        else:
            out += PUNCT.get(c) or (str(c - 0x63) if 0x63 <= c <= 0x6C else
                                    chr(c + 32) if c + 32 < 0x7F else f"[{c:02X}]")
            o += 1
    return out


def chain_text(fl):
    out = ""
    for f in fl:
        out += f"{f & 0xFFF:03X}"
        if f & 0x7000:
            out += " or " if f & 0x4000 else " and " if f & 0x2000 else " xor "
    return f"not ({out})" if fl[-1] & 0x8000 else out


def raw_bytes(rom, pc, n):
    return " ".join(f"{rom.b(pc + 2 + i):02X}" for i in range(n))


def walk(rom, cops, start, limit):
    """Code-flow disassembly. -> sorted {addr: (text, length)}"""
    out, work = {}, [(start, 0, 0)]
    while work and len(out) < limit:
        pc, m, x = work.pop()
        while pc not in out and len(out) < limit:
            bank = pc & 0xFF0000
            if rom.b(pc) == 0x02:
                c = rom.b(pc + 1)
                length, jumps, yields, goes_on = cops.get(c)
                if c in (0x09, 0x47):
                    fl, n = flag_list(rom, pc + 2)
                    if c == 0x47:
                        out[pc] = (f"COP 47  remove actor if {chain_text(fl)}", 2 + n)
                        pc = bank | ((pc + 2 + n) & 0xFFFF)
                        continue
                    tgt = rom.w(pc + 2 + n)
                    length, jumps = n + 2, [n]
                    note = f"if {chain_text(fl)} -> {tgt:04X}"
                    goes_on = True
                else:
                    note = describe(rom, pc, c, length, jumps)
                raw = raw_bytes(rom, pc, length)
                out[pc] = (f"COP {c:02X}  {raw:<24} {note}{'  [yield]' if yields else ''}",
                           2 + length)
                jumps = JUMPS.get(c, jumps)
                if c == 0x1A:   # choice: count, pointer to a table of targets
                    table = bank | rom.w(pc + 3)
                    tgts = [rom.w(table + 2 * i) for i in range(rom.b(pc + 2) + 1)]
                    note = "choice -> " + " ".join(f"{t:04X}" for t in tgts)
                    out[pc] = (f"COP 1A  {raw_bytes(rom, pc, length):<24} {note}", 2 + length)
                    work += [(bank | t, 0, 0) for t in tgts if t >= 0x8000]
                    break
                for j in [] if c in SPAWN_COPS else jumps:
                    t = bank | rom.w(pc + 2 + j)
                    if (t & 0xFFFF) >= 0x8000 or bank >= 0xC00000:
                        work.append((t, 0, 0))
                if c == 0x06:
                    work.append((rom.w(pc + 2) | rom.b(pc + 4) << 16, 0, 0))
                if not goes_on:
                    break
                pc = bank | ((pc + 2 + length) & 0xFFFF)
                m = x = 0
                continue
            i = insn_at(rom, pc, m, x)
            if i is None:
                out[pc] = ("???", 1)
                break
            op, mode, v = i.mnem.lower(), mode_name(i.mode), i.operand
            out[pc] = (f"{op.upper():<4} {fmt_operand(i)}", i.length)
            if op == "rep":
                m, x = (0 if v & 0x20 else m), (0 if v & 0x10 else x)
            elif op == "sep":
                m, x = (1 if v & 0x20 else m), (1 if v & 0x10 else x)
            if op in ("rts", "rtl", "rti", "stp", "brk"):
                break
            if op in ("bra", "brl") or op == "jmp" and mode == "ABS":
                pc = bank | (v & 0xFFFF)
                continue
            if op in ("jmp", "jml"):
                break
            if mode == "REL" or op == "jsr" and mode == "ABS":
                work.append((bank | (v & 0xFFFF), m, x))
            pc = bank | ((pc + i.length) & 0xFFFF)
    return dict(sorted(out.items()))


def describe(rom, pc, c, length, jumps):
    w0 = rom.w(pc + 2)
    note = []
    if c == 0x07:
        note.append(f"{'set' if w0 & 0x8000 else 'clear'} flag {w0 & 0xFFF:03X}")
    elif c == 0x05:
        note.append(f"wait until flag {w0 & 0xFFF:03X} {'clear' if w0 & 0x8000 else 'set'}")
    elif c == 0x08:
        note.append(f"if {'' if w0 & 0x8000 else 'NOT '}flag {w0 & 0xFFF:03X}")
    elif c == 0x48:
        note.append(f"remove actor {'if' if w0 & 0x8000 else 'unless'} flag {w0 & 0xFFF:03X}")
    elif c in ITEM_COPS:
        item = rom.b(pc + 2)
        verb = {0x54: "give", 0x55: "take", 0x56: "room for", 0x57: "has",
                0x58: "used", 0x60: "give+text"}[c]
        note.append(f"{verb} ${item:02X} {decode_name(rom, item)}")
    elif c == 0x14:
        note.append(f"warp to map {w0}")
    for j in jumps:
        note.append(f"-> {rom.w(pc + 2 + j):04X}")
    if c in (0x1B, 0x1C, 0x1D, 0x1E):
        ptr = rom.w(pc + 2)
        txt = dialog(rom, (pc & 0xFF0000) | ptr)
        note.append(f"text {ptr:04X}: {txt!r}")
    return " ".join(note)


def show(rom, cops, addr, limit):
    for a, (text, _n) in walk(rom, cops, addr, limit).items():
        print(f"  ${a >> 16:02X}:{a & 0xFFFF:04X}  {text}")


def objects(rom, m):
    for table in (0x828000, 0x838000):
        ptr = rom.w(table + 2 * m)
        if not ptr:
            continue
        seen, work = set(), [((table & 0xFF0000) | (ptr + 2), "default")]
        while work:
            a, cond = work.pop(0)
            if a in seen:
                continue
            seen.add(a)
            while True:
                t = rom.b(a)
                if t == 0xFF:
                    break
                if t == 0xFA:
                    fl, n = flag_list(rom, a + 1)
                    p = rom.w(a + 1 + n)
                    name = chain_text(fl)
                    work.append(((a & 0xFF0000) | p, name))
                    yield dict(cond=cond, kind="branch", flags=name, to=p, at=a)
                    a += 3 + n
                elif t == 0xFD:
                    yield dict(cond=cond, kind="spot", at=a, x=rom.b(a + 1), y=rom.b(a + 2),
                               arg=rom.b(a + 3), script=rom.w(a + 4) | rom.b(a + 6) << 16)
                    a += 7
                elif t in (0xFE, 0xFB):
                    yield dict(cond=cond, kind=f"{t:02X}", at=a, arg=rom.b(a + 1),
                               script=rom.w(a + 2) | rom.b(a + 4) << 16)
                    a += 5
                elif t < 0x80:
                    yield dict(cond=cond, kind=f"actor{t:02X}", at=a, x=rom.b(a + 1),
                               y=rom.b(a + 2), arg=rom.b(a + 3),
                               script=rom.w(a + 4) | rom.b(a + 6) << 16)
                    # these bits: what it leaves behind, six bytes more ($C0:F564)
                    a += 16 if rom.b(a + 3) & 0xC0 == 0xC0 else 10
                elif t == 0xFC:     # before an object: it goes to the front of the list
                    a += 1
                else:
                    yield dict(cond=cond, kind=f"?{t:02X}", at=a)
                    break


def find_flag(rom, flag):
    d = rom.d
    for o in range(len(d) - 4):
        if d[o] != 0x02 or d[o + 1] not in FLAG_COPS:
            continue
        w = d[o + 2] | d[o + 3] << 8
        if w & 0x7000 == 0 and (w & 0xFFF) == flag:
            yield 0xC00000 | o, d[o + 1], w


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--map", type=int)
    ap.add_argument("--full", action="store_true")
    ap.add_argument("--at")
    ap.add_argument("--max", type=int, default=300)
    ap.add_argument("--flag")
    ap.add_argument("--cops", action="store_true")
    a = ap.parse_args()
    rom = Rom(a.rom)
    s.set_rom_mapping(s.detect_rom_mapping(rom.d))
    cops = Cops(rom)
    if a.cops:
        for c in range(0xF0):
            length, jumps, yields, goes_on = cops.get(c)
            print(f"{c:02X} len={length} jumps={jumps} yield={int(yields)} goes_on={int(goes_on)}")
    if a.map is not None:
        for o in objects(rom, a.map):
            if o["kind"] == "branch":
                print(f"[{o['cond']}] {o['at']:06X} if {o['flags']} -> list {o['to']:04X}")
                continue
            pos = f"({o['x']},{o['y']})" if "x" in o else ""
            print(f"[{o['cond']}] {o['at']:06X} {o['kind']} {pos} arg={o.get('arg', 0):02X} "
                  f"script={o.get('script', 0):06X}")
            if a.full and o.get("script", 0) >= 0x800000 and o["script"] != PLAYER_SCRIPT:
                # FB and FE objects have no size words: 3 header bytes.
                show(rom, cops, o["script"] + (3 if o["kind"] in ("FB", "FE") else 5), a.max)
    if a.at:
        show(rom, cops, int(a.at, 16), a.max)
    if a.flag:
        for addr, c, w in find_flag(rom, int(a.flag, 16)):
            print(f"${addr >> 16:02X}:{addr & 0xFFFF:04X}  COP {c:02X} {w:04X}")


if __name__ == "__main__":
    main()
