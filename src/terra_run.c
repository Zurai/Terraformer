/* Numbers of a run and the end of the game, see terra_run.h. */

#include "terra_run.h"

#include <stdio.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "terra_file.h"
#include "terra_maps.h"
#include "terra_revive.h"
#include "terra_rock.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_select.h"
#include "terra_state.h"
#include "terra_tower.h"

#define MAP_FIRST_ROOM    10        /* below: title, save screen, the worlds */
#define MAP_OVERWORLD     2
#define MAP_SAVE_SCREEN   4
#define MAP_ENDING        38
#define MAP_THE_END       503

#define MAP_NOW           0x047Eu
#define PADS              0x0456u   /* both pads, as $4218 has them */
#define LEVEL             0x0656u
#define MAX_HP            0x0657u
#define HP                0x065Du
#define EXP               0x0690u   /* 3 bytes BCD */
#define ACTIONS           0x0986u   /* what Ark does */
#define JUMPS             0x0400    /* until he lands; 0x0800 is an attack */

/* Our own story flags: gifts taken, in the order of the seed file.
 * (0x3D0-0x3E7: terra_story.c, terra_revive.c, terra_star.c, terra_quest.c) */
#define FLAG_GIFT         0x3E8
#define FLAG_GIFT_MORE    0x7D0     /* + 0-31: from the 21st on */
#define GIFTS             40
#define GiftFlag(i)       ((i) < 20 ? FLAG_GIFT + (i) : FLAG_GIFT_MORE + (i) - 20)

/* Storkolm: the last scene, and that the door there opened. The picture goes dark,
 * then the original writes "THE END" and stays there for ever. */
#define FLAG_ENDING       0x1B4
#define FLAG_DOOR         0x001
#define FADE_IN           40        /* frames */

#define SAVE_EVERY        600       /* frames */

static TerraRunStats s_run;
static bool s_changed;
static bool s_fresh;                /* what was there a frame ago is another game */
static int s_shown;                 /* frames the last screen is there */

const TerraRunStats *TerraRunGet(void)
{
    return &s_run;
}

static int Word(uint32 at)
{
    return g_ram[at] | g_ram[at + 1] << 8;
}

/* ---- file ---------------------------------------------------------------- */

#define FIELDS 6
static const char *const kField[FIELDS] = {"frames", "deaths", "jumps", "enemies", "hits", "rooms"};

static uint32_t *Field(int i)
{
    uint32_t *const at[FIELDS] = {&s_run.frames, &s_run.deaths, &s_run.jumps,
                                  &s_run.enemies, &s_run.hits, &s_run.rooms};
    return at[i];
}

static bool Path(char *out, size_t size)
{
    if (!TerraSeedActive() || !TerraSeedId())
        return false;
    snprintf(out, size, "%s/%08X.run", TerraSeedRunDir(), (unsigned)TerraSeedId());
    return true;
}

static void Load(void)
{
    char path[64], name[16];
    unsigned long value;
    memset(&s_run, 0, sizeof s_run);
    FILE *f = Path(path, sizeof path) ? fopen(path, "r") : NULL;
    if (!f)
        return;
    while (fscanf(f, "%15s %lu", name, &value) == 2)
        for (int i = 0; i < FIELDS; i++)
            if (strcmp(name, kField[i]) == 0)
                *Field(i) = (uint32_t)value;
    fclose(f);
}

static void Save(void)
{
    char path[64];
    FILE *f = Path(path, sizeof path) ? TerraFileBegin(path, "w") : NULL;
    s_changed = false;
    if (!f)
        return;
    for (int i = 0; i < FIELDS; i++)
        fprintf(f, "%s %lu\n", kField[i], (unsigned long)*Field(i));
    TerraFileCommit(f, path);
}

/* ---- numbers ------------------------------------------------------------- */

void TerraRunTime(char *out, size_t size)
{
    const uint32_t s = (uint32_t)(s_run.frames / 60.0988);
    snprintf(out, size, "%02u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
}

void TerraRunGift(uint32_t site)
{
    for (int i = 0; i < GIFTS && TerraSeedGiftSite(i); i++)
        if (TerraSeedGiftSite(i) == site)
            TerraSetFlag(GiftFlag(i), true);
}

int TerraRunGiftFlag(uint32_t site)
{
    for (int i = 0; i < GIFTS && TerraSeedGiftSite(i); i++)
        if (TerraSeedGiftSite(i) == site)
            return GiftFlag(i);
    return -1;
}

/* Every place of the seed that gave its item adds to found[item]; n: all of them
 * but the excluded ones. */
static int Found(int *found, int count)
{
    uint16 item;
    int n = 0;
#define GAVE(kind, key, has, flag) do { if ((has) && (flag)) { \
        n += !TerraSeedExcluded(kind, key); if (item < count) found[item]++; } } while (0)
    for (int i = 1; i <= TERRA_TOWERS; i++) {
        GAVE('t', i, TerraSeedTower(i, &item), TerraTowerDone(i));
    }
    for (int i = 1; i <= TERRA_EVENTS; i++)
        GAVE('e', i, TerraSeedEvent(i, &item), TerraReviveDone(i));
    for (int i = 0; i < 0x200; i++)
        GAVE('c', i, TerraSeedChest((uint16)i, &item), TerraFlag(i + 0x500));
    for (int i = 0; i < 0x100; i++)
        GAVE('r', i, TerraSeedRock(i, &item), TerraRockTaken(i));
    for (int i = 1; i < TERRA_MAX_SHOPS; i++) {
        const TerraShopPlace *s = TerraSeedShop(i);
        item = s ? s->item : 0;
        GAVE('s', i, s, TerraShopSold(i));
    }
    for (int i = 0; i < GIFTS && TerraSeedGiftSite(i); i++)
        GAVE('g', (int)TerraSeedGiftSite(i), TerraSeedGift(TerraSeedGiftSite(i), &item), TerraFlag(GiftFlag(i)));
#undef GAVE
    return n;
}

bool TerraRunDone(char kind, int key)
{
    switch (kind) {
    case 'c': return TerraFlag(key + 0x500);
    case 'r': return TerraRockTaken(key);
    case 't': return TerraTowerDone(key);
    case 'e': return TerraReviveDone(key);
    case 's': return TerraShopSold(key);
    }
    for (int i = 0; i < GIFTS && TerraSeedGiftSite(i); i++)
        if (TerraSeedGiftSite(i) == (uint32)key)
            return TerraFlag(GiftFlag(i));
    return false;
}

int TerraRunFound(int want)
{
    int found[0xC0] = {0};
    const int n = Found(found, 0xC0);
    return want < 0 ? n : want < 0xC0 ? found[want] : 0;
}

void TerraRunFoundItems(int *found, int count)
{
    Found(found, count);
}

void TerraRunChecks(int *done, int *all)
{
    *done = TerraRunFound(-1);
    *all = TerraSeedPlaceCount();
}

/* ---- credits ------------------------------------------------------------- */

/*
 * The text of the rolling credits: "/n" colour, "\" next line, "=" end of a
 * page, "/$80=" end of a part. Every part is followed by a fixed wait, which
 * leaves the first and the last one time for one more page. Lines are centred.
 * Its letters are those of ASCII from $30 on; ";" is a slash.
 */
#define CREDITS           0x87ED24u
#define CREDITS_SIZE      0x634
#define CREDITS_ROOM      0x900
#define OUR_CREDITS       0xA3CE60u     /* unused part of the ROM */

typedef struct Patch {
    uint32 addr;
    int len;
    uint8 vanilla[2], ours[2];
} Patch;

static const Patch kPatch[] = {
    {0x87CF0F, 2, {0x24, 0xED}, {0x60, 0xCE}},  /* where the text is: address, bank */
    {0x87EC02, 1, {0x87}, {0xA3}},
};
#define PATCHES (int)(sizeof kPatch / sizeof kPatch[0])

static bool s_patched;

static void PatchCredits(bool on)
{
    static uint8 saved[PATCHES][2];
    if (s_patched == on)
        return;
    for (int i = 0; on && i < PATCHES; i++) {
        if (memcmp(RomPtr(kPatch[i].addr), kPatch[i].vanilla, (size_t)kPatch[i].len) != 0) {
            fprintf(stderr, "[terra] credits: unexpected bytes at $%06X, left alone\n",
                    (unsigned)kPatch[i].addr);
            fflush(stderr);
            return;
        }
    }
    for (int i = 0; i < PATCHES; i++) {
        uint8 *p = RomPtr(kPatch[i].addr);
        if (on)
            memcpy(saved[i], p, (size_t)kPatch[i].len);
        memcpy(p, on ? kPatch[i].ours : saved[i], (size_t)kPatch[i].len);
    }
    s_patched = on;
}

static void WriteCredits(void)
{
    static const char kEndOfPart[] = "/\x80=";
    const uint8 *from = RomPtr(CREDITS);
    uint8 *to = RomPtr(OUR_CREDITS);
    char names[80], page[160];
    int done, all, pages = 0, parts = 0, n = 0;
    const uint32_t s = (uint32_t)(s_run.frames / 60.0988);

    TerraRunChecks(&done, &all);
    const int names_len = snprintf(names, sizeof names, "/%cTERRAFORMER\\/%cZURAI=", 4, 1);
    const int page_len = snprintf(page, sizeof page,
                                  "/%cYOUR JOURNEY\\/%cCHECKS %d;%d\\DEATHS %u   JUMPS %u\\TIME %uH %02uM %02uS=",
                                  4, 1, done, all, (unsigned)s_run.deaths, (unsigned)s_run.jumps,
                                  (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    for (int i = 0; i < CREDITS_SIZE && n < CREDITS_ROOM; i++) {
        if (memcmp(from + i, kEndOfPart, 3) == 0 && ++parts == 5) {
            memcpy(to + n, page, (size_t)page_len);
            n += page_len;
        }
        to[n++] = from[i];
        if (from[i] == '=' && ++pages == 1) {
            memcpy(to + n, names, (size_t)names_len);
            n += names_len;
        }
    }
    for (int i = 0; i < n; i++)     /* 4 stood for 0, which ends a string */
        if (to[i] == 4)
            to[i] = 0;
}

/* ---- last screen --------------------------------------------------------- */

static void Plot(int x, int y, int color)
{
    Ppu *ppu = g_ppu;
    x += ppu->extraFrameLeft;
    if (y < 0 || y >= 224 || x < 0 || (size_t)(x + 1) * 4 > ppu->renderPitch)
        return;
    uint8 *p = ppu->renderBuffer + (size_t)y * ppu->renderPitch + (size_t)x * 4;
    p[0] = (uint8)color;
    p[1] = (uint8)(color >> 8);
    p[2] = (uint8)(color >> 16);
    p[3] = 0xFF;
}

enum { GOLD = 0xFFDE31, WHITE = 0xFFFFFF, LIGHT = 0xD6C69C, SHADE = 0x5A4A21 };

static void Centered(int y, const char *text, int color)
{
    TerraText((256 - TerraText(0, 0, text, 0, 0, NULL)) / 2, y, text, color, SHADE, Plot);
}

static void Row(int *y, const char *label, const char *value)
{
    TerraText(44, *y, label, LIGHT, SHADE, Plot);
    TerraText(212 - TerraText(0, 0, value, 0, 0, NULL), *y, value, WHITE, SHADE, Plot);
    *y += 17;
}

void TerraRunDraw(void)
{
    char text[64];
    int done, all, y = 50;
    if (!s_shown || !PpuPixelsRequested() || !g_ppu->renderBuffer)
        return;
    memset(g_ppu->renderBuffer, 0, (size_t)g_ppu->renderPitch * 224);
    Centered(8, "Randomizer complete!", GOLD);
    snprintf(text, sizeof text, "Seed %.20s", TerraSeedName());
    Centered(26, text, LIGHT);
    TerraRunTime(text, sizeof text);
    Row(&y, "Time", text);
    TerraRunChecks(&done, &all);
    snprintf(text, sizeof text, "%d/%d", done, all);
    Row(&y, "Checks", text);
    const struct { const char *label; uint32_t n; } rows[] = {
        {"Deaths", s_run.deaths}, {"Hits taken", s_run.hits}, {"Enemies beaten", s_run.enemies},
        {"Jumps", s_run.jumps}, {"Rooms entered", s_run.rooms}, {"Level", g_ram[LEVEL]},
    };
    for (int i = 0; i < (int)(sizeof rows / sizeof rows[0]); i++) {
        snprintf(text, sizeof text, "%u", (unsigned)rows[i].n);
        Row(&y, rows[i].label, text);
    }
    Centered(196, "Thanks for playing!", GOLD);
    if (s_shown < FADE_IN) {
        uint8 *p = g_ppu->renderBuffer;
        for (size_t i = 0; i < (size_t)g_ppu->renderPitch * 224; i++)
            if (i % 4 != 3)
                p[i] = (uint8)(p[i] * s_shown / FADE_IN);
    }
}

static void LastScreen(void)
{
    static int held;
    const int pads = Word(PADS), fresh = pads & ~held;
    held = pads;
    if (Word(MAP_NOW) != MAP_THE_END || !TerraFlag(FLAG_ENDING) || !TerraFlag(FLAG_DOOR)) {
        s_shown = 0;
        return;
    }
    /* The picture goes dark behind Elle; the numbers come instead of "THE END". */
    if (!s_shown && PPU_brightness(g_ppu))
        return;
    if (++s_shown > 120 && fresh) {
        s_shown = 0;
        RtlReset(1);    /* to the title, as the player would do here */
    }
}

/* ---- once per frame ------------------------------------------------------ */

void TerraRunInit(void)
{
    PatchCredits(TerraSeedActive());
    Load();
    s_changed = false;
    s_fresh = true;
}

void TerraRunStateLoaded(void)
{
    s_fresh = true;
}

void TerraRunFlush(void)
{
    if (s_changed)
        Save();
}

void TerraRunReset(void)
{
    memset(&s_run, 0, sizeof s_run);
    Save();
}

static bool s_playing;

bool TerraRunPlaying(void)
{
    return s_playing;
}

void TerraRunPoll(void)
{
    static int last_map, last_hp, last_air;
    static uint32_t last_exp;
    if (!TerraSeedActive()) {
        s_shown = 0;
        s_playing = false;
        return;
    }
    LastScreen();

    const int map = Word(MAP_NOW), hp = Word(HP), air = Word(ACTIONS) & JUMPS;
    const uint32_t exp = (uint32_t)Word(EXP) | (uint32_t)g_ram[EXP + 2] << 16;
    const bool was = s_playing && !s_fresh;
    s_fresh = false;
    s_playing = map >= MAP_OVERWORLD && map != MAP_SAVE_SCREEN && map != MAP_ENDING &&
              map != MAP_THE_END && Word(MAX_HP) > 0;
    if (map == MAP_ENDING && last_map != map) {
        Save();
        WriteCredits();
    }
    if (s_playing) {
        s_run.frames++;
        s_changed = true;
        if (was) {
            s_run.deaths += last_hp > 0 && hp == 0;
            s_run.hits += hp < last_hp;
            s_run.enemies += exp > last_exp;
            s_run.jumps += map >= MAP_FIRST_ROOM && map == last_map && !last_air && air;
            s_run.rooms += map != last_map;
        }
    }
    if (s_changed && (s_run.frames % SAVE_EVERY == 0 || !s_playing))
        Save();
    last_map = map;
    last_hp = hp;
    last_air = air;
    last_exp = exp;
}
