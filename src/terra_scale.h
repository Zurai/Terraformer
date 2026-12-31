#ifndef TERRA_SCALE_H
#define TERRA_SCALE_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Enemy scaling: enemies keep their kind but not their level, so that a game
 * may begin anywhere. Seed file line "scale <mode>":
 *
 *   1  down: enemies above Ark's level come down to it
 *   2  match: enemies below it come up as well
 *   3  seed: every area has levels of its own, in the order the seed opens them.
 *      Lines "level <area> <from> <to>", area as in kLevelArea (terra_places.h).
 *      They stay as they are whatever Ark's level is, also where he comes too early.
 *      Where the seed names none it is as with 1
 *
 * With 1 and 2:
 * No enemy stays stronger than Ark can handle with what he carries: normal
 * ones die after at most 7 average hits and need at least 5 to kill him,
 * bosses 25 and 6.
 */
enum { TERRA_SCALE_OFF, TERRA_SCALE_DOWN, TERRA_SCALE_MATCH, TERRA_SCALE_SEED };

/* Once per frame. The dev switch TERRA_SCALE=1|2|3 overrides the seed. */
void TerraScalePoll(void);

#ifdef __cplusplus
}
#endif

#endif
