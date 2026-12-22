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
 * tiles go where they always go. The packed frames go one after the other to
 * $7E:7000, the room's map lies behind them: a room must load each record only
 * once (PutRecords), or its map breaks.
 */

#include "terra_enemy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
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
    int before;         /* the enemy before it whose record it could share, or -1 */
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
        int before = -1;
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
                        e->before = before;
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
                if (own || me >= 0)     /* others leave what is loaded alone */
                    before = me;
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

/* The records into the entries. A room loads a record for each entry that
 * names one, and has little room for that, so an enemy that shows the same as
 * the one before names none (0), as in the original. */
static void PutRecords(void)
{
    for (int i = 0; i < s_count; i++) {
        const Enemy *e = &s_enemy[i], *b = e->before >= 0 ? &s_enemy[e->before] : NULL;
        if (e->shows == e->record && (!b || b->shows == b->record))
            continue;
        const uint32 v = b && b->shows == e->shows ? 0 : e->shows;
        uint8 *p = RomPtr(e->at) + 7;
        p[0] = (uint8)v;
        p[1] = (uint8)(v >> 8);
        p[2] = (uint8)(v >> 16);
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

/* The record an enemy shows with this plan. */
static uint32 Shown(const Enemy *e, const int *from, const int *to, int n)
{
    if (Movable(e))
        for (int j = 0; j < n; j++)
            if (from[j] == e->type)
                return ModelOf(to[j]);
    return e->record;
}

/* Whether the frames of all the map loads fit before the room's map; one byte
 * more and the map breaks. Loads as PutRecords writes them. */
static bool FramesFit(int map, const int *from, const int *to, int n)
{
    int sum = s_others[map];
    for (int i = 0; i < s_count; i++) {
        const Enemy *e = &s_enemy[i], *b = e->before >= 0 ? &s_enemy[e->before] : NULL;
        if (e->map != map)
            continue;
        const uint32 now = Shown(e, from, to, n), last = b ? Shown(b, from, to, n) : 0;
        const bool same = now == e->record && (!b || last == b->record);
        const uint32 own = e->vanilla[4] | e->vanilla[5] << 8 | (uint32)e->vanilla[6] << 16;
        if (same ? own != 0 : last != now)
            sum += FrameBytes(now);
    }
    return sum <= FRAMES_ROOM;
}

/* One draw for a map: each type becomes one that fits beside the others; when
 * none does, the first again. */
static void Draw(unsigned *rng, int map, const int *pool, int k, int *from, int *to, int *n)
{
    unsigned x = *rng;
    *n = 0;
    for (int i = 0; i < s_count; i++) {
        const Enemy *e = &s_enemy[i];
        if (e->map != map || !Movable(e))
            continue;
        bool known = false;
        for (int j = 0; j < *n && !known; j++)
            known = from[j] == e->type;
        if (known || *n == 8)
            continue;
        int pick = 0;
        for (int tries = 0; tries < 24 && !pick; tries++) {
            const int t = pool[Next(&x) % (unsigned)k];
            bool fits = true;
            for (int j = 0; j < *n && fits; j++)
                fits = t == to[j] || Apart(ModelOf(t), ModelOf(to[j]));
            if (fits)
                pick = t;
        }
        from[*n] = e->type;
        to[*n] = pick ? pick : *n ? to[0] : pool[Next(&x) % (unsigned)k];
        (*n)++;
    }
    *rng = x;
}

/* What the types of one map become, for "all:<seed>": the first draw whose
 * frames fit. None (n = 0): the map stays as it is. */
static void Plan(unsigned seed, int map, int *from, int *to, int *n)
{
    int pool[TYPES], k = 0;
    *n = 0;
    for (int t = 1; t < TYPES; t++)
        if (s_like[t] && Fights(t) && FitsStaying(map, t))
            pool[k++] = t;
    if (!k)
        return;
    unsigned x = seed * 2654435761u ^ (unsigned)map * 40503u | 1u;
    for (int i = 0; i < 4; i++)
        Next(&x);
    for (int tries = 0; tries < 100; tries++) {
        Draw(&x, map, pool, k, from, to, n);
        if (FramesFit(map, from, to, *n))
            return;
    }
    *n = 0;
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
    const bool all = !strncmp(spec, "all:", 4);
    const unsigned seed = all ? (unsigned)strtoul(spec + 4, NULL, 10) : 0;
    int from[8], to[8], n = 0, map = -1, swapped = 0;
    for (int i = 0; i < s_count; i++) {
        const Enemy *e = &s_enemy[i];
        if (!Movable(e))
            continue;
        if (all && e->map != map) {
            map = e->map;
            Plan(seed, map, from, to, &n);
            if (getenv("TERRA_ENEMY_LIST")) {
                fprintf(stderr, "[terra] enemizer map %d:", map);
                for (int j = 0; j < n; j++)
                    fprintf(stderr, " %02X>%02X", from[j], to[j]);
                fputc('\n', stderr);
            }
        }
        int type = 0;
        if (all) {
            for (int j = 0; j < n; j++)
                if (from[j] == e->type)
                    type = to[j];
        } else {
            type = ByMap(spec, e->map);
        }
        if (type) {
            Become(i, type);
            swapped++;
        }
    }
    PutRecords();
    fprintf(stderr, "[terra] enemizer: %d enemies in the lists, %d swapped (%s)\n", s_count, swapped, spec);
    fflush(stderr);
}

void TerraEnemySet(const char *spec)
{
    static bool read;
    const bool any = spec && *spec;
    if (!read && !any)
        return;
    if (!read) {
        ReadAll();
        ChooseModels();
        read = true;
    }
    for (int i = 0; i < s_count; i++) {     /* all that Become and PutRecords change */
        memcpy(RomPtr(s_enemy[i].at) + 3, s_enemy[i].vanilla, 7);
        s_enemy[i].shows = s_enemy[i].record;
    }
    if (any)
        Apply(spec);
}

void TerraEnemyPoll(void)
{
    static bool done;
    if (done)
        return;
    done = true;
    const char *spec = getenv("TERRA_ENEMY_SWAP");
    if (!spec || !*spec)
        return;
    TerraEnemySet(spec);
    if (getenv("TERRA_ENEMY_LIST")) {
        FILE *f = fopen("enemies.txt", "w");
        for (int i = 0; f && i < s_count; i++)
            fprintf(f, "%d %06X %02X %06X\n", s_enemy[i].map, s_enemy[i].at, s_enemy[i].type, s_enemy[i].record);
        if (f)
            fclose(f);
    }
}
