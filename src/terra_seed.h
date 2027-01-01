#ifndef TERRA_SEED_H
#define TERRA_SEED_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "types.h"

/*
 * Randomizer seed file: one entry per line, hex numbers, '#' starts a
 * comment, unknown keywords are ignored.
 *
 *   chest <flag> <item>     chest with that chest flag gives <item>
 *   gift  <site> <item>     script item give (COP 54 / COP 60) at ROM
 *                           address <site> (the COP byte, $C0-$FF bank form)
 *   tower <n> <item>        what the top of tower n (1-5) gives instead of
 *                           reviving its continent (terra_tower.h); 6 and 7 are
 *                           the rooms that raise Mu and Polynesia
 *
 *   event <n> <item>        what reviving plants, birds, wind, animals or
 *                           humans (1-5) gives (terra_revive.h)
 *                           6 Rich for the painting, 7 and 8 Stoma for the meat
 *                           and the sardines (terra_town.h)
 *   gate <map> <n>          the overworld's entrances to this map are shut
 *                           until n is revived
 *
 *   start <map> <x> <y> <dir> <b490> <map> <x> <y>
 *                           a new game begins there instead of in Ark's bed:
 *                           arrival as an exit gives it, then the place on
 *                           the world map outside (terra_story.h)
 *   have  <item>            in the inventory from the start
 *   rock  <n> <item>        what Magirock crystal n gives (terra_rock.h)
 *   ware  <address> <item> <price> <limit>
 *                           what a shop sells (terra_shop.h)
 *   shop  <n> <item> <gems> <Magirocks>
 *                           the nth ware of all lists is a place, sold once
 *   gone  <n>               it is not for sale
 *   rings free              rings and pins that are no places cost no Magirocks
 *   portal <x> <y>          where the portal comes out on the overworld
 *                           (tile); default: the cave in South America
 *   dock <x> <y> <north>    a jetty for the ship at this overworld tile; the
 *                           ship lies south of it, or north (1)
 *
 *   scale <mode>            enemies by Ark's level: 1 down, 2 both ways; 3 by area
 *                           (terra_scale.h)
 *   level <area> <from> <to>
 *                           with "scale 3": the levels of the enemies there
 *
 *   stars <n>               the goal: so many Starstones open the airship
 *                           (terra_star.h)
 *
 *   rocks all               once Ark has the RocSpear, every weapon breaks its rocks, and
 *                           a progressive weapon never is the RocSpear (terra_gear.h)
 *   rocks strong            older seeds: what is better than the RocSpear breaks them, too,
 *                           with or without it; it is one of the progressive ones
 *
 *   bombs <mode>            the Time Bombs for the airship are items of the seed:
 *                           1 all seven in one place, 2 each on its own
 *
 *   town vote               Loire is as large as it gets once the election is over
 *   town full               all towns are once the humans are back
 *
 *   skip dryvale            enough Starstones in the pack open the airship,
 *                           nobody holds them up
 *   skip airfields          none is there before the Airfield Plans are found
 *   skip intro              no chapter card and no talk with Elle at the start
 *   skip towers             every tower is open, not one after the other
 *   skip avalanche           the one in Eklemata waits until the Sharp Claws are found
 *   skip crysta             open the start of the game, and no remarks on rooms
 *                           Ark sees for the first time (terra_story.h)
 *   world <n>               how the land is split into continents: 2 is today's, without
 *                           the line it is the older one (terra_rando.h)
 *   exclude <kind> <key>    the player excluded this place (terra_places.h; a shop
 *                           by its first ware): it holds a filler, no tracker
 *                           shows it and nothing waits for it
 *   text <address> <string> changed dialog (terra_story.h); no '#' comment
 *                           on this line
 *
 * Items as the chest lists hold them: $00-$BF inventory items, $8000 + BCD
 * gems ($8500 = 500 gems). Randomizer-only: $4001-$4005 is the continent
 * tower n revives in the vanilla game (1 Eurasia, 2 South America,
 * 3 Africa, 4 North America, 5 Australia), $4006 Mu, $4007 Polynesia; $4010 is the portal between the
 * Underworld and the overworld (terra_tower.h); $4011 is the box, i.e. the
 * game's menu on SELECT (terra_story.h); $4012 is the ship (terra_tower.h);
 * $4014 are seven Time Bombs (terra_star.h); $4015 and $4016 four and five logs (terra_bridge.h); $4020 is a Magirock; $4031-$4035 are the plants, birds, wind, animals and
 * humans (terra_revive.h); $4021 and $4022 are the next better weapon and armor
 * (terra_gear.h). Gifts cannot hold money.
 *
 * The files are made by src/terra_rando.cpp and lie in seeds/, named after the
 * seed's number; each save knows its own (src/terra_newgame.h). Without a
 * seed everything here is empty and the game is the vanilla one. The dev
 * switch TERRA_SEED=<file> loads one file for every game instead.
 */

#define TERRA_SEED_DIR "seeds"
/* Where the statistics and the skipped checks of a seed go: TERRA_SEED_DIR, but while a
 * test is loaded (terra_testplan.h) somewhere else. NULL = TERRA_SEED_DIR again. */
void TerraSeedSetRunDir(const char *dir);
/* That folder, without a slash at the end. */
const char *TerraSeedRunDir(void);

/* First call reads TERRA_SEED and TERRA_CHEST_LOG; later calls do nothing. */
void TerraSeedLoad(void);
/* Reads the seed file again, after it was edited. */
void TerraSeedReload(void);
/* TERRA_SEED is set: the saves' own seeds do not count. */
bool TerraSeedFixed(void);
/* Loads seeds/<id>.txt, 0: no seed. False if there is no such file. The
 * caller patches the ROM anew (TerraStoryInit and so on). */
bool TerraSeedSelect(uint32 id);
/* Of the seed chosen last, also if its file is missing; 0: none. */
uint32 TerraSeedId(void);
/* seeds/<id>.txt; whether the file is there is not looked at. */
void TerraSeedPathOf(uint32 id, char *out, size_t size);
/* So many lines of it could not be read and count for nothing: the file is damaged, or
 * from a newer version. Each is named on stderr. */
int TerraSeedBadLines(void);
/* A seed file is loaded. */
bool TerraSeedActive(void);
/* The file of the seed that is loaded, "" without one. */
const char *TerraSeedPath(void);
/* Name from the "# seed <name>" header line, "" if there is none. */
const char *TerraSeedName(void);
/* Its code (terra_rando.h), "" for seeds from before there were any. */
const char *TerraSeedCode(void);

#define TERRA_ITEM_CONTINENT 0x4000u   /* | 1-5, 6 Mu, 7 Polynesia */
#define TERRA_ITEM_PORTAL    0x4010u
#define TERRA_ITEM_BOX       0x4011u
#define TERRA_ITEM_SHIP      0x4012u
#define TERRA_ITEM_PLANE     0x4013u
#define TERRA_ITEM_BOMBS     0x4014u
#define TERRA_ITEM_LOGS4     0x4015u   /* for the bridge (terra_bridge.h) */
#define TERRA_ITEM_LOGS5     0x4016u
#define TERRA_ITEM_MAGIROCK  0x4020u
#define TERRA_ITEM_WEAPON    0x4021u   /* TerraGearNext says which one that is now */
#define TERRA_ITEM_ARMOR     0x4022u
#define TERRA_ITEM_REVIVAL   0x4030u   /* | 1-5 */
/* Randomizer-only items: the game never sees them. */
#define TERRA_ITEM_IS_OURS(i) (((i) & 0xC000u) == 0x4000u)
#define TERRA_ITEM_GEMS      0x8000u   /* | BCD amount */

/* What the seed has in the chest with this flag. Like all of its kind below: false, and *item
 * as it was, if the seed says nothing about the place. */
bool TerraSeedChest(uint16 flag, uint16 *item);
/* Tower n = 1-5, the rooms of Mu and Polynesia 6 and 7; the count is of the towers. */
#define TERRA_TOWERS 7
/* What tower n gives. */
bool TerraSeedTower(int n, uint16 *item);
/* How many of the towers 1-5 the seed changes. */
int TerraSeedTowerCount(void);
#define TERRA_EVENTS 8
/* What event n of TERRA_EVENTS gives. */
bool TerraSeedEvent(int n, uint16 *item);
/* How many "event" lines there are. */
int TerraSeedEventCount(void);
/* What must be revived before the overworld leads to map: bit n = deed n (1-5). */
unsigned TerraSeedGate(int map);
/* How many "gate" lines there are. */
int TerraSeedGateCount(void);
/* Starstones the goal wants, 1-5; 0: the airship stays shut. */
int TerraSeedStars(void);
/* Time Bombs: 0 Ark gets them in the airship, 1 and 2 as the "bombs" line. */
int TerraSeedBombs(void);
enum { TERRA_TOWNS_QUESTS, TERRA_TOWNS_VOTE, TERRA_TOWNS_FULL };
/* TERRA_TOWNS_..., the "town" line. */
int TerraSeedTowns(void);
/* How the land is split into continents (TerraRandoWorld); 0: as before the "world" line. */
int TerraSeedWorld(void);
/* "skip dryvale". */
bool TerraSeedSkipDryvale(void);
/* "skip airfields". */
bool TerraSeedAirfieldsWait(void);
/* Eklemata: no avalanche without the Sharp Claws, terra_cliff.c. Seeds from before may have
 * them behind it. */
bool TerraSeedAvalancheWaits(void);
enum { TERRA_ROCKS_VANILLA, TERRA_ROCKS_STRONG, TERRA_ROCKS_ALL };
/* TERRA_ROCKS_..., the "rocks" line. */
int TerraSeedRocks(void);
/* Places of the seed: all of them, and the nth one that a script gives
 * (its address, 0 past the end). */
int TerraSeedPlaceCount(void);      /* without the excluded ones */
bool TerraSeedExcluded(char kind, int key);
/* n: 0 on; as TerraSeedGift wants it. */
uint32 TerraSeedGiftSite(int n);

typedef enum TerraPlaceKind {
    TERRA_PLACE_NONE, TERRA_PLACE_CHEST, TERRA_PLACE_TOWER, TERRA_PLACE_ROCK, TERRA_PLACE_EVENT,
    TERRA_PLACE_SHOP, TERRA_PLACE_GIFT
} TerraPlaceKind;
/* Where the seed puts item; *key is the chest flag, tower, crystal, event,
 * shop or gift. */
TerraPlaceKind TerraSeedPlacedAt(uint16 item, int *key);
/* "skip crysta". */
bool TerraSeedSkipCrysta(void);
/* "skip intro". */
bool TerraSeedSkipIntro(void);
/* "skip towers". */
bool TerraSeedSkipTowers(void);
/* TERRA_SCALE_... */
int TerraSeedScale(void);
/* The levels of an area of kPlaceName, with TERRA_SCALE_SEED; false: it has none. */
bool TerraSeedLevels(const char *area, int *from, int *to);

typedef struct TerraStart {
    int map, x, y, dir, b490;   /* arrival */
    int out_map, out_x, out_y;  /* outside, on map 2 or 3 */
} TerraStart;
/* NULL if the seed starts in Crysta as usual. */
const TerraStart *TerraSeedStart(void);
#define TERRA_MAX_HAVE 16
/* How many "have" lines there are. */
int TerraSeedHaveCount(void);
/* The item of the ith, from 0 on. */
uint16 TerraSeedHave(int i);
/* The seed has a "have" line for item. */
bool TerraSeedHas(uint16 item);
/* What Magirock crystal n gives. */
bool TerraSeedRock(int n, uint16 *item);
/* False if the seed leaves the portal's way out where it is. */
bool TerraSeedPortal(int *tile_x, int *tile_y);

typedef struct TerraDock {
    int x, y;
    bool north;
} TerraDock;
#define TERRA_MAX_DOCKS 40
/* How many jetties the seed builds. */
int TerraSeedDockCount(void);
/* All of them, one behind the other. */
const TerraDock *TerraSeedDocks(void);
/* One of them is Greenland's, wherever older seeds have it. */
bool TerraSeedGreenlandJetty(void);

typedef struct TerraWare {
    uint32_t addr;
    int item, price, limit;
} TerraWare;
#define TERRA_MAX_WARES 320
/* How many "ware" lines there are. */
int TerraSeedWareCount(void);
/* The ith of them, from 0 on. */
const TerraWare *TerraSeedWare(int i);

/* Shop place n = 1 to TERRA_MAX_SHOPS - 1: the nth ware of all lists as they lie
 * in the ROM ($99:D04D on). Its price: gems (BCD) and Magirocks. */
#define TERRA_MAX_SHOPS  300
typedef struct TerraShopPlace {
    uint16 item;
    int price, rocks;
} TerraShopPlace;
/* NULL: that ware is no place of the seed. */
const TerraShopPlace *TerraSeedShop(int n);
/* How many places of the seed are wares. */
int TerraSeedShopCount(void);
/* "gone n": it is not for sale. */
bool TerraSeedWareGone(int n);
/* "rings free". */
bool TerraSeedRingsFree(void);
#define TERRA_MAX_TEXTS 64
/* How many "text" lines there are. */
int TerraSeedTextCount(void);
/* The ith of them, from 0 on, and where it goes. i is not checked. */
const char *TerraSeedText(int i, uint32_t *addr);
/* What the COP at site gives. */
bool TerraSeedGift(uint32 site, uint16 *item);
/* How many "chest" lines there are. */
int TerraSeedChestCount(void);
/* How many gifts the seed changes. */
int TerraSeedGiftCount(void);

/* Shared item log (chest_log.txt): on with TERRA_CHEST_LOG or from the menu. */
FILE *TerraItemLog(void);
/* chest_log.txt: on goes on at its end. */
void TerraItemLogSetEnabled(bool on);

#endif
