#ifndef TERRA_SKIP_H
#define TERRA_SKIP_H

#include <stdbool.h>

/*
 * Text boxes that only hold the player up.
 *
 * Level up (Enhancements menu, with and without a seed): $85:F425 raises the
 * level and then opens a text box with one page per value. The values still
 * rise, the game just goes on.
 *
 * With a seed only:
 *  - Astarica (map 637): Elle at the altar has one page instead of six. The
 *    scene before that is skipped by its flag, see terra_story.c.
 *  - Ra Tree: Yomi explains that Ark can't swim. Not if he has the Giant
 *    Leaves already ($19C is the flag of the scene).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* The setting for the text box at level up; patches the ROM image at once. */
void TerraSkipSetLevelText(bool skip);
/* Patches the ROM image. After the seed is (re)loaded. */
void TerraSkipInit(void);
/* Once per frame. */
void TerraSkipPoll(void);

#ifdef __cplusplus
}
#endif

#endif
