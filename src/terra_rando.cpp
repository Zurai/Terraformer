/*
 * Terranigma — seed generator, see terra_rando.h.
 *
 * Shuffles the chests, the free-standing Magirock crystals, a few safe NPC
 * gifts and the five tower ends, together with the randomizer-only items: the
 * five continents, Mu, Polynesia, the portal to the surface and the box (the game's menu).
 * Two chests that the vanilla game does not have replace the scene with the
 * sealed box (terra_story.h). Key items (chest type $08: keys, quest items)
 * stay in their vanilla chests. The shops' wares change places among the
 * shops, and one ware of most of them is a place like any other. What the seed
 * needs goes to a shop less often than elsewhere (kShopWeight).
 *
 * Logic: what has to be found only goes where Ark gets without it.
 *   Start       the two chests in the elder's room (opened by "skip crysta")
 *               and the two in the sealed chest room. The box and the
 *               CrySpear are here unless Ark has them from the start or
 *               starts on the overworld with the revivals (FreeGear): the
 *               spear is the first weapon, and without the box there is no
 *               menu to equip it.
 *   Underworld  needs the box and the CrySpear. Tower chests, crystals and
 *               tower ends. With the key items two places there want more: the
 *               top of tower 5 the ElleCape, and Elle the Crystal Thread; two
 *               rooms that raise Mu and Polynesia open after tower 5. It is
 *               one piece on foot, so every start there reaches Crysta, the
 *               towers and the portal.
 *   Surface     Ark comes from his start or through the portal and gets as far
 *               as his continents, the ship, the airplane and the passes let
 *               him (Travel). What a place wants besides is in kKnown.
 * With "shuffle_revivals" the five deeds that bring life back (terra_revive.h)
 * are places, and the plants, birds, wind, animals and humans are items. They
 * shut the entrances of kGate until they are found, and some places need them
 * or one of the key items in kKeyItem. Ship and airplane are then always items.
 * All of these, the continents and the portal are shuffled together (FillWorld).
 * There a start on the overworld shuffles the box and the CrySpear as well, and
 * counts on peaceful places only until Ark has both. A start by chance has at least three
 * places that are open right away; one that was chosen may get the ship and
 * more continents as a present if nothing else helps.
 * With "starstones" the same goes for the five Starstones, and the places
 * where the game has them are places, too (kStar). So many of them open the
 * airship, which leads to the end of the game. With "time_bombs" the seven bombs
 * for the airship are items as well, in one place or in seven, and money chests
 * give way to them. So they do to four pieces of gear that the vanilla game
 * hands out where no seed leads (kExtra).
 * With "shuffle_quest_items" some things join that only somebody's quest needs.
 * With "progressive_weapons" every weapon is the same item, "the next better
 * one" (terra_gear.h), but for the RocSpear, which stays an item of its own: only
 * that one opens the rocks of Grecliff. The armor likewise.
 * Without "shuffle_revivals" nobody knows what a place on the surface needs.
 * Then the portal and all continents are in Start or the Underworld, and for a
 * start on the overworld also in the few places that are proven (FillVoyage:
 * kShoreChest, kShoreRock); what finds no such place Ark has from the beginning.
 * With "portal_near_start", and where there is no coast, it is simpler: he has
 * the portal, and it comes out near the start.
 * "excluded_checks" get a small filler before anything else is placed (FillExcluded).
 *
 * The readers of the ROM's tables are explained where they were worked out:
 * tools/re/{chests,exits,script,worldmap}.py, tools/rando/{shops,starts,
 * world}.py.
 */

#include "terra_rando.h"
#include "terra_file.h"
#include "terra_places.h"
#include "terra_scale.h"

#include <algorithm>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

const int kOverworld = 2, kUnderworld = 3, kFlight = 5, kCrysta = 10;
const int kRaTree = 300, kLumina = 70;
const int kExitMaps = 1110;

const int kGems = 0x8000, kOurs = 0x4000;
const int kPortal = 0x4010, kBox = 0x4011, kShip = 0x4012, kPlane = 0x4013, kMagirock = 0x4020, kCrySpear = 0x81;
const int kAnyWeapon = 0x4021, kAnyArmor = 0x4022;
const int kRevival = 0x4030, kLeaves = 0x7C, kDewdrop = 0x3F, kClaws = 0x7D, kSnowgrass = 0x33;
const int kHolySeal = 0x35, kProtectBell = 0x36, kDogWhistle = 0x43, kTowerKey = 0x3E;
const int kRing = 0x4A, kAirHerb = 0x7E, kAnchor = 0x49, kSewerKey = 0x4B;
const int kRocSpear = 0x83, kThread = 0x32, kCape = 0xBF;
const int kSapphire = 0x37, kBlackOpal = 0x38, kRuby = 0x39, kTopaz = 0x3A;
const int kSpeedShoes = 0x7B;
const int kSleeplessSeal = 0x59;    /* no seed needs it */
/* Dragoon Castle: the crystal in the west of the dungeon. Its door (1069) only
 * gives way to who runs into it with the Speed Shoes, so they never lie there. The
 * shoes are for nothing else. */
const int kShoeRock = 0x52;
const int kCaravanCrystal = 0x55;
/* "shuffle_quest_items": what somebody in the game wants to have, but no seed.
 * Red Scarf, Portrait, Mushroom. Only the election in Loire needs one of them. */
const int kPortrait = 0x3B;
const int kQuestItem[] = {0x34, kPortrait, 0x50};
/* And the logs for the bridge at Colorado: four, five. The two creatures in Gumin
 * Forest leave them; in the lists of chests the ROM has no flag for these two, so
 * they get one of ours (terra_bridge.h). */
const int kLogs4 = 0x4015, kLogs5 = 0x4016;
const int kGumin = 722, kLogChest = 0x0F2, kBridge = 120, kBridgeRock = 0x55;
/* And the Pretty Flower: the flower girl in Loire sells something else then (terra_flower.h),
 * and what the family of the silent girl has in Yunkou is a place that counts. */
const int kFlower = 0x5A, kFlowerSite = 0xCAA7F6, kFamilyRock = 0x50;
/* The man stands on the east bank, and no way on foot leads there from the west. So
 * it takes a door on his side: that of Freedom. */
const int kEastBank = 843;
/* Once it stands it is a way from one bank to the other: the tiles beside it. */
const int kBankEast = 107 << 8 | 195, kBankWest = 107 << 8 | 191;
/* Guiana (map 520), between the Americas: with the plants a vine leads up its east
 * wall (terra_revive.c), and in the west Ark jumps up and down the ledges.
 * The tiles in front of its two entrances. */
const int kGuianaEast = 132 << 8 | 205, kGuianaWest = 132 << 8 | 202;
/* "town_quest_items": what makes towns grow, see kTownGift. The Tin Sheet lies in
 * a chest, the Crystal is for sale. */
const int kTinSheet = 0x5C, kSardines = 0x56, kWine = 0x51, kClothes = 0x4E, kPainting = 0x4F;
const int kCamera = 0x53, kPlans = 0x57, kMeat = 0x52, kRoyalLetter = 0x40, kLetters = 0x5D;
const int kHeroPike = 0x9C, kHeroArmor = 0xBC, kXSpear = 0x96, kNeoFang = 0x85;
const int kExtra[] = {kHeroPike, kHeroArmor, kXSpear, kNeoFang};
const int kStarstone = 0x4C, kTimeBomb = 0x48, kTimeBombs = 0x4014, kBombCount = 7;
const int kKeyItemType = 0x08;
const int kFillers[] = {0x10, 0x11};   /* S.Bulb, M.Bulb */
const int kMu = kOurs | 6, kPolynesia = kOurs | 7;     /* only the ship gets there, and nobody walks on */
const char *const kContinentName[8] = {"", "Eurasia", "South America", "Africa",
                                       "North America", "Australia", "Mu", "Polynesia"};

/* Script gifts (COP $54/$60) that are safe to shuffle without logic:
 * equipment handed out once, not a story requirement, no second variant. */
const int kElleCape = 0xC8C9C8, kBonePin = 0xC98429, kWaterPin = 0xCC806F;
const int kHornPin = 0xCFA6E8, kGrassPin = 0xD68324, kWindPin = 0xD894A3;
const struct { int site, item; } kSafeGifts[] = {
    {kBonePin, 0x0D}, {kWaterPin, 0x0F},
    {kHornPin, 0x0E}, {kGrassPin, 0x0B}, {kWindPin, 0x0C},
};

/* The rich man's grave in Louran (terra_grave.c), 500 Gems in the game: a COP 54 of ours. */
const int kGrave = 0xD8F12B;

/* The two chests terra_story.c adds in map 33, with what the scene they
 * replace gives. */
const int kSealedRoom = 33;
const struct { int flag, x, y, item; } kSealedChest[] = {
    {0x0F8, 7, 12, kBox}, {0x0F9, 9, 12, kCrySpear},
};

/* ---- what brings life back ---- */

const char *const kRevived[6] = {"", "Plants", "Birds", "Wind", "Animals", "Humans"};
const char *const kDeed[6] = {"", "Ra Tree - Parasite", "Grecliff - Dark Twins", "Windvale - wind room",
                              "Zue - Stormkeeper", "Eklemata - Dark Morph"};

typedef uint64_t Need;
enum : Need {
    NEED_PLANTS = 1 << 1, NEED_BIRDS = 1 << 2, NEED_WIND = 1 << 3, NEED_ANIMALS = 1 << 4,
    NEED_HUMANS = 1 << 5,
    NEED_LEAVES = 1 << 6, NEED_DEWDROP = 1 << 7,
    NEED_CLAWS = 1 << 8, NEED_SNOWGRASS = 1 << 9,
    NEED_SEAL = 1 << 10, NEED_BELL = 1 << 11, NEED_WHISTLE = 1 << 12,
    NEED_TOWERKEY = 1 << 13,
    NEED_RING = 1 << 14, NEED_HERB = 1 << 15, NEED_ANCHOR = 1 << 16,
    NEED_SEWERKEY = 1 << 17,
    NEED_PLANE = 1 << 18,       /* never a place's own need: it is on the way there */
    NEED_THREAD = 1 << 19, NEED_CAPE = 1 << 20, NEED_ROCSPEAR = 1 << 21,
    NEED_SAPPHIRE = 1 << 22, NEED_OPAL = 1 << 23, NEED_RUBY = 1 << 24, NEED_TOPAZ = 1 << 25,
    NEED_JEWELS = NEED_SAPPHIRE | NEED_OPAL | NEED_RUBY | NEED_TOPAZ,
    NEED_LAKES = NEED_RING | NEED_LEAVES | NEED_HERB,   /* past the first waterfall and the whirlpools */
    NEED_PORTRAIT = 1ull << 26, NEED_TIN = 1ull << 27, NEED_SARDINES = 1ull << 28, NEED_WINE = 1ull << 29,
    NEED_CLOTHES = 1ull << 30, NEED_PAINTING = 1ull << 31, NEED_PLANS = 1ull << 32, NEED_MEAT = 1ull << 33,
    NEED_LETTERS = 1ull << 34, NEED_CRYSTAL = 1ull << 35,
    /* No items: what follows from them and from where Ark gets, see kFact. */
    IS_BELL = 1ull << 36,       /* Amanda has heard what Bell says */
    IS_LOIRE = 1ull << 37, IS_LOIRE2 = 1ull << 38,      /* after the vote; the largest town */
    IS_FREEDOM = 1ull << 39, IS_FREEDOM2 = 1ull << 40,
    IS_LITZ = 1ull << 41, IS_BURNT = 1ull << 42, IS_NIRLAKE = 1ull << 43, IS_SUNCOAST = 1ull << 44,
    IS_RESCUED = 1ull << 45, IS_FLYING = 1ull << 46,    /* Will, out of the Great Lakes; his airplane */
    IS_PLANNED = 1ull << 47,                            /* Will has drawn the plans for an airfield */
    IS_SERVED = 1ull << 48, IS_SOLD = 1ull << 49,       /* the wine, the painting */
    IS_DRESSED = 1ull << 50, IS_FED = 1ull << 51,       /* the clothes; the sailor knows of his sardines */
    IS_LATER = 1ull << 52, IS_LATER2 = 1ull << 53,      /* shops of Freedom after the mermaids */
    IS_YUNKOU = 1ull << 54,                             /* that of Yunkou after the rescue */
    IS_BIRD = 1ull << 55,                               /* the King of Birds is free */
    NEED_MU = 1ull << 56, NEED_POLYNESIA = 1ull << 57,
    NEED_SHOES = 1ull << 58,
    NEED_LOGS4 = 1ull << 59, NEED_LOGS5 = 1ull << 60, NEED_LOGS = NEED_LOGS4 | NEED_LOGS5,
    NEED_FLOWER = 1ull << 61,
    IS_FAMILY = 1ull << 62,                             /* the silent girl is back with her family */
};
/* Maps whose entrances stay shut until this is revived. */
const std::map<int, Need> kGate = {
    {350, NEED_PLANTS}, {418, NEED_PLANTS},     /* Zue, Norfest */
    {73, NEED_PLANTS | NEED_ANIMALS},           /* the maze */
    {149, NEED_BIRDS},                          /* Penginea */
    {1045, NEED_BIRDS}, {1046, NEED_BIRDS}, {1047, NEED_BIRDS},     /* the gulls */
    {1048, NEED_BIRDS}, {1049, NEED_BIRDS},
    {370, NEED_ANIMALS}, {530, NEED_ANIMALS},   /* Eklemata, Canyon; Safarium's shops need no animals */
    {539, NEED_HUMANS}, {540, NEED_HUMANS},     /* Great Lakes, Mermaid Tower */
    {113, NEED_HUMANS}, {115, NEED_HUMANS}, {136, NEED_HUMANS},     /* Toll, Molly, nomads */
    {140, NEED_HUMANS}, {144, NEED_HUMANS}, {156, NEED_HUMANS},     /* Quatros, caravan, Loire Castle */
    {190, NEED_HUMANS}, {843, NEED_HUMANS}, {910, NEED_HUMANS},     /* Loire, Freedom, Litz */
    {937, NEED_HUMANS}, {938, NEED_HUMANS}, {939, NEED_HUMANS},     /* three harbours */
    {942, NEED_HUMANS}, {956, NEED_HUMANS}, {968, NEED_HUMANS},     /* Nirlake, Liotto, Yunkou */
    {1004, NEED_HUMANS},                        /* Suncoast */
    {984, NEED_HUMANS}, {293, NEED_HUMANS},     /* Neotokio, Astarica: somebody waits at its end */
    {1036, NEED_HUMANS}, {1098, NEED_HUMANS}, {1102, NEED_HUMANS},  /* Mosque, Rich's, tent */
    {97, NEED_HUMANS}, {420, NEED_HUMANS}, {519, NEED_HUMANS},      /* Louran by day, by night, as sand */
    {470, NEED_HUMANS},                         /* Sylvain Castle: new seeds only, the seed file names it */
    {1054, NEED_HUMANS},                        /* Dragoon Castle: as well */
};

const int kGrecliff = 327, kEklemata = 370, kCastle = 156, kNorfest = 418, kSylvain = 470;
const int kLakes = 539, kMermaids = 540, kNeotokio = 984, kLab = 551, kLabtower = 600;
const int kLouran = 420;    /* by night */
const int kDragoon = 1054;
const int kAstarica = 293;      /* open with "starstones" only */
const int kSpring = 0xD7C2DD, kNest = 0xD0A844, kSnowgrassSite = 0xD0DFC1, kNana = 0xD39F8F;
const int kSapphireSite = 0xD1A42A, kOpalSite = 0xD1A4CE, kTopazSite = 0xD1A5F1;
const int kColumbus = 0xD7F136;     /* ours (terra_quest.c), the game goes on with the story there */

/* "shuffle_key_items": the COP 60 or 54 that gives it, 0 for a chest; door:
 * where the game has it, 0 is the Underworld; home: what it takes to get there. */
const struct { int item; Need need; int site, door; const char *name; Need home; } kKeyItem[] = {
    {kLeaves, NEED_LEAVES, 0, kLumina, "", 0},
    {kDewdrop, NEED_DEWDROP, kSpring, kLumina, "Ra Tree - spring", 0},
    {kClaws, NEED_CLAWS, kNest, kGrecliff, "Grecliff - Periton's nest", NEED_ROCSPEAR},
    {kSnowgrass, NEED_SNOWGRASS, kSnowgrassSite, kEklemata, "Eklemata - Snowgrass", 0},
    {kHolySeal, NEED_SEAL, 0, kLouran, "", 0},
    {kProtectBell, NEED_BELL, 0, kCastle, "", 0},
    {kDogWhistle, NEED_WHISTLE, 0, kNorfest, "", NEED_BELL},
    {kTowerKey, NEED_TOWERKEY, 0, kSylvain, "", 0},
    {kRing, NEED_RING, kNana, kMermaids, "Mermaid Tower - Nana", 0},
    {kAirHerb, NEED_HERB, 0, kLakes, "", NEED_RING},
    {kAnchor, NEED_ANCHOR, 0, kLakes, "", NEED_LAKES},
    {kSewerKey, NEED_SEWERKEY, 0, kNeotokio, "", 0},
    {kThread, NEED_THREAD, 0, 0, "", 0},
    {kCape, NEED_CAPE, kElleCape, 0, "Crysta - Elle", NEED_THREAD},
    {kRocSpear, NEED_ROCSPEAR, 0, kGrecliff, "", 0},
    {kSapphire, NEED_SAPPHIRE, kSapphireSite, kSylvain, "Sylvain Castle - Sapphire", NEED_TOWERKEY},
    {kBlackOpal, NEED_OPAL, kOpalSite, kSylvain, "Sylvain Castle - Black Opal", 0},
    {kRuby, NEED_RUBY, 0, kSylvain, "", 0},
    {kTopaz, NEED_TOPAZ, kTopazSite, kSylvain, "Sylvain Castle - Topaz", NEED_TOWERKEY},
    {kSpeedShoes, NEED_SHOES, 0, 708, "", 0},
};

/* The goblet stands in the temple; the enemies are in the dungeon behind it. */
const int kGoblet = 0xD7CB16;

/* "starstones": the COP 60 that gives one, and what it takes to get there. The
 * goblet's is one of ours (terra_star.c), the game has a vision there. */
const struct { int site, door; const char *name; Need need; bool ours; } kStar[] = {
    {0xC9EDFD, 149, "Penginea - penguin", 0, false},
    {0xD3AB78, kNeotokio, "Neotokio Sewers - girl with the lion", NEED_SEWERKEY, false},
    {0xD78045, 634, "Desert - skeleton", 0, false},
    {0xD78B7B, 521, "Airsrock - man at the top", NEED_CLAWS, false},
    {kGoblet, kAstarica, "Astarica - goblet", 0, true},
};

/* "time_bombs": where the game hands out the seven in the airship. Nothing
 * leads back from there, so nothing lies there that a seed needs (it is no
 * kKnown place), and no filler either. */
const int kAirshipSite = 0xD3D8B6, kAboard = 0x2A8;

/* In the lists, but not in the rooms: a chest opens only where the map has its
 * tile ($F0) or one to search (value >> 9 = 4, $87:C7F0), and these have
 * neither in any version of their room. Louran, Safarium, Ra Tree, Astarica. The last three lie in rooms that nothing leads to. */
const std::set<int> kGhostChests = {0x006, 0x00A, 0x0D5, 0x0FE,
                                    0x0AF, 0x0B1, 0x0B3};
/* And a crystal with them: nothing in the game leads to the rooms 385 and 387. */
const int kGhostRock = 0x1B;

/* With the humans the game opens mountain passes: to Louran, into Persia, and
 * the bridge to the Lab (condition 0 of the tile swaps at $9A:0000). */
const struct { int x, y; } kPass[] = {{102, 91}, {51, 97}, {67, 87}, {67, 88}};

/* The airfields: runway tiles ($90-$9F) that the game draws under conditions
 * $09 and $0F, and where Ark gets off ($99:FADA). Near East, Freedom,
 * Suncoast. */
const struct { int x, y, length; } kRunway[] = {{69, 78, 5}, {206, 98, 5}, {124, 161, 5}};

/* Surface places whose needs are known: what the place is, the map behind the
 * entrance of the overworld it belongs to, and what Ark must have besides
 * the way there. All are on open paths, without any story; terra_revive.c
 * sees to that in Louran and Loire Castle. */
const struct { char kind; int key, door; Need need; } kKnown[] = {
    {'c', 0x08A, kLumina, 0}, {'c', 0x08B, kLumina, 0},
    {'c', 0x08C, kLumina, 0}, {'c', 0x08D, kLumina, NEED_LEAVES},
    {'c', 0x09A, kLumina, 0}, {'c', 0x09B, kLumina, 0},
    {'c', 0x09C, kLumina, 0}, {'c', 0x0A4, kLumina, 0},
    {'c', 0x0AC, kLumina, 0}, {'c', 0x0B2, kLumina, 0},
    {'c', 0x0D3, kLumina, 0}, {'c', 0x0D4, kLumina, 0},
    {'c', 0x0D6, kLumina, 0},
    {'c', 0x0EC, kLumina, 0}, {'c', 0x0ED, kLumina, 0},
    {'g', kSpring, kLumina, NEED_LEAVES},
    {'e', 1, kLumina, NEED_DEWDROP},    /* no way to him leads through water */
    {'c', 0x013, kLumina, NEED_LEAVES | NEED_DEWDROP | NEED_ANIMALS},   /* the revived Lumina */
    {'c', 0x09D, kGrecliff, 0}, {'c', 0x0A1, kGrecliff, NEED_ROCSPEAR},
    {'c', 0x09E, kGrecliff, NEED_CLAWS}, {'c', 0x0A0, kGrecliff, NEED_CLAWS},
    {'c', 0x0A2, kGrecliff, NEED_CLAWS}, {'c', 0x0A3, kGrecliff, NEED_CLAWS},
    {'c', 0x08E, kGrecliff, 0},         /* the RocSpear's; its rocks are in the cave 340, the way up */
    {'g', kNest, kGrecliff, NEED_ROCSPEAR},
    {'e', 2, kGrecliff, NEED_CLAWS},
    {'e', 3, 76, NEED_BIRDS},           /* from Sanctuar */
    {'c', 0x0D8, 350, 0}, {'c', 0x0D9, 350, 0},
    {'c', 0x0DA, 350, NEED_CLAWS}, {'c', 0x0FA, 350, NEED_CLAWS},
    {'c', 0x09F, 350, NEED_CLAWS | NEED_LEAVES}, {'c', 0x0A5, 350, NEED_CLAWS | NEED_LEAVES},
    {'c', 0x0A6, 350, NEED_CLAWS | NEED_LEAVES}, {'c', 0x0A7, 350, NEED_CLAWS | NEED_LEAVES},
    {'c', 0x0A8, 350, NEED_CLAWS | NEED_LEAVES}, {'c', 0x0D7, 350, NEED_CLAWS | NEED_LEAVES},
    {'e', 4, 350, NEED_CLAWS | NEED_LEAVES},
    {'c', 0x0AE, 370, 0}, {'c', 0x0B0, 370, 0}, {'g', kSnowgrassSite, 370, 0},
    {'c', 0x0A9, 370, NEED_SNOWGRASS}, {'c', 0x0AA, 370, NEED_SNOWGRASS},
    /* Behind the avalanche: from the cave under it only claws lead out (terra_cliff.c). */
    {'c', 0x0AB, 370, NEED_SNOWGRASS | NEED_CLAWS}, {'c', 0x0AD, 370, NEED_SNOWGRASS | NEED_CLAWS},
    {'e', 5, 370, NEED_SNOWGRASS | NEED_CLAWS},
    {'r', 0x049, kLouran, 0},           /* by day */
    {'c', 0x08F, kLouran, 0},           /* Meilin's room */
    {'c', 0x090, kLouran, 0}, {'c', 0x091, kLouran, 0}, {'c', 0x092, kLouran, 0},
    {'c', 0x0BB, kLouran, 0}, {'c', 0x0BC, kLouran, 0},
    {'r', 0x020, kLouran, 0}, {'r', 0x021, kLouran, 0},
    {'c', 0x0BE, kLouran, NEED_SEAL}, {'c', 0x0BF, kLouran, NEED_SEAL},
    {'c', 0x0FB, kLouran, NEED_SEAL}, {'r', 0x01F, kLouran, NEED_SEAL},
    {'r', 0x022, kLouran, NEED_SEAL}, {'r', 0x023, kLouran, NEED_SEAL},
    {'r', 0x024, kLouran, NEED_SEAL}, {'g', kGrave, kLouran, NEED_SEAL},
    {'c', 0x00B, kCastle, 0}, {'r', 0x059, kCastle, 0}, {'r', 0x05A, kCastle, 0},
    {'c', 0x0B4, kNorfest, 0},
    {'c', 0x0C9, kNorfest, NEED_BELL}, {'c', 0x0CA, kNorfest, NEED_BELL},
    {'c', 0x0CC, kNorfest, NEED_BELL}, {'r', 0x01C, kNorfest, NEED_BELL},
    {'r', 0x01D, kNorfest, NEED_BELL}, {'r', 0x01E, kNorfest, NEED_BELL},
    {'c', 0x0CB, kNorfest, NEED_BELL},
    {'c', 0x097, kNorfest, NEED_BELL | NEED_WHISTLE},   /* Storkolm, behind the forest */
    {'c', 0x096, kNorfest, NEED_BELL | NEED_WHISTLE},
    {'c', 0x093, kSylvain, 0}, {'c', 0x094, kSylvain, 0}, {'c', 0x0B5, kSylvain, 0},
    {'c', 0x0B6, kSylvain, 0}, {'c', 0x0B7, kSylvain, 0}, {'c', 0x0B9, kSylvain, 0},
    {'c', 0x0BA, kSylvain, 0}, {'r', 0x025, kSylvain, 0}, {'r', 0x026, kSylvain, 0},
    {'c', 0x0B8, kSylvain, NEED_TOWERKEY}, {'r', 0x027, kSylvain, NEED_TOWERKEY},   /* east tower */
    {'c', 0x095, kSylvain, 0}, {'g', kOpalSite, kSylvain, 0},
    {'g', kSapphireSite, kSylvain, NEED_TOWERKEY},      /* the east tower drains the acid */
    {'g', kTopazSite, kSylvain, NEED_TOWERKEY},
    {'g', kColumbus, kSylvain, NEED_JEWELS},
    {'g', kNana, kMermaids, 0}, {'c', 0x0FF, kMermaids, 0},     /* both behind the Big Fish */
    {'c', 0x0CE, kLakes, NEED_RING},
    {'c', 0x098, kLakes, NEED_LAKES}, {'c', 0x0CD, kLakes, NEED_LAKES},
    {'c', 0x0CF, kLakes, NEED_LAKES}, {'r', 0x028, kLakes, NEED_LAKES},
    {'c', 0x0DB, kLakes, NEED_LAKES | NEED_ANCHOR},
    {'r', 0x04C, kNeotokio, 0},         /* a bedroom; $5B is a prize of the noodle shop */
    {'c', 0x099, kNeotokio, 0},         /* the sewers */
    {'c', 0x0C6, kNeotokio, NEED_SEWERKEY}, {'c', 0x0C7, kNeotokio, NEED_SEWERKEY},
    {'c', 0x0C8, kNeotokio, NEED_SEWERKEY}, {'c', 0x0D1, kNeotokio, NEED_SEWERKEY},
    {'r', 0x029, kNeotokio, NEED_SEWERKEY}, {'r', 0x02A, kNeotokio, NEED_SEWERKEY},
    {'c', 0x0C0, kLab, 0}, {'c', 0x0FC, kLab, 0},
    {'c', 0x0D0, kLabtower, 0}, {'r', 0x02B, kLabtower, 0},
    {'c', 0x0C5, kAstarica, 0}, {'r', 0x00C, kAstarica, 0},
    {'c', 0x00D, 714, 0}, {'c', 0x00E, 714, 0}, {'c', 0x00F, 714, 0}, {'c', 0x010, 910, 0},
    {'c', 0x0DC, 701, 0}, {'c', 0x0DD, 701, 0}, {'c', 0x0DE, 702, 0}, {'c', 0x0DF, 702, 0},
    {'c', kLogChest, kGumin, 0}, {'c', kLogChest + 1, kGumin, 0}, {'r', kBridgeRock, kEastBank, NEED_LOGS},
    {'g', kFlowerSite, 190, 0}, {'r', kFamilyRock, 968, IS_FAMILY},
    {'c', 0x0E0, 703, 0}, {'c', 0x0E1, 707, 0}, {'c', 0x0E2, 707, 0}, {'c', 0x0E3, 708, 0}, {'c', 0x0D2, 708, 0},
    {'c', 0x0E4, 709, NEED_LEAVES}, {'c', 0x0E5, 709, NEED_LEAVES}, {'c', 0x0E7, 713, 0},
    {'c', 0x0E8, 716, 0}, {'c', 0x0E9, 716, 0}, {'c', 0x0EE, 719, 0},
    {'c', 0x0EF, 730, 0}, {'c', 0x0F0, 730, 0}, {'c', 0x0F1, 732, NEED_LEAVES},   /* South Pole, Australia */
    {'c', 0x0EA, 730, NEED_MU}, {'c', 0x0EB, 730, NEED_MU},     /* where the ship gets to the South Pole, it gets to Mu */
    {'r', 0x02C, 723, 0}, {'r', 0x02D, 725, 0}, {'r', 0x02E, 726, 0}, {'r', 0x02F, 727, 0},
    {'r', 0x030, 736, 0},
    {'r', 0x00D, kLumina, NEED_LEAVES}, {'r', 0x00E, kLumina, NEED_LEAVES},
    {'r', 0x00F, kGrecliff, NEED_ROCSPEAR}, {'r', 0x010, kGrecliff, 0},
    {'r', 0x011, kGrecliff, NEED_CLAWS}, {'r', 0x012, kGrecliff, NEED_CLAWS},
    {'r', 0x013, kGrecliff, NEED_ROCSPEAR},
    {'r', 0x014, 350, NEED_CLAWS | NEED_LEAVES}, {'r', 0x015, 350, NEED_CLAWS | NEED_LEAVES},
    {'r', 0x016, 350, NEED_CLAWS | NEED_LEAVES},
    {'r', 0x017, kEklemata, 0}, {'r', 0x018, kEklemata, NEED_SNOWGRASS},
    {'r', 0x019, kEklemata, NEED_SNOWGRASS | NEED_CLAWS}, {'r', 0x01A, kEklemata, NEED_SNOWGRASS},
    {'r', 0x048, 149, 0},               /* an igloo in Penginea */
    {'c', 0x011, 942, 0},               /* old Nirlake, a crystal in the new one (terra_town.c) */
    {'c', 0x00C, 942, 0},               /* Will's house, behind every Nirlake */
    /* Grown towns; Bell's and Tom's crystals move with them (terra_town.c). */
    {'r', 0x054, 843, IS_BELL}, {'r', 0x04E, 843, IS_FREEDOM},
    {'r', 0x04F, 910, IS_LITZ}, {'r', 0x060, 910, IS_LITZ}, {'r', 0x04B, 942, IS_NIRLAKE},
    {'r', 0x063, 76, NEED_BIRDS | IS_BIRD},
    {'c', 0x012, 937, 0},               /* the ship in Litz's harbour */
    {'r', 0x04A, 938, 0}, {'r', 0x057, 956, 0}, {'r', 0x058, 968, 0},
    {'r', 0x056, 1004, IS_SUNCOAST},    /* on the mayor's shelf (1016), and only that of the grown town (1029) is in reach */
    {'r', 0x062, 1036, 0},
    /* Dragoon Castle. The guard lets Ark pass (terra_revive.c), no
     * door on the way asks for the story, and who is caught may come again. */
    {'c', 0x0C1, 1054, NEED_HUMANS}, {'r', 0x04D, 1054, NEED_HUMANS},
    {'c', 0x0C2, 1054, NEED_HUMANS}, {'c', 0x0C3, 1054, NEED_HUMANS},
    {'r', 0x053, 1054, NEED_HUMANS}, {'c', 0x0C4, 1054, NEED_HUMANS},
    {'r', kShoeRock, 1054, NEED_HUMANS | NEED_SHOES},
    {'g', kWaterPin, kMermaids, 0},     /* the mermaids at the entrance, freed with Nana */
    {'g', kWindPin, 76, NEED_BIRDS | NEED_WIND},        /* King of Birds */
    {'g', kGrassPin, kLumina, NEED_DEWDROP | NEED_PLANTS},    /* the Ra Tree's spirit */
    {'g', kBonePin, 121, NEED_HUMANS},  /* Kumari in Lhasa */
    {'g', kHornPin, kLakes, NEED_LAKES | NEED_ANCHOR},  /* on from the last chest, 583 to 588; Hitoderon */
};

/* ---- towns --------------------------------------------------------------- */

/* "town_quest_items": who hands out something, 'e' for those who pay
 * (terra_town.c). What they ask for is in need. */
const struct { char kind; int key, item, door; Need need; const char *name; } kTownGift[] = {
    {'g', 0xCBE27B, kSardines, 910, NEED_TIN, "Litz - sailor"},
    {'g', 0xCADFE7, kWine, 190, IS_LOIRE, "Loire - winemaker"},
    {'g', 0xCAE90B, kClothes, 190, IS_LOIRE, "Loire - Marily"},
    {'g', 0xCAC9FB, kPainting, 190, IS_LOIRE, "Loire - Matis"},
    {'g', 0xCAF3D4, kCamera, 190, IS_LOIRE, "Loire - Pierre"},
    {'g', 0xCCCAFB, kPlans, 942, IS_PLANNED, "Nirlake - Will"},
    {'g', 0xCCF8B0, kMeat, 1004, 0, "Suncoast - rancher"},
    {'g', 0xCB8063, kRoyalLetter, 938, 0, "Freedom - harbour, sailor"},
    {'g', 0xCCE030, kLetters, 942, IS_BURNT, "Nirlake - letters"},
    {'e', 6, kGems | 0x1000, 1098, NEED_PAINTING, "Rich"},
    {'e', 7, kGems | 0x100, 843, NEED_MEAT, "Freedom - Stoma, meat"},
    {'e', 8, kGems | 0x100, 843, NEED_SARDINES, "Freedom - Stoma, sardines"},
};
const struct { int item; Need need; } kTownItem[] = {
    {kPortrait, NEED_PORTRAIT}, {kTinSheet, NEED_TIN}, {kSardines, NEED_SARDINES}, {kWine, NEED_WINE},
    {kClothes, NEED_CLOTHES}, {kPainting, NEED_PAINTING}, {kPlans, NEED_PLANS}, {kMeat, NEED_MEAT},
    {kLetters, NEED_LETTERS}, {kCaravanCrystal, NEED_CRYSTAL},
};

/* How one thing leads to another. towns: in which ways for towns to grow (bits
 * 1 << TERRA_RANDO_TOWNS_...); doors: where Ark has to get to; item: only while
 * the seed has not shuffled this, so that it is where the game has it. */
enum { kGrow = 1 << TERRA_RANDO_TOWNS_QUESTS | 1 << TERRA_RANDO_TOWNS_VOTE, kFull = 1 << TERRA_RANDO_TOWNS_FULL,
       kAny = kGrow | kFull };
const struct Fact { Need is; int towns; Need need; int doors[4]; int item; } kFact[] = {
    {IS_BELL, kGrow, 0, {843, 942}, 0},
    {IS_RESCUED, kAny, NEED_LAKES | NEED_ANCHOR, {kLakes}, 0},
    {IS_FLYING, kAny, IS_RESCUED, {942}, 0},
    {IS_PLANNED, kAny, IS_FLYING, {}, 0},                /* Will draws them as soon as he flies */
    {IS_SERVED, kAny, NEED_WINE, {843}, 0},
    {IS_SOLD, kAny, NEED_PAINTING, {1098, 190}, 0},
    {IS_DRESSED, kAny, NEED_CLOTHES, {843}, 0},
    {IS_FED, kAny, NEED_TIN | NEED_SARDINES, {910, 843}, 0},
    /* Storkolm, the Portrait for the King, the night in the inn, the vote. */
    {IS_LOIRE, kGrow, NEED_PORTRAIT | NEED_BELL | NEED_WHISTLE, {kNorfest, kCastle, 113, 190}, 0},
    {IS_LOIRE2, 1 << TERRA_RANDO_TOWNS_QUESTS, IS_LOIRE | IS_FREEDOM | IS_SERVED | IS_SOLD | IS_DRESSED, {}, 0},
    {IS_LOIRE2, 1 << TERRA_RANDO_TOWNS_VOTE, IS_LOIRE, {}, 0},
    {IS_FREEDOM, kGrow, IS_BELL, {843}, 0},
    {IS_FREEDOM2, kGrow, IS_FREEDOM | IS_FLYING, {843}, 0},
    {IS_LITZ, kGrow, IS_FED | NEED_CRYSTAL, {910, 938}, 0},
    {IS_BURNT, kGrow, IS_BELL, {942}, 0},
    /* Eddy and Bell read their letters only in the largest Freedom, Marily in her boutique. */
    {IS_NIRLAKE, kGrow, IS_BURNT | IS_LOIRE2 | IS_FREEDOM2 | IS_SERVED | IS_FED | NEED_LETTERS, {190, 910, 942, 1098}, 0},
    {IS_SUNCOAST, kGrow, IS_NIRLAKE | IS_PLANNED | NEED_PLANS | NEED_MEAT, {1004, 843}, 0},
    {IS_BELL | IS_LOIRE | IS_LOIRE2 | IS_FREEDOM | IS_FREEDOM2 | IS_LITZ | IS_BURNT | IS_NIRLAKE | IS_SUNCOAST |
     IS_LATER | IS_LATER2 | IS_YUNKOU, kFull, NEED_HUMANS, {}, 0},
    {IS_LATER, kGrow, 0, {kMermaids}, 0}, {IS_LATER, kGrow, IS_FREEDOM, {}, 0},
    {IS_LATER2, kGrow, IS_FREEDOM, {kMermaids}, 0}, {IS_LATER2, kGrow, IS_FREEDOM2, {}, 0},
    {IS_YUNKOU, kGrow, IS_RESCUED, {}, 0},
    {IS_BIRD, kAny, IS_FREEDOM, {843}, 0},
    {IS_FAMILY, kAny, NEED_FLOWER, {136, 968}, 0},      /* to and fro between the nomads and Yunkou */
    {NEED_PORTRAIT, kAny, NEED_BELL | NEED_WHISTLE, {kNorfest}, kPortrait},
    {NEED_TIN, kAny, 0, {942}, kTinSheet},
    {NEED_SARDINES, kAny, NEED_TIN, {910}, kSardines},
    {NEED_WINE, kAny, IS_LOIRE, {190}, kWine},
    {NEED_CLOTHES, kAny, IS_LOIRE, {190}, kClothes},
    {NEED_PAINTING, kAny, IS_LOIRE, {190}, kPainting},
    {NEED_PLANS, kAny, IS_PLANNED, {942}, kPlans},
    {NEED_MEAT, kAny, 0, {1004}, kMeat},
    {NEED_LETTERS, kAny, IS_BURNT, {942}, kLetters},
    {NEED_CRYSTAL, kAny, 0, {144}, kCaravanCrystal},
};

/* What becomes true with this. at: can Ark get to a door (and do something
 * there)? shuffled: is it an item of the seed? gate: what shuts the door (GateOf). */
template <class At, class Shuffled, class Gate> Need Facts(Need have, int towns, At at, Shuffled shuffled, Gate gate)
{
    const Need before = have;
    auto there = [&](int door) { return !door || (!(gate(door) & ~have) && at(door)); };
    for (bool more = true; more;) {
        more = false;
        for (const Fact &f : kFact) {
            if (!(f.towns >> towns & 1) || !(f.is & ~have) || (f.need & ~have) || (f.item && shuffled(f.item)) ||
                !std::all_of(std::begin(f.doors), std::end(f.doors), there))
                continue;
            have |= f.is;
            more = true;
        }
    }
    return have & ~before;
}

/* For the tracker: the flag of the game that says it is so, and what it is if a
 * place waits for it. stage: a town as it grows, named at its shops. */
const struct { Need is; int flag; const char *town; bool stage = false; } kFactFlag[] = {
    {IS_BELL, 0x207, "Bell's thanks"}, {IS_LOIRE, 0x078, "Loire after the election", true},
    {IS_LOIRE2, 0x079, "The largest Loire", true}, {IS_FREEDOM, 0x404, "The grown Freedom", true},
    {IS_FREEDOM2, 0x405, "The largest Freedom", true}, {IS_LITZ, 0x415, "The grown Litz", true},
    {IS_BURNT, 0x0EB, "Nirlake after the fire", true}, {IS_NIRLAKE, 0x0EC, "The new Nirlake", true},
    {IS_SUNCOAST, 0x416, "The grown Suncoast", true}, {IS_PLANNED, 0x0E4, "Will's plans"},
    {IS_FLYING, 0x0B5, ""}, {IS_RESCUED, 0x12B, ""}, {IS_SERVED, 0x0D9, ""}, {IS_SOLD, 0x0DC, ""},
    {IS_DRESSED, 0x2A5, ""}, {IS_FED, 0x20E, ""},
    {IS_LATER, 0x25E, "Opens after a gift of the mermaids, or when Freedom grows"},
    {IS_LATER2, 0x25E, "Opens in the grown Freedom, after a gift of the mermaids"},
    {IS_YUNKOU, 0x12B, "Opens once Will is saved in the Great Lakes"},
    {IS_BIRD, 0x258, "Buy the King of Birds at the black market of the grown Freedom, for 1000 gems"},
    {IS_FAMILY, 0x201, ""},
};
const struct { Need is; int flag; const char *what; } kStep[] = {
    {IS_BELL, 0x202, "ask Bell in Freedom"}, {IS_BELL, 0x203, "tell Amanda in Nirlake"},
    {IS_LOIRE, 0x3E1, "a visit to Storkolm with the Dog Whistle"},
    {IS_LOIRE, 0x06E, "take the Portrait to the King in Loire Castle"},
    {IS_LOIRE, 0x081, "the vote in Loire"},
    {IS_LOIRE2, 0x078, "the election in Loire"}, {IS_LOIRE2, 0x20F, "Eddy's light in the grown Freedom"},
    {IS_LOIRE2, 0x0D9, "Wine for the woman in the pub of Freedom"},
    {IS_LOIRE2, 0x0DB, "Matis's Painting for Rich"}, {IS_LOIRE2, 0x0DC, "tell Matis about Rich"},
    {IS_LOIRE2, 0x0E3, "talk to Pierre"}, {IS_LOIRE2, 0x2A5, "Fancy Clothes for the ladies in Freedom"},
    {IS_FREEDOM, 0x09B, "Eddy's experiment"}, {IS_FREEDOM, 0x209, "Bell's thanks"},
    {IS_FREEDOM, 0x09C, "a look at the children's house"},
    {IS_FREEDOM2, 0x404, "the grown Freedom"}, {IS_FREEDOM2, 0x20F, "Eddy's light"},
    {IS_FREEDOM2, 0x22A, "Bell's telephone"}, {IS_FREEDOM2, 0x12B, "Will in the Great Lakes"},
    {IS_FREEDOM2, 0x0B5, "Will's airplane"},
    {IS_LITZ, 0x0DF, "the Tin Sheet for the sailor"}, {IS_LITZ, 0x20C, "Tinned Sardines for Stoma in Freedom"},
    {IS_LITZ, 0x20E, "tell the sailor about Stoma"}, {IS_LITZ, 0x0B6, "the Crystal for the glassmaker"},
    {IS_LITZ, 0x09D, "the sailor with the Royal Letter in Freedom's harbour"},
    {IS_BURNT, 0x0EA, "the burger of the cook in Nirlake: ground beef, in a bun"},
    {IS_BURNT, 0x207, "Bell's message for Amanda in Nirlake"},
    {IS_BURNT, 0x511, "the old chest in Nirlake"},
    {IS_NIRLAKE, 0x0EB, "the fire in Nirlake"}, {IS_NIRLAKE, 0x20F, "Eddy's light in the grown Freedom"},
    {IS_NIRLAKE, 0x210, "a letter for Rich"}, {IS_NIRLAKE, 0x211, "a letter for Matis"},
    {IS_NIRLAKE, 0x212, "a letter for Marily"}, {IS_NIRLAKE, 0x213, "a letter for Eddy"},
    {IS_NIRLAKE, 0x214, "a letter for Bell"}, {IS_NIRLAKE, 0x215, "a letter for Pierre"},
    {IS_NIRLAKE, 0x216, "a letter for the winemaker"}, {IS_NIRLAKE, 0x217, "a letter for the sailor in Litz"},
    {IS_NIRLAKE, 0x218, "a letter for Will"},
    {IS_SUNCOAST, 0x20F, "Eddy's light in the grown Freedom"}, {IS_SUNCOAST, 0x20D, "Airfield Plans for the mayor"},
    {IS_SUNCOAST, 0x20B, "Tasty Meat for Stoma in Freedom"}, {IS_SUNCOAST, 0x250, "the tourist office in Loire"},
    {IS_SUNCOAST, 0x251, "the tourist office in Freedom"}, {IS_SUNCOAST, 0x252, "the tourist office in Nirlake"},
    {IS_PLANNED, 0x12B, "Will in the Great Lakes"}, {IS_PLANNED, 0x0B5, "Will's airplane"},
    {IS_PLANNED, 0x0E4, "Will's first flight"},
};

/* terra_checks.c says what NEED_MU is in a seed without that item. */
const char kOnMu[] = "On Mu, the ship gets there. In seeds where Mu is no item it rises in a cave of the Underworld, once tower 5 is cleared";

/* More places, for the tracker only: the generator puts nothing that counts
 * there. Either the story has a say (flag: what must have happened; hint: how
 * that comes about), or it is not proven that the way is free (sure: false). */
const struct { char kind; int key, door; Need need; int flag; bool sure; const char *hint; } kQuest[] = {
    {'r', 0x05F, 73, 0, 0x24A, true, "Prize of the maze"},
    {'r', 0x05D, 83, NEED_HUMANS, 0x248, true, "Prize of the game in the cave"},
    {'r', 0x05E, 189, NEED_HUMANS, 0x249, true,
     "Prize of the eating contest. First the story of the King: Storkolm with the Dog Whistle, the Portrait for him, a night in the inn of Loire. After that a visit to Toll, and nothing may be left in Loire Castle"},
    {'r', 0x05C, 956, 0, 0x24B, true, "Prize of Cream-a-Cat"},
    {'r', 0x05B, kNeotokio, 0, 0x24C, true, "Prize of the noodle contest"},
    {'r', 0x055, 120, NEED_HUMANS, 0x2B1, true,
     "Nine logs for the man at the bridge, he takes them all at once. Then leave, and it stands. The logs come from Gumin Forest, unless they are items of the seed (4 and 5)"},
    {'r', 0x050, 968, 0, 0x201, true,
     "Talk to the family, give the Pretty Flower to the silent girl at the nomads and talk to the family again. Then to the woman next to the girl's place, and once more to the family. The flower girl in Loire has the flower, unless it is an item of the seed"},
    {'c', 0x0EA, 730, NEED_MU, 0x11F, true, kOnMu}, {'c', 0x0EB, 730, NEED_MU, 0x11F, true, kOnMu},
    {'c', 0x013, kLumina, NEED_LEAVES | NEED_DEWDROP | NEED_ANIMALS, 0x3D8, true,
     "Lumina grows once nothing is left in the Ra Tree"},
    {'r', kShoeRock, 1054, NEED_HUMANS | NEED_SHOES, 0, true,
     "Up the stairs in the middle and past the guards. Use the Speed Shoes at the door between the statues"},
    {'g', kAirshipSite, kLabtower, 0, kAboard, true, "In the airship, behind the last switch. Nothing leads back from there"},
};

/* "shopsanity": the lists of wares ($99:D04D on) and where they are sold; the
 * first address, the door and what it takes as in kKnown. grown: only in a town
 * that has grown or late in the story. Some are sold in more than one town, this
 * is the one the generator counts on (kAlso: the others). A town that grows sells
 * on what is left of its older lists (terra_shop.c). Louran stays by day until
 * its shop is empty (terra_revive.c). */
const struct ListFact { int at, door; Need need; bool grown; } kList[] = {
    {0xD04D, kCrysta, 0, false}, {0xD062, kCrysta, NEED_THREAD, false},   /* terra_quest.c */
    {0xD2BF, kCrysta, 0, false},
    {0xD077, kLumina, 0, false}, {0xD084, kLumina, NEED_LEAVES | NEED_DEWDROP | NEED_PLANTS, false},
    {0xD0AE, 78, 0, false}, {0xD09D, 76, NEED_BIRDS, false}, {0xD2D1, 78, 0, false},    /* Sanctuar */
    {0xD0BB, 83, 0, false}, {0xD2DE, 83, 0, false},         /* Safarium */
    {0xD0CC, 909, 0, false}, {0xD2F3, 909, 0, false},       /* Indus */
    {0xD0E1, kLouran, 0, false},
    {0xD0F6, 144, 0, false}, {0xD103, 144, 0, false},       /* caravan */
    {0xD114, 121, NEED_HUMANS, false},                      /* Lhasa */
    {0xD125, 190, 0, false}, {0xD136, 190, 0, false}, {0xD304, 190, 0, false},          /* Loire */
    {0xD147, 190, IS_LOIRE, true}, {0xD15C, 190, IS_LOIRE, true}, {0xD31D, 190, IS_LOIRE, true},
    {0xD175, 190, IS_LOIRE2, true}, {0xD182, 190, IS_LOIRE2, true}, {0xD34A, 190, IS_LOIRE2, true},
    {0xD18F, 190, IS_LOIRE2, true},
    {0xD2C8, 727, 0, false},                                /* the mage south of Lumina */
    {0xD19C, 843, 0, false}, {0xD1B1, 843, 0, false}, {0xD377, 843, 0, false},          /* Freedom */
    {0xD390, 843, IS_LATER, true}, {0xD1CA, 843, IS_FREEDOM, true}, {0xD1D7, 843, IS_FREEDOM, true},
    {0xD3AD, 843, IS_FREEDOM, true}, {0xD3D2, 843, IS_LATER2, true}, {0xD1E4, 843, IS_FREEDOM2, true},
    {0xD1F5, 843, IS_FREEDOM2, true}, {0xD434, 843, IS_FREEDOM2, true},
    {0xD206, 910, 0, false}, {0xD217, 910, IS_LITZ, true},        /* Litz */
    {0xD262, 942, IS_NIRLAKE, true}, {0xD22C, 956, 0, false},        /* Nirlake, Liotto */
    {0xD249, 968, 0, false}, {0xD471, 968, 0, false}, {0xD4AA, 968, IS_YUNKOU, true},           /* Yunkou */
    {0xD2A2, 1004, 0, false}, {0xD26F, 1004, 0, false}, {0xD278, 1004, IS_SUNCOAST, true}, {0xD3FB, 1004, IS_SUNCOAST, true},
    {0xD28D, 1036, 0, false},                               /* Mosque */
};
const struct { int at, door; } kAlso[] = {{0xD19C, 910}, {0xD19C, 942}};
/* Every town that sells from a list of several, for the location tracker: with this fact. In
 * Nirlake nobody sells between the fire and the new town. */
const struct { int at, door; Need fact; } kSoldIn[] = {
    {0xD19C, 843, 0}, {0xD19C, 910, 0}, {0xD19C, 942, 0},
    {0xD2A2, 1004, 0}, {0xD2A2, 843, IS_FREEDOM}, {0xD2A2, 910, IS_LITZ}, {0xD2A2, 942, IS_NIRLAKE},
};

/* "growth_checks" off: what comes with grown towns is no place of the seed. */
const std::set<int> kGrownRock = {0x4E, 0x4F, 0x60, 0x4B, 0x63};

/* No start, after a new game at every one of them. */
const std::set<int> kSkipStart = {
    295,        /* the portal room */
    298, 299,   /* secret rooms */
    540,        /* Mermaid Tower: no way off the rocks without the boat */
    551,        /* Lab: its entrance lies in a lake */
};
const std::set<int> kSkipInside = {
    73,         /* maze: Ark cannot turn back */
    83,         /* Safarium: begins in the middle of a scene */
    156,        /* Loire Castle: Ark stands on the guard, who blocks the way out */
};
/* The game puts Ark on a post of the chickens' pen: one step up and he is locked in.
 * Two tiles to the right the way is open (the entrance: terra_skip.c). */
const int kChicken = 118, kChickenX = 0xA0;
/* People in there, though no gate of ours keeps Ark out: the chickens' farmer, Lhasa,
 * Dragoon Castle, the farm. No start by chance while the humans are an item. */
const std::set<int> kPeople = {kChicken, kBridge, 121, 1096};
const std::set<int> kSkipOutside = {938, 939};   /* Ark walks straight into the town */
/* Mu, which only the story raises: a start by chance may be there, never one
 * that is chosen. Such a seed has Mu from the beginning, and the ship lies in
 * one of its two chests, else Ark could not leave the island. */
const int kMuMap = 717;
const int kMuChest[] = {0x0EA, 0x0EB};
int s_mu_sea = -1;      /* the tile outside it, where the ship waits (FindStarts) */

const std::set<int> kAustralianIslands = {708, 709};

/* Chests that a game without any story reaches: the first room behind an
 * entrance of the overworld, on level ground (the room's own collision map).
 * chest flag -> map behind the entrance. */
const std::map<int, int> kShoreChest = {
    {0x00D, 714}, {0x00E, 714}, {0x00F, 714},   /* Mushroom Forest, Eurasia */
    {0x010, 910},                   /* Litz, Eurasia */
    {0x0DD, 701},                   /* Ruins SW of Liotto, South America */
    {0x0DE, 702}, {0x0DF, 702},     /* Trees SE of Sanctuar, North America */
    {0x0E0, 703},                   /* Alaska - forest ruins, North America */
    {0x0EF, 730}, {0x0F0, 730},     /* South Pole, which never sinks */
};
/* The same for crystals. */
const std::map<int, int> kShoreRock = {
    {0x4A, 938},                    /* a house at Freedom's harbour, North America */
};

/* Entrances to places without enemies: towns, harbours, Penginea. */
const std::set<int> kPeaceful = {121, 149, 910, 937, 938, 942, 956, 968, 1004, 1036};
/* And where there are plenty, with gems. */
const int kHunting[] = {kLumina, kGrecliff, 350, kEklemata, kLouran, kNorfest, kSylvain, kLakes, kLab, kLabtower};
/* What a place may need and still be open without the box. */
const Need kAlive = NEED_PLANTS | NEED_BIRDS | NEED_WIND | NEED_ANIMALS | NEED_HUMANS | NEED_MU | NEED_POLYNESIA;
/* Overworld checks that come only after a fight: the bosses, and Lily's room in
 * the Ra Tree, whose chest and find are there once she is saved. A seed counts
 * on the first weapon in Crysta; the tracker wants it in Ark's hand. */
const std::set<std::pair<char, int>> kFight = {
    {'e', 0x1}, {'g', kGrassPin}, {'e', 0x2}, {'e', 0x4}, {'e', 0x5}, {'g', kHornPin},
    {'c', 0x08C}, {'r', 0x0D},
    {'c', kLogChest}, {'c', kLogChest + 1},         /* Gumin Forest, who beats them gets it */
    {'g', kNana}, {'g', kWaterPin}, {'c', 0x0FF},   /* Mermaid Tower, the Big Fish */
};
/* Full of enemies; Ark might run past them without a weapon. */
const std::set<int> kEnemies = {kLumina, kGrecliff, 350, kEklemata, kLouran, kNorfest, kSylvain, kLakes,
                                kNeotokio, kLab, kLabtower, kAstarica};

/* A jetty: the ship lies south or north of this tile. The game has some
 * ($99:FAF3); these are ours, where a piece of land had none. */
struct Dock { int x, y; bool north; };
const Dock kNewDock[] = {
    {215, 133, true},                       /* north coast by the portal cave */
    {199, 132, false}, {192, 126, false},   /* Central America */
    {201, 107, false},                      /* Freedom, beside the airfield */
    {216, 60, false},                       /* Greenland, with "greenland_jetty" */
    {32, 100, false},                       /* Litz */
    {73, 112, false}, {87, 116, false},     /* Indus, India */
    {63, 123, false},                       /* East Africa */
};
bool InGreenland(const Dock &d) { return d.x == 216 && d.y == 60; }
/* The gulls between South America and Greenland, once the birds and the wind are back: where
 * Ark comes out of their stopovers (1046, 1048). The gate of the birds is on the way in. With
 * the humans they fly on to all other places, which the logic does not count on. */
const int kGullSouth = 166 * 256 + 209, kGullGreenland = 43 * 256 + 225;
const int kCaveDoor = 142 * 256 + 208;      /* in front of the portal cave */

std::vector<uint8_t> s_rom;
const char *(*s_map_name)(int);

int B(int addr) { return s_rom[addr & 0x3FFFFF]; }
int W(int addr) { return B(addr) | B(addr + 1) << 8; }

std::string Format(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return buf;
}

/* ---- random numbers ------------------------------------------------------
 * Our own, because the ones of <random> differ between compilers. */

uint64_t Hash(const std::string &text)   /* FNV-1a */
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (unsigned char c : text)
        h = (h ^ c) * 0x100000001B3ull;
    return h;
}

struct Rng {
    uint64_t state;
    explicit Rng(const std::string &name) : state(Hash(name)) {}
    uint64_t Next()   /* splitmix64 */
    {
        uint64_t z = state += 0x9E3779B97F4A7C15ull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    int Below(size_t n) { return (int)(Next() % n); }
    template <class T> void Shuffle(std::vector<T> &v)
    {
        for (size_t i = v.size(); i > 1; i--)
            std::swap(v[i - 1], v[Below(i)]);
    }
};

/* ---- names --------------------------------------------------------------- */

std::string DecodeText(int addr, int depth = 0)
{
    std::string out;
    for (int i = 0; i < 60; i++) {
        const int c = B(addr++);
        if (c == 0xD4 || c == 0)
            break;
        if (c == 0xC9) {
            addr++;
        } else if ((c == 0xE5 || c == 0xE6) && depth == 0) {
            out += DecodeText(0xD20000 | W((c == 0xE5 ? 0xD2C793 : 0xD2D2BB) + 2 * B(addr++)), 1);
        } else if (c >= 0xC0) {
            addr++;
        } else if (c == 0x20) {
            out += ' ';
        } else if (c == 0x6D) {
            out += '!';
        } else if (c == 0x6E) {
            out += ',';
        } else if (c == 0x76) {
            out += '\'';
        } else if (c == 0x7C) {
            out += '-';
        } else if (c == 0x7F) {
            out += '.';
        } else if (c >= 0x63 && c <= 0x6C) {
            out += (char)('0' + c - 0x63);
        } else if (c + 32 < 0x7F) {
            out += (char)(c + 32);
        }
    }
    return out;
}

std::string ItemName(int item)
{
    if (item == kPortal)
        return "Portal";
    if (item == kBox)
        return "Box";
    if (item == kShip)
        return "Ship";
    if (item == kPlane)
        return "Airplane";
    if (item == kTimeBombs)
        return "7 Time Bombs";
    if (item == kLogs4 || item == kLogs5)
        return item == kLogs4 ? "4 Logs" : "5 Logs";
    if (item == kMagirock)
        return "Magirock";
    if (item == kAnyWeapon)
        return "Progressive Weapon";
    if (item == kAnyArmor)
        return "Progressive Armor";
    if (item > kOurs && item <= kOurs + 7)
        return kContinentName[item - kOurs];
    if (item > kRevival && item <= kRevival + 5)
        return kRevived[item - kRevival];
    if (item & kGems)
        return Format("%X Gems", item & 0x7FFF);
    std::string name;   /* runs of spaces collapsed, trimmed */
    for (char c : DecodeText(0xD20000 | W(0xD281A4 + 2 * item)))
        if (c != ' ' || (!name.empty() && name.back() != ' '))
            name += c;
    while (!name.empty() && name.back() == ' ')
        name.pop_back();
    return name.empty() ? Format("item $%02X", item) : name;
}

std::string MapName(int map)
{
    const char *name = s_map_name ? s_map_name(map) : "";
    return name && name[0] ? name : Format("Map %d", map);
}

/* ---- tables of the ROM --------------------------------------------------- */

struct Chest { int map, x, y, type, item, flag; };

std::vector<Chest> Chests()
{
    const int table = 0x99D859, empty = 0xE105;
    int first = 0xFFFF;
    for (int i = 0; i < 0x400; i++)
        if (W(table + 2 * i) >= 0x8000)
            first = std::min(first, W(table + 2 * i));
    std::vector<Chest> out;
    for (int m = 0; m < (first - (table & 0xFFFF)) / 2; m++) {
        const int list = W(table + 2 * m);
        if (list == empty)
            continue;
        int a = 0x990000 | list;
        for (int i = 0; i < 64 && B(a) != 0xFF; i++) {
            Chest c = {m, B(a), B(a + 1), B(a + 2), 0, 0};
            const int cond = c.type & 0xC0 ? 2 : 0;
            const int size = c.type & 0x80 ? 9 : c.type & 0x40 ? 11 : 7;
            c.item = W(a + 3 + cond);
            c.flag = W(a + size - 2);
            if (m == kGumin && !c.flag) {
                c.flag = kLogChest + i;
                c.item = i ? kLogs5 : kLogs4;
            }
            out.push_back(c);
            a += size;
        }
    }
    return out;
}

/* flag -1: always open. */
struct Exit { int x, y, w, h, dest, dir, b490, ax, ay, flag; bool inverse; int at; };

std::vector<Exit> Exits(int map, int most = 256)
{
    std::vector<Exit> out;
    const int list = W(0x818000 + 2 * map);
    if (list < 0x8000)
        return out;
    int a = 0x810000 | list;
    for (int i = 0; i < most && B(a) != 0xFF; i++, a += 12) {
        Exit e = {B(a), B(a + 1), B(a + 2), B(a + 3), W(a + 4), B(a + 6), B(a + 7),
                  W(a + 8), W(a + 10), -1, false, a};
        if (e.dest < 0x8000) {
            out.push_back(e);
            continue;
        }
        int c = 0x810000 | e.dest;
        e.inverse = (e.dir & 0x80) != 0;
        for (int k = 0; k < 32 && W(c) != 0xFFFF; k++, c += 10) {
            e.flag = W(c);
            e.dest = W(c + 2);
            e.dir = B(c + 4);
            e.b490 = B(c + 5);
            e.ax = W(c + 6);
            e.ay = W(c + 8);
            e.at = c;
            out.push_back(e);
            if (e.flag == 0)
                break;
        }
    }
    return out;
}

/* The crystals (script $84:DD38): number -> the first place it stands. */
struct Rock { int n, map, x, y; };

std::vector<Rock> Rocks(bool twice = false)     /* also where one stands again */
{
    std::vector<Rock> out;
    std::set<int> have;
    for (int m = 0; m < kExitMaps; m++) {
        for (int table : {0x828000, 0x838000}) {
            const int ptr = W(table + 2 * m);
            if (!ptr)
                continue;
            std::set<int> seen;
            std::vector<int> work = {(table & 0xFF0000) | (ptr + 2)};
            for (size_t i = 0; i < work.size(); i++) {
                int a = work[i];
                if (!seen.insert(a).second)
                    continue;
                for (;;) {
                    const int t = B(a);
                    if (t == 0xFA) {            /* other objects if flags are set */
                        int n = 2;
                        while (n < 32 && (W(a - 1 + n) & 0x7000))
                            n += 2;
                        work.push_back((a & 0xFF0000) | W(a + 1 + n));
                        a += 3 + n;
                    } else if (t == 0xFE || t == 0xFB) {
                        a += 5;
                    } else if (t == 0xFD || t < 0x80) {
                        const int script = W(a + 4) | B(a + 6) << 16, n = B(a + 3);
                        if (script == 0x84DD38 && (have.insert(n).second || twice))
                            out.push_back({n, m, B(a + 1), B(a + 2)});
                        /* An actor with these bits brings six bytes more ($C0:F564). */
                        a += t == 0xFD ? 7 : (n & 0xC0) == 0xC0 ? 16 : 10;
                    } else if (t == 0xFC) {     /* before an object: it goes to the front */
                        a++;
                    } else {                    /* $FF: end */
                        break;
                    }
                }
            }
        }
    }
    return out;
}

/* Every place in a list of wares, numbered from 1 on as they lie in the ROM. */
struct Ware { int addr, item, price, limit; };
struct Slot {
    int n;
    Ware was;
    const ListFact *list;
    bool magic;
    bool check;             /* a place of the seed; of the ware it was: */
    Ware now;
    bool gone = false;      /* no longer for sale (ThinOut) */
};

std::vector<Slot> Slots()
{
    std::vector<Slot> out;
    std::set<int> magic;
    for (int a = 0x99CE26; W(a) < 0x8000; a += 9)
        if (B(a + 8) == 3)
            magic.insert(W(a + 4));
    int a = 0x99D04D;
    for (size_t k = 0; k < std::size(kList); k++, a++) {
        const ListFact *list = std::find_if(std::begin(kList), std::end(kList),
                                            [&](const ListFact &l) { return l.at == (a & 0xFFFF); });
        if (list == std::end(kList))
            return {};
        for (; B(a) != 0xFF; a += 4) {
            const Ware w = {a, B(a), W(a + 1), B(a + 3)};
            out.push_back({(int)out.size() + 1, w, list, magic.count(list->at) != 0, false, w});
        }
    }
    return out;
}

/* ---- overworld ----------------------------------------------------------- */

struct World {
    std::vector<uint8_t> tile, continent;
    std::vector<char> door;     /* leads somewhere: no way across */
    std::vector<char> taken;    /* these and their neighbours */
    std::vector<Dock> docks;
    std::map<int, std::vector<int>> door_tiles;     /* by the map behind */
};
World s_world;
/* How the land is split into continents: seed files from before "world 2"
 * keep the old border of Africa and Asia (IsAfrica). */
const int kWorldNow = 2;
int s_world_version = kWorldNow;

int At(int x, int y) { return y * 256 + (x & 255); }

bool IsWater(int v)
{
    return v == 0xAA || v == 0xAB || v == 0xA6 || v == 0xA7 || v == 0xAE || v == 0xAF ||
           v == 0xC6 || v == 0xC7 || v == 0xCE || v == 0xCF || (v >= 0xB2 && v < 0xC0);
}

/* South of the Mediterranean and west of the Red Sea. From row 121 on the Horn
 * of Africa touches Arabia: in rows 121-123 the mouth of the Red Sea is at
 * x 61 and Arabia's tip east of it, from row 124 on there is only the Horn.
 * Before world 2 the line ran at x 72 there too and cut off Arabia's tip. */
bool IsAfrica(int x, int y)
{
    if (y >= 124)
        return x < 72;
    if (y >= 121)
        return x < (s_world_version >= 2 ? 62 : 72);
    if (y >= 117)
        return x < 61;
    if (y >= 106)
        return x < 56 + (y - 106) * 3 / 10;
    return y >= 101 && x < 56 && !(x < 35 && y <= 102);     /* but Spain */
}

/* Every land tile gets one of the five continents, as the towers revive them;
 * Antarctica has no tower. tools/re/worldmap.py tells how. */
void FindContinents()
{
    const std::vector<uint8_t> &tile = s_world.tile;
    std::vector<int> label(0x10000, 0);
    std::vector<std::vector<int>> piece(1);
    for (int start = 0; start < 0x10000; start++) {
        if (IsWater(tile[start]) || label[start])
            continue;
        const int n = (int)piece.size();
        piece.push_back({start});
        label[start] = n;
        for (size_t i = 0; i < piece[n].size(); i++) {
            const int x = piece[n][i] & 255, y = piece[n][i] >> 8;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    if (y + dy < 0 || y + dy > 255)
                        continue;
                    const int t = At(x + dx, y + dy);
                    if (!IsWater(tile[t]) && !label[t]) {
                        label[t] = n;
                        piece[n].push_back(t);
                    }
                }
            }
        }
    }
    int eurafrica = 0, americas = 0, antarctica = 0;
    for (int n = 1; n < (int)piece.size(); n++) {
        if (piece[n].size() > piece[eurafrica].size()) {
            americas = eurafrica;
            eurafrica = n;
        } else if (piece[n].size() > piece[americas].size()) {
            americas = n;
        }
        if (!antarctica && *std::min_element(piece[n].begin(), piece[n].end()) >= 210 * 256)
            antarctica = n;
    }
    std::vector<uint8_t> &c = s_world.continent;
    c.assign(0x10000, 0);
    for (int t : piece[eurafrica])
        c[t] = IsAfrica(t & 255, t >> 8) ? 3 : 1;
    for (int t : piece[americas]) {
        const int x = t & 255, y = t >> 8;
        c[t] = y >= 127 || (y >= 125 && x >= 193) ? 2 : 4;
    }
    for (int t : piece[label[At(110, 165)]])
        c[t] = 5;
    /* Two islands count as Australia's (maps "Island NNW of Australia"). */
    for (const Exit &e : Exits(kOverworld))
        if (kAustralianIslands.count(e.dest))
            for (int t : piece[label[At(e.x, e.y)]])
                c[t] = 5;
    /* every other tile takes the nearest of these */
    std::vector<int> queue;
    for (int t = 0; t < 0x10000; t++)
        if (c[t])
            queue.push_back(t);
    for (size_t i = 0; i < queue.size(); i++) {
        const int x = queue[i] & 255, y = queue[i] >> 8;
        const int next[4][2] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
        for (const auto &n : next) {
            if (n[1] < 0 || n[1] > 255 || c[At(n[0], n[1])])
                continue;
            c[At(n[0], n[1])] = c[queue[i]];
            queue.push_back(At(n[0], n[1]));
        }
    }
    /* and an island goes with most of its own */
    for (int n = 1; n < (int)piece.size(); n++) {
        if (n == eurafrica || n == americas)
            continue;
        int count[6] = {0};
        for (int t : piece[n])
            count[c[t]]++;
        const int most = (int)(std::max_element(count, count + 6) - count);
        for (int t : piece[n])
            c[t] = (uint8_t)most;
    }
    for (int t = 0; t < 0x10000; t++)
        if (!label[t] || label[t] == antarctica)
            c[t] = 0;
}

void LoadWorld()
{
    s_world.tile.resize(0x10000);
    for (int t = 0; t < 0x10000; t++)
        s_world.tile[t] = s_rom[t < 0x8000 ? 0x190000 + t : 0x1B8000 + t - 0x8000];
    s_world.door.assign(0x10000, 0);
    s_world.taken.assign(0x10000, 0);
    for (const Exit &e : Exits(kOverworld)) {
        if (e.dest == kFlight)
            continue;           /* a runway, no door */
        for (int y = std::max(0, e.y - 1); y <= std::min(255, e.y + e.h); y++) {
            for (int x = e.x - 1; x <= e.x + e.w; x++) {
                s_world.taken[At(x, y)] = 1;
                if (x >= e.x && x < e.x + e.w && y >= e.y && y < e.y + e.h) {
                    s_world.door[At(x, y)] = 1;
                    s_world.door_tiles[e.dest].push_back(At(x, y));
                }
            }
        }
    }
    FindContinents();

    /* 14 bytes: x, y, w, h, button (word), map (word), ...; with "down" Ark
     * boards. Two lie on islands that only the story raises. */
    s_world.docks.assign(std::begin(kNewDock), std::end(kNewDock));
    for (int a = 0x99FAF3; B(a) != 0xFF; a += 14)
        if (W(a + 4) == 0x0400 && W(a + 6) == 0 && (s_world.tile[At(B(a), B(a + 1))] & 0xFE) != 0xAA)
            s_world.docks.push_back({B(a), B(a + 1), false});
}

/* Tiles in reach on foot, nearest first; steps gets how far (-1: not). Tiles
 * below $A0 can be walked on ($80:C471). */
std::vector<int> Walk(int from, int without, std::vector<int> *steps)
{
    std::vector<int> queue = {from};
    steps->assign(0x10000, -1);
    (*steps)[from] = 0;
    for (size_t i = 0; i < queue.size(); i++) {
        const int x = queue[i] & 255, y = queue[i] >> 8;
        const int next[4][2] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
        for (const auto &n : next) {
            if (n[1] < 0 || n[1] > 255)
                continue;
            const int t = At(n[0], n[1]);
            if ((*steps)[t] >= 0 || t == without || s_world.door[t] || s_world.tile[t] >= 0xA0)
                continue;
            (*steps)[t] = (*steps)[queue[i]] + 1;
            queue.push_back(t);
        }
    }
    return queue;
}

/* The Mermaid Tower stands in the open sea, the ship sails right into it: the
 * water south of its entrance. */
const int kTowerSea = 159 << 8 | 253;

/* Tiles Ark gets to with these continents (bit n = continent n), with the
 * ship also by sea, with the humans through the passes, with the airplane from
 * one airfield to the others, with the humans and all logs over the bridge at
 * Colorado, which is built from the east, with the plants through Guiana
 * between South and North America, with the birds and the wind by gull between
 * South America and Greenland. jetty: the ship lands in Greenland, too. */
std::vector<char> Reach(int from, unsigned up, bool ship, bool humans = false, bool plane = false, bool bridge = false,
                        bool vine = false, bool gull = false, bool jetty = false)
{
    std::vector<char> in(0x10000, 0), dock(0x10000, 0), pass(0x10000, 0), runway(0x10000, 0);
    if (plane)
        for (const auto &r : kRunway)
            for (int i = 0; i < r.length; i++)
                runway[At(r.x, r.y + i)] = 1;
    for (const Dock &d : s_world.docks)
        dock[At(d.x, d.y)] = jetty || !InGreenland(d);
    if (from == s_mu_sea)
        dock[from] = 1;     /* Mu's own jetty: the ship waits there once he has it */
    if (humans)
        for (const auto &p : kPass)
            pass[At(p.x, p.y)] = 1;
    auto dry = [&](int t) { return !s_world.continent[t] || (up >> s_world.continent[t] & 1); };
    std::vector<int> queue = {from};
    in[from] = 1;
    auto go = [&](int t) {
        if (!in[t] && dry(t) && !s_world.door[t] && (s_world.tile[t] < 0xA0 || dock[t] || pass[t] || runway[t])) {
            in[t] = 1;
            queue.push_back(t);
        }
    };
    for (size_t i = 0; i < queue.size(); i++) {
        const int t = queue[i], x = t & 255, y = t >> 8;
        go(At(x + 1, y));
        go(At(x - 1, y));
        if (y < 255)
            go(At(x, y + 1));
        if (y > 0)
            go(At(x, y - 1));
        if (ship && dock[t]) {
            ship = false;       /* one voyage goes everywhere */
            in[kTowerSea] = 1;
            for (const Dock &d : s_world.docks)
                if (jetty || !InGreenland(d))
                    go(At(d.x, d.y));
        }
        if (bridge && t == kBankEast)
            go(kBankWest);
        if (vine && (t == kGuianaEast || t == kGuianaWest))
            go(kGuianaEast + kGuianaWest - t);
        if (gull && (t == kGullSouth || t == kGullGreenland))
            go(kGullSouth + kGullGreenland - t);
        if (plane && runway[t]) {
            plane = false;
            for (const auto &r : kRunway)
                go(At(r.x, r.y));
        }
    }
    return in;
}

/* A door with a tile next to it that Ark gets to. */
bool ReachDoor(const std::vector<char> &in, int map)
{
    const auto door = s_world.door_tiles.find(map);
    if (door == s_world.door_tiles.end())
        return false;
    for (int t : door->second) {
        const int x = t & 255, y = t >> 8;
        if (in[At(x + 1, y)] || in[At(x - 1, y)] || in[At(x, std::min(y + 1, 255))] ||
            in[At(x, std::max(y - 1, 0))])
            return true;
    }
    return false;
}

/* What of the world Ark has: continents (bit n = continent n) and how he moves. */
struct Way {
    unsigned up;
    bool ship, portal, humans, plane, bridge, vine, gull, jetty;
    unsigned Key() const
    {
        return up | ship | portal << 6 | humans << 7 | plane << 8 | bridge << 9 | vine << 10 |
               gull << 11 | jetty << 12;
    }
};

/* Tiles Ark gets to from the place where the game began (-1: the Underworld), and
 * from the portal's cave once he can use it. -> he gets to the Underworld */
bool Travel(int start, int portal, const Way &way, std::vector<char> *in)
{
    const int cave = portal >= 0 ? std::min(portal + 256, 0xFFFF) : kCaveDoor;
    auto from = [&](int tile) {
        const int c = s_world.continent[tile];
        if (c && !(way.up >> c & 1))
            return;
        const std::vector<char> more = Reach(tile, way.up, way.ship, way.humans, way.plane, way.bridge, way.vine,
                                             way.gull, way.jetty);
        for (size_t t = 0; t < more.size(); t++)
            (*in)[t] |= more[t];
    };
    in->assign(0x10000, 0);
    if (start >= 0)
        from(start);
    if (!way.portal || (start >= 0 && !(*in)[cave]))
        return start < 0;
    from(cave);
    return true;
}

/* Tile for the cave mouth of the portal near a start: best in a mountain,
 * else on open ground where it blocks no way. -1: no room. */
int PortalTile(int from)
{
    static const std::set<int> kMountain = {
        0xC3, 0xC4, 0xC5, 0xC9, 0xCB, 0xCC, 0xCD, 0xD3, 0xD4, 0xD5, 0xD6, 0xD8, 0xD9,
        0xE0, 0xE1, 0xE8, 0xE9};
    static const std::set<int> kPlain = {
        0x00, 0x03, 0x0B, 0x1A, 0x1B, 0x22, 0x23, 0x2C, 0x2D, 0x31, 0x35, 0x39, 0x60};
    static const std::set<int> kForest = {0x28, 0x29, 0x2A, 0x2B, 0x34, 0x38, 0x3A, 0x02};
    struct Spot { int cost, tile; bool ground; };
    std::vector<int> steps, after;
    const std::vector<int> reach = Walk(from, -1, &steps);
    std::vector<Spot> spots;
    for (int step : reach) {
        const int n = steps[step], cave = step - 256;   /* Ark walks out to the south */
        if (n < 2 || n > 24 || cave < 0 || s_world.taken[cave] || s_world.taken[step])
            continue;
        if (s_world.continent[from] && s_world.continent[cave] != s_world.continent[from])
            continue;                                   /* would sink with its continent */
        const int tile = s_world.tile[cave];
        if (kMountain.count(tile)) {
            spots.push_back({n, cave, false});
        } else if (steps[cave] >= 0) {
            const bool near_start = std::abs((cave & 255) - (from & 255)) < 2;
            spots.push_back({n + (kPlain.count(tile) ? 8 : kForest.count(tile) ? 16 : 99) +
                             (near_start ? 200 : 0), cave, true});
        }
    }
    std::sort(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) {
        return a.cost != b.cost ? a.cost < b.cost
             : (a.tile & 255) != (b.tile & 255) ? (a.tile & 255) < (b.tile & 255) : a.tile < b.tile;
    });
    int best = -1, least = 0;
    for (const Spot &s : spots) {
        const int lost = s.ground ? (int)(reach.size() - 1 - Walk(from, s.tile, &after).size()) : 0;
        if (lost == 0 && s.cost < 200)
            return s.tile;
        if (best < 0 || lost < least) {     /* tiny islands: what cuts off least */
            best = s.tile;
            least = lost;
        }
    }
    return best;
}

/* ---- where a game can begin ----------------------------------------------
 * Every entrance of the two world maps gives two starts, both exactly as the
 * game's own exits arrive: inside (a town, the first room of a dungeon) and
 * outside, in front of it. */

struct Start {
    std::string id, label;
    bool inside;
    int owner;      /* the map behind the entrance */
    int map, x, y, dir, b490, out_map, out_x, out_y;
    int region;     /* continent; 0: the Underworld or Antarctica */
};
std::vector<Start> s_starts;
Start s_mu;             /* map 0: none */

/* One exit per tile: of conditional ones the one that a new game takes. The
 * overworld has 23 more (hidden areas, Dryvale, Airsrock ...), where no game
 * was started yet. */
std::vector<Exit> FirstVisit(int map)
{
    std::vector<std::vector<Exit>> tiles;
    for (const Exit &e : Exits(map, 64)) {
        auto t = std::find_if(tiles.begin(), tiles.end(), [&](const std::vector<Exit> &v) {
            return v[0].x == e.x && v[0].y == e.y;
        });
        if (t == tiles.end())
            tiles.push_back({e});
        else
            t->push_back(e);
    }
    std::vector<Exit> out;
    for (const std::vector<Exit> &v : tiles) {
        auto e = std::find_if(v.begin(), v.end(), [](const Exit &x) {
            return x.flag <= 0 || x.inverse;
        });
        out.push_back(e == v.end() ? v[0] : *e);
    }
    return out;
}

/* Some entrances stand on a tile that counts as water: look around. */
int RegionAt(int tx, int ty)
{
    for (int r = 0; r < 4; r++)
        for (int y = std::max(0, ty - r); y <= std::min(255, ty + r); y++)
            for (int x = tx - r; x <= tx + r; x++)
                if (s_world.continent[At(x, y)])
                    return s_world.continent[At(x, y)];
    return 0;
}

/* Fills s_starts from the exits of the two world maps: for every entrance one start inside and
 * one outside, where Ark can also leave again in a new game. tools/rando/starts.py is the same on
 * its own. */
void FindStarts()
{
    std::map<int, Exit> way_out;
    for (int m = 0; m < kExitMaps; m++)
        if (m != kOverworld && m != kUnderworld && m != kFlight)
            for (const Exit &e : FirstVisit(m))
                if (e.dest == kOverworld || e.dest == kUnderworld)
                    way_out.emplace(m, e);

    s_starts.clear();
    std::set<int> seen;
    std::map<std::string, std::set<int>> owners;
    auto add = [&](const Exit &enter, int world, const Exit &leave) {
        const int m = enter.dest;
        if (kSkipStart.count(m) || !seen.insert(m).second)
            return;
        std::string name = MapName(m);
        for (const char *tail : {" (auto)", " - Entrance"}) {
            const size_t at = name.find(tail);
            if (at != std::string::npos)
                name.erase(at, std::strlen(tail));
        }
        owners[name].insert(m);
        const int region = world == kOverworld ? RegionAt(leave.ax / 16, leave.ay / 16) : 0;
        if (!kSkipInside.count(m))
            s_starts.push_back({Format("%d", m), name, true, m, m, m == kChicken ? kChickenX : enter.ax, enter.ay, enter.dir,
                                enter.b490, world, leave.ax, leave.ay, region});
        if (m != kRaTree && !kSkipOutside.count(m))
            s_starts.push_back({Format("o%d", m), name, false, m, world, leave.ax, leave.ay,
                                leave.dir, leave.b490, world, leave.ax, leave.ay, region});
    };
    for (int world : {kUnderworld, kOverworld})
        for (const Exit &e : FirstVisit(world))
            if (way_out.count(e.dest))      /* else Ark could not leave in a new game */
                add(e, world, way_out[e.dest]);
    for (const Exit &e : Exits(kLumina)) {  /* the Ra Tree is entered from Lumina */
        if (e.dest == kRaTree) {
            add(e, way_out[kLumina].dest, way_out[kLumina]);
            break;
        }
    }
    s_mu = {};
    s_mu_sea = -1;
    for (const Exit &e : Exits(kOverworld)) {
        if (e.dest == kMuMap && way_out.count(kMuMap)) {
            const Exit &leave = way_out[kMuMap];
            s_mu = {Format("%d", kMuMap), MapName(kMuMap), true, kMuMap, kMuMap, e.ax, e.ay, e.dir, e.b490,
                    kOverworld, leave.ax, leave.ay, 0};
            s_mu_sea = At(leave.ax / 16, leave.ay / 16);
        }
    }
    for (Start &s : s_starts) {
        if (owners[s.label].size() > 1)
            s.label += Format(" (%d)", s.owner);
        if (!s.inside)
            s.label = (s.out_map == kUnderworld ? "Underworld, outside " : "Overworld, outside ") +
                      s.label;
    }
}

/* ---- settings ------------------------------------------------------------ */

enum {
    SET_START, SET_SPEAR, SET_BOX, SET_PORTAL, SET_NEAR, SET_CONTINENTS, SET_GEMS, SET_WORLD, SET_JETTY,
    SET_REVIVALS, SET_KEYS, SET_QUESTS, SET_WEAPONS, SET_ARMOR, SET_STRONG, SET_STARS, SET_DRYVALE, SET_BOMBS, SET_GIFTS,
    SET_MAGIROCKS, SET_GROWTH, SET_TOWN_QUESTS, SET_AIRFIELDS, SET_TOWNS_FULL, SET_LOIRE, SET_SHOPS, SET_RINGS, SET_RING_COST, SET_RING_GEMS, SET_PRICES, SET_TOWERS, SET_SCENES, SET_SCALE, SET_EXCLUDED, SET_COUNT
};
const char *const kSettingName[SET_COUNT] = {
    "random_start", "start_with_spear", "start_with_box", "start_with_portal", "portal_near_start",
    "start_continents", "start_gems", "shuffle_world", "greenland_jetty", "shuffle_revivals", "shuffle_key_items",
    "shuffle_quest_items",
    "progressive_weapons", "progressive_armor", "strong_weapons", "starstones",
    "skip_dryvale", "time_bombs", "shuffle_gifts",
    "shuffle_magirocks", "growth_checks", "town_quest_items", "airfields_need_plans", "towns_fully_grown", "loire_needs_vote",
    "shopsanity", "shop_rings", "ring_magirocks", "rings_without_gems", "shop_prices", "open_towers", "skip_scenes",
    "scale_enemies", "excluded_checks",
};
const char *const kPriceMode[] = {"random", "fair", "original"};
const char *const kBombMode[] = {"off", "together", "single"};
const char *const kScaleMode[] = {"off", "down", "match", "seed"};

bool *SettingSwitch(TerraRandoSettings *s, int i)
{
    switch (i) {
    case SET_SPEAR: return &s->start_with_spear;
    case SET_BOX: return &s->start_with_box;
    case SET_PORTAL: return &s->start_with_portal;
    case SET_NEAR: return &s->portal_near_start;
    case SET_WORLD: return &s->shuffle_world;
    case SET_JETTY: return &s->greenland_jetty;
    case SET_REVIVALS: return &s->shuffle_revivals;
    case SET_KEYS: return &s->shuffle_key_items;
    case SET_QUESTS: return &s->shuffle_quest_items;
    case SET_WEAPONS: return &s->progressive_weapons;
    case SET_ARMOR: return &s->progressive_armor;
    case SET_STRONG: return &s->strong_weapons;
    case SET_DRYVALE: return &s->skip_dryvale;
    case SET_GIFTS: return &s->shuffle_gifts;
    case SET_MAGIROCKS: return &s->shuffle_magirocks;
    case SET_GROWTH: return &s->growth_checks;
    case SET_TOWN_QUESTS: return &s->town_quest_items;
    case SET_AIRFIELDS: return &s->airfields_need_plans;
    case SET_TOWNS_FULL: return &s->towns_fully_grown;
    case SET_LOIRE: return &s->loire_needs_vote;
    case SET_SHOPS: return &s->shopsanity;
    case SET_RINGS: return &s->shop_rings;
    case SET_RING_COST: return &s->ring_magirocks;
    case SET_RING_GEMS: return &s->rings_without_gems;
    case SET_TOWERS: return &s->open_towers;
    case SET_SCENES: return &s->skip_scenes;
    default: return nullptr;
    }
}

const Start *StartById(const std::string &id)
{
    for (const Start &s : s_starts)
        if (s.id == id)
            return &s;
    return nullptr;
}

/* An id as FindStarts makes them: a map, with "o" before it the place outside. For settings
 * that are read before the ROM is: there is nothing to look it up in yet. */
bool LooksLikeStart(const std::string &id)
{
    const size_t digits = id.rfind('o', 0) == 0 ? 1 : 0;
    return id.size() > digits && id.size() <= digits + 4 &&
           std::all_of(id.begin() + (std::ptrdiff_t)digits, id.end(), [](unsigned char c) { return std::isdigit(c); });
}

std::string SettingsText(const TerraRandoSettings &s)
{
    std::string out;
    for (int i = 0; i < SET_COUNT; i++) {
        char value[TERRA_RANDO_VALUE];
        TerraRandoSettingGet(&s, i, value, sizeof value);
        if (i == SET_EXCLUDED && !std::strcmp(value, "none"))
            continue;           /* so these seeds are the same as before there was such a thing */
        out += std::string(i ? ", " : "") + kSettingName[i] + "=" + value;
    }
    return out;
}

/* Everything random hangs on this. */
std::string SeedKey(const TerraRandoSettings &s, const std::string &seed)
{
    return Format("v%d|", TERRA_RANDO_VERSION) + SettingsText(s) + "|" + seed;
}

/* One seed's frame. */
struct Setup {
    TerraRandoSettings settings;
    const Start *start;         /* null: Ark's bed */
    std::vector<int> have;      /* items in the inventory */
    std::vector<int> up;        /* continents that are there without being found */
    int portal;                 /* tile of the way out, -1: the cave */
    bool voyage;                /* starts on the overworld, the cave is far */
    std::vector<int> dropped = {};      /* items that made room for the fillers of excluded places */
    bool mu = false;            /* starts on Mu: the ship goes into one of its chests */
    struct Levels { int area, from, to; };
    std::vector<Levels> levels = {};    /* with "scale 3", in the order Ark gets there */
    bool Has(int item) const
    {
        return std::count(have.begin(), have.end(), item) || std::count(up.begin(), up.end(), item);
    }
    bool Above() const { return start && start->out_map == kOverworld; }
};

int Outside(const Start &s) { return At(s.out_x / 16, s.out_y / 16); }

/* On Mu Ark has the island and, as far as the logic goes, the ship: it lies
 * right there (Fill). */
void ToMu(Setup *su)
{
    su->mu = true;
    su->have.push_back(kMu);
    su->have.push_back(kShip);
}

/* Ark can get from there to the portal cave: with the revivals by any means, else
 * on foot or by sea. quest: the logs for the bridge are in the seed. */
bool HasCoast(const Start &s, bool jetty, bool revivals, bool quest = false)
{
    const unsigned up = revivals ? 0x3E : 1u << s.region | 1u << 2;
    return Reach(Outside(s), up, true, revivals, revivals, quest, revivals, revivals, jetty)[kCaveDoor] != 0;
}

/* What is settled before anything is shuffled: where the game begins, what Ark has, which
 * continents are up. key: seed and settings (SeedKey), all chance comes from it. good: whether a
 * start drawn by chance has enough to do. */
Setup MakeSetup(const TerraRandoSettings &settings, const std::string &key,
                const std::function<bool(const Start &)> &good)
{
    Setup su = {settings, nullptr, {}, {}, -1, false};
    const std::string where = settings.start;
    if (where == "all" || where == "underworld") {
        std::vector<const Start *> list;
        for (const Start &s : s_starts) {
            if (settings.shuffle_revivals && s.inside && (kGate.count(s.owner) || kPeople.count(s.owner)))
                continue;       /* nobody is there yet */
            if (s.out_map == kUnderworld || (where == "all" && good(s)))
                list.push_back(&s);
        }
        const bool mu_chest = std::any_of(std::begin(kMuChest), std::end(kMuChest), [&](int key) {
            const TerraPlaceName *name = TerraPlaceNameOf('c', key);
            return name && !settings.excluded[name - kPlaceName];
        });
        if (where == "all" && s_mu.map && mu_chest && !settings.portal_near_start && good(s_mu))
            list.push_back(&s_mu);
        su.start = list[Rng("start|" + key).Below(list.size())];
    } else if (where != "off") {
        su.start = StartById(where);
    }
    if (su.start && su.start->inside && su.start->map == kCrysta)
        su.start = nullptr;
    if (su.start == &s_mu)
        ToMu(&su);

    /* A chosen start deep inland, with nothing to find there, gets the portal. */
    su.voyage = su.Above() && !settings.portal_near_start &&
                (HasCoast(*su.start, settings.greenland_jetty, false) || (settings.shuffle_revivals && good(*su.start)));

    if (settings.start_with_spear)
        su.have.push_back(kCrySpear);
    if (settings.start_with_box)
        su.have.push_back(kBox);
    if (settings.start_with_portal || (su.Above() && !su.voyage))
        su.have.push_back(kPortal);
    if (settings.start_gems)    /* BCD: the decimal digits read as hex */
        su.have.push_back(kGems | (int)std::strtol(Format("%d", settings.start_gems).c_str(), nullptr, 16));

    if (su.Above() && su.start->region)
        su.up.push_back(kOurs | su.start->region);
    std::vector<int> more;
    for (int n = 1; n <= 5; n++)
        if (!su.Has(kOurs | n))
            more.push_back(kOurs | n);
    Rng("continents|" + key).Shuffle(more);
    for (int i = 0; i < settings.start_continents && i < (int)more.size(); i++)
        su.up.push_back(more[i]);

    if (su.Above() && !su.voyage)
        su.portal = PortalTile(Outside(*su.start));
    return su;
}

/* ---- places and shuffle -------------------------------------------------- */

enum Kind { kTower, kChest, kRock, kGift, kEvent, kShopWare };
enum Region { kRegionStart, kRegionUnder, kRegionSurface };
const char *const kRegionName[] = {"Start", "Underworld", "Surface"};

struct Place {
    Kind kind;
    int key;
    Region region;
    std::string name;
    int vanilla, item;      /* item -1: still empty */
    int shore;              /* kShoreChest, kShoreRock: the map there, or 0 */
    int door = 0;           /* kKnown: the map behind the entrance, or 0 */
    Need need = 0;
    int map = 0;            /* chests and crystals */
    int price = 0;          /* shops: gems, BCD */
    int rocks = 0;          /* and Magirocks */
    bool picky = false;     /* no fillers */
    bool calm = false;      /* Ark needs no weapon to get there */
    bool excluded = false;  /* by the player: just a filler */
    Need inside = 0;        /* need without the entrance's kGate: the tracker takes the seed's.
                               Last: places are made with their fields in order */
};

/* One of the two chests on Mu (kMuChest). */
bool MuChest(const Place &p)
{
    return p.kind == kChest && std::count(std::begin(kMuChest), std::end(kMuChest), p.key);
}

const char kKindLetter[] = "tcrges";     /* of every Kind */

int Bcd(int v) { return (int)std::strtol(Format("%d", v).c_str(), nullptr, 16); }

/* "ring_magirocks": there are 73 Magirocks, and 134 rings and pins for sale. So many of
 * them stay, for one Magirock each: Ark can buy them all, and a few Magirocks may lie
 * where the logic does not count on them. Every magic shop keeps its share, the same in
 * every seed and at least one; which wares these are is up to the seed, but of every
 * ring and pin at least one stays. */
const int kMagicWares = 65;
void ThinOut(std::vector<Slot> *slots, const std::string &key)
{
    std::map<int, int> size, share;     /* by the first ware of the list */
    std::map<const ListFact *, int> first;
    std::vector<Slot *> all;
    std::set<int> kinds;
    for (Slot &s : *slots)
        if (s.magic && s.check) {
            all.push_back(&s);
            kinds.insert(s.was.item);
            size[first.emplace(s.list, s.n).first->second]++;
        }
    const int total = (int)all.size();
    if (total <= kMagicWares)
        return;
    int left = kMagicWares;
    std::vector<std::pair<int, int>> next;      /* who is closest to one more */
    for (const auto &[list, n] : size) {
        share[list] = std::max(1, n * kMagicWares / total);
        left -= share[list];
        next.push_back({share[list] * total - n * kMagicWares, list});
    }
    std::sort(next.begin(), next.end());
    for (int i = 0; i < left; i++)
        share[next[(size_t)i].second]++;

    Rng rng("magic shops|" + key);
    std::set<const Slot *> stay;
    for (std::set<int> have; have.size() < kinds.size();) {     /* rarely more than once */
        rng.Shuffle(all);
        std::map<int, int> room = share;
        have.clear();
        stay.clear();
        for (const bool any : {false, true})
            for (const Slot *s : all)
                if (room[first[s->list]] > 0 && !stay.count(s) && (any || !have.count(s->was.item))) {
                    room[first[s->list]]--;
                    have.insert(s->was.item);
                    stay.insert(s);
                }
    }
    for (Slot *s : all)
        if (!stay.count(s)) {
            s->check = false;
            s->gone = true;
        }
}

/* "shopsanity": what is for sale. All gear is a place of the seed, with
 * "shop_rings" the rings and pins, too. These stay in the magic shops, which take
 * Magirocks; in the others gear and healing items change places, so that every
 * shop has at least one place and nothing twice. A ware keeps its price. */
std::vector<Slot> Stock(const TerraRandoSettings &settings, const std::string &key)
{
    std::vector<Slot> out = Slots();
    if (!settings.shopsanity)
        return out;
    Rng rng("shopsanity|" + key);
    std::map<const ListFact *, int> checks;
    std::map<const ListFact *, std::set<int>> stock;
    std::vector<Slot *> slots;
    for (Slot &s : out) {
        if (s.list->grown && !settings.growth_checks)
            continue;
        const bool crystal = s.was.item == kCaravanCrystal;
        s.check = s.magic ? settings.shop_rings : s.was.item >= 0x80 || (crystal && settings.town_quest_items);
        if (s.magic || (crystal && !s.check))
            continue;
        slots.push_back(&s);
        checks[s.list] += s.check;
        if (!s.check)
            stock[s.list].insert(s.was.item);
    }
    auto swap = [&](Slot *a, Slot *b, int least) {
        if (a->list == b->list)
            return false;
        if (a->check != b->check) {
            if (!a->check)
                std::swap(a, b);        /* the place goes from a to b */
            if (checks[a->list] <= least || stock[a->list].count(b->now.item))
                return false;
            checks[a->list]--;
            checks[b->list]++;
            stock[b->list].erase(b->now.item);
            stock[a->list].insert(b->now.item);
        } else if (!a->check && a->now.item != b->now.item) {
            if (stock[a->list].count(b->now.item) || stock[b->list].count(a->now.item))
                return false;
            stock[a->list].erase(a->now.item);
            stock[b->list].erase(b->now.item);
            stock[a->list].insert(b->now.item);
            stock[b->list].insert(a->now.item);
        }
        std::swap(a->now, b->now);
        std::swap(a->check, b->check);
        return true;
    };
    for (Slot *s : slots)
        while (!checks[s->list]) {
            Slot *from = slots[rng.Below(slots.size())];
            if (from->check)
                swap(from, s, 1);
        }
    for (size_t i = 0; i < slots.size() * 12; i++) {
        Slot *a = slots[rng.Below(slots.size())];
        swap(a, slots[rng.Below(slots.size())], 1);
    }
    if (settings.ring_magirocks)
        ThinOut(&out, key);
    return out;
}

/* The second and later ones of a weapon or an armor make room for this. */
int Double(Rng *rng)
{
    const int n = rng->Below(10);
    if (n < 4) {
        static const int kHundreds[] = {1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 5};
        return kGems | kHundreds[rng->Below(std::size(kHundreds))] << 8;
    }
    return n < 7 ? 0x10 : n < 9 ? 0x11 : 0x12;
}

/* slots: of the shops (Stock). */
std::vector<Place> Places(const TerraRandoSettings &settings, const std::vector<Slot> &slots, const std::string &key_of_seed)
{
    std::vector<Place> out;
    std::set<int> seen = kGhostChests;
    auto key = [&](int item) {
        if (settings.shuffle_quest_items && std::count(std::begin(kQuestItem), std::end(kQuestItem), item))
            return true;
        if (settings.town_quest_items && item == kTinSheet)
            return true;
        return settings.shuffle_key_items && (item == kSleeplessSeal ||
            std::any_of(std::begin(kKeyItem), std::end(kKeyItem),
                        [&](const auto &k) { return k.item == item && !k.site; }));
    };
    for (const Chest &c : Chests()) {
        /* One place per chest flag (some chests appear on two map variants).
         * Type $40, two contents depending on a flag, is not used in the EU ROM. */
        if (c.flag == 0 || !seen.insert(c.flag).second || (c.type & 0x40) ||
            (c.type == kKeyItemType && !key(c.item)) || (c.map == kGumin && !settings.shuffle_quest_items))
            continue;
        const Region r = c.map == 11 ? kRegionStart
                       : c.map >= 257 && c.map < 292 ? kRegionUnder : kRegionSurface;
        const auto shore = kShoreChest.find(c.flag);
        out.push_back({kChest, c.flag, r, MapName(c.map) + Format(" (%d,%d)", c.x, c.y), c.item, -1,
                       shore == kShoreChest.end() ? 0 : shore->second, 0, 0, c.map});
    }
    if (settings.shuffle_gifts) {
        for (const auto &g : kSafeGifts)
            out.push_back({kGift, g.site, kRegionSurface, "Gift " + ItemName(g.item), g.item, -1, 0});
        out.push_back({kGift, kGrave, kRegionSurface, "Louran - grave", kFillers[1], -1, 0});
    }
    if (settings.shuffle_key_items) {
        for (const auto &k : kKeyItem)
            if (k.site)
                out.push_back({kGift, k.site, k.door ? kRegionSurface : kRegionUnder, k.name, k.item, -1, 0, 0,
                               k.door ? 0 : k.home});
        out.push_back({kGift, kColumbus, kRegionSurface, "Sylvain Castle - Columbus", kHeroPike, -1, 0});
    }
    if (settings.starstones)
        for (const auto &s : kStar)
            out.push_back({kGift, s.site, kRegionSurface, s.name, kStarstone, -1, 0});
    if (settings.starstones && settings.time_bombs != TERRA_BOMBS_OFF) {
        out.push_back({kGift, kAirshipSite, kRegionSurface, "Airship", kFillers[1], -1, 0});
        out.back().picky = true;
    }
    if (settings.shuffle_magirocks)
        for (const Rock &r : Rocks())
            if (r.n != kGhostRock && (settings.growth_checks || !kGrownRock.count(r.n)))
                out.push_back({kRock, r.n, r.map >= 257 && r.map < 292 ? kRegionUnder : kRegionSurface,
                               "Crystal: " + MapName(r.map) + Format(" (%d,%d)", r.x, r.y), kMagirock, -1,
                               kShoreRock.count(r.n) ? kShoreRock.at(r.n) : 0, 0, 0, r.map});
    if (settings.shuffle_quest_items)
        out.push_back({kGift, kFlowerSite, kRegionSurface, "Loire - flower girl", kFlower, -1, 0});
    if (settings.town_quest_items)
        for (const auto &t : kTownGift)
            out.push_back({t.kind == 'e' ? kEvent : kGift, t.key, kRegionSurface, t.name, t.item, -1, 0, t.door, t.need});
    std::set<int> gear;
    for (const Place &p : out)
        if (p.vanilla >= 0x80 && p.vanilla < 0xC0)
            gear.insert(p.vanilla);
    if (settings.shuffle_world)
        gear.insert(std::begin(kExtra), std::end(kExtra));
    Rng doubles("doubles|" + key_of_seed), prices("prices|" + key_of_seed);
    for (const Slot &s : slots) {
        if (!s.check)
            continue;
        /* no gems without the towers */
        Place p = {kShopWare, s.n, s.list->door == kCrysta ? kRegionUnder : kRegionSurface, "",
                   s.now.item, -1, 0, 0, s.list->door == kCrysta ? s.list->need : 0};
        if (s.now.item >= 0x80 && !gear.insert(s.now.item).second)
            p.vanilla = Double(&doubles);
        p.price = settings.shop_prices == TERRA_PRICES_RANDOM ? Bcd(10 * (1 + prices.Below(500)))
                : settings.shop_prices == TERRA_PRICES_FAIR ? Bcd(10 * (10 + prices.Below(91))) : s.now.price;
        if (s.magic && settings.ring_magirocks)
            p.rocks = 1;
        if (s.magic && settings.rings_without_gems)
            p.price = 0;
        out.push_back(p);
    }
    if (settings.shuffle_world) {
        for (int n = 1; n <= 5; n++)
            out.push_back({kTower, n, kRegionUnder, Format("Tower %d - top", n), kOurs | n, -1, 0, 0,
                           n == 5 && settings.shuffle_key_items ? Need(NEED_CAPE) : 0});
        for (int n = 6; n <= 7; n++)    /* Mu's and Polynesia's rooms open after tower 5 */
            out.push_back({kTower, n, kRegionUnder, "", kOurs | n, -1, 0, 0,
                           settings.shuffle_key_items ? Need(NEED_CAPE) : 0});
        for (const auto &c : kSealedChest)
            out.push_back({kChest, c.flag, kRegionStart,
                           MapName(kSealedRoom) + Format(" (%d,%d)", c.x, c.y), c.item, -1, 0});
    }
    if (settings.shuffle_revivals) {
        for (int n = 1; n <= 5; n++)
            out.push_back({kEvent, n, kRegionSurface, kDeed[n], kRevival | n, -1, 0});
        auto know = [&](Place *p, int door, Need need) {
            const auto gate = kGate.find(door);
            p->door = door;
            p->inside = need;
            p->need = need | (gate == kGate.end() ? 0 : gate->second);
        };
        for (Place &p : out) {
            for (const auto &s : kStar)
                if (p.kind == kGift && p.key == s.site)
                    know(&p, s.door, s.need);
            for (const auto &k : kKnown) {
                if ((k.door == kAstarica && !settings.starstones) || (k.kind == 'r' && (k.key == kBridgeRock || k.key == kFamilyRock) && !settings.shuffle_quest_items))
                    continue;
                if (p.key == k.key && p.kind == (k.kind == 'c' ? kChest : k.kind == 'g' ? kGift :
                                                 k.kind == 'r' ? kRock : kEvent))
                    know(&p, k.door, k.need);
            }
            if (p.kind == kShopWare) {
                const ListFact *list = slots[p.key - 1].list;
                if (list->door != kCrysta)
                    know(&p, list->door, list->need);
            }
            if (settings.town_quest_items)
                for (const auto &t : kTownGift)
                    if (p.key == t.key && p.kind == (t.kind == 'e' ? kEvent : kGift))
                        know(&p, t.door, t.need);
            /* Somebody may want to see an item in Ark's hand, and that takes the box. */
            p.calm = p.kind != kShopWare && (p.shore || kPeaceful.count(p.door) || (p.kind == kGift && p.key == kGoblet)) && !(p.need & ~kAlive);
            if (kGate.count(p.shore))
                p.shore = 0;
        }
    }
    for (Place &p : out)
        if (const TerraPlaceName *name = TerraPlaceNameOf(kKindLetter[p.kind], p.key)) {
            p.name = std::string(name->area) + " - " + name->name;
            p.excluded = settings.excluded[name - kPlaceName];
            if (p.excluded)
                p.rocks = 0;    /* nobody saves up for it */
        }
    return out;
}

Need NeedBit(int item);

/* What the Time Bombs add to the items. */
std::vector<int> Bombs(const TerraRandoSettings &s)
{
    if (s.time_bombs == TERRA_BOMBS_OFF)
        return {};
    return s.time_bombs == TERRA_BOMBS_TOGETHER ? std::vector<int>{kTimeBombs}
                                                : std::vector<int>(kBombCount, kTimeBomb);
}

/* Gems, Magirocks, Bulbs and P. Cures. */
bool Filler(int item)
{
    return (item & kGems) || item == kMagirock || (item >= 0x10 && item <= 0x13);
}

/* A "fair" price is 100 to 1000 Gems. What the seed needs costs 100 to 300: Ark may have
 * to buy it when all he can do for money is to fight, with little to fight with. */
const int kNeededMost = 300;
void Cheapen(std::vector<Place> *places, const TerraRandoSettings &s)
{
    if (s.shop_prices != TERRA_PRICES_FAIR)
        return;
    for (Place &p : *places) {
        const bool needed = NeedBit(p.item) || p.item == kPortal || p.item == kShip || p.item == kBox ||
                            p.item == kCrySpear || p.item == kStarstone || p.item == kTimeBomb ||
                            p.item == kTimeBombs || (p.item > kOurs && p.item <= kOurs + 5);
        if (p.kind != kShopWare || !needed)
            continue;
        const int tens = std::atoi(Format("%X", p.price).c_str()) / 10;     /* 10 to 100 */
        if (p.price)
            p.price = Bcd(10 * (10 + (tens - 10) * (kNeededMost / 10 - 10) / 90));
    }
}

/* What an excluded place may hold. */
const int kCure = 0x13, kSmallMoney = 0x500;
bool Small(int item)
{
    return item == kFillers[0] || item == kCure || ((item & kGems) && (item & ~kGems) <= kSmallMoney);
}

/* What a weapon or an armor is in this seed. The first weapon, the RocSpear and
 * the cape are things of their own. */
int Gear(const TerraRandoSettings &s, int item)
{
    if (s.progressive_weapons && item >= 0x80 && item < 0xA0 && item != kCrySpear && item != kRocSpear)
        return kAnyWeapon;
    if (s.progressive_armor && item >= 0xA0 && item < 0xC0 && item != kCape)
        return kAnyArmor;
    return item;
}

/* Whoever gives something hands over an item, no money. */
bool Fits(const Place &p, int item)
{
    if (p.excluded && !Small(item))
        return false;
    if (p.picky && !p.excluded && Filler(item))
        return false;
    if (p.kind == kRock && p.key == kShoeRock && item == kSpeedShoes)
        return false;
    if (p.kind == kShopWare && ((item & kGems) || (p.rocks && item == kMagirock)))
        return false;       /* nobody buys money */
    return p.kind != kGift || !(item & kGems);
}

bool Remove(std::vector<int> *pool, int item)
{
    auto at = std::find(pool->begin(), pool->end(), item);
    if (at == pool->end())
        return false;
    pool->erase(at);
    return true;
}

/* Of the places where open says so: are the Magirocks enough for all that cost
 * some? So it does not matter what Ark buys first. */
template <class Open> bool RocksPay(const std::vector<Place> &places, Open open)
{
    int have = 0, cost = 0;
    for (const Place &p : places)
        if ((p.rocks || p.item == kMagirock) && open(p)) {
            cost += p.rocks;
            have += p.item == kMagirock;
        }
    return have >= cost;
}

bool Put(std::vector<Place> *places, int item, Region last, Rng *rng)
{
    std::vector<Place *> spots;
    const bool pay = RocksPay(*places, [&](const Place &p) { return p.region <= last && !p.need; });
    for (Place &p : *places)
        if (p.item < 0 && p.region <= last && !p.need && Fits(p, item) && (pay || !p.rocks))
            spots.push_back(&p);
    if (spots.empty())
        return false;
    spots[rng->Below(spots.size())]->item = item;
    return true;
}

/* Without the revivals, the way to the portal cave: one item after the other goes where Ark gets
 * with those before it. An item may only come next if something is left to
 * search with it. What leads on but finds no place, he has from the start. */
void FillVoyage(std::vector<Place> *places, Setup *su, Rng *rng)
{
    const int from = Outside(*su->start);
    std::vector<int> left;
    for (int item : {kPortal, kShip, kOurs | 1, kOurs | 2, kOurs | 3, kOurs | 4, kOurs | 5})
        if (!su->Has(item))
            left.push_back(item);
    std::set<int> have(su->have.begin(), su->have.end());
    have.insert(su->up.begin(), su->up.end());

    /* empty places in reach; -1: Ark is down in the Underworld */
    auto search = [&](int with, std::vector<Place *> *spots) {
        auto has = [&](int item) { return item == with || have.count(item); };
        unsigned up = 0;
        for (int n = 1; n <= 5; n++)
            if (has(kOurs | n))
                up |= 1u << n;
        const std::vector<char> in = Reach(from, up, has(kShip), false, false, false, false, false,
                                           su->settings.greenland_jetty);
        if (has(kPortal) && in[kCaveDoor])
            return -1;
        int count = 0;
        for (Place &p : *places) {
            if (p.item < 0 && !p.excluded && p.shore && ReachDoor(in, p.shore)) {
                count++;
                if (spots)
                    spots->push_back(&p);
            }
        }
        return count;
    };
    for (;;) {
        std::vector<Place *> spots;
        const int now = search(0, &spots);
        if (now < 0)
            return;
        std::vector<int> next, gift;
        for (int item : left) {
            const int then = search(item, nullptr);
            if (then < 0 || then > now)
                gift.push_back(item);
            /* one place fewer; what has to fit anyway may take it */
            const bool must = item == kPortal || item == kShip || item == (kOurs | 2);
            if (now > 0 && (then < 0 || then > now || (then > 1 && (must || now > 3))))
                next.push_back(item);
        }
        int item;
        if (!next.empty()) {
            item = next[rng->Below(next.size())];
            spots[rng->Below(spots.size())]->item = item;
        } else {
            /* The ship first: it is what every way there has in common. */
            if (std::count(left.begin(), left.end(), kShip))
                item = kShip;
            else if (gift.size() > 1 || (gift.size() == 1 && gift[0] != kPortal))
                do
                    item = gift[rng->Below(gift.size())];
                while (item == kPortal);
            else
                item = std::count(left.begin(), left.end(), kOurs | 2) ? kOurs | 2 : kPortal;
            (item == kShip || item == kPortal ? su->have : su->up).push_back(item);
        }
        have.insert(item);
        Remove(&left, item);
    }
}

int Towns(const TerraRandoSettings &s)
{
    return s.towns_fully_grown ? TERRA_RANDO_TOWNS_FULL
         : s.loire_needs_vote ? TERRA_RANDO_TOWNS_VOTE : TERRA_RANDO_TOWNS_QUESTS;
}

/* Is it an item of the seed, or where the game has it? */
bool Shuffled(const TerraRandoSettings &s, int item)
{
    return item == kPortrait || item == kLogs4 || item == kLogs5 || item == kFlower ? s.shuffle_quest_items
         : item == kCaravanCrystal ? s.town_quest_items && s.shopsanity : s.town_quest_items;
}

/* The items for towns that something in the seed asks for. In towns that are
 * there already these are only for who hands out something himself. */
std::vector<int> TownItems(const TerraRandoSettings &s)
{
    std::vector<int> out;
    for (const auto &t : kTownItem) {
        const bool asked = t.item == kPlans && s.airfields_need_plans ? true : s.towns_fully_grown ? std::any_of(std::begin(kTownGift), std::end(kTownGift),
                                                             [&](const auto &g) { return g.need & t.need; })
                                               : s.growth_checks;
        if (s.shuffle_revivals && asked && Shuffled(s, t.item))
            out.push_back(t.item);
    }
    return out;
}

/* Which of the NEED_ bits the items stand for. */
Need NeedBit(int item)
{
    for (const auto &t : kTownItem)
        if (item == t.item)
            return t.need;
    for (const auto &k : kKeyItem)
        if (item == k.item)
            return k.need;
    if (item == kPlane)
        return NEED_PLANE;
    if (item == kLogs4 || item == kLogs5)
        return item == kLogs4 ? NEED_LOGS4 : NEED_LOGS5;
    if (item == kFlower)
        return NEED_FLOWER;
    if (item == kMu || item == kPolynesia)
        return item == kMu ? NEED_MU : NEED_POLYNESIA;
    return item > kRevival && item <= kRevival + 5 ? Need(1) << (item - kRevival) : 0;
}

/* Where Ark gets with what he has; remembered, many tries ask the same. */
struct Seen { bool below; std::set<int> doors; };
class Map {
public:
    Map(const Setup &su) : start_(su.Above() ? Outside(*su.start) : -1), portal_(su.portal) {}
    const Seen &With(const Way &way)
    {
        const auto at = seen_.find(way.Key());
        if (at != seen_.end())
            return at->second;
        Seen &s = seen_[way.Key()];
        s.below = Travel(start_, portal_, way, &in_);
        for (const auto &door : s_world.door_tiles)
            if (ReachDoor(in_, door.first))
                s.doors.insert(door.first);
        return s;
    }
private:
    int start_, portal_;
    std::vector<char> in_;
    std::map<unsigned, Seen> seen_;
};

/* What Ark has: the NEED_ bits and how he gets around. */
struct Bag {
    Need have = 0;
    unsigned up = 0;
    bool ship = false, portal = false, box = false, spear = false;
    bool airfields_wait = false;    /* "airfields_need_plans" */
    bool jetty = false;             /* "greenland_jetty" */
    void Add(int item)
    {
        have |= NeedBit(item);
        if (item > kOurs && item <= kOurs + 5)
            up |= 1u << (item - kOurs);
        ship |= item == kShip;
        portal |= item == kPortal;
        box |= item == kBox;
        spear |= item == kCrySpear;
    }
    Way Moves() const
    {
        return {up, ship, portal, (have & NEED_HUMANS) != 0,
                (have & NEED_PLANE) && (!airfields_wait || (have & NEED_PLANS)),
                (have & NEED_HUMANS) && (have & NEED_LOGS) == NEED_LOGS, (have & NEED_PLANTS) != 0,
                (have & NEED_BIRDS) && (have & NEED_WIND), jetty};
    }
};

Need GateOf(int door)
{
    const auto gate = kGate.find(door);
    return gate == kGate.end() ? 0 : gate->second;
}

/* Is this place open? Before Ark has the box and the first weapon only peaceful
 * places count, and shops do once there are enemies with gems in reach. */
bool Open(const Place &p, const Bag &bag, const Seen &seen)
{
    if (p.need & ~bag.have)
        return false;
    const bool fights = bag.box && bag.spear;
    if (p.region != kRegionSurface)
        return seen.below && (fights || p.region == kRegionStart);
    if (!p.door || !seen.doors.count(p.door))
        return false;
    if (p.kind != kShopWare)
        return p.calm || fights;
    return fights && (seen.below || std::any_of(std::begin(kHunting), std::end(kHunting), [&](int door) {
        return seen.doors.count(door) && !(GateOf(door) & ~bag.have);
    }));
}

Bag Beginning(const Setup &su)
{
    Bag bag;
    bag.airfields_wait = su.settings.airfields_need_plans;
    bag.jetty = su.settings.greenland_jetty;
    for (int item : su.have)
        bag.Add(item);
    for (int item : su.up)
        bag.Add(item);
    return bag;
}

/* Places for something important that are open right away. */
int FreePlaces(const std::vector<Place> &places, const Setup &su)
{
    const Bag bag = Beginning(su);
    const Seen seen = Map(su).With(bag.Moves());
    return (int)std::count_if(places.begin(), places.end(), [&](const Place &p) {
        /* On Mu Ark stands at its chests, and nobody is there to fight. */
        return !p.rocks && Fits(p, kShip) && (Open(p, bag, seen) || (su.mu && MuChest(p)));
    });
}

/* The box and the CrySpear may lie anywhere: Ark starts far from Crysta, and what
 * can be reached without them is known. */
bool FreeGear(const Setup &su)
{
    return su.Above() && su.settings.shuffle_revivals;
}

/* Without "shuffle_key_items" they are in their own places, with nothing but the
 * gate and k.home before them: those that Ark gets to with this. */
Need KeysAtHome(const TerraRandoSettings &s, const Bag &bag, const Seen &seen)
{
    Need out = 0;
    if (!s.shuffle_key_items && bag.box && bag.spear)
        for (const auto &k : kKeyItem)
            if ((k.door ? seen.doors.count(k.door) != 0 : seen.below) && !((k.home | GateOf(k.door)) & ~bag.have))
                out |= k.need;
    return out;
}

/* A ware is picked less often than another place, 2 to 5: more than a third of
 * all places is for sale, but what counts is to be found, not bought. Of the 57 things
 * that all settings together ask for, about twelve are in shops then. */
const int kShopWeight = 2, kFoundWeight = 5;

/* Everything that opens something: the continents, the portal, ship and
 * airplane, what brings life back, the key items, and what the goal asks for.
 * Each goes where Ark gets without it, when he has everything else that is
 * still to place and whatever that opens. */
bool FillWorld(std::vector<Place> *places, std::vector<int> *pool, const Setup &su, Map *map, Rng *rng)
{
    std::vector<int> left = {kRevival | 1, kRevival | 2, kRevival | 3, kRevival | 4, kRevival | 5, kPlane};
    for (int item : {kMu, kPolynesia})
        if (!su.Has(item))      /* a start on Mu has it */
            left.push_back(item);
    for (int item : {kPortal, kShip, kOurs | 1, kOurs | 2, kOurs | 3, kOurs | 4, kOurs | 5})
        if (!su.Has(item))
            left.push_back(item);
    for (int item : {kBox, kCrySpear})
        if (FreeGear(su) && !su.Has(item))
            left.push_back(item);
    if (su.settings.shuffle_key_items)
        for (const auto &k : kKeyItem)
            left.push_back(k.item);
    if (su.settings.starstones)
        left.insert(left.end(), std::size(kStar), kStarstone);
    const std::vector<int> bombs = Bombs(su.settings);
    left.insert(left.end(), bombs.begin(), bombs.end());
    const std::vector<int> town = TownItems(su.settings);
    left.insert(left.end(), town.begin(), town.end());
    if (su.settings.shuffle_quest_items)
        left.insert(left.end(), {kLogs4, kLogs5, kFlower});
    /* What needs no item of the seed: key items in their own places, and what
     * Ark can do for the towns. */
    auto own = [&](const Bag &bag, const Seen &seen) {
        Need more = 0;
        if (!(bag.box && bag.spear))
            return more;
        more = Facts(bag.have, Towns(su.settings), [&](int door) { return seen.doors.count(door) != 0; },
                     [&](int item) { return Shuffled(su.settings, item); }, GateOf);
        return more | KeysAtHome(su.settings, bag, seen);
    };
    rng->Shuffle(left);
    /* What is placed late ends up near the start, and without the ship Ark gets so
     * little done that it nearly always would. So in three of four seeds it goes first (from the back),
     * to any place that he can get to with all the rest. */
    if (su.Above() && rng->Below(4) < 3)
        std::stable_partition(left.begin(), left.end(), [](int item) { return item != kShip; });
    std::vector<char> got(places->size());
    while (!left.empty()) {
        const int item = left.back();
        left.pop_back();
        Bag bag = Beginning(su);
        for (int other : left)
            bag.Add(other);
        std::fill(got.begin(), got.end(), 0);
        const Seen *seen;
        for (bool more = true; more;) {
            more = false;
            seen = &map->With(bag.Moves());
            const Need mine = own(bag, *seen) & ~bag.have;
            bag.have |= mine;
            more = mine != 0;
            for (size_t i = 0; i < places->size(); i++) {
                const Place &p = (*places)[i];
                if (p.item >= 0 && !got[i] && Open(p, bag, *seen)) {
                    got[i] = 1;
                    bag.Add(p.item);
                    more = true;
                }
            }
        }
        std::vector<Place *> spots;
        const bool pay = RocksPay(*places, [&](const Place &p) {
            return Open(p, bag, *seen);
        });
        for (Place &p : *places)
            if (p.item < 0 && Fits(p, item) && (pay || !p.rocks) && Open(p, bag, *seen))
                spots.push_back(&p);
        if (spots.empty() || !Remove(pool, item))
            return false;
        std::vector<Place *> lots;
        for (Place *p : spots)
            lots.insert(lots.end(), p->kind == kShopWare ? kShopWeight : kFoundWeight, p);
        lots[rng->Below(lots.size())]->item = item;
    }
    return true;
}

/* The item of the pool that the seed misses least, so that a filler gets its
 * place; -1: all are needed. */
int Spare(const std::vector<int> &pool, Rng *rng)
{
    auto rank = [&](int item) {
        if (item & kGems)
            return item & ~kGems;           /* small money first */
        const int most = 0x10000;
        if (Filler(item))
            return item == kMagirock ? most + 1 : most;
        if (item > 0 && item < 0x10)        /* rings and pins */
            return most + 2;
        if (item >= 0x14 && item <= 0x1A)   /* potions */
            return most + 3;
        if (item == kAnyArmor || item == kAnyWeapon ||
            (item >= 0x80 && item < 0xC0 && item != kCrySpear && item != kRocSpear && item != kCape))
            return most + 4;
        return INT_MAX;
    };
    std::vector<int> least;
    for (int item : pool) {
        if (!least.empty() && rank(item) < rank(least[0]))
            least.clear();
        if (least.empty() || rank(item) == rank(least[0]))
            least.push_back(item);
    }
    return least.empty() || rank(least[0]) == INT_MAX ? -1 : least[rng->Below(least.size())];
}

/* The excluded places get the small fillers of the pool. If there are too few
 * of them, more are made, and other items leave the seed. */
bool FillExcluded(std::vector<Place> *places, std::vector<int> *pool, Setup *su, const std::string &key)
{
    Rng rng("excluded|" + key);
    su->dropped.clear();
    std::vector<Place *> spots;
    for (Place &p : *places)
        if (p.excluded)
            spots.push_back(&p);
    rng.Shuffle(spots);         /* gifts and shops first, they take no money */
    std::stable_partition(spots.begin(), spots.end(),
                          [](const Place *p) { return !Fits(*p, kGems | 0x100); });
    for (Place *p : spots) {
        std::vector<int> fit;
        for (int item : *pool)
            if (Fits(*p, item))
                fit.push_back(item);
        if (!fit.empty()) {
            p->item = fit[rng.Below(fit.size())];
            Remove(pool, p->item);
            continue;
        }
        const int spare = Spare(*pool, &rng);
        if (spare < 0)
            return false;
        Remove(pool, spare);
        su->dropped.push_back(spare);
        const int n = rng.Below(10);
        p->item = n < 4 && Fits(*p, kGems | 0x100) ? kGems | (1 + n % 3) << 8 : n < 8 ? kFillers[0] : kCure;
    }
    return true;
}

/* Gives every place an item; on a voyage it may add to what Ark has. */
bool Fill(std::vector<Place> *places, Setup *setup, Map *map, const std::string &key)
{
    Rng rng("fill|" + key);
    if (setup->mu) {
        std::vector<Place *> spots;
        for (Place &p : *places)
            if (MuChest(p) && !p.excluded)
                spots.push_back(&p);
        if (!spots.empty())     /* else he has it, as the logic says */
            spots[rng.Below(spots.size())]->item = kShip;
    }
    if (setup->voyage && !setup->settings.shuffle_revivals)
        FillVoyage(places, setup, &rng);
    const Setup &su = *setup;
    std::vector<int> pool;
    for (const Place &p : *places)
        pool.push_back(Gear(su.settings, p.vanilla));
    if (su.settings.shuffle_world) {
        for (int item : kExtra)
            if (std::none_of(places->begin(), places->end(), [&](const Place &p) { return p.vanilla == item; }))
                pool.push_back(Gear(su.settings, item));
        pool.push_back(kPortal);    /* has no place of its own */
        if (su.voyage || su.settings.shuffle_revivals)
            pool.push_back(kShip);
        if (su.settings.shuffle_revivals)
            pool.push_back(kPlane);
        const std::vector<int> bombs = Bombs(su.settings);
        pool.insert(pool.end(), bombs.begin(), bombs.end());
        std::vector<int> there = su.have;
        there.insert(there.end(), su.up.begin(), su.up.end());
        const bool ship_put = std::any_of(places->begin(), places->end(), [](const Place &p) { return p.item == kShip; });
        for (int item : there)
            if (!(item & kGems) && !(item == kShip && ship_put) && !Remove(&pool, item))
                return false;
        for (int i = 0; pool.size() < places->size(); i++)
            pool.push_back(kFillers[i % 2]);
        while (pool.size() > places->size()) {      /* a few small money chests give way */
            int least = 0xFFFF;
            for (int item : pool)
                if (item & kGems)
                    least = std::min(least, item);
            if (!Remove(&pool, least))
                return false;
        }
        if (!FillExcluded(places, &pool, setup, key))
            return false;
        for (const Place &p : *places)
            if (p.item >= 0 && !p.excluded && !Remove(&pool, p.item))
                return false;
        auto placed = [&](int item) {
            return std::any_of(places->begin(), places->end(), [&](const Place &p) { return p.item == item; });
        };
        for (int item : {kBox, kCrySpear})
            if (!FreeGear(su) && !su.Has(item) && (!Put(places, item, kRegionStart, &rng) || !Remove(&pool, item)))
                return false;
        if (std::any_of(places->begin(), places->end(), [](const Place &p) { return p.rocks; })) {
            /* Where the Magirocks are says what can be bought. */
            std::vector<Place *> spots;
            for (Place &p : *places)
                if (p.item < 0 && Fits(p, kMagirock))
                    spots.push_back(&p);
            rng.Shuffle(spots);
            for (Place *p : spots)
                if (Remove(&pool, kMagirock))
                    p->item = kMagirock;
        }
        if (su.settings.shuffle_revivals) {
            if (!FillWorld(places, &pool, su, map, &rng))
                return false;
        } else {
            std::vector<int> rest = {kPortal, kOurs | 1, kOurs | 2, kOurs | 3, kOurs | 4, kOurs | 5, kMu, kPolynesia};
            if (su.voyage)
                rest.push_back(kShip);
            rng.Shuffle(rest);
            for (int item : rest)
                if (!su.Has(item) && !placed(item) && (!Put(places, item, kRegionUnder, &rng) || !Remove(&pool, item)))
                    return false;
        }
    } else if (!FillExcluded(places, &pool, setup, key)) {
        return false;
    }
    /* Gifts first, they take the fewest items; then the shops. What one turn
     * could not take must not be the first choice of the next. */
    for (int turn = 0; turn < 3; turn++) {
        rng.Shuffle(pool);
        for (Place &p : *places) {
            if (p.item >= 0 || turn != (p.kind == kGift ? 0 : p.kind == kShopWare ? 1 : 2))
                continue;
            auto at = std::find_if(pool.begin(), pool.end(), [&](int item) { return Fits(p, item); });
            if (at == pool.end())
                return false;
            p.item = *at;
            pool.erase(at);
        }
    }
    return pool.empty();
}

/* ---- output -------------------------------------------------------------- */

/* The seed file. Every line has to be one that ReadSeedFile (terra_seed.c) understands; the
 * format is in terra_seed.h. */
std::string SeedText(const std::vector<Place> &places, const std::vector<Slot> &slots,
                     const Setup &su, const std::string &seed)
{
    std::string out = "# Terraformer seed\n# seed " + seed + "\n# settings: " +
                      SettingsText(su.settings) + Format("\n# version: %d\n", TERRA_RANDO_VERSION);
    char code[TERRA_CODE_SIZE];
    if (TerraRandoCode(&su.settings, seed.c_str(), code))
        out += std::string("# code ") + code + "\n";
    out += "\n";
    if (su.settings.skip_scenes)
        out += "skip crysta\nskip intro\n";
    if (su.settings.open_towers)
        out += "skip towers\n";
    out += "skip avalanche   # until the Sharp Claws are found\n";
    if (su.settings.airfields_need_plans)
        out += "skip airfields   # until the Airfield Plans are found\n";
    if (su.settings.scale_enemies)
        out += Format("scale %d   # %s\n", su.settings.scale_enemies, kScaleMode[su.settings.scale_enemies]);
    for (const Setup::Levels &l : su.levels)
        out += Format("level %X %X %X   # %s: %d-%d\n", l.area, l.from, l.to, kLevelArea[l.area].area, l.from, l.to);
    if (const Start *s = su.start)
        out += Format("start %X %X %X %X %X %X %X %X   # %s\n", s->map, s->x, s->y, s->dir, s->b490,
                      s->out_map, s->out_x, s->out_y, s->label.c_str());
    if (su.portal >= 0)
        out += Format("portal %X %X\n", su.portal & 255, su.portal >> 8);
    if (su.voyage || su.settings.shuffle_revivals)
        for (const Dock &d : s_world.docks)
            if (su.settings.greenland_jetty || !InGreenland(d))
                out += Format("dock %X %X %d\n", d.x, d.y, d.north);
    if (su.settings.shuffle_revivals)
        for (const auto &g : kGate)
            for (int n = 1; n <= 5; n++)
                if (g.second >> n & 1)
                    out += Format("gate %X %d   # %s: %s\n", g.first, n, MapName(g.first).c_str(), kRevived[n]);
    out += Format("world %d\n", kWorldNow);
    if (su.settings.towns_fully_grown || su.settings.loire_needs_vote)
        out += su.settings.towns_fully_grown ? "town full\n" : "town vote\n";
    if (su.settings.starstones)
        out += Format("stars %d\n", su.settings.starstones);
    if (su.settings.strong_weapons)
        out += "rocks all\n";
    if (su.settings.skip_dryvale)
        out += "skip dryvale\n";
    if (su.settings.time_bombs)
        out += Format("bombs %d   # %s\n", su.settings.time_bombs, kBombMode[su.settings.time_bombs]);
    for (int item : su.have)
        if (item != kShip || std::none_of(places.begin(), places.end(), [](const Place &p) { return p.item == kShip; }))
            out += Format("have %04X   # %s\n", item, ItemName(item).c_str());
    static const char *const kLine[] = {"tower %d", "chest %03X", "rock %02X", "gift %06X", "event %d",
                                        "shop %03X"};
    for (int kind = kTower; kind <= kShopWare; kind++) {
        std::vector<const Place *> rows;
        for (const Place &p : places)
            if (p.kind == kind)
                rows.push_back(&p);
        std::sort(rows.begin(), rows.end(), [](const Place *a, const Place *b) { return a->key < b->key; });
        if (!rows.empty())
            out += "\n";
        for (const Place *p : rows)
            out += Format(kLine[kind], p->key) +
                   Format(" %04X", p->item) + (p->kind == kShopWare ? Format(" %X %X", p->price, p->rocks) : "") +
                   Format("   # %s: %s -> %s\n", p->name.c_str(),
                          ItemName(p->vanilla).c_str(), ItemName(p->item).c_str());
    }
    out += "\n";
    for (int i = 0; i < kPlaceNames; i++)
        if (su.settings.excluded[i] && TerraPlaceHead(i) == i) {
            char title[128];
            TerraPlaceTitle(i, false, title, sizeof title);
            out += Format("exclude %c %X   # %s - %s\n", kPlaceName[i].kind, kPlaceName[i].key, kPlaceName[i].area, title);
        }
    for (const Slot &s : slots)     /* healing items that lie somewhere else now */
        if (!s.check && s.now.addr != s.was.addr)
            out += Format("ware %06X %02X %X %X   # %s\n", s.was.addr, s.now.item, s.now.price, s.now.limit,
                          ItemName(s.now.item).c_str());
    for (const Slot &s : slots)
        if (s.gone)
            out += Format("gone %X   # %s\n", s.n, ItemName(s.was.item).c_str());
    /* Grown shops that are none of the seed: their rings must not take what the
     * places cost. */
    if (su.settings.ring_magirocks && !su.settings.growth_checks)
        out += "rings free\n";
    return out;
}

/* The spoiler log, for people only. */
std::string SpoilerText(const std::vector<Place> &places, const Setup &su, const std::string &seed)
{
    std::string out = "Terraformer - spoiler log, seed " + seed + "\n\nSettings\n";
    for (int i = 0; i < SET_EXCLUDED; i++) {
        char value[32];
        TerraRandoSettingGet(&su.settings, i, value, sizeof value);
        out += Format("  %-18s %s\n", kSettingName[i], value);
    }
    std::string excluded;
    for (int i = 0; i < kPlaceNames; i++)
        if (su.settings.excluded[i] && TerraPlaceHead(i) == i) {
            char title[128];
            TerraPlaceTitle(i, false, title, sizeof title);
            excluded += std::string("  ") + kPlaceName[i].area + " - " + title + "\n";
        }
    if (!excluded.empty())
        out += "\nExcluded checks (only fillers)\n" + excluded;
    if (!su.dropped.empty()) {
        std::map<int, int> count;
        for (int item : su.dropped)
            count[item]++;
        out += "\nNot in this seed, to make room for these fillers\n";
        for (const auto &c : count)
            out += Format("  %d x ", c.second) + ItemName(c.first) + "\n";
    }
    if (su.settings.shuffle_world) {
        out += "\nStart: " + (su.start ? su.start->label : std::string("Crysta, Ark's bed")) + "\n";
        if (su.portal >= 0) {
            const int dx = (su.portal & 255) - su.start->out_x / 16;
            const int dy = (su.portal >> 8) - su.start->out_y / 16;
            std::string way;
            if (dy)
                way += Format("%d %s", std::abs(dy), dy > 0 ? "south" : "north");
            if (dx)
                way += Format("%s%d %s", dy ? ", " : "", std::abs(dx), dx > 0 ? "east" : "west");
            out += "Portal cave: " + way + " of the place outside (tiles)\n";
        }
        if (su.voyage)
            out += "Portal cave: where it always was, in the north of South America\n";
        out += "\nImportant items\n";
        std::vector<int> important = {kBox, kCrySpear, kPortal, kShip, kPlane, kOurs | 1, kOurs | 2, kOurs | 3,
                                      kOurs | 4, kOurs | 5, kMu, kPolynesia, kRevival | 1, kRevival | 2, kRevival | 3,
                                      kRevival | 4, kRevival | 5};
        if (su.settings.shuffle_key_items)
            for (const auto &k : kKeyItem)
                important.push_back(k.item);
        for (int item : TownItems(su.settings))
            important.push_back(item);
        for (int item : important) {
            if ((item == kShip && !su.voyage && !su.settings.shuffle_revivals) ||
                (item == kPlane && !su.settings.shuffle_revivals) ||
                ((item & ~7) == kRevival && !su.settings.shuffle_revivals))
                continue;
            std::string where = "from the start";
            for (const Place &p : places)
                if (p.item == item)
                    where = p.name;
            out += Format("  %-15s %s\n", ItemName(item).c_str(), where.c_str());
        }
        if (su.settings.starstones)
            out += Format("\nStarstones (%d open the airship)\n", su.settings.starstones);
        for (const Place &p : places)
            if (su.settings.starstones && p.item == kStarstone)
                out += "  " + p.name + "\n";
        if (su.settings.time_bombs)
            out += "\nTime Bombs (the airship needs all seven)\n";
        for (const Place &p : places)
            if (p.item == kTimeBomb || p.item == kTimeBombs)
                out += "  " + p.name + "\n";
    }
    if (!su.levels.empty())
        out += "\nLevels of the enemies, in the order the areas open\n";
    for (const Setup::Levels &l : su.levels)
        out += Format("  %-15s %d-%d\n", kLevelArea[l.area].area, l.from, l.to);
    for (int region = kRegionStart; region <= kRegionSurface; region++) {
        bool first = true;
        for (const Place &p : places) {
            if (p.region != region)
                continue;
            if (first)
                out += Format("\n%s\n", kRegionName[region]);
            first = false;
            out += Format("  %-55s %s", p.name.c_str(), ItemName(p.item).c_str()) +
                   (p.kind == kShopWare && p.price ? Format(", %X Gems", p.price) : "") +
                   (p.rocks ? Format(", %d Magirock%s\n", p.rocks, p.rocks > 1 ? "s" : "") : "\n");
        }
    }
    return out;
}

bool SaveText(const char *path, const std::string &text)
{
    FILE *f = TerraFileBegin(path, "wb");
    if (!f)
        return false;
    std::fwrite(text.data(), 1, text.size(), f);    /* TerraFileCommit sees if it failed */
    return TerraFileCommit(f, path);
}

std::set<int> s_found;
/* In which round each area opened when the seed was played last, by kLevelArea; -1: never. */
int s_opened[TERRA_LEVEL_AREAS];

/* Plays the seed by what the tracker says. A ware that costs Magirocks counts
 * as bought once nothing else is open and there are enough for all of them that
 * Ark could buy instead. Before that, more of them could still open up. A
 * Magirock where the generator does not know the way (Place.door) is a spare. */
bool Winnable(const std::vector<Place> &places, const Setup &su, Map *map)
{
    static std::vector<TerraRandoCheck> checks(800);
    std::map<std::pair<char, int>, const Place *> left;
    for (const Place &p : places)
        left[{kKindLetter[p.kind], p.key}] = &p;
    auto has = [](int item) { return s_found.count(item) != 0; };
    static bool tower5;
    auto flag = [](int f) { return f == 0x3D8 || f == 0x3D9 || (f == 0x109 && tower5) || (f == 0x11F && s_found.count(kMu)); };
    static const TerraRandoSettings *settings;
    settings = &su.settings;
    auto shuffled = [](int item) { return Shuffled(*settings, item); };
    TerraRandoNow now = {has, flag, su.Above() ? Outside(*su.start) : -1, su.portal, true, su.settings.starstones > 0,
                         Towns(su.settings), shuffled, true, nullptr, su.settings.airfields_need_plans,
                         su.settings.greenland_jetty};
    s_found = std::set<int>(su.have.begin(), su.have.end());
    s_found.insert(su.up.begin(), su.up.end());
    for (int item : {kPortal, kBox, kShip, kPlane, kRevival | 1, kRevival | 2, kRevival | 3, kRevival | 4, kRevival | 5})
        if (std::none_of(places.begin(), places.end(), [&](const Place &p) { return p.item == item; }))
            s_found.insert(item);
    tower5 = false;
    std::fill(std::begin(s_opened), std::end(s_opened), -1);
    int rocks = 0, round = 0;
    for (bool more = true; more; round++) {
        more = false;
        /* Not all from the start: what is behind them may pay for a ware. */
        for (bool keys = !su.settings.shuffle_key_items; keys;) {
            keys = false;
            Bag bag;
            bag.airfields_wait = su.settings.airfields_need_plans;
            bag.jetty = su.settings.greenland_jetty;
            for (int item : s_found)
                bag.Add(item);
            const Need home = KeysAtHome(su.settings, bag, map->With(bag.Moves()));
            for (const auto &k : kKeyItem)
                if (home & k.need)
                    keys |= s_found.insert(k.item).second;
        }
        bool labtower;
        const int n = TerraRandoChecks(&now, checks.data(), (int)checks.size(), &labtower);
        std::vector<const Place *> found, wares;
        int cost = 0;
        for (int i = 0; i < n; i++) {
            const auto at = left.find({checks[i].kind, checks[i].key});
            if (at == left.end())
                continue;
            if (checks[i].state != TERRA_CHECK_OPEN)
                continue;
            (at->second->rocks ? wares : found).push_back(at->second);
            cost += at->second->rocks;
        }
        for (const Place *p : found)
            rocks += p->item == kMagirock && (p->region != kRegionSurface || p->door);
        if (found.empty() && rocks >= cost) {
            for (const Place *p : wares)
                rocks -= p->rocks;
            found = wares;
        }
        for (const Place *p : found) {
            const TerraPlaceName *name = p->kind == kShopWare ? nullptr : TerraPlaceNameOf(kKindLetter[p->kind], p->key);
            const int area = name ? TerraLevelAreaOf(name->area) : -1;
            if (area >= 0 && s_opened[area] < 0)
                s_opened[area] = round;
            left.erase({kKindLetter[p->kind], p->key});
            s_found.insert(p->item);
            tower5 |= p->kind == kTower && p->key == 5;
            more = true;
        }
    }
    const std::vector<int> town = TownItems(su.settings);
    for (const auto &l : left) {
        const int item = l.second->item;
        const bool quest = std::any_of(std::begin(kTownItem), std::end(kTownItem),
                                       [&](const auto &t) { return t.item == item; });
        if ((quest ? std::count(town.begin(), town.end(), item) != 0 : NeedBit(item) != 0) || item == kStarstone || item == kTimeBomb || item == kTimeBombs ||
            ((item & kOurs) && item < kMagirock))
            return false;
    }
    return true;
}

/* EXP of a usual enemy, as kCurve in terra_scale.c. */
int EnemyExp(int level)
{
    static const int kExp[][2] = {{1, 2}, {2, 4}, {4, 7}, {8, 10}, {11, 14}, {13, 19}, {15, 23}, {17, 25},
                                  {20, 32}, {23, 50}, {25, 75}, {28, 98}, {33, 110}, {37, 150}, {50, 400}};
    for (size_t i = 1; i < std::size(kExp); i++)
        if (level <= kExp[i][0])
            return kExp[i - 1][1] + (kExp[i][1] - kExp[i - 1][1]) * (level - kExp[i - 1][0]) / (kExp[i][0] - kExp[i - 1][0]);
    return kExp[std::size(kExp) - 1][1];
}

/* What Ark needs for a level, $8D:B92A: BCD, 11 bytes for each. */
int ExpFor(int level)
{
    const int at = 0x8DB92A + 11 * (level - 1);
    return (int)std::strtol(Format("%X", W(at) | B(at + 2) << 16).c_str(), nullptr, 10);
}

/* The levels of the enemies in every area: as many as Ark will have when he gets there, if
 * he goes where the seed opens the way, by the EXP of what stood in the areas before. Often
 * several open at once; chance says which of them is the easy one. played: s_opened is that
 * of this seed, else the areas follow each other as in the vanilla game. */
void SetLevels(Setup *su, const std::string &key, bool played)
{
    const int kAirship = TERRA_LEVEL_AREAS - 2, kGaia = TERRA_LEVEL_AREAS - 1;
    const int kLast = 40, kWidest = 4;
    std::vector<int> order;
    for (int i = 0; i < kAirship; i++)
        order.push_back(i);
    Rng rng("levels|" + key);
    if (played)
        rng.Shuffle(order);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        auto when = [&](int i) { return !played ? kLevelArea[i].low : s_opened[i] < 0 ? 999 : s_opened[i]; };
        return when(a) < when(b);
    });
    int level = 1, exp = 0;
    su->levels.clear();
    for (int area : order) {
        const int from = level;
        for (int n = kLevelArea[area].enemies * 4 / 5; n > 0; n--) {    /* nobody meets all of them */
            exp += EnemyExp(level + 1);
            while (level < kLast && exp >= ExpFor(level + 1))
                level++;
        }
        su->levels.push_back({area, from, std::clamp(level + 1, from + 2, from + kWidest)});
    }
    su->levels.push_back({kAirship, level, level + 3});
    su->levels.push_back({kGaia, level + 2, level + 4});
}

} // namespace

/* ---- interface ----------------------------------------------------------- */

extern "C" bool TerraRandoInit(const uint8_t *rom, size_t size, const char *(*map_name)(int map))
{
    if (size < 0x400000)
        return false;
    s_rom.assign(rom, rom + 0x400000);
    s_map_name = map_name;
    for (const auto &g : kSafeGifts) {
        if (B(g.site) != 0x02 || (B(g.site + 1) != 0x54 && B(g.site + 1) != 0x60) ||
            B(g.site + 2) != g.item) {
            s_rom.clear();
            return false;
        }
    }
    for (const auto &k : kKeyItem) {
        if (k.site && (B(k.site) != 0x02 || (B(k.site + 1) != 0x60 && B(k.site + 1) != 0x54) || B(k.site + 2) != k.item)) {
            s_rom.clear();
            return false;
        }
    }
    for (const auto &t : kTownGift) {
        if (t.kind == 'g' && (B(t.key) != 0x02 || (B(t.key + 1) != 0x60 && B(t.key + 1) != 0x54) || B(t.key + 2) != t.item)) {
            s_rom.clear();
            return false;
        }
    }
    for (const auto &s : kStar) {
        if (!s.ours && (B(s.site) != 0x02 || B(s.site + 1) != 0x60 || B(s.site + 2) != kStarstone)) {
            s_rom.clear();
            return false;
        }
    }
    LoadWorld();
    FindStarts();
    return true;
}

extern "C" void TerraRandoDefaults(TerraRandoSettings *s)
{
    *s = TerraRandoSettings();
    std::snprintf(s->start, sizeof s->start, "all");
    s->start_with_spear = s->start_with_box = true;
    s->shuffle_world = s->shuffle_gifts = s->shuffle_magirocks = true;
    s->shuffle_revivals = s->shuffle_key_items = s->shuffle_quest_items = true;
    s->starstones = 5;
    s->growth_checks = s->town_quest_items = true;
    s->shopsanity = true;
    s->shop_rings = s->ring_magirocks = false;
    s->shop_prices = TERRA_PRICES_FAIR;
    s->open_towers = s->skip_scenes = true;
    s->scale_enemies = TERRA_SCALE_DOWN;
}

extern "C" void TerraRandoCheckStart(TerraRandoSettings *s)
{
    const std::string v = s->start;
    if (v == "off" || v == "underworld" || v == "all" || StartById(v))
        return;
    TerraRandoSettings standard;
    TerraRandoDefaults(&standard);
    std::snprintf(s->start, sizeof s->start, "%s", standard.start);
}

/* The wares of a shop go together. */
static void Exclude(TerraRandoSettings *s, int place)
{
    const int head = TerraPlaceHead(place);
    for (int i = head; i < kPlaceNames && TerraPlaceHead(i) == head; i++)
        s->excluded[i] = true;
}

extern "C" int TerraRandoSettingCount(void) { return SET_COUNT; }
extern "C" const char *TerraRandoSettingName(int i) { return kSettingName[i]; }

extern "C" void TerraRandoSettingGet(const TerraRandoSettings *s, int i, char *out, size_t size)
{
    switch (i) {
    case SET_START:
        std::snprintf(out, size, "%s", s->start);
        break;
    case SET_CONTINENTS:
        std::snprintf(out, size, "%d", s->start_continents);
        break;
    case SET_STARS:
        std::snprintf(out, size, "%d", s->starstones);
        break;
    case SET_GEMS:
        std::snprintf(out, size, "%d", s->start_gems);
        break;
    case SET_PRICES:
        std::snprintf(out, size, "%s", kPriceMode[s->shop_prices]);
        break;
    case SET_BOMBS:
        std::snprintf(out, size, "%s", kBombMode[s->time_bombs]);
        break;
    case SET_SCALE:
        std::snprintf(out, size, "%s", kScaleMode[s->scale_enemies]);
        break;
    case SET_EXCLUDED: {
        std::string list;
        for (int k = 0; k < kPlaceNames; k++)
            if (s->excluded[k] && TerraPlaceHead(k) == k)
                list += Format("%s%c%X", list.empty() ? "" : ",", kPlaceName[k].kind, kPlaceName[k].key);
        std::snprintf(out, size, "%s", list.empty() ? "none" : list.c_str());
        break;
    }
    default:
        std::snprintf(out, size, "%s",
                      *SettingSwitch(const_cast<TerraRandoSettings *>(s), i) ? "yes" : "no");
    }
}

extern "C" bool TerraRandoSettingSet(TerraRandoSettings *s, const char *name, const char *value)
{
    int i = 0;
    while (i < SET_COUNT && std::strcmp(kSettingName[i], name) != 0)
        i++;
    if (i == SET_COUNT)
        return false;
    const std::string v = value;
    if (bool *on = SettingSwitch(s, i)) {
        if (v != "yes" && v != "no")
            return false;
        *on = v == "yes";
        return true;
    }
    if (i == SET_START) {
        if (v != "off" && v != "underworld" && v != "all" && (s_starts.empty() ? !LooksLikeStart(v) : !StartById(v)))
            return false;
        std::snprintf(s->start, sizeof s->start, "%s", value);
        return true;
    }
    if (i == SET_PRICES || i == SET_SCALE || i == SET_BOMBS) {
        for (int mode = 0; mode < (i == SET_SCALE ? 4 : 3); mode++) {
            if (v == (i == SET_PRICES ? kPriceMode : i == SET_SCALE ? kScaleMode : kBombMode)[mode]) {
                (i == SET_PRICES ? s->shop_prices : i == SET_SCALE ? s->scale_enemies : s->time_bombs) = mode;
                return true;
            }
        }
        return false;
    }
    if (i == SET_EXCLUDED) {        /* what it knows of the list counts */
        bool all = true;
        std::fill(std::begin(s->excluded), std::end(s->excluded), false);
        for (size_t at = 0; v != "none" && at < v.size();) {
            const size_t comma = std::min(v.find(',', at), v.size());
            const TerraPlaceName *p =
                TerraPlaceNameOf(v[at], (int)std::strtol(v.substr(at + 1, comma - at - 1).c_str(), nullptr, 16));
            if (p)
                Exclude(s, (int)(p - kPlaceName));
            all &= p != nullptr;
            at = comma + 1;
        }
        return all;
    }
    char *end;
    const long n = std::strtol(value, &end, 10);
    if (end == value || *end || n < 0 || n > (i == SET_GEMS ? 7999 : 5))
        return false;
    (i == SET_CONTINENTS ? s->start_continents : i == SET_STARS ? s->starstones : s->start_gems) = (int)n;
    return true;
}

extern "C" void TerraRandoNormalize(TerraRandoSettings *s)
{
    if (!s->shopsanity) {
        s->shop_rings = false;
        s->shop_prices = TERRA_PRICES_FAIR;
    }
    if (!s->shop_rings)
        s->ring_magirocks = false;
    if (!s->ring_magirocks)
        s->rings_without_gems = false;
    if (!s->growth_checks || !s->shuffle_world || !s->shuffle_revivals)
        s->town_quest_items = s->towns_fully_grown = s->loire_needs_vote = false;
    if (!s->town_quest_items)           /* else they are where Will is, and he has flown by then */
        s->airfields_need_plans = false;
    if (s->towns_fully_grown)
        s->loire_needs_vote = false;
    if (!s->shuffle_world || !s->shuffle_revivals)      /* the ship is no item then */
        s->greenland_jetty = false;
    if (s->progressive_weapons)         /* the RocSpear is soon too weak to be wielded */
        s->strong_weapons = true;
    if (s->shuffle_world) {
        s->skip_scenes = true;      /* the box may be in the elder's room */
        if (!s->shuffle_revivals) {         /* the logic for them hangs on it */
            s->shuffle_key_items = false;
            s->starstones = 0;
        }
        if (!s->starstones) {               /* no airship */
            s->skip_dryvale = false;
            s->time_bombs = TERRA_BOMBS_OFF;
        }
        s->shuffle_quest_items &= s->shuffle_key_items;
        return;
    }
    /* Nothing of this exists without the world items. */
    std::snprintf(s->start, sizeof s->start, "off");
    s->start_with_spear = s->start_with_box = s->start_with_portal = false;
    s->portal_near_start = s->shuffle_revivals = s->shuffle_key_items = s->shuffle_quest_items = false;
    s->skip_dryvale = false;
    s->start_continents = s->starstones = s->time_bombs = 0;
}

/* ---- the code of a seed (terra_rando.h) ---- */

namespace {

const char kSymbol[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
enum { VERSION_BITS = 8, NUMBER_BITS = 36, START_BITS = 8, GEM_BITS = 13, SHOP_BITS = 10, CHECK_SYMBOLS = 2 };

struct Bits {
    std::vector<bool> bit;
    size_t at = 0;              /* reading: behind the end everything is 0 */
    void Put(uint64_t value, int n)
    {
        while (n--)
            bit.push_back(value >> n & 1);
    }
    uint64_t Get(int n)
    {
        uint64_t value = 0;
        for (; n--; at++)
            value = value << 1 | (at < bit.size() && bit[at]);
        return value;
    }
};

/* Of the settings that are neither a switch nor listed here; 0 = none. */
int *SmallSetting(TerraRandoSettings *s, int i, int *bits, int *last)
{
    *bits = 2;
    *last = 2;
    switch (i) {
    case SET_PRICES: return &s->shop_prices;
    case SET_BOMBS: return &s->time_bombs;
    case SET_SCALE: *last = 3; return &s->scale_enemies;
    }
    *bits = 3;
    *last = 5;
    return i == SET_CONTINENTS ? &s->start_continents : i == SET_STARS ? &s->starstones : nullptr;
}

const char *const kRandomStart[] = {"off", "underworld", "all"};
enum { RANDOM_STARTS = 3 };

/* What can be excluded by itself. */
std::vector<int> Heads()
{
    std::vector<int> out;
    for (int i = 0; i < kPlaceNames; i++)
        if (TerraPlaceHead(i) == i)
            out.push_back(i);
    return out;
}

/* As a list or one bit for each, whichever is shorter. */
void PutExcluded(Bits *to, const TerraRandoSettings &s)
{
    const std::vector<int> heads = Heads();
    std::vector<int> out;
    for (size_t k = 0; k < heads.size(); k++)
        if (s.excluded[heads[k]])
            out.push_back((int)k);
    to->Put(!out.empty(), 1);
    if (out.empty())
        return;
    const bool list = SHOP_BITS * (out.size() + 1) < heads.size();
    to->Put(list, 1);
    if (list) {
        to->Put(out.size(), SHOP_BITS);
        for (int k : out)
            to->Put((uint64_t)k, SHOP_BITS);
    } else {
        for (int head : heads)
            to->Put(s.excluded[head], 1);
    }
}

bool GetExcluded(Bits *from, TerraRandoSettings *s)
{
    const std::vector<int> heads = Heads();
    if (!from->Get(1))
        return true;
    if (from->Get(1)) {
        for (size_t n = from->Get(SHOP_BITS); n--;) {
            const size_t k = from->Get(SHOP_BITS);
            if (k >= heads.size())
                return false;
            Exclude(s, heads[k]);
        }
    } else {
        for (int head : heads)
            if (from->Get(1))
                Exclude(s, head);
    }
    return true;
}

std::string CheckSymbols(const std::string &symbols)
{
    uint64_t h = Hash(symbols);
    h ^= h >> 32;
    h ^= h >> 16;
    return {kSymbol[h >> 5 & 31], kSymbol[h & 31]};
}

/* A number of a seed as it stands in a code, -1: it is none. */
int64_t NumberOf(const std::string &seed)
{
    if (seed.empty() || seed.size() > 11 || (seed[0] == '0' && seed.size() > 1) ||
        seed.find_first_not_of("0123456789") != std::string::npos)
        return -1;
    const int64_t n = std::strtoll(seed.c_str(), nullptr, 10);
    return n >> NUMBER_BITS ? -1 : n;
}

/* The symbols alone; "" if something else is in it. */
std::string Symbols(const std::string &text)
{
    std::string out;
    for (char c : text) {
        if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n')
            continue;
        c = (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
        c = c == 'I' || c == 'L' ? '1' : c == 'O' ? '0' : c;
        if (!c || !std::strchr(kSymbol, c))
            return "";
        out += c;
    }
    return out;
}

} // namespace

extern "C" void TerraRandoNumber(const char *name, char out[TERRA_NUMBER_SIZE])
{
    int64_t n = NumberOf(name);
    if (n < 0) {
        const uint64_t h = Hash(name);
        n = (int64_t)((h ^ h >> NUMBER_BITS) & ((1ull << NUMBER_BITS) - 1));
    }
    std::snprintf(out, TERRA_NUMBER_SIZE, "%lld", (long long)n);
}

extern "C" bool TerraRandoCode(const TerraRandoSettings *settings, const char *seed, char out[TERRA_CODE_SIZE])
{
    TerraRandoSettings s = *settings;
    const int64_t number = NumberOf(seed);
    out[0] = 0;
    if (number < 0)
        return false;
    TerraRandoNormalize(&s);
    Bits bits;
    bits.Put(TERRA_RANDO_VERSION, VERSION_BITS);
    bits.Put((uint64_t)number, NUMBER_BITS);
    for (int i = 0; i < SET_COUNT; i++) {
        int width, last;
        if (const bool *on = SettingSwitch(&s, i)) {
            bits.Put(*on, 1);
        } else if (const int *small = SmallSetting(&s, i, &width, &last)) {
            bits.Put((uint64_t)*small, width);
        } else if (i == SET_GEMS) {
            bits.Put(s.start_gems != 0, 1);
            if (s.start_gems)
                bits.Put((uint64_t)s.start_gems, GEM_BITS);
        } else if (i == SET_EXCLUDED) {
            PutExcluded(&bits, s);
        } else {
            size_t at = 0;
            while (at < RANDOM_STARTS && std::strcmp(kRandomStart[at], s.start) != 0)
                at++;
            if (at == RANDOM_STARTS)
                while (at < RANDOM_STARTS + s_starts.size() && s_starts[at - RANDOM_STARTS].id != s.start)
                    at++;
            if (at == RANDOM_STARTS + s_starts.size() || at >> START_BITS)
                return false;
            bits.Put(at, START_BITS);
        }
    }
    std::string symbols;
    while (bits.at < bits.bit.size())
        symbols += kSymbol[bits.Get(5)];
    symbols += CheckSymbols(symbols);
    std::string text = "TF";
    for (size_t i = 0; i < symbols.size(); i++)
        text += std::string(i % 5 ? "" : "-") + symbols[i];
    if (text.size() >= TERRA_CODE_SIZE)
        return false;
    std::snprintf(out, TERRA_CODE_SIZE, "%s", text.c_str());
    return true;
}

extern "C" int TerraRandoCodeRead(const char *code, TerraRandoSettings *settings, char seed[TERRA_NUMBER_SIZE],
                                  int *version)
{
    std::string symbols = Symbols(code);
    if (symbols.compare(0, 2, "TF") == 0)       /* no code of ours begins so before version 211 */
        symbols.erase(0, 2);
    if (symbols.size() <= CHECK_SYMBOLS + (VERSION_BITS + NUMBER_BITS) / 5)
        return TERRA_CODE_BAD;
    const std::string body = symbols.substr(0, symbols.size() - CHECK_SYMBOLS);
    if (CheckSymbols(body) != symbols.substr(body.size()))
        return TERRA_CODE_BAD;
    Bits bits;
    for (char c : body)
        bits.Put((uint64_t)(std::strchr(kSymbol, c) - kSymbol), 5);
    *version = (int)bits.Get(VERSION_BITS);
    if (*version != TERRA_RANDO_VERSION)
        return TERRA_CODE_VERSION;
    TerraRandoSettings s = TerraRandoSettings();
    const std::string number = Format("%lld", (long long)bits.Get(NUMBER_BITS));
    for (int i = 0; i < SET_COUNT; i++) {
        int width, last;
        if (bool *on = SettingSwitch(&s, i)) {
            *on = bits.Get(1);
        } else if (int *small = SmallSetting(&s, i, &width, &last)) {
            *small = (int)bits.Get(width);
            if (*small > last)
                return TERRA_CODE_BAD;
        } else if (i == SET_GEMS) {
            s.start_gems = bits.Get(1) ? (int)bits.Get(GEM_BITS) : 0;
            if (s.start_gems > 7999)
                return TERRA_CODE_BAD;
        } else if (i == SET_EXCLUDED) {
            if (!GetExcluded(&bits, &s))
                return TERRA_CODE_BAD;
        } else {
            const size_t at = bits.Get(START_BITS);
            if (at >= RANDOM_STARTS + s_starts.size())
                return TERRA_CODE_BAD;
            std::snprintf(s.start, sizeof s.start, "%s",
                          at < RANDOM_STARTS ? kRandomStart[at] : s_starts[at - RANDOM_STARTS].id.c_str());
        }
    }
    /* One game, one code: whatever is written differently was not made here. */
    char again[TERRA_CODE_SIZE];
    if (!TerraRandoCode(&s, number.c_str(), again) || Symbols(again + 2) != symbols)
        return TERRA_CODE_BAD;
    *settings = s;
    std::snprintf(seed, TERRA_NUMBER_SIZE, "%s", number.c_str());
    return TERRA_CODE_OK;
}

extern "C" void TerraRandoInGame(const TerraRandoSettings *settings, bool in[TERRA_PLACES_MAX])
{
    std::fill(in, in + TERRA_PLACES_MAX, false);
    if (s_rom.empty())
        return;
    TerraRandoSettings s = *settings;
    TerraRandoNormalize(&s);
    std::vector<Slot> slots = Slots();
    for (Slot &slot : slots)            /* as in Stock: gear can be in any of them */
        slot.check = s.shopsanity && (s.growth_checks || !slot.list->grown) &&
                     (slot.magic ? s.shop_rings : slot.was.item != kCaravanCrystal || s.town_quest_items);
    for (const Place &p : Places(s, slots, ""))
        if (const TerraPlaceName *name = TerraPlaceNameOf(kKindLetter[p.kind], p.key))
            in[name - kPlaceName] = true;
}

extern "C" int TerraRandoStartCount(void) { return (int)s_starts.size(); }
extern "C" const char *TerraRandoStartId(int i) { return s_starts[i].id.c_str(); }
extern "C" const char *TerraRandoStartLabel(int i) { return s_starts[i].label.c_str(); }

/* Where a door is on its world map: the middle of its tiles, of the first ones if it
 * has more than one. */
static int DoorSpot(bool below, int door)
{
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    for (const Exit &e : Exits(below ? kUnderworld : kOverworld)) {
        if (e.dest != door)
            continue;
        if (x1 < 0) {
            x0 = x1 = e.x;
            y0 = y1 = e.y;
        } else if (std::abs(e.x - x0) > 3 || std::abs(e.y - y0) > 3) {
            continue;
        }
        x0 = std::min(x0, e.x);
        y0 = std::min(y0, e.y);
        x1 = std::max(x1, e.x + e.w - 1);
        y1 = std::max(y1, e.y + e.h - 1);
    }
    return x1 < 0 ? -1 : TERRA_SPOT(below, (x0 + x1) / 2, (y0 + y1) / 2);
}

/* For the map tracker: where Ark goes in to get to this place. */
static int SpotOf(const Place &p)
{
    static const int kTowerDoor[] = {kCrysta, 256, 263, 270, 277, 284, 298, 299};   /* 6 and 7: Mu's and Polynesia's rooms */
    if (p.region != kRegionSurface) {
        int n = 0;
        if (p.kind == kTower)
            n = p.key;
        else if (p.map >= 257)
            n = p.map < 263 ? 1 : p.map < 270 ? 2 : p.map < 277 ? 3 : p.map < 284 ? 4 : 5;
        return DoorSpot(true, kTowerDoor[n]);
    }
    if (p.need & NEED_MU)
        return DoorSpot(false, 717);
    int door = p.kind == kRock && p.key == kBridgeRock ? 0 : p.door ? p.door : p.shore;
    for (const auto &q : kQuest)
        if (!door && q.kind == kKindLetter[p.kind] && q.key == p.key)
            door = q.door;
    return DoorSpot(false, door);
}

/* The places and the shops are those of every possible seed and made once. Each call translates
 * what Ark has into the bits of Need, asks Travel where he gets on the overworld (kept while
 * nothing of that has changed) and then asks every place. */
extern "C" int TerraRandoChecks(const TerraRandoNow *now, TerraRandoCheck *out, int max, bool *labtower)
{
    *labtower = false;
    if (s_rom.empty())
        return 0;
    static std::vector<Slot> slots = Slots();
    static const std::vector<Place> all = [] {
        TerraRandoSettings s;
        TerraRandoDefaults(&s);
        s.starstones = 5;
        s.time_bombs = TERRA_BOMBS_SINGLE;
        for (Slot &slot : slots)        /* any of them, the seed says which */
            slot.check = true;
        return Places(s, slots, "");
    }();
    static const std::vector<int> spots = [] {
        std::vector<int> at;
        for (const Place &p : all)
            at.push_back(SpotOf(p));
        return at;
    }();

    Need have = 0;
    unsigned up = 0;
    for (const auto &k : kKeyItem)
        if (now->has(k.item))
            have |= k.need;
    for (int item : {kPlane, kMu, kPolynesia, kLogs4, kLogs5, kFlower, kRevival | 1, kRevival | 2, kRevival | 3, kRevival | 4, kRevival | 5})
        if (now->has(item))
            have |= NeedBit(item);
    for (const auto &t : kTownItem)
        if (now->has(t.item))
            have |= t.need;
    if (now->flag(0x0E9) || now->flag(0x2B1))       /* the man has the logs; the bridge stands */
        have |= NEED_LOGS;
    if (now->flag(0x06B))       /* the King has it, or is about to */
        have |= NEED_PORTRAIT;
    for (int n = 1; n <= 5; n++)
        if (now->has(kOurs | n))
            up |= 1u << n;

    /* Where Ark gets on the overworld: from the place where the game began, and
     * from the portal, if he can use it. */
    static std::vector<char> in;
    static bool below;
    static unsigned long long known = ~0ull;
    const Way way = {up, now->has(kShip), now->has(kPortal), (have & NEED_HUMANS) != 0,
                     (have & NEED_PLANE) && (!now->airfields_wait || (have & NEED_PLANS)),
                     (have & NEED_HUMANS) && (have & NEED_LOGS) == NEED_LOGS, (have & NEED_PLANTS) != 0,
                     (have & NEED_BIRDS) && (have & NEED_WIND), now->jetty};
    const unsigned long long state = (unsigned long long)s_world_version << 60 |
                                     (unsigned long long)(now->start + 1) << 40 |
                                     (unsigned long long)(now->portal + 1) << 20 | way.Key();
    if (state != known) {
        known = state;
        below = Travel(now->start, now->portal, way, &in);
    }

    /* The seed names its gates; one from before Sylvain Castle had one does not. */
    auto gate_of = [&](int door) -> Need {
        const unsigned deeds = now->gate ? now->gate(door) : ~0u;
        return deeds != ~0u ? Need(deeds) : GateOf(door);
    };
    auto opened = [&](int door, Need need) {
        need |= gate_of(door);
        if (door == kCrysta)
            return below;
        return !(need & ~have) && ReachDoor(in, door);
    };
    /* What has happened in the towns, and what would once Ark has seen to it. */
    Need done = 0;
    for (const auto &f : kFactFlag)
        if (now->flag(f.flag) || (f.is == IS_BURNT && now->flag(0x0EC)))
            done |= f.is;
    if (!(done & IS_FREEDOM))           /* its flag is the mermaids' alone, the shop is in the new town */
        done &= ~IS_LATER2;
    /* A grown shop sells on what is left of the older ones (kOlder in terra_shop.c). */
    if (done & IS_FREEDOM)
        done |= IS_LATER;
    if (done & IS_FREEDOM2)
        done |= IS_LATER2;
    for (const Fact &f : kFact)         /* towns that are there at once, with no flag for each thing */
        if (now->towns == TERRA_RANDO_TOWNS_FULL && f.towns == kFull && f.need == NEED_HUMANS && (have & NEED_HUMANS))
            done |= f.is;
    have |= done;
    have |= Facts(have, now->towns, [&](int door) { return ReachDoor(in, door); }, now->shuffled, gate_of);
    if (now->diligent)
        done = have;
    static std::map<Need, std::string> hints;
    hints.clear();
    auto hint = [&](Need fact, const char *town) {
        std::string &text = hints[fact];
        if (text.empty()) {
            /* A step that is a stage of its own, the fire in Nirlake say, has its steps below it. */
            std::function<std::string(Need, int)> steps = [&](Need is, int depth) {
                std::string out;
                for (const auto &step : kStep) {
                    if (step.is != is || now->flag(step.flag))
                        continue;
                    out += "\n" + std::string(2 * depth, ' ') + step.what;
                    for (const auto &f : kFactFlag)
                        if (f.stage && f.flag == step.flag && f.is != is && depth < 3)
                            out += steps(f.is, depth + 1);
                }
                return out;
            };
            const std::string todo = steps(fact, 1);
            text = town + (!todo.empty() ? ". Still to do:" + todo
                           : std::string(fact == IS_BURNT || fact == IS_NIRLAKE ? ". All done, it comes once Ark has left Nirlake" : ""));
        }
        return text.c_str();
    };
    auto tower = [&](int n) {
        return below && now->has(kBox) && now->has(kCrySpear) &&
               (now->open_towers || n == 1 || now->flag(0x0FF + 2 * (n - 1)));
    };
    bool armed = now->has(kCrySpear) || now->has(kAnyWeapon);
    for (int item = 0x80; item < 0xA0; item++)
        armed |= now->has(item);
    int count = 0;
    for (const Place &p : all) {
        if (count == max)
            break;
        TerraRandoCheck c = {kKindLetter[p.kind], p.key, TERRA_CHECK_SHUT, "", spots[&p - all.data()]};
        bool open = false;
        if (p.region == kRegionStart)
            open = below;
        else if (p.kind == kTower)
            open = tower(std::min(p.key, 5));
        else if (p.kind == kShopWare && p.region == kRegionUnder)
            open = tower(1);
        else if (p.region == kRegionUnder)
            open = tower(p.map < 263 ? 1 : p.map < 270 ? 2 : p.map < 277 ? 3 : p.map < 284 ? 4 : 5);
        else if (p.door)
            open = opened(p.door, p.inside);
        if (now->start >= 0 && now->start == s_mu_sea && MuChest(p))
            open = true;        /* a game that began on Mu: Ark stands at them */
        if (p.region == kRegionUnder && (p.need & ~have))
            open = false;
        if (p.kind == kShopWare) {
            const ListFact *list = slots[p.key - 1].list;
            for (const auto &a : kAlso)
                if (!open && a.at == list->at && opened(a.door, 0)) {
                    open = true;        /* it is sold there, and shown there */
                    c.room = a.door;
                    c.spot = DoorSpot(false, a.door);
                }
        }
        if (p.kind == kShopWare) {
            int n = 0;
            for (const auto &a : kSoldIn) {
                if (a.at != slots[p.key - 1].list->at || (a.fact & ~done) || n == TERRA_SOLD_IN ||
                    (a.door == 942 && (done & IS_BURNT) && !(done & IS_NIRLAKE)))
                    continue;
                c.sold[n].door = a.door;
                c.sold[n].spot = DoorSpot(false, a.door);
                c.sold[n++].open = opened(a.door, 0);
            }
        }
        bool later = false;
        for (const auto &f : kFactFlag) {
            if ((p.need & f.is & ~done) && f.town[0]) {
                later = true;
                c.hint = hint(f.is, f.town);
            }
            if (p.kind == kShopWare && (p.need & f.is) && f.stage)
                c.stage = f.town;
        }
        if (p.kind == kTower && p.key > 5 && !now->flag(0x109)) {
            later = true;
            c.hint = "Opens once tower 5 is cleared";
        }
        if (open && later)
            c.state = TERRA_CHECK_QUEST;
        else if (open)       /* Astarica without the goal is as the story has it */
            c.state = p.door == kAstarica && !now->stars ? TERRA_CHECK_UNSURE : TERRA_CHECK_OPEN;
        if (open && p.kind == kShopWare && slots[p.key - 1].list->at == 0xD084 && !now->flag(0x3D9)) {
            c.state = TERRA_CHECK_QUEST;
            c.hint = "Lumina grows once nothing is left in the Ra Tree";
        }
        for (const auto &q : kQuest) {
            if (q.kind != c.kind || q.key != c.key)
                continue;
            c.hint = q.hint;
            const int brings = q.door == kBridge ? kLogs4 : q.kind == 'r' && q.key == kFamilyRock ? kFlower : 0;
            if (brings && now->shuffled(brings))
                break;              /* a place like others, with what the seed has */
            if (opened(q.door, q.need))
                c.state = q.flag && !now->flag(q.flag) ? TERRA_CHECK_QUEST
                        : q.sure ? TERRA_CHECK_OPEN : TERRA_CHECK_UNSURE;
        }
        /* Dragoon Castle has no gate: the logic waits for the humans, its door does not. */
        if (c.state == TERRA_CHECK_SHUT && p.door == kDragoon && !(have & NEED_HUMANS) &&
            opened(p.door, p.inside & ~NEED_HUMANS)) {
            c.state = TERRA_CHECK_UNSURE;
            c.hint = "Reachable, but the logic counts on it only once the Humans are back";
        }
        if (!armed && c.state != TERRA_CHECK_SHUT && p.kind != kShopWare) {
            if (p.region == kRegionSurface && kFight.count({c.kind, c.key})) {
                c.state = TERRA_CHECK_SHUT;
                c.hint = "Behind a fight, and Ark has no weapon";
            } else if (c.state == TERRA_CHECK_OPEN &&
                       (p.region == kRegionUnder || (p.region == kRegionSurface && kEnemies.count(p.door) && !(p.kind == kGift && p.key == kGoblet)))) {
                c.state = TERRA_CHECK_RISKY;
                c.hint = "Check might need a weapon, but is reachable (Not considered in logic yet)";
            }
        }
        out[count++] = c;
    }
    *labtower = opened(kLabtower, 0);
    return count;
}

/* Everything the maps have standing around: script, map and tile. Some have no tile:
 * -1, or where their script waits for Ark (COP 0C 7F and a box of tiles). */
struct Actor { int script, map, x, y; };

/* Reads the lists of objects of all maps, the format is in tools/re/script.py. */
static std::vector<Actor> Actors()
{
    std::vector<Actor> out;
    for (int m = 0; m < kExitMaps; m++)
        for (int table : {0x828000, 0x838000}) {
            const int ptr = W(table + 2 * m);
            if (!ptr)
                continue;
            std::set<int> seen;
            std::vector<int> work = {(table & 0xFF0000) | (ptr + 2)};
            for (size_t i = 0; i < work.size(); i++) {
                int a = work[i];
                if (!seen.insert(a).second)
                    continue;
                for (int step = 0; step < 400; step++) {    /* as in Rocks() */
                    const int t = B(a);
                    if (t == 0xFA) {
                        int n = 2;
                        while (n < 32 && (W(a - 1 + n) & 0x7000))
                            n += 2;
                        work.push_back((a & 0xFF0000) | W(a + 1 + n));
                        a += 3 + n;
                    } else if (t == 0xFE || t == 0xFB) {
                        if (t == 0xFE && B(a + 4) >= 0x80) {
                            const int script = (W(a + 2) | B(a + 4) << 16) | 0xC00000;
                            Actor actor = {script, m, -1, -1};
                            for (int i = script; i < script + 0x18; i++)
                                if (B(i) == 0x02 && B(i + 1) == 0x0C && B(i + 2) == 0x7F) {
                                    actor.x = B(i + 3);
                                    actor.y = B(i + 4);
                                    break;
                                }
                            out.push_back(actor);
                        }
                        a += 5;
                    } else if (t == 0xFD || t < 0x80) {
                        out.push_back({(W(a + 4) | B(a + 6) << 16) | 0xC00000, m, B(a + 1), B(a + 2)});
                        a += t == 0xFD ? 7 : (B(a + 3) & 0xC0) == 0xC0 ? 16 : 10;
                    } else if (t == 0xFC) {
                        a++;
                    } else {
                        break;
                    }
                }
            }
        }
    return out;
}

extern "C" bool TerraRandoRoomOf(char kind, int key, int n, int *map, int *x, int *y)
{
    struct Room { int map, x, y; };
    static std::map<std::pair<char, int>, std::vector<Room>> rooms;
    if (rooms.empty() && !s_rom.empty()) {
        for (const Chest &c : Chests())
            if (c.flag)
                rooms[{'c', c.flag}].push_back({c.map, c.x, c.y});
        for (const Rock &r : Rocks(true))
            rooms[{'r', r.n}].push_back({r.map, r.x, r.y});
        for (const auto &c : kSealedChest)
            rooms[{'c', c.flag}].push_back({kSealedRoom, c.x, c.y});
        /* where the scenes at the top begin */
        const Room top[] = {{261, 31, 20}, {268, 24, 15}, {275, 23, 9}, {282, 23, 33}, {291, 8, 12}};
        for (int t = 1; t <= 5; t++)
            rooms[{'t', t}].push_back(top[t - 1]);
        /* the bosses, see terra_revive.h, and the wind */
        const Room deed[] = {{320, 8, 4}, {333, 15, 24}, {81, 8, 6}, {368, 7, 8}, {395, 8, 4}};
        for (int e = 1; e <= 5; e++)
            rooms[{'e', e}].push_back(deed[e - 1]);
        rooms[{'r', 0x5E}].push_back({189, -1, -1});     /* the castle as the eating contest */
        for (const Slot &s : Slots())
            for (int a = 0x99CE26; W(a) < 0x8000; a += 9)
                if (W(a + 4) == s.list->at)
                    rooms[{'s', s.n}].push_back({W(a), B(a + 6), B(a + 7)});
        /* A gift is in the script of the one who gives it: the last that begins before it. */
        std::vector<Actor> actors = Actors();
        std::stable_sort(actors.begin(), actors.end(), [](const Actor &a, const Actor &b) { return a.script < b.script; });
        for (int i = 0; i < kPlaceNames; i++) {
            const TerraPlaceName &p = kPlaceName[i];
            if (p.kind != 'g')
                continue;
            auto last = std::upper_bound(actors.begin(), actors.end(), p.key,
                                         [](int site, const Actor &a) { return site < a.script; });
            if (last == actors.begin() || p.key - (last - 1)->script > 0x200)
                continue;
            for (const int script = (last - 1)->script; last != actors.begin() && (last - 1)->script == script; --last)
                rooms[{'g', p.key}].push_back({(last - 1)->map, (last - 1)->x, (last - 1)->y});
        }
    }
    const auto at = rooms.find({kind, key});
    if (at == rooms.end() || n < 0 || n >= (int)at->second.size())
        return false;
    const Room &room = at->second[n];
    *map = room.map;
    *x = room.x;
    *y = room.y;
    return true;
}

extern "C" int TerraRandoExits(int map, TerraRandoExit *out, int max)
{
    if (s_rom.empty() || map < 0 || map >= kExitMaps)
        return 0;
    int n = 0, door = -1;
    const Exit *was = nullptr;
    const std::vector<Exit> all = Exits(map);
    for (const Exit &e : all) {
        /* the next one of the same door, or another */
        if (!was || e.flag < 0 || was->flag <= 0 || e.x != was->x || e.y != was->y || e.w != was->w || e.h != was->h)
            door++;
        was = &e;
        if (n < max)
            out[n] = {door, e.x, e.y, e.w, e.h, e.dest, e.ax, e.ay, e.flag, e.inverse, (uint32_t)e.at};
        n++;
    }
    return n;
}

extern "C" int TerraRandoRockIn(int map)
{
    static std::map<int, int> rock;
    if (rock.empty() && !s_rom.empty())
        for (const Rock &r : Rocks(true))
            rock.emplace(r.map, r.n);
    const auto at = rock.find(map);
    return at == rock.end() ? -1 : at->second;
}

extern "C" void TerraRandoWorld(int version)
{
    if (version == s_world_version)
        return;
    s_world_version = version;
    if (!s_world.tile.empty())
        FindContinents();
}

extern "C" void TerraRandoContinents(uint8_t *mask)
{
    if (s_world.continent.empty())
        std::memset(mask, 0, 0x10000);
    else
        std::memcpy(mask, s_world.continent.data(), 0x10000);
}

extern "C" uint32_t TerraRandoSeedId(const TerraRandoSettings *settings, const char *seed)
{
    TerraRandoSettings s = *settings;
    TerraRandoNormalize(&s);
    const uint64_t h = Hash(SeedKey(s, seed));
    const uint32_t id = (uint32_t)(h ^ (h >> 32));
    return id ? id : 1;
}

/* Settings and name -> key -> start (MakeSetup) -> places filled (Fill), again with another
 * order if it did not work out -> prices, levels -> the two files. Every step draws from a random
 * row of its own, named after what it is for, so a change in one does not move the others. */
extern "C" bool TerraRandoGenerate(const TerraRandoSettings *settings, const char *seed,
                                   const char *seed_path, const char *spoiler_path, char *error,
                                   size_t error_size)
{
    if (s_rom.empty()) {
        std::snprintf(error, error_size, "not the ROM this randomizer knows");
        return false;
    }
    /* A new seed has today's world; whatever was in play gets its own back. */
    struct Keep {
        int was = s_world_version;
        Keep() { TerraRandoWorld(kWorldNow); }
        ~Keep() { TerraRandoWorld(was); }
    } keep;
    TerraRandoSettings s = *settings;
    TerraRandoNormalize(&s);
    const std::string key = SeedKey(s, seed);
    const std::vector<Slot> slots = Stock(s, key);
    const std::vector<Place> empty = Places(s, slots, key);
    /* A start by chance: enough to do right there, or the portal next to it. On
     * Freedom's side of the bridge that is Gumin Forest alone, but the humans open
     * the towns there, and with the logs it goes on over the bridge. */
    const int kLeast = 3, kLeastEast = 2;
    const Setup setup = MakeSetup(s, key, [&](const Start &start) {
        if (!s.shuffle_revivals)
            return s.portal_near_start || HasCoast(start, s.greenland_jetty, false);
        if (!HasCoast(start, s.greenland_jetty, true, s.shuffle_quest_items))     /* no way to everything else */
            return false;
        Setup su = {s, &start, {}, {}, -1, false};
        if (start.region)
            su.up.push_back(kOurs | start.region);
        if (&start == &s_mu)
            ToMu(&su);
        if (s.start_with_spear)
            su.have.push_back(kCrySpear);
        if (s.start_with_box)
            su.have.push_back(kBox);
        const bool east = s.shuffle_quest_items && start.out_map == kOverworld && start.region == 4 &&
                          Reach(Outside(start), 1u << 4, false)[kBankEast];
        return s.portal_near_start || FreePlaces(empty, su) >= (east ? kLeastEast : kLeast);
    });
    Setup su = setup;
    std::vector<Place> places = empty;
    Map map(setup);
    /* An unlucky order can run out of places; then once more from scratch. A
     * start that was chosen may be too poor for that: then the ship is there
     * from the beginning, after that one continent after the other. */
    const int kTries = 40, kHelp = 6;
    bool filled = false;
    if (!su.Above() || su.voyage || su.portal >= 0)
        for (int n = 0; n < kTries * kHelp && !filled; n++) {
            su = setup;
            places = empty;
            if (su.voyage && s.shuffle_revivals) {
                if (n >= kTries && !su.Has(kShip))
                    su.have.push_back(kShip);
                int more = n / kTries - 1;
                for (int c : {2, 4, 1, 3, 5})
                    if (!su.Has(kOurs | c) && more-- > 0)
                        su.up.push_back(kOurs | c);
            }
            filled = Fill(&places, &su, &map, n ? key + Format("|%d", n) : key) &&
                     ((!s.ring_magirocks && !s.shuffle_revivals) || Winnable(places, su, &map));
        }
    if (!filled) {
        std::snprintf(error, error_size, su.Above() && s.shuffle_revivals && !HasCoast(*su.start, s.greenland_jetty, true, s.shuffle_quest_items)
                                             ? "this start is cut off from the sea, choose another or turn Revivals off"
                      : std::any_of(places.begin(), places.end(), [](const Place &p) { return p.excluded; })
                          ? "too many checks are excluded for these settings"
                          : "these settings leave no room for an item");
        return false;
    }
    Cheapen(&places, s);
    if (s.scale_enemies == TERRA_SCALE_SEED)
        SetLevels(&su, key, s.shuffle_revivals && Winnable(places, su, &map));
    const char *failed = nullptr;
    if (seed_path && !SaveText(seed_path, SeedText(places, slots, su, seed)))
        failed = seed_path;
    else if (spoiler_path && !SaveText(spoiler_path, SpoilerText(places, su, seed)))
        failed = spoiler_path;
    if (failed) {
        std::snprintf(error, error_size, "cannot write %s", failed);
        return false;
    }
    return true;
}
