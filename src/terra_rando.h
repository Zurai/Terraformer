#ifndef TERRA_RANDO_H
#define TERRA_RANDO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "terra_places.h"

/*
 * The randomizer itself: makes a seed file (format: src/terra_seed.h) and its
 * spoiler log from settings and a seed name. Knows nothing of the running
 * game: everything comes from the ROM it is given, so the same code also runs
 * as a command line tool (tools/rando/cli.cpp). The independent check of what
 * it makes is tools/rando/verify.py.
 *
 * The same seed name, settings and TERRA_RANDO_VERSION give the same seed on
 * every computer.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* The number of the build branch (CLAUDE.md), raised when one is opened: in a new
 * release the same seed name may give another result than before. */
#define TERRA_RANDO_VERSION 25

enum { TERRA_PRICES_RANDOM, TERRA_PRICES_FAIR, TERRA_PRICES_ORIGINAL };
enum { TERRA_BOMBS_OFF, TERRA_BOMBS_TOGETHER, TERRA_BOMBS_SINGLE };

typedef struct TerraRandoSettings {
    char start[16];         /* off, underworld, all, or an id: 190, o190 */
    bool start_with_spear, start_with_box, start_with_portal;
    bool portal_near_start; /* overworld start: the portal's cave stands near it */
    int start_continents;   /* 0-5 */
    int start_gems;         /* 0-7999 */
    bool shuffle_world;     /* towers, continents, portal, box */
    bool greenland_jetty;   /* the ship lands in Greenland; off: only the gull goes there */
    bool shuffle_revivals;  /* plants, birds, wind, animals, humans (terra_revive.h) */
    bool shuffle_key_items; /* kKeyItem: Giant Leaves, Holy Seal, ... */
    bool shuffle_quest_items;   /* Mushroom, Red Scarf, Portrait: for their quests */
    bool progressive_weapons, progressive_armor;    /* each is the next better one (terra_gear.h) */
    bool strong_weapons;    /* once Ark has the RocSpear, every weapon breaks its rocks */
    int starstones;         /* 0-5: so many open the airship (terra_star.h); 0: no goal */
    bool skip_dryvale;      /* having them is enough, nobody holds them up */
    int time_bombs;         /* TERRA_BOMBS_...: the seven for the airship are items */
    bool shuffle_gifts, shuffle_magirocks;
    bool growth_checks;     /* places that only a grown town has; off: they are none of the seed */
    bool town_quest_items;  /* what people in towns hand out and want (terra_town.h) */
    bool airfields_need_plans;  /* no airfield before the Airfield Plans are found */
    bool towns_fully_grown; /* they are as soon as the humans are back */
    bool loire_needs_vote;  /* Loire is at its largest right after the election */
    bool shopsanity;        /* every weapon and armor for sale is a place of the seed */
    bool shop_rings;        /* and every ring and pin */
    bool ring_magirocks;    /* those cost Magirocks, too */
    bool rings_without_gems;    /* and no gems then */
    int shop_prices;        /* TERRA_PRICES_...: 10-5000, 100-1000, as the ware that was there */
    bool open_towers, skip_scenes;
    int scale_enemies;      /* TERRA_SCALE_... (terra_scale.h) */
    /* By the line in kPlaceName: this check holds only a filler (S.Bulb, P. Cure, a
     * few gems). The wares of a shop go together. "excluded_checks" in files: kind
     * and key with commas between them, a shop by its first ware, or "none". What
     * a seed has no place for then: money, Bulbs, Magirocks, rings, potions, gear,
     * in this order. */
    bool excluded[TERRA_PLACES_MAX];
} TerraRandoSettings;

/* rom: the 4 MB of the EU ROM, unpatched; it is copied. map_name gives the
 * names for the spoiler log. False if the ROM is not the one expected. */
bool TerraRandoInit(const uint8_t *rom, size_t size, const char *(*map_name)(int map));

/* The settings of a new installation. */
void TerraRandoDefaults(TerraRandoSettings *s);
/* Settings by name, as they stand in seed files and randomizer.ini. */
int TerraRandoSettingCount(void);
/* i: 0 to TerraRandoSettingCount() - 1. */
const char *TerraRandoSettingName(int i);
/* Room for every value. */
#define TERRA_RANDO_VALUE 2560
/* The value as text, which TerraRandoSettingSet reads again. */
void TerraRandoSettingGet(const TerraRandoSettings *s, int i, char *out, size_t size);
/* False for an unknown name or a value that does not fit. Before TerraRandoInit the starts are not known yet: then any well-formed id is taken, and
 * TerraRandoCheckStart has to follow. */
bool TerraRandoSettingSet(TerraRandoSettings *s, const char *name, const char *value);
/* After TerraRandoInit: a start that does not exist becomes the default. */
void TerraRandoCheckStart(TerraRandoSettings *s);
/* Settings that exclude each other: what the generator will really use. */
void TerraRandoNormalize(TerraRandoSettings *s);

/*
 * The code of a seed: "TF-" and groups of five of 0-9 A-Z without I L O U. It holds
 * TERRA_RANDO_VERSION, the number of the seed and all the settings, so it alone gives
 * the same game on every computer. Every excluded check makes it longer. The
 * last two characters are a check of the others.
 */
#define TERRA_CODE_SIZE   256       /* room for every code */
#define TERRA_NUMBER_SIZE 16
enum { TERRA_CODE_OK, TERRA_CODE_BAD, TERRA_CODE_VERSION };

/* The number behind the name of a seed; a number stays what it is. Seeds that are to have
 * a code are generated with this as their name. */
void TerraRandoNumber(const char *name, char out[TERRA_NUMBER_SIZE]);
/* False (and "") if seed is no such number. */
bool TerraRandoCode(const TerraRandoSettings *s, const char *seed, char out[TERRA_CODE_SIZE]);
/* TERRA_CODE_VERSION: a good code of another version, only *version is set. Case, blanks
 * and dashes do not matter. */
int TerraRandoCodeRead(const char *code, TerraRandoSettings *s, char seed[TERRA_NUMBER_SIZE], int *version);

/* Which lines of kPlaceName can be checks with these settings. */
void TerraRandoInGame(const TerraRandoSettings *s, bool in[TERRA_PLACES_MAX]);

/* Every place a game can begin, for the menu. */
int TerraRandoStartCount(void);
/* i: 0 to TerraRandoStartCount() - 1. "190": inside map 190, "o190": outside of it. */
const char *TerraRandoStartId(int i);
/* What the menu calls it. */
const char *TerraRandoStartLabel(int i);

/* ---- for the location tracker (terra_checks.h) ---- */

enum {
    TERRA_CHECK_SHUT,       /* something is missing */
    TERRA_CHECK_OPEN,       /* Ark gets there */
    TERRA_CHECK_QUEST,      /* Ark gets there, but must do something first: hint */
    TERRA_CHECK_UNSURE,     /* should work, but was never proven: hint */
    TERRA_CHECK_RISKY,      /* Ark gets there, but without a weapon; the logic does not ask for it: hint */
};

/* How towns grow, as TERRA_TOWNS_... in terra_seed.h. */
enum { TERRA_RANDO_TOWNS_QUESTS, TERRA_RANDO_TOWNS_VOTE, TERRA_RANDO_TOWNS_FULL };

typedef struct TerraRandoNow {
    bool (*has)(int item);  /* found, or from the start; items as in seed files */
    bool (*flag)(int flag); /* of the game */
    int start;              /* y << 8 | x on the overworld where the game began; -1: below */
    int portal;             /* the same for the portal's cave, -1: where it always was */
    bool open_towers, stars;
    int towns;              /* TERRA_RANDO_TOWNS_... */
    bool (*shuffled)(int item);     /* quest items: one of the seed, not where the game has it */
    bool diligent;          /* for tests: what Ark can do for the towns he has done */
    unsigned (*gate)(int map);      /* the seed's gates, bit n for revival n; ~0u or NULL: the generator's */
    bool airfields_wait;    /* they are there only with the Airfield Plans */
    bool jetty;             /* the ship lands in Greenland */
} TerraRandoNow;

#define TERRA_SOLD_IN 4

typedef struct TerraRandoCheck {
    char kind;              /* as in terra_places.h */
    int key;
    int state;              /* TERRA_CHECK_... */
    const char *hint;       /* "" if there is none */
    int spot;               /* its entrance on the world map, TERRA_SPOT; -1: unknown */
    const char *stage;      /* wares: the town as it has to be for them, NULL: as it is at first */
    int room;               /* wares: the map of another town that sells them, as theirs is out of reach; else 0 */
    /* Wares that several towns sell: all of these towns as they are now, door 0: no more. */
    struct { int door, spot; bool open; } sold[TERRA_SOLD_IN];
} TerraRandoCheck;

/* A tile of a world map: 256 x 256 of them above, 64 x 64 in the Underworld. */
#define TERRA_SPOT(below, x, y) ((below) << 16 | (y) << 8 | (x))
#define TERRA_SPOT_BELOW(spot)  ((spot) >> 16)
#define TERRA_SPOT_X(spot)      ((spot) & 255)
#define TERRA_SPOT_Y(spot)      ((spot) >> 8 & 255)

/* Every place a seed can have, with what the logic says about it now; -> how
 * many. *labtower: the way to the airship is free. */
int TerraRandoChecks(const TerraRandoNow *now, TerraRandoCheck *out, int max, bool *labtower);

/* The n-th map this place is on (a town has others once it has grown), and the tile
 * there, -1: somewhere in the room. A gift is where the one stands who gives it. False:
 * there are no more, or it is not known. */
bool TerraRandoRoomOf(char kind, int key, int n, int *map, int *x, int *y);

/* The exits of a map as the ROM has them, without what the randomizer changes. One door can lead to several maps: the
 * first with its flag set (inverse: not set) counts, flag <= 0 always. */
typedef struct TerraRandoExit {
    int door;                       /* the same for all of one door */
    int x, y, w, h;                 /* tiles */
    int dest, ax, ay;               /* where Ark comes out, pixels */
    int flag;
    bool inverse;
    uint32_t at;                    /* its entry in the ROM; flag -1: 12 bytes, else 10 */
} TerraRandoExit;
/* -> how many there are, also when they are more than max. */
int TerraRandoExits(int map, TerraRandoExit *out, int max);

/* Number of the Magirock crystal that stands in this map, -1: none. */
int TerraRandoRockIn(int map);

/* Continent 0-5 of every overworld tile, 256 x 256 (src/terra_world.c). */
void TerraRandoContinents(uint8_t *mask);
/* Which split of the land into continents: a seed file's "world" line, 0 if it has none. */
void TerraRandoWorld(int version);

/* The number a seed is known by: seeds/<id>.txt, and in the save. Never 0. */
uint32_t TerraRandoSeedId(const TerraRandoSettings *s, const char *seed);
/* Writes both files; a path that is NULL leaves its file out. False: error holds why. */
bool TerraRandoGenerate(const TerraRandoSettings *s, const char *seed, const char *seed_path,
                        const char *spoiler_path, char *error, size_t error_size);

#ifdef __cplusplus
}
#endif

#endif
