#ifndef TERRA_SIGN_H
#define TERRA_SIGN_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Below the name that comes up when Ark enters an area, the levels of its enemies
 * in the same letters ("Lv 4-8"), if the seed names some (TERRA_SCALE_SEED).
 */
void TerraSignInstall(void);
/* The setting that shows them. */
void TerraSignSetLevels(bool on);
/* Around the drawing of a picture, after TerraWideBeginDraw. */
void TerraSignBeginDraw(void);
/* Takes the sprites of ours away again. */
void TerraSignEndDraw(void);

#ifdef __cplusplus
}
#endif

#endif
