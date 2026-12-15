#!/usr/bin/env python3
"""The shops and their wares.

ROM: shop heads at $99:CE26, 9 bytes each: map word, flag word (0, or the
flag this version of the shop needs), address word of its wares, x, y, kind
(3 = magic shop: paid in gems and Magirocks). The heads end at $99:D04B.
Wares: 4 bytes each (item, price word BCD, limit: 1 = only while Ark has
none), $FF ends the list. Some shops share a list.

Usage: shops.py ROM     list them
"""

import collections
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "re"))
from chests import Rom, decode_name  # noqa: E402

HEADS = 0x99CE26
MAGIC = 3
S_BULB = 0x10
HEALING = range(0x10, 0x17)
QUEST = {0x55}      # the Crystal of the caravan

Shop = collections.namedtuple("Shop", "map flag kind wares")   # wares: [(address, (item, price, limit))]


def shops(rom):
    d = rom.d
    def byte(a): return d[a & 0x3FFFFF]
    def word(a): return byte(a) | byte(a + 1) << 8
    out, a = [], HEADS
    while word(a) < 0x8000:
        p, wares = 0x990000 | word(a + 4), []
        while byte(p) != 0xFF:
            wares.append((p, (byte(p), word(p + 1), byte(p + 3))))
            p += 4
        out.append(Shop(word(a), word(a + 2), byte(a + 8), wares))
        a += 9
    return out


def lists(rom):
    """Every list once: first address -> (magic, wares)."""
    return {s.wares[0][0]: (s.kind == MAGIC, s.wares) for s in shops(rom)}


def shuffle(rom, mode, seed):
    """-> {address: (item, price, limit)} of the wares that took part.

    Two slots trade places, many times, if neither list then has something
    twice; so every ware stays on sale as often as before."""
    if mode == "off":
        return {}
    rng = random.Random(f"shops {seed}")
    stay = QUEST | ({S_BULB} if mode == "all" else set(HEALING))
    now, home, stock = {}, {}, {}
    groups = {True: [], False: []}
    for first, (magic, wares) in lists(rom).items():
        stock[first] = {w[0] for _, w in wares}
        for at, ware in wares:
            if ware[0] not in stay:
                now[at], home[at] = ware, first
                groups[magic].append(at)
    for slots in groups.values():
        for _ in range(len(slots) * 12):
            a, b = rng.sample(slots, 2)
            x, y, p, q = now[a][0], now[b][0], home[a], home[b]
            if p != q and x != y:
                if y in stock[p] or x in stock[q]:
                    continue
                stock[p] = stock[p] - {x} | {y}
                stock[q] = stock[q] - {y} | {x}
            now[a], now[b] = now[b], now[a]
    return now


def verify(rom, wares):
    before, after = collections.Counter(), collections.Counter()
    for magic, goods in lists(rom).values():
        new = [wares.get(at, ware) for at, ware in goods]
        assert len({w[0] for w in new}) == len(new), "a shop sells something twice"
        assert all((w[0] < 0x10) == magic for w in new), "ring or pin outside of a magic shop"
        before.update(w for _, w in goods)
        after.update(new)
    assert before == after, "wares lost"


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rom = Rom(sys.argv[1])
    for s in shops(rom):
        print(f"{s.map:5} flag {s.flag:03X} kind {s.kind}  "
              + ", ".join(f"{decode_name(rom, i)} {price:X}" for _, (i, price, _) in s.wares))


if __name__ == "__main__":
    main()
