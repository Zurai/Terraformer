#ifndef TERRA_PLACES_H
#define TERRA_PLACES_H

/*
 * What the places of a seed are called: area and spot, for the location
 * tracker and the spoiler log. The order is that of the tracker.
 */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TerraPlaceName {
    char kind;              /* chest, rock, gift, event, tower, shop: the first letter */
    int key;                /* as in the seed file */
    const char *area, *name;
} TerraPlaceName;

extern const TerraPlaceName kPlaceName[];
extern const int kPlaceNames;

/* The area this map belongs to, "" if it has no name. */
const char *TerraPlaceAreaOf(int map);
/* The same for the overworld: continent 1-5, 0 = Antarctica and the sea; x: the tile. */
const char *TerraPlaceWilds(int continent, int x);

/* NULL if it has none. */
const TerraPlaceName *TerraPlaceNameOf(char kind, int key);

#ifdef __cplusplus
}
#endif

#endif
