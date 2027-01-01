#ifndef TERRA_PAUSE_H
#define TERRA_PAUSE_H

#include <stdbool.h>

#include "cpu_state.h"
#include "types.h"

/*
 * "Save and quit" in the game's own pause (Start), only in a randomizer game:
 * the game is saved where the seed began, then the console is reset; or, as an
 * option, Ark is simply there and plays on. Either way he goes there first: as
 * the map has changed by then, nothing of the room he left gets into the save.
 * Up/Down and A choose, Select alone is the short way.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Arms the hook in the pause. Once, at the start. */
void TerraPauseInstall(void);
/* The setting "Save and quit". */
void TerraPauseSetEnabled(bool on);
/* No title screen: Ark plays on at the start. */
void TerraPauseSetStay(bool on);
/* Once per frame, after TerraMapsPoll. */
void TerraPausePoll(void);
/* The menu over the finished picture. */
void TerraPauseDraw(void);
/* A save state was loaded: what was going on is over. */
void TerraPauseStateLoaded(void);

#ifdef __cplusplus
}
#endif

#endif
