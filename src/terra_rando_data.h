#ifndef TERRA_RANDO_DATA_H
#define TERRA_RANDO_DATA_H

/*
 * Numbers that more than one part of the seed generator knows (terra_rando_internal.h): items,
 * maps, the bits of what a place needs, and the tables of whoever gives something. What only
 * one part needs stands there.
 */

#include "terra_rando.h"

#include <cstdint>
#include <map>

namespace rando {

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

/* The two chests terra_story.c adds in map 33, with what the scene they
 * replace gives. */
const int kSealedRoom = 33;
const struct { int flag, x, y, item; } kSealedChest[] = {
    {0x0F8, 7, 12, kBox}, {0x0F9, 9, 12, kCrySpear},
};

/* ---- what brings life back ---- */

const char *const kRevived[6] = {"", "Plants", "Birds", "Wind", "Animals", "Humans"};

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

/* Maps whose entrances stay shut until this is revived; terra_rando_logic.cpp. */
extern const std::map<int, Need> kGate;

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

/* Mu, which only the story raises: a start by chance may be there, never one
 * that is chosen. Such a seed has Mu from the beginning, and the ship lies in
 * one of its two chests, else Ark could not leave the island. */
const int kMuMap = 717;
const int kMuChest[] = {0x0EA, 0x0EB};

} // namespace rando

#endif
