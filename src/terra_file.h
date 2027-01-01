#ifndef TERRA_FILE_H
#define TERRA_FILE_H

#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Writing a file so that the old one is only gone once the new one is complete.
 *
 * Opening the real file with "w" empties it at once: a crash or a full disk between
 * that and fclose() costs the player's settings or statistics. So everything is
 * written to "<path>.tmp" first, and that takes the place of the old file at the end.
 *
 *     FILE *f = TerraFileBegin(path, "w");
 *     if (f) {
 *         fprintf(f, ...);
 *         ok = TerraFileCommit(f, path);
 *     }
 *
 * It does not wait for the disk (no flush to the hardware), so it is no protection
 * against a power cut. Logs, which only ever grow, do not need this.
 */

/* Opens the temporary file beside path. mode: "w" or "wb". NULL, with a line on
 * stderr, if that is not possible; the old file is as it was. */
FILE *TerraFileBegin(const char *path, const char *mode);

/* Closes f, which TerraFileBegin gave for the same path, and puts it in place of the
 * old file. False, with a line on stderr, if anything was not written: then the old
 * file stays and the temporary one is removed. f is closed in any case. */
bool TerraFileCommit(FILE *f, const char *path);

#ifdef __cplusplus
}
#endif

#endif
