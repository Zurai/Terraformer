/*
 * Terranigma — randomizer seed file loader. Format in terra_seed.h.
 */

#include "terra_seed.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "terra_places.h"

#define TERRA_CHEST_FLAGS 0x1000u   /* chest flags are 12-bit */
#define TERRA_MAX_GIFTS   512

static uint16 s_chest_item[TERRA_CHEST_FLAGS];
static uint8 s_chest_has[TERRA_CHEST_FLAGS];
static int s_chest_count;

static uint32 s_gift_site[TERRA_MAX_GIFTS];
static uint16 s_gift_item[TERRA_MAX_GIFTS];
static int s_gift_count;

static uint16 s_tower_item[TERRA_TOWERS + 1];
static uint8 s_tower_has[TERRA_TOWERS + 1];
static uint16 s_event_item[TERRA_EVENTS + 1];
static uint8 s_event_has[TERRA_EVENTS + 1];
static int s_towns;
static int s_world;      /* "world" line, 0: none */
#define TERRA_MAX_GATES 64
static int s_gate_map[TERRA_MAX_GATES], s_gate_event[TERRA_MAX_GATES];
static int s_gate_count;
static int s_stars, s_bombs;

static bool s_skip_crysta, s_skip_intro, s_skip_towers, s_skip_dryvale, s_airfields_wait, s_avalanche_waits;
static int s_rocks_break;       /* TERRA_ROCKS_... */
static int s_scale;
static struct { int from, to; } s_level[TERRA_LEVEL_AREAS];

static TerraStart s_start;
static bool s_has_start;
static uint16 s_have[TERRA_MAX_HAVE];
static int s_have_count;

static uint16 s_rock_item[0x100];
static uint8 s_rock_has[0x100];
static TerraWare s_ware[TERRA_MAX_WARES];
static int s_ware_count;
static TerraShopPlace s_shop[TERRA_MAX_SHOPS];
static uint8 s_shop_has[TERRA_MAX_SHOPS];
static uint8 s_gone[TERRA_MAX_SHOPS];
static bool s_rings_free;
static int s_shop_count;
static int s_portal_x, s_portal_y;
static bool s_has_portal;
static TerraDock s_dock[TERRA_MAX_DOCKS];
static int s_dock_count;

static uint32_t s_text_addr[TERRA_MAX_TEXTS];
static char s_text[TERRA_MAX_TEXTS][1000];
static int s_text_count;

static bool s_loaded;
static bool s_fixed;             /* TERRA_SEED: one file for every game */
static bool s_active;            /* a seed file is loaded */
static uint32 s_id;              /* TerraSeedSelect */
static bool s_excluded[TERRA_PLACES_MAX];   /* by the line in kPlaceName */
static FILE *s_log;
static char s_path[260];
static char s_name[64];
static char s_code[256];                    /* TERRA_CODE_SIZE */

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
    memset(s_tower_has, 0, sizeof s_tower_has);
    memset(s_event_has, 0, sizeof s_event_has);
    s_towns = 0;
    s_world = 0;
    s_gate_count = 0;
    s_stars = s_bombs = 0;
    s_skip_crysta = s_skip_intro = s_skip_towers = s_skip_dryvale = s_airfields_wait = s_avalanche_waits = false;
    s_rocks_break = TERRA_ROCKS_VANILLA;
    s_scale = 0;
    memset(s_level, 0, sizeof s_level);
    s_has_start = false;
    s_have_count = 0;
    memset(s_rock_has, 0, sizeof s_rock_has);
    s_ware_count = s_shop_count = 0;
    memset(s_shop_has, 0, sizeof s_shop_has);
    memset(s_gone, 0, sizeof s_gone);
    s_rings_free = false;
    s_has_portal = false;
    s_dock_count = 0;
    s_text_count = 0;
    memset(s_excluded, 0, sizeof s_excluded);
    s_name[0] = s_code[0] = 0;

    const char *path = s_path;
    s_active = false;
    FILE *f = path[0] ? fopen(path, "r") : NULL;
    if (!f)
        return;
    s_active = true;

    static char line[4096];         /* the settings in the header are long */
    int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        /* "# seed <name>" in the header names the seed for the menu. */
        if (strncmp(line, "# seed ", 7) == 0 && !s_name[0]) {
            snprintf(s_name, sizeof s_name, "%s", line + 7);
            s_name[strcspn(s_name, "\r\n")] = 0;
        }
        if (strncmp(line, "# code ", 7) == 0 && !s_code[0]) {
            snprintf(s_code, sizeof s_code, "%s", line + 7);
            s_code[strcspn(s_code, "\r\n")] = 0;
        }
        char *p = line;
        while (isspace((unsigned char)*p))
            p++;
        unsigned a, b;
        if (Keyword(&p, "text")) {
            char *rest;
            a = (unsigned)strtoul(p, &rest, 16);
            if (rest == p || a < 0x800000u || a > 0xFFFFFFu || s_text_count >= TERRA_MAX_TEXTS) {
                fprintf(stderr, "terra: %s:%d: bad text line\n", path, lineno);
                continue;
            }
            while (*rest == ' ' || *rest == '\t')
                rest++;
            rest[strcspn(rest, "\r\n")] = 0;
            snprintf(s_text[s_text_count], sizeof s_text[0], "%s", rest);
            s_text_addr[s_text_count++] = a;
            continue;
        }
        char *hash = strchr(p, '#');
        if (hash)
            *hash = 0;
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
        } else if (Keyword(&p, "tower")) {
            if (sscanf(p, "%x %x", &a, &b) != 2 || a < 1 || a > TERRA_TOWERS) {
                fprintf(stderr, "terra: %s:%d: bad tower line\n", path, lineno);
                continue;
            }
            s_tower_has[a] = 1;
            s_tower_item[a] = (uint16)b;
        } else if (Keyword(&p, "event")) {
            if (sscanf(p, "%x %x", &a, &b) != 2 || a < 1 || a > TERRA_EVENTS) {
                fprintf(stderr, "terra: %s:%d: bad event line\n", path, lineno);
                continue;
            }
            s_event_has[a] = 1;
            s_event_item[a] = (uint16)b;
        } else if (Keyword(&p, "exclude")) {
            char kind;
            const TerraPlaceName *place =
                sscanf(p, " %c %x", &kind, &a) == 2 ? TerraPlaceNameOf(kind, (int)a) : NULL;
            if (!place) {
                fprintf(stderr, "terra: %s:%d: bad exclude line\n", path, lineno);
                continue;
            }
            const int head = TerraPlaceHead((int)(place - kPlaceName));
            for (int i = head; i < kPlaceNames && TerraPlaceHead(i) == head; i++)
                s_excluded[i] = true;
        } else if (Keyword(&p, "gate")) {
            if (sscanf(p, "%x %x", &a, &b) != 2 || b < 1 || b > 5 || s_gate_count >= TERRA_MAX_GATES) {
                fprintf(stderr, "terra: %s:%d: bad gate line\n", path, lineno);
                continue;
            }
            if (a == 83)        /* Safarium in older seeds: its shops are there without the animals */
                continue;
            s_gate_map[s_gate_count] = (int)a;
            s_gate_event[s_gate_count++] = (int)b;
        } else if (Keyword(&p, "town")) {
            char what[16] = "";
            sscanf(p, "%15s", what);
            if (strcmp(what, "vote") == 0)
                s_towns = TERRA_TOWNS_VOTE;
            else if (strcmp(what, "full") == 0)
                s_towns = TERRA_TOWNS_FULL;
            else
                fprintf(stderr, "terra: %s:%d: unknown town line\n", path, lineno);
        } else if (Keyword(&p, "world")) {
            s_world = atoi(p);
        } else if (Keyword(&p, "stars")) {
            if (sscanf(p, "%x", &a) != 1 || a < 1 || a > 5) {
                fprintf(stderr, "terra: %s:%d: bad stars line\n", path, lineno);
                continue;
            }
            s_stars = (int)a;
        } else if (Keyword(&p, "bombs")) {
            if (sscanf(p, "%x", &a) != 1 || a < 1 || a > 2) {
                fprintf(stderr, "terra: %s:%d: bad bombs line\n", path, lineno);
                continue;
            }
            s_bombs = (int)a;
        } else if (Keyword(&p, "skip")) {
            char what[16] = "";
            sscanf(p, "%15s", what);
            if (strcmp(what, "crysta") == 0)
                s_skip_crysta = true;
            else if (strcmp(what, "intro") == 0)
                s_skip_intro = true;
            else if (strcmp(what, "towers") == 0)
                s_skip_towers = true;
            else if (strcmp(what, "dryvale") == 0)
                s_skip_dryvale = true;
            else if (strcmp(what, "avalanche") == 0)
                s_avalanche_waits = true;
            else if (strcmp(what, "airfields") == 0)
                s_airfields_wait = true;
            else
                fprintf(stderr, "terra: %s:%d: unknown skip\n", path, lineno);
        } else if (Keyword(&p, "start")) {
            unsigned v[8];
            if (sscanf(p, "%x %x %x %x %x %x %x %x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
                       &v[6], &v[7]) != 8 || v[0] < 2 || v[0] > 0x7FFF || v[5] < 2 || v[5] > 3) {
                fprintf(stderr, "terra: %s:%d: bad start line\n", path, lineno);
                continue;
            }
            s_start = (TerraStart){(int)v[0], (int)v[1], (int)v[2], (int)v[3], (int)v[4],
                                   (int)v[5], (int)v[6], (int)v[7]};
            s_has_start = true;
        } else if (Keyword(&p, "scale")) {
            if (sscanf(p, "%x", &a) != 1 || a > 3) {
                fprintf(stderr, "terra: %s:%d: bad scale line\n", path, lineno);
                continue;
            }
            s_scale = (int)a;
        } else if (Keyword(&p, "level")) {
            unsigned from, to;
            if (sscanf(p, "%x %x %x", &a, &from, &to) != 3 || a >= TERRA_LEVEL_AREAS || !from || from > to || to > 50) {
                fprintf(stderr, "terra: %s:%d: bad level line\n", path, lineno);
                continue;
            }
            s_level[a].from = (int)from;
            s_level[a].to = (int)to;
        } else if (Keyword(&p, "have")) {
            if (sscanf(p, "%x", &a) != 1 || s_have_count >= TERRA_MAX_HAVE) {
                fprintf(stderr, "terra: %s:%d: bad have line\n", path, lineno);
                continue;
            }
            s_have[s_have_count++] = (uint16)a;
        } else if (Keyword(&p, "rocks")) {
            char what[16] = "";
            sscanf(p, "%15s", what);
            s_rocks_break = !strcmp(what, "all") ? TERRA_ROCKS_ALL
                          : !strcmp(what, "strong") ? TERRA_ROCKS_STRONG : TERRA_ROCKS_VANILLA;
        } else if (Keyword(&p, "rock")) {
            if (sscanf(p, "%x %x", &a, &b) != 2 || a > 0xFF) {
                fprintf(stderr, "terra: %s:%d: bad rock line\n", path, lineno);
                continue;
            }
            s_rock_has[a] = 1;
            s_rock_item[a] = (uint16)b;
        } else if (Keyword(&p, "ware")) {
            unsigned price, limit;
            if (sscanf(p, "%x %x %x %x", &a, &b, &price, &limit) != 4 || price > 0x9999 ||
                limit > 0xFF || s_ware_count >= TERRA_MAX_WARES) {
                fprintf(stderr, "terra: %s:%d: bad ware line\n", path, lineno);
                continue;
            }
            s_ware[s_ware_count++] = (TerraWare){a, (int)b, (int)price, (int)limit};
        } else if (Keyword(&p, "shop")) {
            unsigned price, rocks;
            if (sscanf(p, "%x %x %x %x", &a, &b, &price, &rocks) != 4 || !a || a >= TERRA_MAX_SHOPS ||
                price > 0x9999 || rocks > 9) {
                fprintf(stderr, "terra: %s:%d: bad shop line\n", path, lineno);
                continue;
            }
            s_shop_count += !s_shop_has[a];
            s_shop_has[a] = 1;
            s_shop[a] = (TerraShopPlace){(uint16)b, (int)price, (int)rocks};
        } else if (Keyword(&p, "gone")) {
            if (sscanf(p, "%x", &a) != 1 || !a || a >= TERRA_MAX_SHOPS) {
                fprintf(stderr, "terra: %s:%d: bad gone line\n", path, lineno);
                continue;
            }
            s_gone[a] = 1;
        } else if (Keyword(&p, "rings")) {
            char what[8] = "";
            sscanf(p, "%7s", what);
            s_rings_free = strcmp(what, "free") == 0;
        } else if (Keyword(&p, "portal")) {
            if (sscanf(p, "%x %x", &a, &b) != 2 || a > 0xFF || b > 0xFE) {
                fprintf(stderr, "terra: %s:%d: bad portal line\n", path, lineno);
                continue;
            }
            s_portal_x = (int)a;
            s_portal_y = (int)b;
            s_has_portal = true;
        } else if (Keyword(&p, "dock")) {
            unsigned north;
            if (sscanf(p, "%x %x %x", &a, &b, &north) != 3 || a > 0xFF || b < 1 || b > 0xFE ||
                north > 1 || s_dock_count >= TERRA_MAX_DOCKS) {
                fprintf(stderr, "terra: %s:%d: bad dock line\n", path, lineno);
                continue;
            }
            s_dock[s_dock_count++] = (TerraDock){(int)a, (int)b, north != 0};
        }
    }
    fclose(f);
    fprintf(stderr, "terra: seed %s: %d chests, %d gifts, %d towers\n", path, s_chest_count,
            s_gift_count, TerraSeedTowerCount());
}

void TerraSeedLoad(void)
{
    if (s_loaded)
        return;
    s_loaded = true;
    const char *log = getenv("TERRA_CHEST_LOG");
    if (log && log[0])
        TerraItemLogSetEnabled(true);
    const char *env = getenv("TERRA_SEED");
    s_fixed = env && env[0];
    snprintf(s_path, sizeof s_path, "%s", s_fixed ? env : "");
    ReadSeedFile();
}

void TerraSeedReload(void)
{
    ReadSeedFile();
}

static const char *s_run_dir = TERRA_SEED_DIR;

void TerraSeedSetRunDir(const char *dir)
{
    s_run_dir = dir ? dir : TERRA_SEED_DIR;
}

const char *TerraSeedRunDir(void)
{
    return s_run_dir;
}

bool TerraSeedFixed(void)
{
    return s_fixed;
}

void TerraSeedPathOf(uint32 id, char *out, size_t size)
{
    snprintf(out, size, "%s/%08X.txt", TERRA_SEED_DIR, (unsigned)id);
}

bool TerraSeedSelect(uint32 id)
{
    s_id = id;
    s_path[0] = 0;
    if (id)
        TerraSeedPathOf(id, s_path, sizeof s_path);
    ReadSeedFile();
    return s_active;
}

uint32 TerraSeedId(void)
{
    return s_id;
}

bool TerraSeedActive(void)
{
    return s_active;
}

const char *TerraSeedPath(void)
{
    return s_path;
}

const char *TerraSeedCode(void)
{
    return s_code;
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

bool TerraSeedTower(int n, uint16 *item)
{
    if (n < 1 || n > TERRA_TOWERS || !s_tower_has[n])
        return false;
    *item = s_tower_item[n];
    return true;
}

int TerraSeedTowerCount(void)
{
    int n = 0;
    for (int i = 1; i <= 5; i++)
        n += s_tower_has[i];
    return n;
}

bool TerraSeedEvent(int n, uint16 *item)
{
    if (n < 1 || n > TERRA_EVENTS || !s_event_has[n])
        return false;
    *item = s_event_item[n];
    return true;
}

int TerraSeedEventCount(void)
{
    int n = 0;
    for (int i = 1; i <= 5; i++)
        n += s_event_has[i];
    return n;
}

int TerraSeedStars(void)
{
    return s_stars;
}

int TerraSeedGateCount(void)
{
    return s_gate_count;
}

unsigned TerraSeedGate(int map)
{
    unsigned deeds = 0;
    for (int i = 0; i < s_gate_count; i++)
        if (s_gate_map[i] == map)
            deeds |= 1u << s_gate_event[i];
    return deeds;
}

TerraPlaceKind TerraSeedPlacedAt(uint16 want, int *key)
{
    for (*key = 1; *key <= TERRA_TOWERS; ++*key)
        if (s_tower_has[*key] && s_tower_item[*key] == want)
            return TERRA_PLACE_TOWER;
    for (*key = 1; *key <= TERRA_EVENTS; ++*key)
        if (s_event_has[*key] && s_event_item[*key] == want)
            return TERRA_PLACE_EVENT;
    for (*key = 0; *key < (int)TERRA_CHEST_FLAGS; ++*key)
        if (s_chest_has[*key] && s_chest_item[*key] == want)
            return TERRA_PLACE_CHEST;
    for (*key = 0; *key < 0x100; ++*key)
        if (s_rock_has[*key] && s_rock_item[*key] == want)
            return TERRA_PLACE_ROCK;
    for (*key = 1; *key < TERRA_MAX_SHOPS; ++*key)
        if (s_shop_has[*key] && s_shop[*key].item == want)
            return TERRA_PLACE_SHOP;
    for (int i = 0; i < s_gift_count; i++)
        if (s_gift_item[i] == want) {
            *key = (int)s_gift_site[i];
            return TERRA_PLACE_GIFT;
        }
    return TERRA_PLACE_NONE;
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

int TerraSeedBombs(void)
{
    return s_bombs;
}

bool TerraSeedAvalancheWaits(void)
{
    return s_avalanche_waits;
}

bool TerraSeedAirfieldsWait(void)
{
    return s_airfields_wait;
}

bool TerraSeedSkipDryvale(void)
{
    return s_skip_dryvale;
}

int TerraSeedRocks(void)
{
    return s_rocks_break;
}

static bool Has(char kind, int key)
{
    uint16 item;
    switch (kind) {
    case 'c': return TerraSeedChest((uint16)key, &item);
    case 'r': return key >= 0 && key < 0x100 && s_rock_has[key];
    case 't': return TerraSeedTower(key, &item);
    case 'e': return TerraSeedEvent(key, &item);
    case 's': return TerraSeedShop(key) != NULL;
    default: return TerraSeedGift((uint32)key, &item);
    }
}

bool TerraSeedExcluded(char kind, int key)
{
    const TerraPlaceName *p = TerraPlaceNameOf(kind, key);
    return p && s_excluded[p - kPlaceName];
}

int TerraSeedPlaceCount(void)
{
    int n = s_chest_count + s_gift_count;
    for (int i = 1; i <= TERRA_TOWERS; i++)
        n += s_tower_has[i];
    for (int i = 1; i <= TERRA_EVENTS; i++)
        n += s_event_has[i];
    for (int i = 0; i < 0x100; i++)
        n += s_rock_has[i];
    n += s_shop_count;
    for (int i = 0; i < kPlaceNames; i++)
        n -= s_excluded[i] && Has(kPlaceName[i].kind, kPlaceName[i].key);
    return n;
}

uint32 TerraSeedGiftSite(int n)
{
    return n >= 0 && n < s_gift_count ? s_gift_site[n] : 0;
}

bool TerraSeedSkipCrysta(void)
{
    return s_skip_crysta;
}

bool TerraSeedSkipIntro(void)
{
    return s_skip_intro;
}

int TerraSeedTowns(void)
{
    return s_towns;
}

int TerraSeedWorld(void)
{
    return s_world;
}

bool TerraSeedSkipTowers(void)
{
    return s_skip_towers;
}

int TerraSeedScale(void)
{
    return s_scale;
}

bool TerraSeedLevels(const char *area, int *from, int *to)
{
    const int i = s_scale == 3 ? TerraLevelAreaOf(area) : -1;       /* TERRA_SCALE_SEED */
    if (i < 0 || !s_level[i].from)
        return false;
    *from = s_level[i].from;
    *to = s_level[i].to;
    return true;
}

const TerraStart *TerraSeedStart(void)
{
    return s_has_start ? &s_start : NULL;
}

int TerraSeedHaveCount(void)
{
    return s_have_count;
}

uint16 TerraSeedHave(int i)
{
    return s_have[i];
}

bool TerraSeedHas(uint16 item)
{
    for (int i = 0; i < s_have_count; i++)
        if (s_have[i] == item)
            return true;
    return false;
}

bool TerraSeedRock(int n, uint16 *item)
{
    if (n < 0 || n > 0xFF || !s_rock_has[n])
        return false;
    *item = s_rock_item[n];
    return true;
}

bool TerraSeedPortal(int *tile_x, int *tile_y)
{
    *tile_x = s_portal_x;
    *tile_y = s_portal_y;
    return s_has_portal;
}

int TerraSeedDockCount(void)
{
    return s_dock_count;
}

const TerraDock *TerraSeedDocks(void)
{
    return s_dock;
}

bool TerraSeedGreenlandJetty(void)
{
    for (int i = 0; i < s_dock_count; i++)
        if (s_dock[i].x >= 213 && s_dock[i].x <= 216 && s_dock[i].y >= 39 && s_dock[i].y <= 60)
            return true;
    return false;
}

int TerraSeedWareCount(void)
{
    return s_ware_count;
}

const TerraWare *TerraSeedWare(int i)
{
    return &s_ware[i];
}

const TerraShopPlace *TerraSeedShop(int n)
{
    return n >= 1 && n < TERRA_MAX_SHOPS && s_shop_has[n] ? &s_shop[n] : NULL;
}

int TerraSeedShopCount(void)
{
    return s_shop_count;
}

bool TerraSeedWareGone(int n)
{
    return n >= 1 && n < TERRA_MAX_SHOPS && s_gone[n];
}

bool TerraSeedRingsFree(void)
{
    return s_rings_free;
}

int TerraSeedTextCount(void)
{
    return s_text_count;
}

const char *TerraSeedText(int i, uint32_t *addr)
{
    *addr = s_text_addr[i];
    return s_text[i];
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
