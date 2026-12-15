#ifndef TERRA_LOOK_H
#define TERRA_LOOK_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Ark wears the colors of his armor (Enhancements menu).
 *
 * Vanilla tints the weapon by its kind but never Ark. His sprites always use
 * OBJ palette 0, read from $B3:DDB2 into the palette shadow at $7F:0600. Two
 * groups of its colors are clothes: 3-5 trousers and headband (red), 11-14
 * shoulders, gloves, sash and boots (purple). The vest shares its golden
 * colors with the hair, so it stays. $7E:064C holds the armor worn, 0 none.
 */
void TerraLookSetEnabled(bool on);
/* Once per frame. */
void TerraLookPoll(void);

#ifdef __cplusplus
}
#endif

#endif
