#ifndef TERRA_BOX_H
#define TERRA_BOX_H

#include <stdbool.h>
#include <stdint.h>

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

/* Queues a text (codes as in TerraStoryEncode) and returns at once. With the queue full it goes
 * to the top edge. */
void TerraBoxSay(const char *text);

/* Text for the script at the end of a tower, see terra_tower.c: writes it and
 * says where the code of ours is in which Ark holds the item up for a second and a
 * half, that shows the text and then does the ten bytes of "jump" (a COP 14). */
void TerraBoxTowerCode(int tower, const unsigned char *jump, unsigned char *out_jml);
/* Where that text is. */
#define TERRA_BOX_TOWER_TEXT 0x97F5F0u
/* Writes the text there; one that is too long is replaced by a general one. */
void TerraBoxTowerText(const char *text);
/* What he holds up there: an item of the game, an id of TerraShopPicture() or gems. */
void TerraBoxTowerPicture(int item);

/* For a script of ours: the code after which Ark holds "item" up until its counter
 * ($7F1020 of his actor) ends. The buttons do nothing until COP 29 50 FF. */
enum { TERRA_BOX_HOLD_SIZE = 11 };
void TerraBoxHoldCode(int item, unsigned char out[TERRA_BOX_HOLD_SIZE]);

/* The same at the end of the scene in the wind room ($98:9E8C, terra_revive.c), but Ark stays there. */
void TerraBoxWindCode(void);
/* The pose alone, to be called with JSL: with the picture of TerraBoxTowerPicture. */
uint32_t TerraBoxHold(void);

/* Once per frame: opens the next text of the queue as soon as Ark may move. */
void TerraBoxPoll(void);
/* How many frames Ark has been free to walk: no text, no scene, no map change. */
int TerraBoxFreeFrames(void);

#ifdef __cplusplus
}
#endif

#endif
