#!/usr/bin/env python3
"""Check seeds of the generator (src/terra_rando*.cpp) on their own terms.

This does not share a line with the generator: it reads the ROM with the
tools of tools/re, works out every place that takes part, plays the seed
through round by round with the logic below, and fails if anything is out of
reach, missing or doubled.

Logic: what has to be found early only goes where Ark gets without anything
else.
  Start       the two chests in the elder's room and the two in the sealed
              chest room; nothing is needed. The box and the CrySpear are here
              unless a start on the overworld with "shuffle_revivals" shuffles
              them as well
  Underworld  tower chests and tower ends; needs the box (the menu) and the
              CrySpear (the first weapon)
  Surface     everything else; also needs the portal and all continents
A start on the overworld reaches nothing of that without the portal and the
way to its cave in South America. With "portal_near_start" the cave stands near
the start instead and Ark has the portal.
With "shuffle_revivals" the plants, birds, wind, animals and humans are items,
and so are ship and airplane. Every round looks where Ark gets on foot, by sea
and by air with the continents he has by then, what GATES shuts, and what AREAS
says is needed inside. On the overworld he gets along without box and CrySpear
only where it is peaceful (PEACE, SHORE), and nobody has gems for a shop before
there are enemies in reach (HUNTING). A start by chance has three places open
right away, and gets no ship for nothing. Everything that counts has to come
up in the rounds.
Without it only the places of SHORE count on the way to the cave, and what
finds no room there Ark has from the start.
With "starstones" so do the five Starstones; Dryvale, where Ark holds them up,
and the Labtower have to be in reach as well ("skip_dryvale": only the latter).
With "time_bombs" so do the seven Time Bombs, as one item or as seven.
With "growth_checks" grown towns hold something as well, see TOWNS: what makes
them grow, with "town_quest_items" as items of the seed, else from who has them
in the game.
With "shuffle_key_items" two places of the Underworld want something, too: the
orb at the top of tower 5 the ElleCape, and Elle the Crystal Thread.
With "shuffle_quest_items" five things join that only somebody's quest needs.
With "progressive_weapons" the RocSpear stays an item of its own, and only that one
opens the rocks of Grecliff.
With "excluded_checks" those places hold a small filler; what has no place then
is the least useful there is (RANKS), and never anything that counts.

Usage:
  terra_rando ROM --many 1000 [--set ...] | verify.py ROM --expect 1000
  verify.py ROM seed.txt ...

A pipe hides that the generator stopped early, so say with --expect how many seeds
there have to be. No seed at all is always an error.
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
LOGS = {0x4015, 0x4016}     # four and five, for the bridge at Colorado
GUMIN, LOG_CHESTS = 722, {(19, 8): (0x0F2, 0x4015), (12, 17): (0x0F3, 0x4016)}     # flags of ours
BRIDGE_ROCK = 0x55
FLOWER, FLOWER_GIRL, FAMILY_ROCK = 0x5A, 0xCAA7F6, 0x50      # Loire; for the silent girl, whose family is in Yunkou
CRYSPEAR = 0x81
CONTINENTS = {0x4001: "Eurasia", 0x4002: "South America", 0x4003: "Africa",
              0x4004: "North America", 0x4005: "Australia"}
MU, POLYNESIA = 0x4006, 0x4007
MU_CHESTS = 0x0EA, 0x0EB      # where the ship lies when a game begins on Mu
OURS = {**CONTINENTS, MU: "Mu", POLYNESIA: "Polynesia", PORTAL: "Portal", BOX: "Box"}     # each exists once
PLANTS, BIRDS, WIND, ANIMALS, HUMANS = range(0x4031, 0x4036)
REVIVALS = {PLANTS: "Plants", BIRDS: "Birds", WIND: "Wind", ANIMALS: "Animals", HUMANS: "Humans"}
LEAVES, DEWDROP, CLAWS, SNOWGRASS, SEAL, BELL, WHISTLE, TOWERKEY, RING, HERB, ANCHOR, SEWERKEY = \
    0x7C, 0x3F, 0x7D, 0x33, 0x35, 0x36, 0x43, 0x3E, 0x4A, 0x7E, 0x49, 0x4B
THREAD, CAPE, ROCSPEAR = 0x32, 0xBF, 0x83
SAPPHIRE, OPAL, RUBY, TOPAZ = JEWELS = 0x37, 0x38, 0x39, 0x3A
SPEED_SHOES, SLEEPLESS_SEAL = 0x7B, 0x59    # no seed asks for the seal
SHOE_ROCK = ("rock", 0x52)      # Dragoon Castle, behind the door only the Speed Shoes open
PORTRAIT, SHEET, SARDINES, WINE, CLOTHES, PAINTING, CAMERA, PLANS, MEAT, ROYAL, LETTERS, CRYSTAL = \
    0x3B, 0x5C, 0x56, 0x51, 0x4E, 0x4F, 0x53, 0x57, 0x52, 0x40, 0x5D, 0x55
QUEST_CHESTS = {0x34, PORTRAIT, 0x50}   # scarf, portrait, mushroom
ANY_WEAPON, ANY_ARMOR = 0x4021, 0x4022
EXTRA = 0x9C, 0xBC, 0x96, 0x85      # HeroPike, HeroArmr, X-Spear, Neo Fang: no seed leads to theirs
KEYS = {SPEED_SHOES, THREAD, CAPE, ROCSPEAR, *JEWELS, LEAVES, DEWDROP, CLAWS, SNOWGRASS, SEAL, BELL, WHISTLE, TOWERKEY, RING, HERB, ANCHOR, SEWERKEY}
KEY_CHESTS = {THREAD, ROCSPEAR, RUBY, SPEED_SHOES, SLEEPLESS_SEAL, LEAVES, SEAL, BELL, WHISTLE, TOWERKEY, HERB, ANCHOR, SEWERKEY}
KEY_HOME = {SPEED_SHOES: 708, ROCSPEAR: 327, SAPPHIRE: 470, OPAL: 470, RUBY: 470, TOPAZ: 470, LEAVES: 70, DEWDROP: 70, CLAWS: 327, SNOWGRASS: 370, SEAL: 420, BELL: 156, TOWERKEY: 470,
            RING: 540, SEWERKEY: 984}
# The Dog Whistle lies behind what the Protect Bell opens, Air Herb and Magic
# Anchor behind Servas, who wants the Engagement Ring.
# Listed, but no version of the room has them, or nothing leads to the room.
GHOST_CHESTS = {0x006, 0x00A, 0x0D5, 0x0FE, 0x0AF, 0x0B1, 0x0B3}
GHOST_ROCKS = {0x1B}
# Script gives that join them: site -> item, map, name
KEY_GIFTS = {0xD7C2DD: (DEWDROP, 318, "Ra Tree - spring"), 0xD0A844: (CLAWS, 325, "Grecliff - nest"),
             0xD0DFC1: (SNOWGRASS, 394, "Eklemata - Snowgrass"),
             0xD39F8F: (RING, 541, "Mermaid Tower - Nana"),
             0xD1A42A: (SAPPHIRE, 470, "Sylvain Castle - courtyard"),
             0xD1A4CE: (OPAL, 481, "Sylvain Castle - fireplace"),
             0xD1A5F1: (TOPAZ, 471, "Sylvain Castle - serpent")}
ELLE, COLUMBUS = 0xC8C9C8, 0xD7F136   # the second one is made by src/terra_quest.c
GRAVE = 0xD8F12B    # made by src/terra_grave.c, 500 Gems in the game
# Up to the nest the rocks of map 340 are in the way (map 329 is in two halves,
# and the cave joins them); what else is on that map is above a wall to climb. The jewels: below the acid that the statue in the east tower
# drains; up behind the east door.
GIFT_MORE = {0xD0A844: {ROCSPEAR}, 0xD1A42A: {TOWERKEY}, 0xD1A5F1: {TOWERKEY}}
# Chests and crystals behind an entrance of the overworld, on level ground ->
# the map there.
SHORE = {("chest", 0x00D): 714, ("chest", 0x00E): 714, ("chest", 0x00F): 714, ("chest", 0x010): 910,
         ("chest", 0x0DD): 701, ("chest", 0x0DE): 702, ("chest", 0x0DF): 702,
         ("chest", 0x0E0): 703, ("chest", 0x0EF): 730, ("chest", 0x0F0): 730, ("rock", 0x4A): 938}
# Entrances without an enemy behind them, and those where gems can be earned.
PEACE = {121, 149, 910, 937, 938, 942, 956, 968, 1004, 1036}
HUNTING = {70, 327, 350, 370, 420, 418, 470, 539, 551, 600}
ROCK_SCRIPT = 0x84DD38
# "starstones": site -> map, name; the goblet's is made by src/terra_star.c.
STARSTONE = 0x4C
STARS = {0xC9EDFD: (149, "Penginea - penguin"), 0xD3AB78: (598, "Neotokio - girl"),
         0xD78045: (634, "Desert - skeleton"), 0xD78B7B: (521, "Airsrock - man"),
         0xD7CB16: (293, "Astarica - goblet")}
GOBLET = 0xD7CB16
DRYVALE, LABTOWER = 517, 600
# With Time Bombs as items something else is handed out where the seven were.
# It is past the last switch: nothing that is needed, but no filler either.
AIRSHIP, AIRSHIP_NEED = 0xD3D8B6, frozenset({"the airship"})

# Script gifts (COP $54/$60) that are safe to shuffle without logic:
# equipment handed out once, not a story requirement, no second variant.
# Site = ROM address of the COP byte. Not yet confirmed in game one by one.
SAFE_GIFTS = {
    0xC98429: 0x0D,  # Bone Pin
    0xCC806F: 0x0F,  # WaterPin
    0xCFA6E8: 0x0E,  # Horn Pin
    0xD68324: 0x0B,  # GrassPin
    0xD894A3: 0x0C,  # Wind Pin
}

# Entrances of the overworld that stay shut until this is revived: map behind.
GATES = {PLANTS: {350, 418, 73}, BIRDS: {149, *range(1045, 1050)}, ANIMALS: {370, 530, 73},
         HUMANS: {113, 115, 136, 140, 144, 156, 190, 843, 910, 937, 938, 939, 942, 956, 968, 1004,
                  1036, 1098, 1102, 97, 420, 519, 539, 540, 984, 293, 470, 1054}}
# People, but no gate: no start by chance there without the humans.
PEOPLE = {120, 118, 121, 1096}
# Areas without story on the way: maps -> entrance, what Ark needs inside.
AREAS = [
    ([318, 319], 70, {LEAVES}), (range(300, 321), 70, set()),
    ([72], 72, {LEAVES, DEWDROP, ANIMALS}),
    ([335, 343], 327, set()), ([328], 327, {ROCSPEAR}), ([329], 327, set()), ([340, 341], 327, {ROCSPEAR}), (range(325, 348), 327, {CLAWS}),
    ([352], 350, set()), ([356], 350, {CLAWS}), (range(350, 369), 350, {CLAWS, LEAVES}),
    ([370, 383, 386], 370, set()), ([373, 374, 379], 370, {SNOWGRASS}),
    ([377, 381], 370, {SNOWGRASS, CLAWS}),      # behind the avalanche
    ([709], 709, {LEAVES}), ([732], 732, {LEAVES}),
    ([424, 460, 461, 462, 464, 466], 420, {SEAL}), (range(421, 456), 420, set()), ([108], 420, set()),
    ([174, 185], 156, set()), ([404], 418, set()), (range(406, 417), 418, {BELL}),
    ([501], 418, {BELL, WHISTLE}),
    (range(493, 496), 470, {TOWERKEY}), (range(470, 493), 470, set()),
    (range(541, 545), 540, set()), ([571], 539, {RING}),
    (range(570, 583), 539, {RING, LEAVES, HERB}), ([583], 539, {RING, LEAVES, HERB, ANCHOR}),
    (range(584, 589), 539, {RING, LEAVES, HERB, ANCHOR}), ([953], 942, set()),    # up to Hitoderon; Will's
    ([594, 997], 984, set()), ([595, 596, 597, 598], 984, {SEWERKEY}),
    ([552, 558], 551, set()), ([608, 621], 600, set()),
    ([521], 521, {CLAWS}), ([636], 293, set()),        # with "starstones"
    (range(1054, 1077), 1054, {HUMANS}),    # Dragoon Castle
    ([GUMIN], GUMIN, set()), ([120], 843, LOGS),     # the two creatures; the man at the bridge, on Freedom's bank
    ([717], 730, {MU}),         # the ship gets to its jetty from there
    ([150], 149, set()), ([731], 730, set()), ([948], 942, set()), ([1053], 937, set()),
    ([1051], 938, set()), ([959], 956, set()), ([968], 968, set()), ([1016, 1029], 1004, set()),
    ([1044], 1036, set()),
    *(([m], m, set()) for m in (149, 293, 634, 701, 702, 703, 707, 708, 713, 714, 716, 719, 723, 725,
                                726, 727, 736, 910)),
]
# Crystals that want more than the chests of their room: one behind the wall of
# Louran, one over water in the Ra Tree.
ROCK_NEEDS = {0x1F: {SEAL}, 0x0D: {LEAVES}, SHOE_ROCK[1]: {SPEED_SHOES}}
# Gifts on ways without story.
GIFT_NEEDS = {0xCFA6E8: (539, {RING, LEAVES, HERB, ANCHOR}), 0xCC806F: (540, set()), 0xD894A3: (76, {BIRDS, WIND}), 0xC98429: (121, {HUMANS}),
              0xD68324: (70, {DEWDROP, PLANTS})}
# The five deeds: entrance, needs. The wind room is reached from Sanctuar.
DEEDS = {1: (70, {DEWDROP}), 2: (327, {CLAWS}), 3: (76, {BIRDS}),
         4: (350, {CLAWS, LEAVES}), 5: (370, {SNOWGRASS, CLAWS})}

# Shops by the first address of their list -> entrance (None: Crysta), needs.
# The others only stand in a town that has grown, or late in the story.
LISTS = {
    0xD04D: (None, set()), 0xD2BF: (None, set()), 0xD062: (None, {THREAD}),  # Crysta
    0xD077: (70, set()), 0xD084: (70, {LEAVES, DEWDROP, PLANTS}),           # Lumina
    0xD0AE: (76, set()), 0xD09D: (76, {BIRDS}), 0xD2D1: (76, set()),        # Sanctuar
    0xD0BB: (83, set()), 0xD2DE: (83, set()), 0xD0CC: (909, set()), 0xD2F3: (909, set()),
    0xD0E1: (97, set()), 0xD0F6: (144, set()), 0xD103: (144, set()), 0xD114: (121, {HUMANS}),
    0xD125: (190, set()), 0xD136: (190, set()), 0xD304: (190, set()), 0xD2C8: (727, set()),
    0xD19C: (843, set()), 0xD1B1: (843, set()), 0xD377: (843, set()),
    0xD206: (910, set()), 0xD22C: (956, set()), 0xD249: (968, set()), 0xD471: (968, set()),
    0xD2A2: (1004, set()), 0xD26F: (1004, set()), 0xD28D: (1036, set()),
}
# In grown towns; the words are those of TOWNS.
GROWN = {
    0xD147: (190, {"Loire"}), 0xD15C: (190, {"Loire"}), 0xD31D: (190, {"Loire"}),
    0xD175: (190, {"big Loire"}), 0xD182: (190, {"big Loire"}), 0xD34A: (190, {"big Loire"}), 0xD18F: (190, {"big Loire"}),
    0xD1CA: (843, {"Freedom"}), 0xD1D7: (843, {"Freedom"}), 0xD3AD: (843, {"Freedom"}),
    0xD1E4: (843, {"big Freedom"}), 0xD1F5: (843, {"big Freedom"}), 0xD434: (843, {"big Freedom"}),
    0xD390: (843, {"magic 1"}), 0xD3D2: (843, {"magic 2"}),
    0xD217: (910, {"Litz"}), 0xD262: (942, {"new Nirlake"}), 0xD4AA: (968, {"Yunkou"}),
    0xD278: (1004, {"Suncoast"}), 0xD3FB: (1004, {"Suncoast"}),
}
# Freedom's first shop has the same list as those of Litz and the old Nirlake.
ALSO = {0xD19C: (910, 942)}
GROWN_ROCKS = {0x4E: (843, {"Freedom"}), 0x4F: (910, {"Litz"}), 0x60: (910, {"Litz"}), 0x4B: (942, {"new Nirlake"}), 0x56: (1004, {"Suncoast"}),
               0x63: (76, {BIRDS, "bird"})}
BELLS_ROCK = 0x54
# Who hands out something, and what for: site or number -> item, entrance, needs.
TOWN_GIFTS = {
    0xCBE27B: (SARDINES, 910, {SHEET}), 0xCADFE7: (WINE, 190, {"Loire"}), 0xCAE90B: (CLOTHES, 190, {"Loire"}),
    0xCAC9FB: (PAINTING, 190, {"Loire"}), 0xCAF3D4: (CAMERA, 190, {"Loire"}), 0xCCCAFB: (PLANS, 942, {"airfield"}),
    0xCCF8B0: (MEAT, 1004, set()), 0xCB8063: (ROYAL, 938, set()), 0xCCE030: (LETTERS, 942, {"fire"}),
}
TOWN_EVENTS = {6: (GEMS | 0x1000, 1098, {PAINTING}), 7: (GEMS | 0x100, 843, {MEAT}), 8: (GEMS | 0x100, 843, {SARDINES})}
# What comes about -> ways to it: needs, entrances Ark must get to. The flags
# are those that the script at $D4:FC80 asks for, and who sets them.
WILL = {RING, LEAVES, HERB, ANCHOR}
TOWNS = {
    "Bell": [(set(), {843, 942})],                                  # $207: Bell, Amanda, Bell
    "Loire": [({PORTRAIT, BELL, WHISTLE}, {418, 156, 113, 190})],   # $081: Storkolm, castle, Toll, the vote
    "Freedom": [({"Bell"}, {843})],                                 # $09B, $209, $09C
    "wine": [({WINE}, {843})], "clothes": [({CLOTHES}, {843})],     # $0D9, $2A5
    "painting": [({PAINTING}, {1098, 190})],                        # $0DB, $0DC
    "sailor": [({SHEET, SARDINES}, {910, 843})],                    # $0DF, $20C, $20E
    "big Loire": [({"Loire", "Freedom", "wine", "clothes", "painting"}, set())],    # and $20F, $0E3
    "airplane": [(WILL, {539, 942})],                               # $12B, $0B5
    "airfield": [({"airplane"}, set())],                            # $0E4, by Terraformer once $0B5 is set
    "big Freedom": [({"Freedom", "airplane"}, {843})],              # $20F, $22A, $0B5
    "Litz": [({"sailor", CRYSTAL}, {910, 938})],                    # $20E, $0B6, $09D
    "fire": [({"Bell"}, {942})],                                    # $0EA, $207
    # $210-$218: Rich; Matis, Pierre, the winemaker and Marily in her boutique;
    # Eddy and Bell in the largest Freedom; the sailor; Will
    "new Nirlake": [({LETTERS, "fire", "big Loire", "wine", "big Freedom", "sailor"}, {1098, 190, 843, 910, 942})],
    "Suncoast": [({"new Nirlake", "airfield", PLANS, MEAT}, {1004, 843})],      # $20D, $20B, $250-$252
    "magic 1": [(set(), {540, 843}), ({"Freedom"}, set())],         # $25E: the WaterPin
    "magic 2": [({"Freedom"}, {540}), ({"big Freedom"}, set())],
    "Yunkou": [(WILL, {539})],                                      # $12B
    "bird": [({"Freedom"}, {843})],                                 # $258, for gems
    "family": [({FLOWER}, {136, 968})],                             # $0ED-$0EF, $200, $201
}
GROWING = {"Bell", "Loire", "big Loire", "Freedom", "big Freedom", "Litz", "fire", "new Nirlake", "Suncoast",
           "magic 1", "magic 2", "Yunkou"}
# Where it is while it is no item of the seed.
TOWN_HOME = {PORTRAIT: ({BELL, WHISTLE}, {418}), SHEET: (set(), {942}), CRYSTAL: (set(), {144}),
             **{item: (need, {door}) for item, door, need in TOWN_GIFTS.values()}}

MAGIC_WARES = 65    # so many stay if they cost Magirocks
# In each shop, if the grown towns are places, too.
MAGIC_SHARE = {0xD2BF: 1, 0xD2C8: 1, 0xD2D1: 2, 0xD2DE: 3, 0xD2F3: 2, 0xD304: 3, 0xD31D: 5, 0xD34A: 5, 0xD377: 3,
               0xD390: 3, 0xD3AD: 4, 0xD3D2: 5, 0xD3FB: 7, 0xD434: 7, 0xD471: 7, 0xD4AA: 7}

FILL = -1       # a weapon or an armor that the seed has already: money or a Bulb
FILLS = {0x10, 0x11, 0x12, *(GEMS | n << 8 for n in range(1, 6))}
FILLERS = {0x10, 0x11}   # S.Bulb, M.Bulb: take the places of items Ark starts with

# What an excluded place may hold: S.Bulb, P. Cure, up to 500 gems.
CURE = 0x13


def small(item):
    return item in (0x10, CURE) or bool(item & GEMS) and item & 0x7FFF <= 0x500


def rank(item):
    """What leaves the seed for them, the lowest first; None: never."""
    if item & GEMS:
        return 0
    if item in (0x10, 0x11, 0x12, CURE):
        return 1
    if item == MAGIROCK:
        return 2
    if 0 < item < 0x10:
        return 3
    if 0x14 <= item <= 0x1A:
        return 4
    if item in (ANY_WEAPON, ANY_ARMOR) or 0x80 <= item < 0xC0 and item not in (CRYSPEAR, ROCSPEAR, CAPE):
        return 5
    return None


CAVE_DOOR = (208, 142)   # in front of the portal's cave
START, UNDERWORLD, SURFACE = "Start", "Underworld", "Surface"
START_MAPS = {11}                    # elder's room
UNDERWORLD_MAPS = range(257, 292)    # the five towers

# door, need: for places in AREAS, else None.
Place = collections.namedtuple("Place", "kind key region name vanilla door need also", defaults=(None, None, ()))
# One seed as read from its file. have: items in the inventory; up: continents
# that are there without being found; start None = Ark's bed.
Seed = collections.namedtuple("Seed", "name settings skip start portal docks have up items wares gates stars bombs prices towns excluded gone rings_free", defaults=(frozenset(), False))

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
    if settings["progressive_weapons"] == "yes" and item in range(0x80, 0xA0) and item not in (CRYSPEAR, ROCSPEAR):
        return ANY_WEAPON
    if settings["progressive_armor"] == "yes" and item in range(0xA0, 0xC0) and item != CAPE:
        return ANY_ARMOR
    return item


def shop_places(rom, seed, rest):
    """The wares that are places, with what they were; checks their kinds and
    prices. rest: the other places. -> list of Place"""
    out, n, alive = [], 0, seed.settings["shuffle_revivals"] == "yes"
    on, rings, grown = (seed.settings[k] == "yes" for k in ("shopsanity", "shop_rings", "growth_checks"))
    quest = on and seed.settings["town_quest_items"] == "yes"
    vanilla, kinds = collections.Counter(), collections.Counter()
    few, magic_left = seed.settings["ring_magirocks"] == "yes", collections.Counter()
    for first, (magic, wares) in sorted(shops.lists(rom).items()):
        known, mine, stock = LISTS.get(first & 0xFFFF) or (grown and GROWN.get(first & 0xFFFF)), 0, []
        part = on and known
        # A shop is excluded as a whole, by its first ware.
        if ("shop", n + 1) in seed.excluded:
            seed.excluded.update(("shop", n + 1 + k) for k in range(len(wares)))
        for at, (item, price, limit) in wares:
            n += 1
            check = ("shop", n) in seed.items
            if n in seed.gone:
                assert few and magic and part and not check and at not in seed.wares, f"ware {n} is gone"
                continue
            if magic and part:
                magic_left[item] += 1
            if not check:
                stock.append(seed.wares.get(at, (item, price, limit))[0])
                kinds[stock[-1]] += 1
            vanilla[item] += 1
            assert not (check and at in seed.wares), f"ware {n} is two things"
            if not part:
                assert not check and at not in seed.wares, f"ware {n} is a place"
            if not check:
                continue
            mine += 1
            assert not magic or rings, f"ware {n}: a ring"
            gems, rocks = seed.prices[n]
            assert rocks == (1 if ("shop", n) not in seed.excluded and magic and seed.settings["ring_magirocks"] == "yes" else 0), f"ware {n}: Magirocks"
            mode = seed.settings["shop_prices"]
            assert (gems == 0) == (magic and seed.settings["rings_without_gems"] == "yes"), f"ware {n}: gems"
            assert not gems or mode == "original" or {"random": 10, "fair": 100}[mode] <= gems <= {"random": 5000, "fair": 1000}[mode], \
                f"ware {n} costs {gems}"
            got = seed.items["shop", n]
            assert not got & GEMS and not (rocks and got == MAGIROCK), f"ware {n} sells money"
            door, need = known if known else (None, None)
            region = UNDERWORLD if known and door is None else SURFACE
            if region == UNDERWORLD:    # the thread waits in its own place, else
                need = frozenset(need) if need and seed.settings["shuffle_key_items"] == "yes" else None
            elif not alive:
                door, need = None, None
            else:
                need = None if need is None else frozenset(need | {i for i, shut in GATES.items() if door in shut})
            out.append(Place("shop", n, region, f"Ware {n}", item if magic else None, door, need, ALSO.get(first & 0xFFFF, ()) if alive else ()))
        assert len(set(stock)) == len(stock), f"list {first:X} sells something twice"
        if part:
            assert mine or (magic and not rings), f"list {first:X} has no place"
        assert not magic or mine == (len(wares) - sum(n - k in seed.gone for k in range(len(wares)))
                                     if part and rings else 0), f"list {first:X}: rings"
        assert part or not mine
        assert not (few and magic and grown) or mine == MAGIC_SHARE[first & 0xFFFF], f"list {first:X} sells {mine}"
    # Ark can buy them all, none of the fifteen is missing, and no other ring takes his Magirocks.
    if few:
        assert sum(magic_left.values()) == min(MAGIC_WARES, sum(magic_left.values()) + len(seed.gone)), "magic shops"
        assert len(magic_left) == 15 or not seed.gone, "a ring or pin is nowhere for sale"
    assert seed.rings_free == (few and not grown), "rings free"
    # What is a place was gear or a ring; healing items are all still there.
    for item, count in vanilla.items():
        if item < 0x80 and not (on and item < 0x10 and rings) and not (quest and item == CRYSTAL):
            assert kinds[item] == count, f"healing items lost: {item:X}"
    gear_wares = [i for first, (magic, w) in shops.lists(rom).items()
                  if on and not magic and (grown or (first & 0xFFFF) in LISTS) for _, (i, _, _) in w if i >= 0x80 or quest and i == CRYSTAL]
    assert sum(p.vanilla is None for p in out) == len(gear_wares), "places for gear"
    # Every one of it once, unless it is already in the seed.
    there = {p.vanilla for p in rest}
    if seed.settings["shuffle_world"] == "yes":
        there |= set(EXTRA)
    new = sorted(set(gear_wares) - there)
    k = iter(new)
    return [p if p.vanilla is not None else p._replace(vanilla=next(k, FILL)) for p in out]


def places(rom, settings):
    """Every place that takes part in the shuffle."""
    maps = load_maps()
    alive, keys = settings["shuffle_revivals"] == "yes", settings["shuffle_key_items"] == "yes"
    quest, town = settings["shuffle_quest_items"] == "yes", settings["town_quest_items"] == "yes"
    grown = settings["growth_checks"] == "yes"
    world, stars = settings["shuffle_world"] == "yes", settings["starstones"] != "0"
    out, seen = [], set(GHOST_CHESTS)
    for c in chests(rom):
        # One place per chest flag (some chests appear on two map variants).
        # Flag 0: what the creatures in Gumin Forest leave.
        if c["flag"] == 0 and c["map"] == GUMIN and quest:
            flag, item = LOG_CHESTS[c["x"], c["y"]]
            c = {**c, "flag": flag, "item": item}
        if c["flag"] == 0 or c["flag"] in seen:
            continue
        seen.add(c["flag"])
        # Type $40: two contents depending on a flag; none in the EU ROM.
        if c["type"] & 0x40 or (c["type"] == KEY_ITEM_TYPE and not (keys and c["item"] in KEY_CHESTS
                                                               or quest and c["item"] in QUEST_CHESTS
                                                               or town and c["item"] == SHEET)):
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
    if stars and settings["time_bombs"] != "off":
        o = AIRSHIP & 0x3FFFFF
        assert tuple(rom.d[o:o + 3]) == (0x02, 0x60, TIME_BOMB), "airship"
        out.append(Place("gift", AIRSHIP, SURFACE, "Airship", 0x11, None, AIRSHIP_NEED))
    if alive:
        for n, (door, need) in DEEDS.items():
            out.append(Place("event", n, SURFACE, f"Deed {n}", 0x4030 | n, door,
                             frozenset(need | {i for i, shut in GATES.items() if door in shut})))
    def behind(door, need):
        return door, frozenset(need | {i for i, shut in GATES.items() if door in shut})
    if quest:
        o = FLOWER_GIRL & 0x3FFFFF
        assert tuple(rom.d[o:o + 3]) == (0x02, 0x54, FLOWER), "flower girl"
        out.append(Place("gift", FLOWER_GIRL, SURFACE, "Loire - flower girl", FLOWER,
                         *(behind(190, set()) if alive else (None, None))))
    if town:
        for site, (item, door, need) in TOWN_GIFTS.items():
            o = site & 0x3FFFFF
            assert rom.d[o] == 0x02 and rom.d[o + 1] in (0x54, 0x60) and rom.d[o + 2] == item, f"gift ${site:06X}"
            out.append(Place("gift", site, SURFACE, f"Town gift {decode_name(rom, item)}", item, *behind(door, need)))
        for n, (item, door, need) in TOWN_EVENTS.items():
            out.append(Place("event", n, SURFACE, f"Town pays {n}", item, *behind(door, need)))
    if settings["shuffle_gifts"] == "yes":
        for site, item in SAFE_GIFTS.items():
            o = site & 0x3FFFFF
            if rom.d[o] != 0x02 or rom.d[o + 1] not in (0x54, 0x60) or rom.d[o + 2] != item:
                sys.exit(f"gift site ${site:06X} does not hold item ${item:02X}: wrong ROM?")
            door, need = GIFT_NEEDS.get(site, (None, None)) if alive else (None, None)
            if door:
                need = frozenset(need | {i for i, shut in GATES.items() if door in shut})
            out.append(Place("gift", site, SURFACE, f"Gift {decode_name(rom, item)}", item, door, need))
    if settings["shuffle_gifts"] == "yes":
        o = 0x89C987 & 0x3FFFFF     # who took his money along, and what is found then
        assert tuple(rom.d[o:o + 4]) == (0x02, 0x48, 0x2C, 0x02) and rom.d[0x9C99A + 1] == 0x1B, "grave"
        out.append(Place("gift", GRAVE, SURFACE, "Louran - grave", 0x11, *(area(424) if alive else (None, None))))
    if settings["shuffle_magirocks"] == "yes":
        for n, spots in rocks(rom).items():
            if n in GHOST_ROCKS or n in GROWN_ROCKS and not grown:
                continue
            m, x, y = spots[0]
            region = UNDERWORLD if m in UNDERWORLD_MAPS else SURFACE
            door, need = area(m, stars) if alive and region == SURFACE else (None, None)
            if n == BRIDGE_ROCK and not quest:
                door, need = None, None
            if n == FAMILY_ROCK:
                door, need = behind(968, {"family"}) if quest and alive else (None, None)
            if n in ROCK_NEEDS and need is not None:
                need |= ROCK_NEEDS[n]
            if alive and n in GROWN_ROCKS:
                door, need = behind(*GROWN_ROCKS[n])
            if alive and n == BELLS_ROCK:
                door, need = behind(843, {"Bell"})
            out.append(Place("rock", n, region,
                             f"Crystal: {maps.get(m, f'Map {m}')} ({x},{y})", MAGIROCK, door, need))
    if settings["shopsanity"] == "yes":
        pass                # which wares are places is up to the seed: shop_places
    if world:
        for n in range(1, 6):
            out.append(Place("tower", n, UNDERWORLD, f"Tower {n} - top", 0x4000 | n, None,
                             frozenset({CAPE}) if n == 5 and keys else None))
        for n, name in (6, "Mu's cave"), (7, "Polynesia's temple"):   # open after tower 5
            out.append(Place("tower", n, UNDERWORLD, name, 0x4000 | n, None, frozenset({CAPE}) if keys else None))
        for flag, x, y, item in SEALED_ROOM:
            assert flag not in seen, "chest flag is taken"
            out.append(Place("chest", flag, START, f"{maps.get(33, 'Map 33')} ({x},{y})", item))
    return out


# ---- reading ----------------------------------------------------------------

SCALES = "off", "down", "match", "seed"
LEVEL_AREAS = 20           # kLevelArea in src/terra_places.c
BOMBS = {"off": [], "together": [TIME_BOMBS], "single": [TIME_BOMB] * 7}


def read(text, all_starts):
    head = dict(re.findall(r"^# (seed|settings|version):? (.*)$", text, re.M))
    settings = dict(p.split("=") for p in head["settings"].split(", "))
    skip, start, portal, docks, have, items, wares = set(), None, None, set(), [], {}, {}
    gates, rocks_strong = collections.defaultdict(set), False
    scale, stars, bombs, prices, towns = "off", 0, "off", {}, "quests"
    gone, rings_free = set(), False
    levels = {}
    excluded, kinds = [], {"c": "chest", "r": "rock", "g": "gift", "e": "event", "t": "tower", "s": "shop"}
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
        elif word == "exclude":
            excluded.append((v[0], int(v[1], 16)))
        elif word == "scale":
            scale = SCALES[int(v[0])]
        elif word == "level":
            area, low, high = (int(x, 16) for x in v)
            assert area not in levels, f"area given twice: {line}"
            assert 1 <= low < high <= low + 4 and high <= 50, f"levels: {line}"
            assert not levels or low >= list(levels.values())[-1], f"levels fall: {line}"
            levels[area] = low
        elif word == "rocks":
            assert v == ["all"], "rocks"
            rocks_strong = True
        elif word == "town":
            towns = v[0]
        elif word == "world":
            assert v == ["2"], "world: this check knows the continents of world 2"
        elif word == "stars":
            stars = int(v[0])
        elif word == "bombs":
            bombs = list(BOMBS)[int(v[0])]
        elif word == "have":
            have.append(int(v[0], 16))
        elif word == "gone":
            assert int(v[0], 16) not in gone, "gone twice"
            gone.add(int(v[0], 16))
        elif word == "rings":
            assert v == ["free"]
            rings_free = True
        elif word == "ware":
            a, item, price, limit = (int(x, 16) for x in v)
            assert a not in wares, "ware given twice"
            wares[a] = (item, price, limit)
        elif word:
            if word == "shop":
                prices[int(v[0], 16)] = int(v[2]), int(v[3])
            key = (word, int(v[0], 16))
            assert key not in items, f"place given twice: {line}"
            items[key] = int(v[1], 16)
    assert scale == settings["scale_enemies"], "enemy scaling"
    assert set(levels) == (set(range(LEVEL_AREAS)) if scale == "seed" else set()), "levels of the areas"
    assert rocks_strong == (settings["strong_weapons"] == "yes") and \
        (rocks_strong or settings["progressive_weapons"] == "no"), "rocks"
    asked = settings.setdefault("excluded_checks", "none")
    assert sorted(excluded) == sorted((p[0], int(p[1:], 16)) for p in asked.split(",") if asked != "none"), "excluded"
    up = [c for c in CONTINENTS if c not in items.values()] if settings["shuffle_world"] == "yes" else []
    return Seed(head["seed"], settings, skip, start, portal, docks, have, up, items, wares,
                dict(gates), stars, bombs, prices, towns, {(kinds[k], n) for k, n in excluded}, gone, rings_free)


def docks_of(overworld, seed):
    """All jetties there are with these settings."""
    ours = set(Wo.NEW_DOCKS)
    return overworld.docks | (ours if seed.settings["greenland_jetty"] == "yes" else ours - {Wo.GREENLAND})


def voyage(overworld, seed):
    """The cave stays in South America and Ark has to get there."""
    if not seed.start or seed.start.out_map != S.OVERWORLD or seed.settings["portal_near_start"] == "yes":
        return False
    at = seed.start.out_x // 16, seed.start.out_y // 16
    mu = {(*at, False)} if on_mu(seed) else set()
    coast = CAVE_DOOR in overworld.travel(at, {0, 2, seed.start.region}, docks_of(overworld, seed) | mu)
    # Inland: some starts are good enough until the humans open the passes.
    return coast or bool(seed.gates) and seed.portal is None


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
    chosen = where not in ("off", "underworld", "all")
    if far and not seed.gates:
        assert PORTAL in seed.have or "start_with_portal" not in on, "portal"
    elif far:
        assert (PORTAL in seed.have) == ("start_with_portal" in on), "portal"
        assert chosen or SHIP not in seed.have, "ship"
    else:
        assert (PORTAL in seed.have) == ("start_with_portal" in on or above), "portal"
        assert SHIP not in seed.have, "ship"
        assert (SHIP in seed.items.values()) == ("shuffle_revivals" in on), "ship"
    assert PLANE not in seed.have and \
        (PLANE in seed.items.values()) == ("shuffle_revivals" in on), "airplane"
    if where == "all":
        assert far or not above or "portal_near_start" in on, "start without a coast"
    if on_mu(seed):
        assert where == "all" and "portal_near_start" not in on, "Mu is a start by chance only"
        assert MU in seed.have and SHIP not in seed.have and \
            SHIP in (seed.items.get(("chest", c)) for c in MU_CHESTS), "Mu without its ship"
    assert seed.stars == int(seed.settings["starstones"]) and \
        (not seed.stars or "shuffle_revivals" in on), "starstones"
    assert seed.bombs == seed.settings["time_bombs"] and (seed.stars or seed.bombs == "off"), "time bombs"
    assert ("dryvale" in seed.skip) == ("skip_dryvale" in on) and \
        (seed.stars or "skip_dryvale" not in on), "dryvale"
    assert seed.towns == ("full" if "towns_fully_grown" in on else "vote" if "loire_needs_vote" in on else "quests"), "towns"
    assert "growth_checks" in on and "shuffle_revivals" in on or \
        not on & {"towns_fully_grown", "loire_needs_vote", "town_quest_items"}, "towns"
    assert seed.gates == (GATES if "shuffle_revivals" in on else {}), "gates"
    if "shuffle_revivals" in on and where in ("all", "underworld"):
        assert not seed.start or not seed.start.inside or \
            not any(seed.start.owner in shut for shut in (*GATES.values(), PEOPLE)), "start in an empty town"
    assert [i for i in seed.have if i & GEMS] == ([GEMS | int(str(gems), 16)] if gems else []), "gems"
    assert ("airfields" in seed.skip) == ("airfields_need_plans" in on) and \
        ("airfields" not in seed.skip or "town_quest_items" in on), "airfields"
    assert ("towers" in seed.skip) == ("open_towers" in on), "towers"
    assert {"crysta", "intro"} - seed.skip == (set() if "skip_scenes" in on else {"crysta", "intro"}), "scenes"
    if "shuffle_world" in on:
        assert "skip_scenes" in on, "scenes hide the box"
        least = min(5, int(seed.settings["start_continents"]) + (above and not on_mu(seed)))
        assert len(seed.up) == least or (far and least < len(seed.up) <= least + 1 and not seed.gates) or \
            (far and chosen and SHIP in seed.have and len(seed.up) > least), "continents"


# ---- logic ------------------------------------------------------------------

def fits(place, item):
    """Whoever gives something hands over an item, no money."""
    return place.kind != "gift" or not item & GEMS


def filler(item):
    return item & GEMS or item == MAGIROCK or item in (0x10, 0x11, 0x12, 0x13)


def needs(region, above):
    """What Ark must have to get everything in a region."""
    need = {PORTAL} if above else set()
    if region != START:
        need |= {BOX, CRYSPEAR}
    if region == SURFACE:
        need |= {PORTAL, *CONTINENTS}
    return need


REACHED = {}    # what Ark has to get around -> tiles in reach


def on_mu(seed):
    return seed.start is not None and seed.start.owner == S.MU


def mu_sea(seed):
    """In front of Mu on the overworld, where its own jetty is."""
    return (seed.start.out_x // 16, seed.start.out_y // 16) if on_mu(seed) else None


def travel(overworld, seed, at, have):
    there = frozenset({0} | {c & 7 for c in CONTINENTS if c in have})
    plane = PLANE in have and ("airfields" not in seed.skip or PLANS in have)
    bridge = HUMANS in have and LOGS <= have
    gull = {BIRDS, WIND} <= have
    key = at, there, SHIP in have, HUMANS in have, plane, bridge, PLANTS in have, gull, frozenset(seed.docks)
    if key not in REACHED:
        dry = overworld.continent[at[1] * 256 + at[0]] in there
        docks = (seed.docks | ({(*at, False)} if at == mu_sea(seed) else set())) if SHIP in have else set()
        REACHED[key] = overworld.travel(at, there, docks, HUMANS in have, plane, bridge, PLANTS in have,
                                        gull) if dry else set()
    return REACHED[key]


def town_items(seed):
    """Items of the seed that somebody in the towns has to get."""
    on = {k for k, v in seed.settings.items() if v == "yes"}
    if "growth_checks" not in on or "shuffle_revivals" not in on:
        return set()
    items = {SHEET, SARDINES, PAINTING, MEAT} if "town_quest_items" in on else set()
    if "airfields" in seed.skip:
        items.add(PLANS)
    if seed.towns == "full":
        return items
    if items:
        items |= {WINE, CLOTHES, PLANS, LETTERS} | ({CRYSTAL} if "shopsanity" in on else set())
    return items | ({PORTRAIT} if "shuffle_quest_items" in on else set())


def grow(seed, have, door):
    """What comes about in the towns with this: words of TOWNS and the items
    that are where the game has them."""
    have = set(have)
    home = {i: way for i, way in TOWN_HOME.items() if i not in seed.items.values()}
    if seed.towns == "full" and HUMANS in have:
        have |= GROWING | ({"airfield"} if WILL <= have and door(539) and door(942) else set())
    while True:
        new = {w for w, ways in TOWNS.items() if w not in have and (seed.towns != "full" or w not in GROWING)
               and any(need <= have and all(map(door, doors)) for need, doors in ways)}
        if seed.towns == "vote" and "Loire" in have:
            new |= {"big Loire"} - have
        new |= {i for i, (need, doors) in home.items() if i not in have and need <= have and all(map(door, doors))}
        if not new:
            return have
        have |= new


def in_reach(overworld, seed, far, have):
    """-> function: can Ark open this place with what he has?"""
    above = seed.start is not None and seed.start.out_map == S.OVERWORLD
    at = (seed.start.out_x // 16, seed.start.out_y // 16) if above else None
    armed = {BOX, CRYSPEAR} <= have
    # Ark stands right at Mu's two chests.
    here = (lambda p: p.kind == "chest" and p.key in MU_CHESTS) if on_mu(seed) else (lambda p: False)
    if not seed.gates:
        in_reach.door = None
        if not far:
            return lambda p: here(p) or needs(p.region, above) <= have and \
                (p.region != UNDERWORLD or p.need is None or p.need <= have)
        seen = travel(overworld, seed, at, have - {HUMANS, PLANE, PLANTS, BIRDS})
        below = CAVE_DOOR in seen
        return lambda p: here(p) or (below and needs(p.region, above) <= have and
                                     (p.region != UNDERWORLD or p.need is None or p.need <= have)) or \
            ((p.kind, p.key) in SHORE and overworld.at_door(seen, SHORE[p.kind, p.key]))

    shut = {m for i, maps in GATES.items() if i not in have for m in maps}
    cave = (seed.portal[0], seed.portal[1] + 1) if seed.portal else CAVE_DOOR
    seen, below = travel(overworld, seed, at, have) if above else set(), not above
    if PORTAL in have and (below or cave in seen):
        seen, below = seen | travel(overworld, seed, cave, have), True

    def door(m):
        return m not in shut and overworld.at_door(seen, m)
    in_reach.door = door
    # Not shuffled: each waits in its area.
    keys = set() if seed.settings["shuffle_key_items"] == "yes" or not armed else {
        i for i, m in KEY_HOME.items() if door(m)} | ({CAPE} if below else set())
    if SAPPHIRE in keys and TOWERKEY not in keys | have:
        keys -= {SAPPHIRE, TOPAZ}
    if CLAWS in keys and ROCSPEAR not in keys | have:
        keys.discard(CLAWS)
    if seed.settings["shuffle_key_items"] != "yes" and BELL in keys | have and armed and door(418):
        keys.add(WHISTLE)
    if RING in keys and door(539):
        keys |= {HERB, ANCHOR} if LEAVES in keys | have else {HERB}
    if armed:
        keys = grow(seed, have | keys, door)
    rich = armed and (below or any(door(m) for m in HUNTING))

    def inside(p):
        if here(p):
            return True
        if p.region == START:
            return below
        if p.region == UNDERWORLD:
            return below and armed and (p.need is None or p.need <= have | keys)
        if p.need is None:      # nobody knows, so nothing that counts may lie there
            return below and needs(SURFACE, above) <= have
        if not any(map(door, (p.door, *p.also))) or not p.need <= have | keys:
            return False
        return rich if p.kind == "shop" else armed or p.door in PEACE or (p.kind, p.key) in SHORE or \
            (p.kind, p.key) == ("gift", GOBLET)
    return inside


def spheres(overworld, result, seed, far):
    """Collect everything in reach, round by round. -> list of rounds;
    places never reached are missing."""
    have, left, rounds = {*seed.have, *seed.up}, dict(result), []
    rocks = 0
    while left:
        can = in_reach(overworld, seed, far, have)
        now = [p for p in left if can(p)]
        # What costs Magirocks counts once nothing else is open and there are
        # enough for all of it; before that, more of it could still open up.
        wares = [p for p in now if p.kind == "shop" and seed.prices[p.key][1]]
        cost = sum(seed.prices[p.key][1] for p in wares)
        rocks += sum(left[p] == MAGIROCK for p in now if p not in wares)
        if rocks < cost or len(wares) < len(now):
            now = [p for p in now if p not in wares]
        else:
            rocks -= sum(seed.prices[p.key][1] for p in wares)
        if not now:
            break
        rounds.append(now)
        for p in now:
            have.add(left.pop(p))
    return rounds


def verify(rom, overworld, all_starts, all_places, seed):
    """-> {place: item}; raises if the seed breaks a rule."""
    far = voyage(overworld, seed)
    check_settings(seed, far, all_starts)
    all_places = all_places + shop_places(rom, seed, all_places)
    result = {p: seed.items.get((p.kind, p.key)) for p in all_places}
    assert None not in result.values(), "a place is empty"
    assert len(result) == len(seed.items), "a place that does not exist"
    assert all(fits(p, i) for p, i in result.items()), "gift with money"
    assert seed.items.get(SHOE_ROCK) != SPEED_SHOES, "the Speed Shoes lie behind the door they open"
    out = {p for p in result if (p.kind, p.key) in seed.excluded}
    assert all(small(result[p]) for p in out), "an excluded place holds " + \
        ", ".join(f"{label(rom, result[p])} at {p.name}" for p in out if not small(result[p]))
    count = collections.Counter(result.values())
    want = collections.Counter(p.vanilla for p in all_places)
    fills = want.pop(FILL, 0)
    extra = [i for i in EXTRA if not want[i]] if seed.settings["shuffle_world"] == "yes" else []
    want.update(extra)
    want = collections.Counter(gear(seed.settings, i) for i in want.elements())
    if out:
        # What left the seed is worth no more than what is still in it, and is
        # no longer missed below.
        gone = [i for i in (want - count).elements() if rank(i)]
        assert len(gone) <= len(out), f"items lost: {gone}"
        kept = [rank(i) for p, i in result.items() if p not in out and rank(i) is not None]
        assert not gone or not kept or min(kept) >= max(map(rank, gone)), "something better left the seed"
        want -= collections.Counter(gone)
        fills += len(out)
    if seed.settings["shuffle_world"] == "no":
        lost, new = want - count, count - want
        if out:
            assert all(i & GEMS for i in lost), f"items lost: {lost}"
            assert all(small(i) or i in FILLS for i in new), f"items appeared: {new}"
            return result
        assert not lost and sum(new.values()) == fills and set(new) <= FILLS, "pool changed"
        return result
    alive = seed.settings["shuffle_revivals"] == "yes"
    keys = {i for i in KEYS if gear(seed.settings, i) == i} if seed.settings["shuffle_key_items"] == "yes" else set()
    rounds = spheres(overworld, result, seed, far)
    if seed.gates and far and seed.settings["random_start"] == "all":
        first = in_reach(overworld, seed, far, {*seed.have, *seed.up, *({SHIP} if on_mu(seed) else ())})
        free = [p for p in result if first(p) and p not in out and (p.kind != "shop" or not seed.prices[p.key][1])]
        # Freedom's side of the bridge has Gumin Forest, and the towns with the humans.
        east = seed.settings["shuffle_quest_items"] == "yes" and seed.start.out_map == S.OVERWORLD and \
            (195, 107) in overworld.travel((seed.start.out_x // 16, seed.start.out_y // 16), {0, 4}, set())
        assert len(free) >= (2 if east else 3), f"only {len(free)} places at the start"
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
    town = town_items(seed)
    logs = LOGS if seed.settings["shuffle_quest_items"] == "yes" else set()
    assert all(count[i] == (i in logs) for i in LOGS), "logs"
    if logs:
        assert count[FLOWER] == 1, "flower"
        logs = {*logs, FLOWER}
    vital = {*stars, *bombs, *logs, *OURS, CRYSPEAR, SHIP, PLANE, *REVIVALS, *keys, *town}
    if seed.settings["shop_prices"] == "fair":
        for p, i in result.items():
            assert p.kind != "shop" or i not in vital or seed.prices[p.key][0] <= 300, \
                f"{label(rom, i)} is needed and costs {seed.prices[p.key][0]}"
    for p, i in result.items():
        if p.key == AIRSHIP:
            assert i not in vital and (p in out or not filler(i)), f"{label(rom, i)} in the airship"
        elif i in vital:
            assert p in got, f"{label(rom, i)} out of reach at {p.name}"
            assert p.region != SURFACE or p.need is not None or (p.kind, p.key) in SHORE or \
                (on_mu(seed) and p.kind == "chest" and p.key in MU_CHESTS), \
                f"{label(rom, i)} at {p.name}, where story may be in the way"
        elif p not in got:
            # An island without a jetty near a start far from everything.
            # There are fewer Magirocks than all rings and pins cost.
            assert (alive and p.door) or (p.kind == "shop" and seed.prices[p.key][1]), f"{p.name} out of reach"
    there = {*seed.have, *seed.up}
    ours = (*OURS, CRYSPEAR, SHIP) if far or alive else (*OURS, CRYSPEAR)
    if alive:
        assert all(count[i] == 1 for i in (PLANE, *REVIVALS, *keys, *town)), "revival missing or doubled"
    assert all(count[i] == (i not in there) for i in ours), \
        "randomizer item missing or doubled"
    want[PORTAL] += 1
    want[SHIP] += far or alive
    want[PLANE] += alive
    want.update(bombs)
    lost, new = want - count, count - want
    assert all(i in there or i & GEMS for i in lost), f"items lost: {lost}"
    assert out or sum(new[i] for i in FILLS) >= fills - sum(bool(i & GEMS) for i in lost.elements()) - 9 or not fills, "fillers"
    assert out or sum(v for i, v in lost.items() if i & GEMS) <= 1 + (far or alive) + alive + len(bombs) + len(extra), f"money lost: {lost}"
    assert set(new) <= (FILLERS | FILLS | ({CURE} if out else set()) if fills else FILLERS), f"items appeared: {new}"
    if seed.start and seed.start.out_map == S.OVERWORLD:
        assert (MU if on_mu(seed) else 0x4000 | seed.start.region) in there, "Ark stands on a sunk continent"
        at = seed.start.out_x // 16, seed.start.out_y // 16
        assert seed.portal == (None if far else overworld.portal_tile(*at)), f"portal at {seed.portal}"
    else:
        assert seed.portal is None, "portal moved"
    assert seed.docks == (docks_of(overworld, seed) if far or alive else set()), "docks"
    return result


def main():
    if not __debug__:
        sys.exit("verify.py checks with assert: run it without -O and PYTHONOPTIMIZE")
    args, expect = sys.argv[1:], None
    if "--expect" in args:
        at = args.index("--expect")
        if not args[at + 1:at + 2] or not args[at + 1].isdigit():
            sys.exit("--expect wants a number")
        expect = int(args[at + 1])
        del args[at:at + 2]
    if not args:
        sys.exit(__doc__)
    rom, all_starts, overworld = Rom(args[0]), S.starts(args[0]) + [S.mu(args[0])], Wo.Overworld(args[0])
    sea = overworld.ship_sails()
    for x, y, north in overworld.docks | set(Wo.NEW_DOCKS):
        shore = (x, y - 1 if north else y + 1)
        off = (x, y - 2 if north else y + 2)
        assert shore in sea or off in sea, f"no ship gets to the jetty at {(x, y)}"
    texts = [open(p, encoding="utf-8").read() for p in args[1:]] or \
        ["# Terra" + t for t in sys.stdin.read().split("# Terra")[1:]]
    if not texts:
        sys.exit("no seed to verify: did the generator fail?")
    if expect is not None and len(texts) != expect:
        sys.exit(f"{len(texts)} seeds instead of {expect}: the generator stopped early")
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
