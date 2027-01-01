#ifndef TERRA_CHECKS_H
#define TERRA_CHECKS_H

#include <stdbool.h>

#include "terra_places.h"
#include "terra_rando.h"

/*
 * The places of the loaded seed as the game stands now: which ones gave their
 * item, and which ones Ark can get to with what he has (the logic of the seed
 * generator, TerraRandoChecks).
 *
 * With them stand the wares that shops sell only once (terra_shop.h). What the
 * player excluded from the seed is not among them, and neither are such shops.
 *
 * A shop that several towns have, with one list of wares, stands in each of them.
 *
 * The player can mark a place as skipped. That stands beside the seed
 * (seeds/<id>.skip, one place a line: kind and key, w for a ware), so it outlasts a death.
 */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TerraCheck {
    const TerraPlaceName *name;     /* NULL: a ware that is no place of the seed */
    int place;              /* its line in kPlaceName; a ware that is none: that of the shop */
    const char *area;
    int ware;               /* its TerraShopOnce.id */
    int state;              /* TERRA_CHECK_... */
    const char *hint;
    int spot;               /* where it is on the world maps, TERRA_SPOT; -1: unknown */
    bool done, skipped;
    char group[64];         /* the shop it is sold in, "" for anything else */
    char label[80];         /* the name; in a shop Ark looked at: item and price */
    bool copy;              /* the same ware in another town that sells it: not to be counted again */
    const char *stage;      /* wares: the town as it has to be for them (in group), NULL: none */
} TerraCheck;

/* The area Ark is in, "" if it has no name. It need not have places. */
const char *TerraChecksHere(void);
/* Looks again; what TerraCheckAt gave before is no longer good. */
void TerraChecksUpdate(void);
/* How many there are since the last TerraChecksUpdate, copies and skipped ones included. */
int TerraChecksCount(void);
/* i: 0 to TerraChecksCount() - 1. Good until the next TerraChecksUpdate. */
const TerraCheck *TerraCheckAt(int i);
/* Marks one as skipped, or takes that back, in every town that sells it, and writes the .skip
 * file. */
void TerraCheckSkip(int i, bool skip);
/* The end of the game can be reached: Starstones, Time Bombs and the way. */
bool TerraChecksGoal(void);

#ifdef __cplusplus
}
#endif

#endif
