/* Enemizer (experimental), see terra_enemy.h.
 *
 * A sprite record, as $C0:FA65 reads it, one part after the other:
 *
 *   frames      ptr3 to packed frames, 1 byte (bits 4-6: where their parts
 *               go), the type ($8D:BCC3); or $FFFF: those of the one before
 *   parts       ptr3 to packed sprite parts, or $FFFF
 *   palette     $80|set ($80:FC72), first, count, to which (OAM palette),
 *               or another form without $80, or $FFFF
 *   tiles       from where (64 bytes), to where (64 bytes, enemy half of
 *               the sprite VRAM), $80|size (64 bytes) and a sheet ($80:FDA4)
 *               or size and a ptr3; or $FFFF: they are there already
 *
 * The parts name their tiles by number, so an enemy works only where its
 * tiles go where they always go: a room can have up to four kinds whose tiles
 * and palettes are apart. Each enemy draws one of these by itself. The packed
 * frames go one after the other to $7E:7000, the room's map lies behind them,
 * so a room must load each record only once. The game shares one only with the
 * enemy right before; TerraEnemyLoad below lets any later one have it.
 */

#include "terra_enemy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "terra_seed.h"
#include "types.h"

#define TABLE_A     0x828000u   /* lists of objects, by map */
#define TABLE_B     0x838000u
#define MAPS        1136
#define RECORDS_LO  0x82E900u   /* the enemies' sprite records */
#define RECORDS_HI  0x82F500u
#define TYPES       0x63
#define FIRST_BOSS  0x3C
#define LAST_BOSS   0x49
#define MAX_ENEMIES 1400
#define FRAMES_ROOM 0x3000      /* $7E:7000 to the room's map at $7E:A000 */

typedef struct Enemy {
    uint32 at;          /* the entry */
    uint32 record;      /* its sprite record, its own or of one before */
    uint32 shows;       /* the record it shows now */
    int map, type;
    uint8 vanilla[7];   /* argument, script, sprite record as the entry has them */
} Enemy;

static Enemy s_enemy[MAX_ENEMIES];
static int s_count;
static int s_others[MAPS];      /* bytes of frames the other objects of a map load */
static int s_like[TYPES];       /* the model of each type, + 1, see ChooseModels */

static int Word(uint32 a)
{
    const uint8 *p = RomPtr(a);
    return p[0] | p[1] << 8;
}

static uint32 Long(uint32 a)
{
    const uint8 *p = RomPtr(a);
    return p[0] | p[1] << 8 | (uint32)p[2] << 16;
}

static bool IsBoss(int type) { return type >= FIRST_BOSS && type <= LAST_BOSS; }

/* How many bytes of frames a record unpacks to $7E:7000 (0: none). */
static int FrameBytes(uint32 r)
{
    return Word(r) == 0xFFFF ? 0 : Word(Long(r) + 1);
}

/* Whether the record brings its own tiles (see above). */
static bool Whole(uint32 r)
{
    r += Word(r) == 0xFFFF ? 2 : 5;                         /* frames */
    r += Word(r) == 0xFFFF ? 2 : 3;                         /* parts */
    r += Word(r) == 0xFFFF ? 2 : *RomPtr(r) & 0x80 ? 4 : 7; /* palette */
    return Word(r) != 0xFFFF;
}

/* Not every entry with a record is one to fight: $05 shoots from the walls
 * of the towers and has no HP, $12 are rocks to push (Mu's cave), $30 has no
 * EXP either. Bosses stay. */
static bool Fights(int type)
{
    return type != 0x05 && type != 0x12 && type != 0x30 && !IsBoss(type);
}

/* Those that never show up away from home: $15 (Zue) and $29 (Norfest) stay
 * hidden in any other room, but it counts them, and its door would never open. */
static bool Travels(int type) { return type != 0x15 && type != 0x29; }

/* Entries with six bytes more: $FF has a script and a number there (what the
 * enemy leaves, once?), that stays with the new one. $C0 is something else. */
static bool Movable(const Enemy *e)
{
    return Fights(e->type) && e->vanilla[0] != 0xC0;
}

/* An entry without a sprite record of its own has that of the one before. */
static void ReadList(int map, uint32 table, uint32 first)
{
    uint32 work[16];
    int works = 0, done = 0;
    uint32 other[32];           /* the other objects counted, lists can overlap */
    int others = 0;
    work[works++] = first;
    while (done < works) {
        uint32 a = work[done++];
        uint32 record = 0;
        for (int guard = 0; guard < 128; guard++) {
            const int t = *RomPtr(a);
            if (t == 0xFF)
                break;
            if (t == 0xFA) {            /* other objects if flags are set */
                int n = 1;
                while (n < 40) {
                    const int w = Word(a + (uint32)n);
                    n += 2;
                    if (!(w >> 12 & 7))
                        break;
                }
                if (works < 16)
                    work[works++] = (table & 0xFF0000u) | (uint32)Word(a + (uint32)n);
                a += (uint32)n + 2;
                continue;
            }
            const int n = t == 0xFB || t == 0xFE ? 5 : t == 0xFC ? 1 : t == 0xFD ? 7 :
                          (*RomPtr(a + 3) & 0xC0) == 0xC0 ? 16 : 10;
            if (t < 0x80) {
                const uint32 own = Long(a + 7);
                int me = -1;
                if (own)
                    record = own;
                if (record >= RECORDS_LO && record < RECORDS_HI && s_count < MAX_ENEMIES) {
                    const int type = *RomPtr(record + 4);
                    for (int i = 0; i < s_count && me < 0; i++)
                        if (s_enemy[i].at == a)
                            me = i;
                    if (me < 0 && type > 0 && type < TYPES) {
                        me = s_count;
                        Enemy *e = &s_enemy[s_count++];
                        e->at = a;
                        e->record = e->shows = record;
                        e->map = map;
                        e->type = type;
                        memcpy(e->vanilla, RomPtr(a + 3), 7);
                    }
                }
                if (own && me < 0 && (own >> 16 == 0x82 || own >> 16 == 0x83)) {
                    bool seen = false;
                    for (int i = 0; i < others && !seen; i++)
                        seen = other[i] == a;
                    if (!seen && others < 32) {
                        other[others++] = a;
                        s_others[map] += FrameBytes(own);
                    }
                }
            }
            a += (uint32)n;
        }
    }
}

/* The model of each type: of the enemies that load their own tiles, the
 * script and record most of them have. The first one may be special: the
 * first $1E (Louran) takes Ark out of the room. */
static void ChooseModels(void)
{
    int best[TYPES] = {0};
    for (int i = 0; i < s_count; i++) {
        const Enemy *e = &s_enemy[i];
        if ((e->vanilla[0] & 0xC0) == 0xC0 || !Whole(e->record))
            continue;
        int n = 0;
        for (int k = 0; k < s_count; k++)
            n += s_enemy[k].type == e->type && !memcmp(s_enemy[k].vanilla + 1, e->vanilla + 1, 3);
        if (n > best[e->type]) {
            best[e->type] = n;
            s_like[e->type] = i + 1;
        }
    }
}

static void ReadAll(void)
{
    for (int m = 0; m < MAPS; m++) {
        const uint32 tables[2] = {TABLE_A, TABLE_B};
        for (int k = 0; k < 2; k++) {
            const int p = Word(tables[k] + 2u * (unsigned)m);
            if (p >= 0x8000)
                ReadList(m, tables[k], (tables[k] & 0xFF0000u) | (uint32)(p + 2));
        }
    }
}

/* Enemy i becomes one of type `type`: its script and its whole record, so its
 * tiles go where they always go. The top two bits of the argument stay: $80
 * makes it one of those that the room counts ($C0:F94D, $0498, a door may
 * wait for them), $C0 six bytes more in the list, kept with the whole
 * argument. */
static void Become(int i, int type)
{
    const Enemy *e = &s_enemy[i], *like = &s_enemy[s_like[type] - 1];
    uint8 *p = RomPtr(e->at);
    if ((e->vanilla[0] & 0xC0) != 0xC0)
        p[3] = (uint8)((e->vanilla[0] & 0xC0) | (like->vanilla[0] & 0x3F));
    memcpy(p + 4, like->vanilla + 1, 3);
    s_enemy[i].shows = like->record;
}

/* The records into the entries of a map. The original names none (0) for what
 * the enemy before has; with others in between that would be a wrong one. */
static void PutRecords(int map)
{
    for (int i = 0; i < s_count; i++) {
        const Enemy *e = &s_enemy[i];
        if (e->map != map)
            continue;
        uint8 *p = RomPtr(e->at) + 7;
        p[0] = (uint8)e->shows;
        p[1] = (uint8)(e->shows >> 8);
        p[2] = (uint8)(e->shows >> 16);
    }
}

static unsigned Next(unsigned *x)
{
    *x ^= *x << 13;
    *x ^= *x >> 17;
    *x ^= *x << 5;
    return *x;
}

/* Where a model's tiles go (64 bytes each, in the enemy half of the sprite
 * VRAM) and which OAM palette it fills; false: it brings no tiles. */
typedef struct Look { int from, to, palette; } Look;

static bool LookOf(uint32 r, Look *l)
{
    r += Word(r) == 0xFFFF ? 2 : 5;                         /* frames */
    r += Word(r) == 0xFFFF ? 2 : 3;                         /* parts */
    l->palette = -1;
    if (Word(r) == 0xFFFF) {
        r += 2;
    } else if (*RomPtr(r) & 0x80) {
        l->palette = *RomPtr(r + 3) >> 1 & 7;
        r += 4;
    } else {
        l->palette = *RomPtr(r + 6) >> 1 & 7;
        r += 7;
    }
    if (Word(r) == 0xFFFF)
        return false;
    l->from = RomPtr(r)[1];
    l->to = l->from + (RomPtr(r)[2] & 0x7F);
    return true;
}

/* Whether two records can share a room: their tiles and palettes apart. */
static bool Apart(uint32 a, uint32 b)
{
    Look x, y;
    if (!LookOf(a, &x) || !LookOf(b, &y))
        return false;
    return (x.to <= y.from || y.to <= x.from) && (x.palette < 0 || x.palette != y.palette);
}

static uint32 ModelOf(int type) { return s_enemy[s_like[type] - 1].record; }

/* Whether a type can stand beside the enemies of the map that stay. One of
 * those without tiles of its own ($04 in towers 3 and 4) needs the ones of the
 * enemies before it: nothing fits there. */
static bool FitsStaying(int map, int type)
{
    for (int i = 0; i < s_count; i++)
        if (s_enemy[i].map == map && !Movable(&s_enemy[i]) && !Apart(ModelOf(type), s_enemy[i].record))
            return false;
    return true;
}

/* What a map has to unpack in any case: other objects and enemies that stay. */
static int FramesStaying(int map)
{
    uint32 seen[16];
    int n = 0, sum = s_others[map];
    for (int i = 0; i < s_count; i++) {
        const Enemy *e = &s_enemy[i];
        bool known = e->map != map || Movable(e);
        for (int k = 0; k < n && !known; k++)
            known = seen[k] == e->record;
        if (known || n == 16)
            continue;
        seen[n++] = e->record;
        sum += FrameBytes(e->record);
    }
    return sum;
}

/* The kinds of a map, for "all:<seed>": as many as go together, up to KINDS.
 * None: the map stays as it is. */
#define KINDS 4
static int Plan(unsigned *rng, int map, int *kind)
{
    int pool[TYPES], k = 0, n = 0;
    for (int t = 1; t < TYPES; t++)
        if (s_like[t] && Fights(t) && Travels(t) && FitsStaying(map, t))
            pool[k++] = t;
    int room = FRAMES_ROOM - FramesStaying(map);
    while (k && n < KINDS) {
        const int at = (int)(Next(rng) % (unsigned)k), t = pool[at];
        pool[at] = pool[--k];
        bool fits = FrameBytes(ModelOf(t)) <= room;
        for (int j = 0; j < n && fits; j++)
            fits = Apart(ModelOf(t), ModelOf(kind[j]));
        if (!fits)
            continue;
        room -= FrameBytes(ModelOf(t));
        kind[n++] = t;
    }
    return n;
}

/* "<map>:<type>,...": every enemy of the map becomes that type (for tests). */
static int ByMap(const char *spec, int map)
{
    for (const char *p = spec; *p;) {
        char *end;
        const int m = (int)strtol(p, &end, 10);
        if (*end != ':')
            break;
        const int t = (int)strtol(end + 1, &end, 16);
        if (m == map && t > 0 && t < TYPES && s_like[t] && Fights(t))
            return t;
        p = *end ? end + 1 : end;
    }
    return 0;
}

static void Apply(const char *spec)
{
    const bool all = !strncmp(spec, "all:", 4), list = getenv("TERRA_ENEMY_LIST") != NULL;
    const unsigned seed = all ? (unsigned)strtoul(spec + 4, NULL, 10) : 0;
    int swapped = 0;
    static bool done[MAPS];
    memset(done, 0, sizeof done);
    for (int first = 0; first < s_count; first++) {
        const int map = s_enemy[first].map;
        if (done[map])
            continue;
        done[map] = true;
        int kind[KINDS], n, here = 0;
        unsigned x = (seed * 2654435761u ^ (unsigned)map * 40503u) | 1u;
        for (int i = 0; i < 4; i++)
            Next(&x);
        if (all)
            n = Plan(&x, map, kind);
        else
            n = (kind[0] = ByMap(spec, map)) != 0;
        if (!n)
            continue;
        /* Everyone for themselves, but none of the kinds comes again before the
         * others have been there: two enemies are never the same if they need not be. */
        int deck[KINDS], left = 0;
        for (int i = first; i < s_count; i++) {
            if (s_enemy[i].map != map || !Movable(&s_enemy[i]))
                continue;
            if (!left)
                for (; left < n; left++)
                    deck[left] = kind[left];
            const int at = (int)(Next(&x) % (unsigned)left), t = deck[at];
            deck[at] = deck[--left];
            if (list)
                {
                if (!here)
                    fprintf(stderr, "[terra] enemizer map %d:", map);
                fprintf(stderr, " %02X>%02X", s_enemy[i].type, t);
            }
            Become(i, t);
            here++;
        }
        if (list && here)
            fputc('\n', stderr);
        if (here)
            PutRecords(map);
        swapped += here;
    }
    fprintf(stderr, "[terra] enemizer: %d enemies in the lists, %d swapped (%s)\n", s_count, swapped, spec);
    fflush(stderr);
}

/* ---- a record that is loaded already -------------------------------------
 *
 *   $80:FA65  the pointer to a record is in $66/$68, 0: as the one before
 *   $80:FA63  it is loaded
 *
 * What the next enemy without a record of its own takes over: where the frames
 * and the parts are ($BF, $48), the palette or the like ($46) and the type ($4A).
 * $BD counts the frames, it is 0 as a room begins to load. Used only while that
 * goes on, a few frames: enemies that come later load theirs as ever. */
static struct { uint32 record; uint16 has[4]; } s_loaded[32];
static int s_loads;
static uint32 s_loading;
static bool s_swapped;
static const uint8 kHas[4] = {0xBF, 0x48, 0x46, 0x4A};

static uint8 *Direct(CpuState *cpu, int at) { return cpu->ram + (uint16)(cpu->D + at); }
static uint16 Get(CpuState *cpu, int at) { return (uint16)(Direct(cpu, at)[0] | Direct(cpu, at)[1] << 8); }
static void Set(CpuState *cpu, int at, uint16 v)
{
    Direct(cpu, at)[0] = (uint8)v;
    Direct(cpu, at)[1] = (uint8)(v >> 8);
}

uint32 TerraEnemyLoad(CpuState *cpu, uint32 pc24)
{
    static int last;
    (void)pc24;
    if (!Get(cpu, 0xBD) || snes_frame_counter - last > 60 || snes_frame_counter < last)
        s_loads = 0;
    last = snes_frame_counter;
    const uint32 record = Get(cpu, 0x66) | (uint32)(Get(cpu, 0x68) & 0xFF) << 16;
    s_loading = Get(cpu, 0x66) ? record : 0;
    for (int i = 0; s_loading && i < s_loads; i++)
        if (s_loaded[i].record == record) {
            for (int k = 0; k < 4; k++)
                Set(cpu, kHas[k], s_loaded[i].has[k]);
            Set(cpu, 0x66, 0);
            s_loading = 0;
        }
    return 0;
}

uint32 TerraEnemyLoaded(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (s_loading && s_loads < (int)(sizeof s_loaded / sizeof s_loaded[0])) {
        s_loaded[s_loads].record = s_loading;
        for (int k = 0; k < 4; k++)
            s_loaded[s_loads].has[k] = Get(cpu, kHas[k]);
        s_loads++;
    }
    s_loading = 0;
    return 0;
}

/* ---- which ones ------------------------------------------------------------ */

bool g_terra_enemies;
static bool s_testing, s_stale = true;
static char s_test[64], s_now[64];

static void Restore(void)
{
    for (int i = 0; i < s_count; i++)       /* all that Become and PutRecords change */
        memcpy(RomPtr(s_enemy[i].at) + 3, s_enemy[i].vanilla, 7);
    s_count = 0;
}

void TerraEnemyReset(void)
{
    Restore();
    s_stale = true;
}

void TerraEnemyTest(const char *spec)
{
    s_testing = spec && strcmp(spec, "menu");
    snprintf(s_test, sizeof s_test, "%s", spec && strcmp(spec, "-") ? spec : "");
}

void TerraEnemyPoll(void)
{
    char want[sizeof s_now] = "";
    const char *dev = getenv("TERRA_ENEMY_SWAP");
    if (s_testing)
        snprintf(want, sizeof want, "%s", s_test);
    else if (dev && *dev)
        snprintf(want, sizeof want, "%s", dev);
    else if (g_terra_enemies)
        snprintf(want, sizeof want, "all:%u", (unsigned)TerraSeedId());
    if (!s_stale && !strcmp(want, s_now))
        return;
    s_stale = false;
    snprintf(s_now, sizeof s_now, "%s", want);
    Restore();
    if ((want[0] != 0) != s_swapped) {
        s_swapped = want[0] != 0;
        s_loads = 0;
        snes_mod_hook_arm(0x80FA65u, s_swapped);
        snes_mod_hook_arm(0x80FA63u, s_swapped);
    }
    if (!s_swapped)
        return;
    memset(s_others, 0, sizeof s_others);
    memset(s_like, 0, sizeof s_like);
    ReadAll();
    ChooseModels();
    static bool listed;
    if (getenv("TERRA_ENEMY_LIST") && !listed) {
        FILE *f = fopen("enemies.txt", "w");
        for (int i = 0; f && i < s_count; i++)
            fprintf(f, "%d %06X %02X %06X\n", s_enemy[i].map, s_enemy[i].at, s_enemy[i].type, s_enemy[i].record);
        if (f)
            fclose(f);
        listed = true;
    }
    Apply(want);
}
