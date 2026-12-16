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

/* NULL if it has none. */
const TerraPlaceName *TerraPlaceNameOf(char kind, int key);

#ifdef __cplusplus
}
#endif

#endif
