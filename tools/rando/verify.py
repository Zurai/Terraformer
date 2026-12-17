#!/usr/bin/env python3
"""Check seeds of the generator (src/terra_rando.cpp) on their own terms.

This does not share a line with the generator: it reads the ROM with the
tools of tools/re, works out every place that takes part, plays the seed
through round by round with the logic below, and fails if anything is out of
reach, missing or doubled.

Logic: what has to be found early only goes where Ark gets without anything
else.
  Start       the two chests in the elder's room and the two in the sealed
              chest room; nothing is needed
  Underworld  tower chests and tower ends; needs the box (the menu) and the
              CrySpear (the first weapon)
  Surface     everything else; also needs the portal and all continents
A start on the overworld reaches nothing of that without the portal and the
way to its cave in South America: on foot and, with the ship, from jetty to
jetty, as far as the continents are there. On the way it can only count on
the places of SHORE. With "portal_near_start", or where there is no coast, the
cave stands near the start instead and Ark has the portal.
With "shuffle_revivals" the plants, birds, wind, animals and humans are items.
They shut the entrances in GATES. They, the Giant Leaves and the Ra Dewdrop
may lie in Start, Underworld or where AREAS says what is needed, and every one
of them has to come up in the rounds.
With "starstones" so do the five Starstones; Dryvale, where Ark holds them up,
and the Labtower have to be in reach as well ("skip_dryvale": only the latter).
With "time_bombs" so do the seven Time Bombs, as one item or as seven.
With "shuffle_key_items" two places of the Underworld want something, too: the
orb at the top of tower 5 the ElleCape, and Elle the Crystal Thread.
With "progressive_weapons" the third weapon found is as good as the RocSpear.

Usage:
  terra_rando ROM --many 1000 [--set ...] | verify.py ROM
  verify.py ROM seed.txt ...
"""

import collections
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "re"))
from chests import Rom, chests, decode_name  # noqa: E402
import script  # noqa: E402
import shops  # noqa: E402
import starts as S  # noqa: E402
import world as Wo  # noqa: E402

KEY_ITEM_TYPE = 0x08
GEMS = 0x8000
PORTAL = 0x4010
BOX = 0x4011
SHIP = 0x4012
PLANE = 0x4013
MAGIROCK = 0x4020
TIME_BOMB, TIME_BOMBS = 0x48, 0x4014
CRYSPEAR = 0x81
CONTINENTS = {0x4001: "Eurasia", 0x4002: "South America", 0x4003: "Africa",
              0x4004: "North America", 0x4005: "Australia"}
OURS = {**CONTINENTS, PORTAL: "Portal", BOX: "Box"}     # each exists once
PLANTS, BIRDS, WIND, ANIMALS, HUMANS = range(0x4031, 0x4036)
REVIVALS = {PLANTS: "Plants", BIRDS: "Birds", WIND: "Wind", ANIMALS: "Animals", HUMANS: "Humans"}
LEAVES, DEWDROP, CLAWS, SNOWGRASS, SEAL, BELL, WHISTLE, TOWERKEY, RING, HERB, ANCHOR, SEWERKEY = \
    0x7C, 0x3F, 0x7D, 0x33, 0x35, 0x36, 0x43, 0x3E, 0x4A, 0x7E, 0x49, 0x4B
THREAD, CAPE, ROCSPEAR = 0x32, 0xBF, 0x83
SAPPHIRE, OPAL, RUBY, TOPAZ = JEWELS = 0x37, 0x38, 0x39, 0x3A
SPEED_SHOES, SLEEPLESS_SEAL = 0x7B, 0x59    # useful or not, nothing asks for them
ANY_WEAPON, ANY_ARMOR = 0x4021, 0x4022
EXTRA = 0x9C, 0xBC, 0x96, 0x85      # HeroPike, HeroArmr, X-Spear, Neo Fang: no seed leads to theirs
KEYS = {THREAD, CAPE, ROCSPEAR, *JEWELS, LEAVES, DEWDROP, CLAWS, SNOWGRASS, SEAL, BELL, WHISTLE, TOWERKEY, RING, HERB, ANCHOR, SEWERKEY}
KEY_CHESTS = {THREAD, ROCSPEAR, RUBY, SPEED_SHOES, SLEEPLESS_SEAL, LEAVES, SEAL, BELL, WHISTLE, TOWERKEY, HERB, ANCHOR, SEWERKEY}
KEY_HOME = {ROCSPEAR: 327, SAPPHIRE: 470, OPAL: 470, RUBY: 470, TOPAZ: 470, LEAVES: 70, DEWDROP: 70, CLAWS: 327, SNOWGRASS: 370, SEAL: 420, BELL: 156, TOWERKEY: 470,
            RING: 540, SEWERKEY: 984}
# The Dog Whistle lies behind what the Protect Bell opens, Air Herb and Magic
# Anchor behind Servas, who wants the Engagement Ring.
# Listed, but no version of the room has them, or nothing leads to the room.
GHOST_CHESTS = {0x006, 0x00A, 0x0D5, 0x0FE, 0x0FF, 0x0AF, 0x0B1, 0x0B3}
GHOST_ROCKS = {0x1B}
# Script gives that join them: site -> item, map, name
KEY_GIFTS = {0xD7C2DD: (DEWDROP, 318, "Ra Tree - spring"), 0xD0A844: (CLAWS, 325, "Grecliff - nest"),
             0xD0DFC1: (SNOWGRASS, 394, "Eklemata - Snowgrass"),
             0xD39F8F: (RING, 541, "Mermaid Tower - Nana"),
             0xD1A42A: (SAPPHIRE, 470, "Sylvain Castle - courtyard"),
             0xD1A4CE: (OPAL, 481, "Sylvain Castle - fireplace"),
             0xD1A5F1: (TOPAZ, 471, "Sylvain Castle - serpent")}
ELLE, COLUMBUS = 0xC8C9C8, 0xD7F136   # the second one is made by src/terra_quest.c
# Up to the nest the rocks of map 340 are in the way (map 329 is in two halves,
# and the cave joins them); what else is on that map is above a wall to climb. The jewels: below the acid that the statue in the east tower
# drains; up behind the east door.
GIFT_MORE = {0xD0A844: {ROCSPEAR}, 0xD1A42A: {TOWERKEY}, 0xD1A5F1: {TOWERKEY}}
# Chests and crystals behind an entrance of the overworld, on level ground ->
# the map there.
SHORE = {("chest", 0x00D): 714, ("chest", 0x00E): 714, ("chest", 0x010): 910,
         ("chest", 0x0DD): 701, ("chest", 0x0DE): 702, ("chest", 0x0DF): 702,
         ("chest", 0x0E0): 703, ("rock", 0x4A): 938}
ROCK_SCRIPT = 0x84DD38
# "starstones": site -> map, name; the goblet's is made by src/terra_star.c.
STARSTONE = 0x4C
STARS = {0xC9EDFD: (149, "Penginea - penguin"), 0xD3AB78: (598, "Neotokio - girl"),
         0xD78045: (634, "Desert - skeleton"), 0xD78B7B: (521, "Airsrock - man"),
         0xD7CB16: (293, "Astarica - goblet")}
GOBLET = 0xD7CB16
DRYVALE, LABTOWER = 517, 600

# Script gifts (COP $54/$60) that are safe to shuffle without logic:
# equipment handed out once, not a story requirement, no second variant.
# Site = ROM address of the COP byte. See the vault note
# "Terranigma Item-Quellen". Not yet confirmed in game one by one.
SAFE_GIFTS = {
    0xC98429: 0x0D,  # Bone Pin
    0xCC806F: 0x0F,  # WaterPin
    0xCFA6E8: 0x0E,  # Horn Pin
    0xD68324: 0x0B,  # GrassPin
    0xD894A3: 0x0C,  # Wind Pin
}

# Entrances of the overworld that stay shut until this is revived: map behind.
GATES = {PLANTS: {350, 418}, BIRDS: {149}, ANIMALS: {83, 370, 530},
         HUMANS: {113, 115, 136, 140, 144, 156, 190, 843, 910, 937, 938, 939, 942, 956, 968, 1004,
                  1036, 1098, 1102, 97, 420, 519, 539, 540, 984}}
# Areas without story on the way: maps -> entrance, what Ark needs inside.
AREAS = [
    (range(300, 321), 70, {LEAVES}),
    ([72], 72, {LEAVES, DEWDROP, ANIMALS}),
    ([335, 343], 327, set()), ([328], 327, {ROCSPEAR}), (range(325, 348), 327, {CLAWS}),
    ([352], 350, set()), ([356], 350, {CLAWS}), (range(350, 369), 350, {CLAWS, LEAVES}),
    ([370, 383, 386], 370, set()), ([373, 374, 377, 379, 381], 370, {SNOWGRASS}),
    ([709], 709, {LEAVES}),
    ([424, 460, 461, 462, 464, 466], 420, {SEAL}), (range(421, 456), 420, set()), ([108], 420, set()),
    ([174, 185], 156, set()), ([404], 418, set()), (range(406, 417), 418, {BELL}),
    ([501], 418, {BELL, WHISTLE}),
    (range(493, 496), 470, {TOWERKEY}), (range(470, 493), 470, set()),
    (range(541, 545), 540, set()), ([571], 539, {RING}),
    (range(570, 583), 539, {RING, LEAVES, HERB}), ([583], 539, {RING, LEAVES, HERB, ANCHOR}),
    ([594, 997], 984, set()), ([595, 596, 597, 598], 984, {SEWERKEY}),
    ([552, 558], 551, set()), ([608, 621], 600, set()),
    ([521], 521, {CLAWS}), ([636], 293, set()),        # with "starstones"
    ([150], 149, set()), ([731], 730, set()), ([948], 942, set()), ([1053], 937, set()),
    ([1051], 938, set()), ([959], 956, set()), ([968], 968, set()), ([1016], 1004, set()),
    ([1044], 1036, set()),
    *(([m], m, set()) for m in (149, 293, 634, 701, 702, 703, 707, 708, 713, 714, 716, 719, 723, 725,
                                726, 727, 732, 736, 910)),
]
# Crystals that want more than the chests of their room: one behind the wall of
# Louran, one behind the rocks of Grecliff.
ROCK_NEEDS = {0x1F: {SEAL}, 0x0F: {CLAWS, ROCSPEAR}}
# Gifts on ways without story.
GIFT_NEEDS = {0xCC806F: (540, set()), 0xD894A3: (76, {BIRDS, WIND}), 0xC98429: (121, {HUMANS}),
              0xD68324: (70, {LEAVES, DEWDROP, PLANTS})}
# The five deeds: entrance, needs. The wind room is reached from Sanctuar.
DEEDS = {1: (70, {LEAVES, DEWDROP}), 2: (327, {CLAWS}), 3: (76, {BIRDS}),
         4: (350, {CLAWS, LEAVES}), 5: (370, {SNOWGRASS})}

# Shops with one ware that is a place: number -> entrance, needs, and where it
# stands, again in every form of a town that grows: (map, magic shop?, how many
# of that sort on the map come before it).
SHOPS = {
    1: (None, set(), [(30, 0, 0), (30, 0, 1)]), 2: (None, set(), [(29, 1, 0)]),     # Crysta
    3: (70, set(), [(70, 0, 0), (71, 0, 0), (72, 0, 0)]),
    4: (76, set(), [(78, 0, 0), (77, 0, 0)]), 5: (76, set(), [(78, 1, 0), (77, 1, 0)]),
    6: (83, set(), [(83, 0, 0)]), 7: (83, set(), [(83, 1, 0)]),
    8: (909, set(), [(909, 0, 0)]), 9: (909, set(), [(909, 1, 0)]),
    10: (144, set(), [(144, 0, 0)]), 11: (144, set(), [(144, 0, 1)]),
    12: (121, {HUMANS}, [(135, 0, 0)]),
    13: (190, set(), [(199, 0, 0), (215, 0, 0), (246, 0, 1)]),
    14: (190, set(), [(199, 0, 1), (215, 0, 1), (246, 0, 0)]),
    15: (190, set(), [(208, 1, 0), (216, 1, 0), (247, 1, 0)]),
    16: (727, set(), [(727, 1, 0)]),
    17: (843, set(), [(850, 0, 0), (871, 0, 0), (894, 0, 0)]),
    18: (843, set(), [(850, 0, 1), (873, 0, 0), (896, 0, 0)]),
    19: (843, set(), [(851, 1, 0), (851, 1, 1), (872, 1, 0), (872, 1, 1), (895, 1, 0)]),
    20: (910, set(), [(912, 0, 0), (924, 0, 0)]), 21: (910, set(), [(912, 0, 1), (924, 0, 1)]),
    22: (942, set(), [(950, 0, 0), (1085, 0, 0)]), 23: (956, set(), [(960, 0, 0)]),
    24: (968, set(), [(982, 0, 0)]), 25: (968, set(), [(981, 1, 0), (981, 1, 1)]),
    26: (1004, set(), [(1006, 0, 1), (1026, 0, 0)]), 27: (1004, set(), [(1006, 0, 0), (1026, 0, 1)]),
    28: (1036, set(), [(1038, 0, 0)]),
}

FILLERS = {0x10, 0x11}   # S.Bulb, M.Bulb: take the places of items Ark starts with

CAVE_DOOR = (208, 142)   # in front of the portal's cave
START, UNDERWORLD, SURFACE = "Start", "Underworld", "Surface"
START_MAPS = {11}                    # elder's room
UNDERWORLD_MAPS = range(257, 292)    # the five towers

# door, need: for places in AREAS, else None.
Place = collections.namedtuple("Place", "kind key region name vanilla door need", defaults=(None, None))
# One seed as read from its file. have: items in the inventory; up: continents
# that are there without being found; start None = Ark's bed.
Seed = collections.namedtuple("Seed", "name settings skip start portal docks have up items wares gates stars bombs prices stalls")

# The two chests src/terra_story.c adds in map 33, with what the scene they
# replace gives. (flag, x, y, item)
SEALED_ROOM = [(0x0F8, 7, 12, BOX), (0x0F9, 9, 12, CRYSPEAR)]


# ---- places -----------------------------------------------------------------

def load_maps():
    return S.X.load_names(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                       "..", "..", "data", "maps.txt"))


def label(rom, item):
    if item in OURS:
        return OURS[item]
    if item == SHIP:
        return "Ship"
    if item == PLANE:
        return "Airplane"
    if item in REVIVALS:
        return REVIVALS[item]
    if item == MAGIROCK:
        return "Magirock"
    if item == TIME_BOMBS:
        return "7 Time Bombs"
    if item in (ANY_WEAPON, ANY_ARMOR):
        return "Progressive " + ("Weapon" if item == ANY_WEAPON else "Armor")
    if item & GEMS:
        return f"{item & 0x7FFF:X} Gems"     # the amount is BCD
    return decode_name(rom, item) or f"item ${item:02X}"


def rocks(rom):
    """The crystals: number -> list of (map, x, y); one is in two maps."""
    out = collections.OrderedDict()
    for m in range(S.X.MAP_COUNT):
        for o in script.objects(rom, m):
            if o.get("script") == ROCK_SCRIPT and (m, o["x"], o["y"]) not in out.get(o["arg"], []):
                out.setdefault(o["arg"], []).append((m, o["x"], o["y"]))
    return out


def area(m, stars=True):
    """-> entrance, needs; None, None where story may be in the way."""
    if m == 636 and not stars:
        return None, None
    for maps, door, need in AREAS:
        if m in maps:
            return door, frozenset(need | {i for i, shut in GATES.items() if door in shut})
    return None, None


def gear(settings, item):
    """What it is in a seed with progressive weapons or armor."""
    if settings["progressive_weapons"] == "yes" and item in range(0x80, 0xA0) and item != CRYSPEAR:
        return ANY_WEAPON
    if settings["progressive_armor"] == "yes" and item in range(0xA0, 0xC0) and item != CAPE:
        return ANY_ARMOR
    return item


def places(rom, settings):
    """Every place that takes part in the shuffle."""
    maps = load_maps()
    alive, keys = settings["shuffle_revivals"] == "yes", settings["shuffle_key_items"] == "yes"
    world, stars = settings["shuffle_world"] == "yes", settings["starstones"] != "0"
    out, seen = [], set(GHOST_CHESTS)
    for c in chests(rom):
        # One place per chest flag (some chests appear on two map variants).
        # Flag 0 marks unsaved pickups (the logs on map 722).
        if c["flag"] == 0 or c["flag"] in seen:
            continue
        seen.add(c["flag"])
        # Type $40: two contents depending on a flag; none in the EU ROM.
        if c["type"] & 0x40 or (c["type"] == KEY_ITEM_TYPE and not (keys and c["item"] in KEY_CHESTS)):
            continue
        m = c["map"]
        region = START if m in START_MAPS else UNDERWORLD if m in UNDERWORLD_MAPS else SURFACE
        out.append(Place("chest", c["flag"], region,
                         f"{maps.get(m, f'Map {m}')} ({c['x']},{c['y']})", c["item"],
                         *(area(m, stars) if alive and region == SURFACE else ())))
    if keys:
        for site, (item, m, name) in KEY_GIFTS.items():
            o = site & 0x3FFFFF
            assert rom.d[o] == 0x02 and rom.d[o + 1] in (0x54, 0x60) and rom.d[o + 2] == item, name
            # The nest and the Snowgrass are in front of what they open.
            door, need = area({CLAWS: 335, SNOWGRASS: 383}.get(item, m))
            out.append(Place("gift", site, SURFACE, name, item, door, need | GIFT_MORE.get(site, set())))
        o = ELLE & 0x3FFFFF
        assert tuple(rom.d[o:o + 3]) == (0x02, 0x60, CAPE), "Elle"
        out.append(Place("gift", ELLE, UNDERWORLD, "Crysta - Elle", CAPE, None, frozenset({THREAD})))
        door, need = area(492)
        out.append(Place("gift", COLUMBUS, SURFACE, "Sylvain Castle - Columbus", EXTRA[0], door,
                         need | set(JEWELS)))
    if stars:
        for site, (m, name) in STARS.items():
            o = site & 0x3FFFFF
            assert site == GOBLET or tuple(rom.d[o:o + 3]) == (0x02, 0x60, STARSTONE), name
            out.append(Place("gift", site, SURFACE, name, STARSTONE, *area(m)))
    if alive:
        for n, (door, need) in DEEDS.items():
            out.append(Place("event", n, SURFACE, f"Deed {n}", 0x4030 | n, door,
                             frozenset(need | {i for i, shut in GATES.items() if door in shut})))
    if settings["shuffle_gifts"] == "yes":
        for site, item in SAFE_GIFTS.items():
            o = site & 0x3FFFFF
            if rom.d[o] != 0x02 or rom.d[o + 1] not in (0x54, 0x60) or rom.d[o + 2] != item:
                sys.exit(f"gift site ${site:06X} does not hold item ${item:02X}: wrong ROM?")
            door, need = GIFT_NEEDS.get(site, (None, None)) if alive else (None, None)
            if door:
                need = frozenset(need | {i for i, shut in GATES.items() if door in shut})
            out.append(Place("gift", site, SURFACE, f"Gift {decode_name(rom, item)}", item, door, need))
    if settings["shuffle_magirocks"] == "yes":
        for n, spots in rocks(rom).items():
            if n in GHOST_ROCKS:
                continue
            m, x, y = spots[0]
            region = UNDERWORLD if m in UNDERWORLD_MAPS else SURFACE
            door, need = area(m, stars) if alive and region == SURFACE else (None, None)
            if n in ROCK_NEEDS and need is not None:
                need |= ROCK_NEEDS[n]
            out.append(Place("rock", n, region,
                             f"Crystal: {maps.get(m, f'Map {m}')} ({x},{y})", MAGIROCK, door, need))
    if settings["shop_checks"] == "yes":
        for n, (door, need, _) in SHOPS.items():
            if door is None:
                out.append(Place("shop", n, UNDERWORLD, f"Shop {n}", None))
            elif alive:
                out.append(Place("shop", n, SURFACE, f"Shop {n}", None, door,
                                 frozenset(need | {i for i, shut in GATES.items() if door in shut})))
            else:
                out.append(Place("shop", n, SURFACE, f"Shop {n}", None))
    if world:
        for n in range(1, 6):
            out.append(Place("tower", n, UNDERWORLD, f"Tower {n} - top", 0x4000 | n, None,
                             frozenset({CAPE}) if n == 5 and keys else None))
        for flag, x, y, item in SEALED_ROOM:
            assert flag not in seen, "chest flag is taken"
            out.append(Place("chest", flag, START, f"{maps.get(33, 'Map 33')} ({x},{y})", item))
    return out


# ---- reading ----------------------------------------------------------------

SCALES = "off", "down", "match"
BOMBS = {"off": [], "together": [TIME_BOMBS], "single": [TIME_BOMB] * 7}


def read(text, all_starts):
    head = dict(re.findall(r"^# (seed|settings|version):? (.*)$", text, re.M))
    settings = dict(p.split("=") for p in head["settings"].split(", "))
    skip, start, portal, docks, have, items, wares = set(), None, None, set(), [], {}, {}
    gates, rocks_strong = collections.defaultdict(set), False
    scale, stars, bombs, prices, stalls = "off", 0, "off", {}, {}
    for line in text.splitlines():
        word, *v = line.partition("#")[0].split() or [""]
        if word == "skip":
            skip.add(v[0])
        elif word == "start":
            v = tuple(int(x, 16) for x in v)
            start = next((s for s in all_starts
                          if (s.map, s.x, s.y, s.dir, s.b490, s.out_map, s.out_x, s.out_y) == v), None)
            assert start, f"no such start: {line}"
        elif word == "portal":
            portal = tuple(int(x, 16) for x in v)
        elif word == "dock":
            docks.add((int(v[0], 16), int(v[1], 16), v[2] == "1"))
        elif word == "gate":
            gates[0x4030 | int(v[1])].add(int(v[0], 16))
        elif word == "scale":
            scale = SCALES[int(v[0])]
        elif word == "rocks":
            rocks_strong = v == ["strong"]
        elif word == "stars":
            stars = int(v[0])
        elif word == "bombs":
            bombs = list(BOMBS)[int(v[0])]
        elif word == "have":
            have.append(int(v[0], 16))
        elif word == "ware":
            a, item, price, limit = (int(x, 16) for x in v)
            assert a not in wares, "ware given twice"
            wares[a] = (item, price, limit)
        elif word == "stall":
            n, shop, at = (int(x, 16) for x in v)
            assert n not in stalls, "two checks in one shop"
            stalls[n] = shop, at
        elif word:
            if word == "shop":
                prices[int(v[0], 16)] = v[2]
            key = (word, int(v[0], 16))
            assert key not in items, f"place given twice: {line}"
            items[key] = int(v[1], 16)
    assert scale == settings["scale_enemies"], "enemy scaling"
    assert rocks_strong == (settings["strong_weapons"] == "yes") and \
        (rocks_strong or settings["progressive_weapons"] == "no"), "rocks"
    up = [c for c in CONTINENTS if c not in items.values()] if settings["shuffle_world"] == "yes" else []
    return Seed(head["seed"], settings, skip, start, portal, docks, have, up, items, wares,
                dict(gates), stars, bombs, prices, stalls)


def voyage(overworld, seed):
    """The cave stays in South America and Ark has to get there."""
    if not seed.start or seed.start.out_map != S.OVERWORLD or seed.settings["portal_near_start"] == "yes":
        return False
    at = seed.start.out_x // 16, seed.start.out_y // 16
    return CAVE_DOOR in overworld.travel(at, {0, 2, seed.start.region},
                                         overworld.docks | set(Wo.NEW_DOCKS))


def check_settings(seed, far, all_starts):
    """The frame of the seed is what its settings ask for."""
    on = {k for k, v in seed.settings.items() if v == "yes"}
    gems = int(seed.settings["start_gems"])
    above = seed.start is not None and seed.start.out_map == S.OVERWORLD
    where = seed.settings["random_start"]
    if where == "off":
        assert seed.start is None, "start"
    elif where == "underworld":
        assert not above, "start"
    elif where != "all":
        # Two places may share a way out (the Indus, dry or not).
        spot = (lambda s: (s.map, s.x, s.y, s.dir, s.b490, s.out_map, s.out_x, s.out_y))
        assert (where in {f"{'' if s.inside else 'o'}{s.owner}" for s in all_starts
                          if spot(s) == spot(seed.start)} if seed.start
                else where == str(S.CRYSTA)), "start"
    assert (CRYSPEAR in seed.have) == ("start_with_spear" in on), "spear"
    assert (BOX in seed.have) == ("start_with_box" in on), "box"
    if far:
        assert PORTAL in seed.have or "start_with_portal" not in on, "portal"
    else:
        assert (PORTAL in seed.have) == ("start_with_portal" in on or above), "portal"
        assert SHIP not in seed.have, "ship"
        assert (SHIP in seed.items.values()) == ("shuffle_revivals" in on), "ship"
    assert PLANE not in seed.have and \
        (PLANE in seed.items.values()) == ("shuffle_revivals" in on), "airplane"
    if where == "all":
        assert far or not above or "portal_near_start" in on, "start without a coast"
    assert seed.stars == int(seed.settings["starstones"]) and \
        (not seed.stars or "shuffle_revivals" in on), "starstones"
    assert seed.bombs == seed.settings["time_bombs"] and (seed.stars or seed.bombs == "off"), "time bombs"
    assert ("dryvale" in seed.skip) == ("skip_dryvale" in on) and \
        (seed.stars or "skip_dryvale" not in on), "dryvale"
    assert seed.gates == (GATES if "shuffle_revivals" in on else {}), "gates"
    if "shuffle_revivals" in on and where in ("all", "underworld"):
        assert not seed.start or not seed.start.inside or \
            not any(seed.start.owner in shut for shut in GATES.values()), "start in an empty town"
    assert [i for i in seed.have if i & GEMS] == ([GEMS | int(str(gems), 16)] if gems else []), "gems"
    assert ("towers" in seed.skip) == ("open_towers" in on), "towers"
    assert {"crysta", "intro"} - seed.skip == (set() if "skip_scenes" in on else {"crysta", "intro"}), "scenes"
    if "shuffle_world" in on:
        assert "skip_scenes" in on, "scenes hide the box"
        least = min(5, int(seed.settings["start_continents"]) + above)
        assert len(seed.up) == least or (far and least < len(seed.up) <= least + 1), "continents"


# ---- logic ------------------------------------------------------------------

def fits(place, item):
    """Gifts always add to the inventory: no money, no item of our own. The
    next weapon or armor is a real one by then."""
    return place.kind != "gift" or item in (ANY_WEAPON, ANY_ARMOR) or not item & 0xC000


def shop_places(rom, seed):
    """Every shop of SHOPS has its check, in a place of its own list, for a fair
    price. -> {shop: the ware that made room}"""
    heads, gone = shops.shops(rom), {}
    if seed.settings["shop_checks"] == "no":
        assert not seed.stalls and not seed.prices, "checks in shops"
        return gone
    assert set(seed.prices) == set(SHOPS) and \
        all(p.isdigit() and 10 <= int(p) <= 600 for p in seed.prices.values()), "prices"
    for n, price in seed.prices.items():
        item = seed.items["shop", n]
        filler = item & GEMS or item == MAGIROCK or item in (0x10, 0x11, 0x12, 0x13)
        assert not filler or seed.settings["shop_no_fillers"] == "no", f"filler in shop {n}"
        assert int(price) >= 50 or item & GEMS, "too cheap"
        assert not item & GEMS or 2 * int(price) <= int(f"{item & 0x7FFF:X}"), "money costs too much"
    left = dict(seed.stalls)
    for n, (_, _, where) in SHOPS.items():
        for m, magic, before in where:
            head = [i for i, s in enumerate(heads) if s.map == m and (s.kind == shops.MAGIC) == bool(magic)][before]
            shop, at = left.pop(head)
            ware = dict(heads[head].wares)[at]
            assert shop == n and ware[0] not in shops.QUEST and len(heads[head].wares) > 1, f"shop {n}"
            gone.setdefault(n, seed.wares.get(at, ware)[0])
    assert not left, "checks in other shops"
    return gone


def needs(region, above):
    """What Ark must have to get everything in a region."""
    need = {PORTAL} if above else set()
    if region != START:
        need |= {BOX, CRYSPEAR}
    if region == SURFACE:
        need |= {PORTAL, *CONTINENTS}
    return need


REACHED = {}    # tile -> tiles in reach with everything


def in_reach(overworld, seed, far, have):
    """-> function: can Ark open this place with what he has?"""
    above = seed.start is not None and seed.start.out_map == S.OVERWORLD
    shut = {m for i, maps in GATES.items() if i not in have for m in maps} if seed.gates else set()

    def inside(p):
        """What the area asks for. Where nothing is known, nothing that counts
        may lie, so it does not matter when that is opened."""
        if p.need is None:
            return True
        if p.region == UNDERWORLD:
            return p.need <= have
        if not seed.gates:
            return True
        if not SHIP in have or not set(CONTINENTS) <= have:
            return False
        home = (seed.start.out_x // 16, seed.start.out_y // 16) if above and not far else CAVE_DOOR
        by = HUMANS in have, PLANE in have
        if (home, by) not in inside.seen:
            inside.seen[home, by] = overworld.travel(home, set(range(6)), seed.docks, *by)
        seen = inside.seen[home, by]
        # Not shuffled: each waits in its area.
        keys = set() if seed.settings["shuffle_key_items"] == "yes" else {
            i for i, door in KEY_HOME.items() if overworld.at_door(seen, door) and door not in shut}
        if SAPPHIRE in keys and TOWERKEY not in keys | have:
            keys -= {SAPPHIRE, TOPAZ}
        if CLAWS in keys and ROCSPEAR not in keys | have:
            keys.discard(CLAWS)
        if seed.settings["shuffle_key_items"] != "yes" and BELL in keys | have and \
                overworld.at_door(seen, 418) and 418 not in shut:
            keys.add(WHISTLE)
        if RING in keys and overworld.at_door(seen, 539) and 539 not in shut:
            keys |= {HERB, ANCHOR} if LEAVES in keys | have else {HERB}
        return p.door not in shut and overworld.at_door(seen, p.door) and p.need <= have | keys
    inside.seen = REACHED

    def door(m):
        return inside(Place("door", m, SURFACE, "", 0, m, frozenset()))
    in_reach.door = door

    if not far:
        return lambda p: needs(p.region, above) <= have and inside(p)
    at = seed.start.out_x // 16, seed.start.out_y // 16
    there = {0} | {c & 7 for c in CONTINENTS if c in have}
    seen = overworld.travel(at, there, seed.docks if SHIP in have else set())
    below = CAVE_DOOR in seen
    return lambda p: (below and needs(p.region, above) <= have and inside(p)) or \
        ((p.kind, p.key) in SHORE and SHORE[p.kind, p.key] not in shut and
         overworld.at_door(seen, SHORE[p.kind, p.key]))


def spheres(overworld, result, seed, far):
    """Collect everything in reach, round by round. -> list of rounds;
    places never reached are missing."""
    have, left, rounds = {*seed.have, *seed.up}, dict(result), []
    weapons = 0
    while left:
        can = in_reach(overworld, seed, far, have)
        now = [p for p in left if can(p)]
        if not now:
            break
        rounds.append(now)
        for p in now:
            weapons += left[p] == ANY_WEAPON
            have.add(left.pop(p))
        if weapons >= 3:
            have.add(ROCSPEAR)
    return rounds


def verify(rom, overworld, all_starts, all_places, seed):
    """-> {place: item}; raises if the seed breaks a rule."""
    far = voyage(overworld, seed)
    check_settings(seed, far, all_starts)
    result = {p: seed.items.get((p.kind, p.key)) for p in all_places}
    assert None not in result.values(), "a place is empty"
    assert len(result) == len(seed.items), "a place that does not exist"
    assert all(fits(p, i) for p, i in result.items()), "gift with money or own item"
    if seed.settings["shuffle_shops"] == "off":
        assert not seed.wares, "wares"
    shops.verify(rom, seed.wares)
    gone = shop_places(rom, seed)
    count = collections.Counter(result.values())
    want = collections.Counter(gone[p.key] if p.kind == "shop" else p.vanilla for p in all_places)
    extra = [i for i in EXTRA if not want[i]] if seed.settings["shuffle_world"] == "yes" else []
    want.update(extra)
    want = collections.Counter(gear(seed.settings, i) for i in want.elements())
    if seed.settings["shuffle_world"] == "no":
        assert count == want, "pool changed"
        return result
    alive = seed.settings["shuffle_revivals"] == "yes"
    keys = {i for i in KEYS if gear(seed.settings, i) == i} if seed.settings["shuffle_key_items"] == "yes" else set()
    rounds = spheres(overworld, result, seed, far)
    got = {p for r in rounds for p in r}
    stars = {STARSTONE} if seed.stars else set()
    assert count[STARSTONE] == (5 if stars else 0), "Starstones"
    if stars:
        all_got = {*seed.have, *seed.up, *(result[p] for p in got)}
        in_reach(overworld, seed, far, all_got)
        assert ("dryvale" in seed.skip or in_reach.door(DRYVALE)) and in_reach.door(LABTOWER), "no way to the goal"
    bombs = BOMBS[seed.bombs]
    assert count[TIME_BOMB] + 7 * count[TIME_BOMBS] == (7 if bombs else 0) and \
        all(count[i] == bombs.count(i) for i in bombs), "time bombs"
    vital = {*stars, *bombs, *OURS, CRYSPEAR, SHIP, PLANE, *REVIVALS, *keys}
    for p, i in result.items():
        if i in vital:
            assert p in got, f"{label(rom, i)} out of reach at {p.name}"
            assert p.region != SURFACE or p.need is not None or (p.kind, p.key) in SHORE, \
                f"{label(rom, i)} at {p.name}, where story may be in the way"
        elif p not in got:
            # An island without a jetty near a start far from everything.
            assert alive and p.door, f"{p.name} out of reach"
    there = {*seed.have, *seed.up}
    ours = (*OURS, CRYSPEAR, SHIP) if far or alive else (*OURS, CRYSPEAR)
    if alive:
        assert all(count[i] == 1 for i in (PLANE, *REVIVALS, *keys)), "revival missing or doubled"
    assert all(count[i] == (i not in there) for i in ours), \
        "randomizer item missing or doubled"
    want[PORTAL] += 1
    want[SHIP] += far or alive
    want[PLANE] += alive
    want.update(bombs)
    lost, new = want - count, count - want
    assert all(i in there or i & GEMS for i in lost), f"items lost: {lost}"
    assert sum(v for i, v in lost.items() if i & GEMS) <= 1 + (far or alive) + alive + len(bombs) + len(extra), f"money lost: {lost}"
    assert set(new) <= FILLERS, f"items appeared: {new}"
    if seed.start and seed.start.out_map == S.OVERWORLD:
        assert 0x4000 | seed.start.region in there, "Ark stands on a sunk continent"
        at = seed.start.out_x // 16, seed.start.out_y // 16
        assert seed.portal == (None if far else overworld.portal_tile(*at)), f"portal at {seed.portal}"
    else:
        assert seed.portal is None, "portal moved"
    assert seed.docks == (overworld.docks | set(Wo.NEW_DOCKS) if far or alive else set()), "docks"
    return result


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    rom, all_starts, overworld = Rom(sys.argv[1]), S.starts(sys.argv[1]), Wo.Overworld(sys.argv[1])
    sea = overworld.ship_sails()
    for x, y, north in overworld.docks | set(Wo.NEW_DOCKS):
        shore = (x, y - 1 if north else y + 1)
        off = (x, y - 2 if north else y + 2)
        assert shore in sea or off in sea, f"no ship gets to the jetty at {(x, y)}"
    texts = [open(p, encoding="utf-8").read() for p in sys.argv[2:]] or \
        ["# Terra" + t for t in sys.stdin.read().split("# Terra")[1:]]
    spots, places_of = collections.defaultdict(collections.Counter), {}
    for text in texts:
        seed = read(text, all_starts)
        key = tuple(seed.settings.items())
        if key not in places_of:
            places_of[key] = places(rom, seed.settings)
        try:
            result = verify(rom, overworld, all_starts, places_of[key], seed)
        except AssertionError as e:
            sys.exit(f"seed {seed.name}: {e}\n  {seed.settings}")
        spots["Start"][S.label(seed.start) if seed.start else "Ark's bed"] += 1
        for i in seed.have:
            if i in (PORTAL, SHIP):
                spots[label(rom, i)]["from the start"] += 1
        for p, i in result.items():
            if i in OURS or i in (SHIP, PLANE) or i in REVIVALS or (i == STARSTONE) or (
                    i in KEYS and gear(seed.settings, i) == i and seed.settings["shuffle_key_items"] == "yes") or (i == CRYSPEAR and seed.settings["shuffle_world"] == "yes"):
                spots[label(rom, i)][p.name] += 1
    print(f"{len(texts)} seeds verified, {', '.join(str(len(p)) for p in places_of.values())} places each")
    for what, c in spots.items():
        print(f"  {what}: {len(c)} places, most {c.most_common(1)[0]}, least {c.most_common()[-1]}")


if __name__ == "__main__":
    main()
