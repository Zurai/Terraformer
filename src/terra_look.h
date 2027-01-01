#ifndef TERRA_LOOK_H
#define TERRA_LOOK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The colors of Ark's clothes (Enhancements menu): his own, those of the
 * armor he wears, or what the player picks.
 *
 * Vanilla tints the weapon by its kind but never Ark. His sprites always use
 * OBJ palette 0, read from $B3:DDB2 into the palette shadow at $7F:0600. Its
 * colors are, by part: 3-5 trousers and headband (red), 11-14 shoulders,
 * gloves, sash and boots (purple), 6-10 hair and vest (gold; the two share
 * them, so the armors leave them alone). $7E:064C holds the armor worn, 0 none.
 */
enum { TERRA_LOOK_ORIGINAL, TERRA_LOOK_ARMOR, TERRA_LOOK_CUSTOM, TERRA_LOOKS };
enum { TERRA_PART_TROUSERS, TERRA_PART_SHOULDERS, TERRA_PART_HAIR, TERRA_PARTS };

/* Ark's own colors as 0xRRGGBB; a part in just this color is as in vanilla. */
extern const uint32_t kTerraArkColors[TERRA_PARTS];

/* custom: 0xRRGGBB for every part, the darker shades follow from it. */
void TerraLookSet(int look, const uint32_t custom[TERRA_PARTS]);
/*
 * The color of his spear. The game has eight sets of six shades at $B3:DDF2 and
 * loads the one of the weapon into colors 2-7 of OBJ palette 1.
 */
enum { TERRA_SPEAR_WEAPON, TERRA_SPEAR_CUSTOM, TERRA_SPEARS };
#define TERRA_SPEAR_COLOR 0x30A0F0u     /* to start from */
/* rgb: 0xRRGGBB for every weapon, the other shades follow from it. */
void TerraLookSpearSet(int spear, uint32_t rgb);
/* Once per frame. */
void TerraLookPoll(void);

/* A picture of Ark as he looks now, from the front, the sides and the back;
 * 0xAABBGGRR, 0 where he is not. false: there is none. */
enum { TERRA_ARK_VIEWS = 4, TERRA_ARK_W = 18, TERRA_ARK_H = 35 };
/* view: 0 to TERRA_ARK_VIEWS - 1. */
bool TerraLookPicture(int view, uint32_t pixels[TERRA_ARK_H][TERRA_ARK_W]);

/* His attacks to the right, with his spear as it looks now: a thrust, many of them, out of a
 * dash, out of a jump, and down from a jump out of a dash. */
enum { TERRA_MOVES = 5, TERRA_MOVE_W = 96, TERRA_MOVE_H = 76 };
/* How long one takes, in frames of the game (50 a second). */
int TerraLookMoveTicks(int move);
/* move: 0 to TERRA_MOVES - 1, tick: frames since it began. Pixels as in TerraLookPicture. */
bool TerraLookMove(int move, int tick, uint32_t pixels[TERRA_MOVE_H][TERRA_MOVE_W]);

#ifdef __cplusplus
}
#endif

#endif
