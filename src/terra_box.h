#ifndef TERRA_BOX_H
#define TERRA_BOX_H

#include <stdbool.h>

/*
 * The randomizer's own words in the game's text box. Ark's script is led to a
 * few commands of ours (COP 1B text, COP 1F close, COP 06 back) as soon as he
 * may move, and then goes on where it was. The world maps (2, 3, 5) have no
 * text box; what is said there waits a moment for a map that has one and then
 * goes to the top edge after all.
 */

#ifdef __cplusplus
extern "C" {
#endif

void TerraBoxSay(const char *text);

/* Text for the script at the end of a tower, see terra_tower.c: writes it and
 * says where the code of ours is that shows it and then does the ten bytes of
 * "jump" (a COP 14). */
void TerraBoxTowerCode(int tower, const unsigned char *jump, unsigned char *out_jml);
/* Where that text is. */
#define TERRA_BOX_TOWER_TEXT 0x97F5B0u
void TerraBoxTowerText(const char *text);

void TerraBoxPoll(void);
/* How many frames Ark has been free to walk: no text, no scene, no map change. */
int TerraBoxFreeFrames(void);

#ifdef __cplusplus
}
#endif

#endif
