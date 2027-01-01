#ifndef TERRA_STORY_H
#define TERRA_STORY_H

#include <stdbool.h>

#include "cpu_state.h"
#include "terra_seed.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Story changes the seed asks for: skips, the box as an item, dialogs.
 *
 * "skip crysta": the chests in the elder's room, the way out of the house
 * and the cellar behind the blue door are open right after the wake-up
 * scene. Only flags the vanilla story sets itself are used; the result is
 * the vanilla state after Ark apologized to the weaver and told the guys at
 * the blue door to do it themselves:
 *   $025  elder's chests appear (vanilla: after the village froze)
 *   $026  elder scolded Ark (until then Ark cannot leave the house)
 *   $027  guys at the door talked to Ark, the elder has gone out
 *   $028  apologized to the weaver: the blue door can be broken
 *   $02F  Ark said no, the guys went in without him
 *   $042  the scene about them vanishing was shown
 *
 * Its later parts go too: the elder at the door ($021, $296), Ark looking at
 * the gate ($03C), and Ark's talk with the first tower and the face on its
 * gate ($100, $115).
 *
 * Everywhere: remarks Ark makes when he sees a room for the first time, as
 * in the cave of the Ra Tree ("an underground cavern", $121). Only those
 * that depend on nothing but their own flag; list in RemarksSkip().
 *
 * "skip towers": the faces on the gates of towers 2-5 let Ark in at once
 * (vanilla: tower n needs the flag of tower n-1).
 *
 * "have ...": handed out once, at the start below or when Ark gets out of bed
 * (marked in flag $5F7, which belongs to no chest).
 *
 * "start ...": a new game warps there instead of to Ark's bed. The start
 * gets what the bed scene gives (Jewel Box, Clothes, $020) and the items of
 * the "have" lines, and Crysta is frozen with the blue door open (before
 * that the village has no gate to come in by). Two warps in the menu, to Crysta
 * and back to the start, are a way out if Ark gets stuck.
 *
 * "skip intro": a new game starts without the "Chapter 1" card, and Elle no
 * longer talks to Ark in bed: he can get up at once.
 *
 * "chest 0F8 <item>" and "chest 0F9 <item>": the sealed chest room (map 33)
 * holds two chests that do not exist in the vanilla game, in place of the
 * scene with the sealed box, Yomi and the tour through the box. The vanilla
 * scene gives two things, so there are two chests: the box (flag $0FE, set
 * by the item $4011; without it SELECT and X do nothing, $85:A218 and
 * $8D:C750) and the CrySpear. Opening either one sets the flags the scene
 * leaves behind: the village is frozen and the elder waits at the door.
 *
 * "text <address> <string>": replaces a dialog in place. The new text may
 * not be longer than the old one. "/" = new line, "|" = new page, {C5 28} =
 * raw control bytes, {ark} = the player's name. The end mark is added.
 */

/* Patches the ROM image as the seed asks. After the seed is (re)loaded. */
void TerraStoryInit(void);
/* What gifts are called in their texts, anew. */
void TerraStoryGiftTexts(void);
/* Once per frame, after TerraMapsPoll. */
void TerraStoryPoll(void);
/* Arms the hook below. Once, at the start. */
void TerraStoryInstall(void);
/* Text box of the next chest that gives gems: "Ark obtained <name>!".
 * NULL: the vanilla text with the number of gems. */
void TerraStoryChestText(const char *name);
/* Ark has as many of it as he can carry: the chest gives 0 gems and stays open. */
void TerraStoryChestFull(const char *name);
/* The same for the next Magirock crystal; NULL: "a Magirock". */
bool TerraStoryRockText(const char *name, const char *aside);
/* An item of the game for which a potion was set aside; NULL: the game's own text. Both
 * -> the text says so. */
bool TerraStoryChestItem(const char *name, const char *aside);
/* A text as the "text" lines of a seed have it -> the game's code with its end
 * mark. The length; more than max: no room; -1: a character it has not. */
int TerraStoryEncode(const char *text, uint8 *out, int max);
/* false while there is no game to warp in. */
bool TerraStoryCanWarp(void);
/* A save continues at Crysta's gate. */
void TerraStoryPlaceCrysta(void);
/* A save continues there; b490 as a script's COP 14 has it. */
void TerraStoryPlaceAt(int map, int b490, int x, int y);
/* Where this game began: the start of the seed, else the door of Ark's room. */
bool TerraStoryStart(TerraStart *out);
/* A save continues there. */
void TerraStoryPlaceStart(const TerraStart *s);
/* mod_hook at $8D:912E, map load, right before the chest tiles are set. */
uint32 TerraStoryMapChests(CpuState *cpu, uint32 pc24);

#ifdef __cplusplus
}
#endif

#endif
