#ifndef TERRA_TOWN_H
#define TERRA_TOWN_H

/*
 * The towns: how they grow, and the people whose quests make them grow.
 *
 * The game looks after every change of maps ($D4:FC80) whose flags are
 * complete, and raises others that open the next version of a town: other
 * maps, with other people. In a seed the quests can be done in any order and
 * also after the town has grown:
 *
 *   Givers   Whoever has an item for Ark asks first whether he gave it yet, and
 *            only then what else has happened. So nothing is lost if somebody
 *            else already got what the giver talks about. Marily has her
 *            clothes also in the boutique of the largest Loire.
 *   Loire    A vote for Louis counts, but Jean wins: with Louis the town never grows.
 *   Nirlake  Burns once Mick has his hamburger and Amanda has spoken, without
 *            Beruga's story, and not before its old chest is open.
 *   Will     Builds his airplane without the story of the Dragoon Castle.
 *   Letters  Nirlake's nine letters are one item.
 *   Crystals What the old towns had stands in the new ones as well: the two
 *            chests as crystals of our own numbers.
 *   Finds    So are the four chests that are things lying about, such as the Tin Sheet
 *            in Will's house: Ark sees what is there. In every seed that has them.
 *
 * Events 6-8 of the seed are what Rich and Stoma pay (terra_seed.h). Seed line
 * "town vote": with the election Loire is as large as it gets. "town full": all
 * towns are, as soon as the humans are back.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Patches the ROM image, in seeds with "event" lines. After TerraStoryInit,
 * and again whenever the seed's items have other names. */
void TerraTownInit(void);
/* Once per frame: crystals of ours, and the flags that make the towns grow. */
void TerraTownPoll(void);

/* Rich (6), Stoma for the meat (7) and for the sardines (8) gave the item. */
bool TerraTownPaid(int event);

/* The seed file's address of a giver that has a second one in our code. */
uint32_t TerraTownGiftSite(uint32_t site);

/* Crystals of our own that stand for a chest: its flag, else 0. */
int TerraTownRockChest(int n);
/* The crystal that we put into this map, else -1. */
int TerraTownRockIn(int map);

#ifdef __cplusplus
}
#endif

#endif
