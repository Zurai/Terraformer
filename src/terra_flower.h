/* The flower girl in Loire and the Pretty Flower.
 *
 * With "Quest items" the flower is an item of the seed: the silent girl at the nomads
 * wants it, and her family in Yunkou then opens the way to what lies in its apartment.
 * The flower girl sells one thing of the seed, once, for her 5 gems. The lottery in
 * Freedom has no flowers then, and one that got lost comes back. */
#ifndef TERRA_FLOWER_H
#define TERRA_FLOWER_H

#define TERRA_FLOWER_SITE 0xCAA7F6u     /* the COP 54 of the flower girl, as the seed names it */

#ifdef __cplusplus
extern "C" {
#endif

/* Patches the ROM image. After the seed is (re)loaded. */
void TerraFlowerInit(void);
/* Once per frame. */
void TerraFlowerPoll(void);

#ifdef __cplusplus
}
#endif

#endif
