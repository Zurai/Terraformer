#ifndef TERRA_WIDE_H
#define TERRA_WIDE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The 16:9 picture (Settings > Graphics). See terra_wide.c. In a window that is wider than
 * that it has more columns, up to 21:9. */
enum { TERRA_WIDE_WIDTH = 342, TERRA_WIDE_MOST = 448 };     /* 256 at 4:3 */
void TerraWideSetEnabled(bool on);
/* The setting, or the dev switch TERRA_WIDE. */
bool TerraWideEnabled(void);

/* Host: the size of the next picture. */
void TerraWidePrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h);
/* Right before the picture is drawn. */
void TerraWideBeginDraw(void);
/* Draws the picture itself if it has to; false = the usual way. */
bool TerraWideDraw(void);
/* And right after. */
void TerraWideEndDraw(void);

#ifdef __cplusplus
}
#endif

#endif
