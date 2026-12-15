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
 *
 * No enemy stays stronger than Ark can handle with what he carries: normal
 * ones die after at most 7 average hits and need at least 5 to kill him,
 * bosses 25 and 6.
 */
enum { TERRA_SCALE_OFF, TERRA_SCALE_DOWN, TERRA_SCALE_MATCH };

/* Once per frame. The dev switch TERRA_SCALE=1|2 overrides the seed. */
void TerraScalePoll(void);

#ifdef __cplusplus
}
#endif

#endif
