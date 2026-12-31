/* The rich man's grave in Louran.
 *
 * By day he asks what is to become of his money when he dies. Who tells him to take it to
 * the grave finds 500 Gems there by night. With "NPC gifts" the grave is a place of the
 * seed, and in any seed it is open without having talked to him. */
#ifndef TERRA_GRAVE_H
#define TERRA_GRAVE_H

#define TERRA_GRAVE_SITE 0xD8F12Bu      /* our COP 54, as the seed names it */

#ifdef __cplusplus
extern "C" {
#endif

/* Patches the ROM image. After the seed is (re)loaded. */
void TerraGraveInit(void);
/* Once per frame. */
void TerraGravePoll(void);

#ifdef __cplusplus
}
#endif

#endif
