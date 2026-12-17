#ifndef TERRA_QUEST_H
#define TERRA_QUEST_H

/*
 * Elle, the jewels of Sylvain Castle and Columbus as places of the seed.
 *
 * Elle (map 20). Vanilla: after four towers she takes the Crystal Thread,
 * Ark sleeps at the Elder's, and in the morning she has the ElleCape for him.
 * Here she is awake from the start, and whoever brings the thread gets her
 * item at once. The cape is what it takes at the top of tower 5: without it
 * on, the orb there throws Ark back ($90:A3E2 and what follows).
 *
 * The jewels: three of them are found by a script (COP 54), the Ruby lies in a
 * chest. Put into the statues of map 472 they lift the Queen's curse. Vanilla:
 * then Ark wakes Columbus in his cell (492) and the story goes on in Litz.
 * Here Columbus gives an item and shows him the way out.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Patches the ROM image, in seeds with "tower" lines. After TerraStoryInit,
 * and again whenever the seed's items have other names. */
void TerraQuestInit(void);

#ifdef __cplusplus
}
#endif

#endif
