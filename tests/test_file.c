/* Files that are replaced in one step (src/terra_file.h). Writes into the current folder. */

#include "terra_file.h"

#include <string.h>

#include "check.h"

#define FILE_NAME "test_file.txt"
#define TEMP_NAME FILE_NAME ".tmp"

static bool Exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

static bool Holds(const char *path, const char *text)
{
    char got[64] = "";
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    got[fread(got, 1, sizeof got - 1, f)] = 0;
    fclose(f);
    return strcmp(got, text) == 0;
}

int main(void)
{
    remove(FILE_NAME);
    remove(TEMP_NAME);

    /* A new file, then one in place of it. */
    FILE *f = TerraFileBegin(FILE_NAME, "wb");
    CHECK(f);
    if (!f)
        return CHECK_RESULT();
    fputs("first", f);
    CHECK(!Exists(FILE_NAME));
    CHECK(TerraFileCommit(f, FILE_NAME));
    CHECK(Holds(FILE_NAME, "first"));
    CHECK(!Exists(TEMP_NAME));

    f = TerraFileBegin(FILE_NAME, "wb");
    CHECK(f);
    if (!f)
        return CHECK_RESULT();
    fputs("second", f);
    fflush(f);
    CHECK(Holds(FILE_NAME, "first"));       /* a crash here costs nothing */
    CHECK(TerraFileCommit(f, FILE_NAME));
    CHECK(Holds(FILE_NAME, "second"));

    /* Something went wrong while writing, as on a full disk. Here the file is open for
     * reading only, so the write fails. The old one stays. */
    f = TerraFileBegin(FILE_NAME, "wb");
    CHECK(f);
    if (!f)
        return CHECK_RESULT();
    fputs("third", f);
    fclose(f);
    f = fopen(TEMP_NAME, "rb");
    CHECK(f);
    if (!f)
        return CHECK_RESULT();
    (void)fputc('x', f);
    CHECK(ferror(f));
    CHECK(!TerraFileCommit(f, FILE_NAME));
    CHECK(Holds(FILE_NAME, "second"));
    CHECK(!Exists(TEMP_NAME));

    CHECK(!TerraFileBegin("no such folder/file.txt", "w"));

    remove(FILE_NAME);
    return CHECK_RESULT();
}
