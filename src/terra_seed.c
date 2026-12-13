/*
 * Terranigma — randomizer seed file loader. Format in terra_seed.h.
 */

#include "terra_seed.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define TERRA_CHEST_FLAGS 0x1000u   /* chest flags are 12-bit */
#define TERRA_MAX_GIFTS   512

static uint16 s_chest_item[TERRA_CHEST_FLAGS];
static uint8 s_chest_has[TERRA_CHEST_FLAGS];
static int s_chest_count;

static uint32 s_gift_site[TERRA_MAX_GIFTS];
static uint16 s_gift_item[TERRA_MAX_GIFTS];
static int s_gift_count;

static bool s_loaded;
static FILE *s_log;
static char s_path[260];
static char s_name[64];

static bool Keyword(char **p, const char *kw)
{
    size_t n = strlen(kw);
    if (strncmp(*p, kw, n) != 0 || !isspace((unsigned char)(*p)[n]))
        return false;
    *p += n;
    return true;
}

static void ReadSeedFile(void)
{
    memset(s_chest_has, 0, sizeof s_chest_has);
    s_chest_count = 0;
    s_gift_count = 0;
    s_name[0] = 0;

    const char *env = getenv("TERRA_SEED");
    snprintf(s_path, sizeof s_path, "%s", env && env[0] ? env : "seed.txt");
    const char *path = s_path;
    FILE *f = fopen(path, "r");
    if (!f)
        return;

    char line[256];
    int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        /* "# seed <name>" in the header names the seed for the menu. */
        if (strncmp(line, "# seed ", 7) == 0 && !s_name[0]) {
            snprintf(s_name, sizeof s_name, "%s", line + 7);
            s_name[strcspn(s_name, "\r\n")] = 0;
        }
        char *hash = strchr(line, '#');
        if (hash)
            *hash = 0;
        char *p = line;
        while (isspace((unsigned char)*p))
            p++;
        unsigned a, b;
        if (Keyword(&p, "chest")) {
            if (sscanf(p, "%x %x", &a, &b) != 2 || a >= TERRA_CHEST_FLAGS) {
                fprintf(stderr, "terra: %s:%d: bad chest line\n", path, lineno);
                continue;
            }
            if (!s_chest_has[a])
                s_chest_count++;
            s_chest_has[a] = 1;
            s_chest_item[a] = (uint16)b;
        } else if (Keyword(&p, "gift")) {
            if (sscanf(p, "%x %x", &a, &b) != 2 || s_gift_count >= TERRA_MAX_GIFTS) {
                fprintf(stderr, "terra: %s:%d: bad gift line\n", path, lineno);
                continue;
            }
            s_gift_site[s_gift_count] = a | 0xC00000u;
            s_gift_item[s_gift_count] = (uint16)b;
            s_gift_count++;
        }
    }
    fclose(f);
    fprintf(stderr, "terra: seed %s: %d chests, %d gifts\n", path, s_chest_count, s_gift_count);
}

void TerraSeedLoad(void)
{
    if (s_loaded)
        return;
    s_loaded = true;
    const char *log = getenv("TERRA_CHEST_LOG");
    if (log && log[0])
        TerraItemLogSetEnabled(true);
    ReadSeedFile();
}

void TerraSeedReload(void)
{
    s_loaded = true;
    ReadSeedFile();
}

bool TerraSeedFileExists(void)
{
    FILE *f = fopen(s_path, "r");
    if (!f)
        return false;
    fclose(f);
    return true;
}

const char *TerraSeedPath(void)
{
    return s_path;
}

const char *TerraSeedName(void)
{
    return s_name;
}

void TerraItemLogSetEnabled(bool on)
{
    if (on && !s_log)
        s_log = fopen("chest_log.txt", "a");
    else if (!on && s_log) {
        fclose(s_log);
        s_log = NULL;
    }
}

bool TerraSeedChest(uint16 flag, uint16 *item)
{
    if (flag >= TERRA_CHEST_FLAGS || !s_chest_has[flag])
        return false;
    *item = s_chest_item[flag];
    return true;
}

bool TerraSeedGift(uint32 site, uint16 *item)
{
    for (int i = 0; i < s_gift_count; i++) {
        if (s_gift_site[i] == site) {
            *item = s_gift_item[i];
            return true;
        }
    }
    return false;
}

FILE *TerraItemLog(void)
{
    return s_log;
}

int TerraSeedChestCount(void)
{
    return s_chest_count;
}

int TerraSeedGiftCount(void)
{
    return s_gift_count;
}
