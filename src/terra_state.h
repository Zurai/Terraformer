#ifndef TERRA_STATE_H
#define TERRA_STATE_H

#include <stdbool.h>

/*
 * Game state behind the overlay's Save Editor: inventory, gems and story
 * flags, read and written straight in WRAM, plus names for items (decoded
 * from the player's ROM), chests and flags, and a log of flag changes.
 *
 * Inventory ($7F:8000, two bytes per slot: item id, count, at most 9). The
 * slot range of an item follows $8D:9732:
 *   $01-$0F      rings and pins: one fixed slot each (table $8D:9790, $80-$9C)
 *   $10-$79      shared list $00-$34 (27 slots: consumables and key items)
 *   $7A-$7F      fixed slots $36-$40
 *   $80-$9B      weapon list $48-$5E (12 slots)
 *   $9C-$9F      fixed slots $40-$46
 *   $A0-$BB      armor list $68-$7E (12 slots)
 *   $BC-$BF      fixed slots $60-$66
 * The game adds into the first free slot of the range and keeps the rest in
 * place; removing here moves the later entries of a list up, as the game's
 * own menus show them without gaps.
 *
 * Gems: $7E:0694, 4 bytes BCD (added at $CD:95DB).
 *
 * Flags: bitfield at $7E:06C0, flag n = byte n/8, bit n&7 ($80:BB77). Script
 * command COP 07 sets and clears them, COP 05/08/48 test them; chest opened
 * flags are the chest's flag + $500. Flags in use run up to about $740.
 *
 * Files in the working directory:
 *   flags.txt     "<flag hex>\t<group>\t<name>" per line, '#' comments;
 *                 read at start, rewritten when a name changes
 *   flag_log.txt  one line per flag change while the log is on
 */

#ifdef __cplusplus
extern "C" {
#endif

#define TERRA_FLAG_COUNT 0x840   /* to $07C7; what the game saves ends at $07FF */
#define TERRA_ITEM_COUNT 0xC0

/* Reads flags.txt. Call once the ROM is loaded. */
void TerraStateLoad(void);
/* Once per simulated frame: notices flag changes. */
void TerraStatePoll(void);

/* Item name from the ROM ($D2:81A4), "" for unused ids. */
const char *TerraItemName(int item);
/* How many of it are in the pack, 0 for an id that is no item. */
int TerraInvCount(int item);
/* Count 0 removes the item. False if its slot range is full. */
bool TerraInvSet(int item, int count);
/* Highest count the editor offers: 9 for rings, pins and consumables, else 1. */
int TerraInvMaxCount(int item);
/* Slots in use / slots in total in the range the item goes into. */
void TerraInvSlots(int item, int *used, int *total);

/* How many gems Ark has. */
int TerraGems(void);
/* 0 to 99999999. */
void TerraSetGems(int gems);

/* False for a flag that does not exist. */
bool TerraFlag(int flag);
/* Our own changes are not in the log of flag changes. */
void TerraSetFlag(int flag, bool on);

/* Named flags from flags.txt. */
const char *TerraFlagName(int flag);
/* The heading it stands under in the save editor. */
const char *TerraFlagGroup(int flag);
/* Rewrites flags.txt. */
void TerraSetFlagName(int flag, const char *group, const char *name);

/* Chests from the ROM's chest lists ($99:D859): opened flag, map, item. */
int TerraChestCount(void);
/* i: 0 to TerraChestCount() - 1, else all three are 0. */
void TerraChestInfo(int i, int *opened_flag, int *map, int *item);

/* Recent flag changes, newest first. A burst of more than 16 changes in one
 * frame (a save state, a new game) is one entry with count > 1. */
typedef struct TerraFlagChange {
    int flag, on, map, count;
    char time[12];
} TerraFlagChange;
/* How many are remembered. */
int TerraFlagChangeCount(void);
/* 0 is the newest; NULL past the end. */
const TerraFlagChange *TerraFlagChangeAt(int i);
/* Forgets them; the log file stays. */
void TerraFlagChangesClear(void);

/* flag_log.txt: on goes on at its end. */
void TerraFlagLogSetEnabled(bool on);
/* It is being written. */
bool TerraFlagLogEnabled(void);

#ifdef __cplusplus
}
#endif

#endif
