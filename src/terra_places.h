#ifndef TERRA_PLACES_H
#define TERRA_PLACES_H

#include <stdbool.h>
#include <stddef.h>

/*
 * What the places of a seed are called: area and spot. The one list for the
 * location tracker, the menu that excludes checks (terra_checklist.h) and the
 * spoiler log. The order is that of the tracker.
 *
 * The player can rename them while playing. What was changed stands in
 * check_names.txt beside the program, one line each:
 *   <kind><key><TAB><name><TAB><area - name as it was, only to read>
 * tools/rando/names.py takes these names over into terra_places.c.
 *
 * The wares of a shop have one name together, that of the shop, and are one entry
 * under the key of its first ware.
 */

#define TERRA_PLACES_MAX   600      /* there are fewer */
#define TERRA_PLACE_TITLE  64       /* room for a name that the player gives */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TerraPlaceName {
    char kind;              /* chest, rock, gift, event, tower, shop: the first letter */
    int key;                /* as in the seed file */
    const char *area, *name;    /* name: as it is now; "Magic shop, ware 3" */
} TerraPlaceName;

extern const TerraPlaceName *const kPlaceName;
extern const int kPlaceNames;

/* The area this map belongs to, "" if it has no name. */
const char *TerraPlaceAreaOf(int map);
/* The same for the overworld: continent 1-5, 0 = Antarctica and the sea; x, y: the tile. */
const char *TerraPlaceWilds(int continent, int x, int y);

/* Areas with enemies whose level a seed can set ("scale 3", terra_scale.h). The number
 * in a seed file is the place in this list, so new ones go to the end. */
typedef struct TerraLevelArea {
    const char *area;
    int enemies;            /* as many stand in its rooms */
    int low, high;          /* their levels in the vanilla game, without a few odd ones */
} TerraLevelArea;
enum { TERRA_LEVEL_AREAS = 20 };
extern const TerraLevelArea kLevelArea[TERRA_LEVEL_AREAS];
/* Its place in the list, -1: none. */
int TerraLevelAreaOf(const char *area);

/* NULL if it has none. */
const TerraPlaceName *TerraPlaceNameOf(char kind, int key);

/* Below: i is the line in kPlaceName. */

/* The first ware of the same shop; i itself for everything else. */
int TerraPlaceHead(int i);
/* The name, for a ware that of its shop. built_in: without the player's changes. */
void TerraPlaceTitle(int i, bool built_in, char *out, size_t size);
/* ", ware 3", "" for what is no ware. */
const char *TerraPlaceWare(int i);
/* Another title, for a ware that of its shop; "" or the built-in one: as it was. */
void TerraPlaceRename(int i, const char *title);
/* The player gave it another name. */
bool TerraPlaceRenamed(int i);

/* Reads check_names.txt; lines of checks that do not exist are left out. */
void TerraPlaceNamesLoad(const char *path);
/* Writes what was changed. False if that is not possible; the old file stays then. */
bool TerraPlaceNamesSave(const char *path);

#ifdef __cplusplus
}
#endif

#endif
