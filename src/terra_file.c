/* Files that are replaced in one step, see terra_file.h. */

#include "terra_file.h"

#include <errno.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define PATH_SIZE 1024

/* "<path>.tmp"; false if that is too long. */
static bool TempPath(const char *path, char out[PATH_SIZE])
{
    const int n = snprintf(out, PATH_SIZE, "%s.tmp", path);
    return n > 0 && n < PATH_SIZE;
}

static void Complain(const char *path, const char *why)
{
    fprintf(stderr, "[terra] cannot write %s: %s\n", path, why);
    fflush(stderr);
}

/* rename() of Windows refuses when the target exists. A virus scanner or a backup can
 * hold the old file for a moment, so it gets a few tries. */
static bool Replace(const char *from, const char *to)
{
#ifdef _WIN32
    for (int i = 0; i < 5; i++) {
        if (MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING))
            return true;
        Sleep(5);
    }
    return false;
#else
    return rename(from, to) == 0;
#endif
}

FILE *TerraFileBegin(const char *path, const char *mode)
{
    char temp[PATH_SIZE];
    if (!TempPath(path, temp)) {
        Complain(path, "the path is too long");
        return NULL;
    }
    FILE *f = fopen(temp, mode);
    if (!f)
        Complain(path, strerror(errno));
    return f;
}

bool TerraFileCommit(FILE *f, const char *path)
{
    char temp[PATH_SIZE];
    bool ok = !ferror(f);
    ok = fclose(f) == 0 && ok;      /* a full disk often shows only here */
    if (!TempPath(path, temp))
        return false;
    if (ok && Replace(temp, path))
        return true;
    Complain(path, ok ? "the old file cannot be replaced" : "not everything was written");
    remove(temp);
    return false;
}
