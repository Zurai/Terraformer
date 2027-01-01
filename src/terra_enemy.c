/* Enemizer (experimental), see terra_enemy.h.
 *
 * A sprite record, as $C0:FA65 reads it, one part after the other:
 *
 *   frames      ptr3 to packed frames, 1 byte (bits 4-6: where their
 *               animations are; 2: at a place the room fills, and the next
 *               part is not there at all), the type ($8D:BCC3); or $FFFF:
 *               those of the one before
 *   animations  ptr3, packed, or $FFFF
 *   palette     $80|set ($80:FC72), first, colours / 8, to which (OAM palette
 *               * 2), or another form without $80, or $FFFF
 *   tiles       from where, to where, $80|size and a sheet ($80:FDA4) or size
 *               and a ptr3; or $FFFF: they are there already
 *
 * Tiles come in blocks of two rows, 32 tiles: "to" counts 16 per block, but the
 * size only 8, it is that of one row ($80:FE0E moves both). The enemies' half of
 * the sprite VRAM has eight blocks. An object whose first byte is even uses the
 * other half.
 *
 * As a record is loaded, the game moves the tile numbers and palettes in its
 * frames to where they went ($80:FE8F). One without tiles goes by what the
 * record before it left in $C5-$CB.
 *
 * Many records load all eight blocks and show only a few. In a room with other
 * enemies each loads just the blocks that its frames show, so up to four kinds
 * fit, with blocks and palettes of their own, beside the objects that stay. No
 * script loads more later: shots and the like are among the frames. The packed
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
#include "terra_select.h"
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
/* What a record shows and loads. Blocks and palettes are bits. */
typedef struct Look {
    uint32 record;
    uint32 tiles;           /* where its tiles part is, 0: it has none */
    uint8 full, shows;      /* blocks it loads, blocks its frames show */
    uint8 fills, colours;   /* palettes it fills, palettes its frames use */
} Look;

/* What the loader keeps from one record to the next. */
typedef struct Left { uint16 c5, c7, c9, cb; } Left;

/* The objects of a room that stay as they are, by record. */
typedef struct Stay {
    int map;
    Look look;
    Left left;              /* what the original leaves for it */
    bool enemies;           /* in the enemies' half */
} Stay;

#define MAX_STAY 1600
static Stay s_stay[MAX_STAY];
static int s_stays;
static uint8 s_gone[MAPS], s_gone_colours[MAPS];    /* blocks, palettes of the enemies that go */
static uint8 s_kept[MAPS];      /* blocks that stay */
static bool s_changed[MAPS];    /* the map has other enemies now */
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

/* ---- what a record needs --------------------------------------------------- */

/* All blocks from the first to the last: a record can only load them in one go. */
static uint8 Cover(uint8 blocks)
{
    int first = 0, last = 7;
    if (!blocks)
        return 0;
    while (!(blocks >> first & 1))
        first++;
    while (!(blocks >> last & 1))
        last--;
    return (uint8)((0xFF << first) & (0xFF >> (7 - last)));
}

/* Its animations are where the room keeps some: nothing for another room. */
static bool Bound(uint32 r)
{
    return Word(r) != 0xFFFF && (*RomPtr(r + 3) >> 4 & 7) == 2;
}

/* Which blocks and palettes the frames at `packed` show, once moved. */
static void Shown(uint32 packed, const Left *left, Look *l)
{
    static uint8 f[0x10000];
    const int size = Word(packed + 1);
    memset(f, 0, 64);
    const int got = (int)TerraUnpack(packed, f, (size_t)size);
#define AT(a) ((a) + 1 < got ? f[a] | f[(a) + 1] << 8 : 0xFFFF)
    int x = AT(AT(0) - 2);          /* the first frame: 16 bytes, how many parts, 7 bytes each */
    const int from = left->c9 | (left->c5 ? left->c5 : AT(x + 0x16) & 0x0E00);
    const int to = left->cb | left->c7;
    for (int guard = 0; guard < 512 && x + 0x11 <= got; guard++) {
        const int n = f[x + 0x10];
        for (int i = 0; i < n; i++) {
            const int a = AT(x + 0x11 + 7 * i + 5) - from + to, block = (a & 0x1FF) >> 5;
            /* Tiles that it does not load belong to frames for another place. */
            if (block > 7 || (l->tiles && !(l->full >> block & 1)))
                continue;
            l->shows |= (uint8)(1 << block);
            l->colours |= (uint8)(1 << (a >> 9 & 7));
        }
        x += 0x11 + 7 * n;
        if (AT(x) == 0xFFFF)
            break;
    }
#undef AT
}

/* What a sprite record loads and shows. left: the parts that go on from the record loaded
 * before, if this one does not name them; it is changed to what the next one finds. */
static Look LookOf(uint32 record, Left *left)
{
    static struct { Look look; Left left; } known[1024];    /* those that need nothing from before */
    Look l = {record};
    uint32 r = record, packed = 0;
    const unsigned slot = (record ^ record >> 10) & 1023;
    if (known[slot].look.record == record) {
        *left = known[slot].left;
        return known[slot].look;
    }
    if (Word(r) == 0xFFFF) {
        r += 2;
    } else {
        packed = Long(r);
        r += 5;
    }
    if (!Bound(record))
        r += Word(r) == 0xFFFF ? 2 : 3;
    if (Word(r) == 0xFFFF) {
        r += 2;
    } else {
        const bool set = *RomPtr(r) & 0x80;     /* source, first, colours, to which */
        const uint8 *p = RomPtr(r + (set ? 1 : 4));
        left->c5 = *RomPtr(r) & 0x40 ? (uint16)((p[0] & 0x0E) << 8) : 0;
        left->c7 = (uint16)((p[2] & 0x0E) << 8);
        for (int k = 0; k < (p[1] > 2 ? p[1] / 2 : 1); k++)
            l.fills |= (uint8)(1 << (p[2] >> 1 & 7) << k);
        r += set ? 4 : 7;
    }
    if (Word(r) != 0xFFFF) {
        const uint8 *p = RomPtr(r);
        const int to = p[1], size = p[2] & 0x7F;
        l.tiles = r;
        left->c9 = (uint16)(p[0] * 2);
        left->cb = (uint16)(to * 2);
        for (int k = to / 16; k < 8 && k * 16 < to + size * 2; k++)
            l.full |= (uint8)(1 << k);
    }
    if (packed)
        Shown(packed, left, &l);
    if (l.tiles && l.fills) {
        known[slot].look = l;
        known[slot].left = *left;
    }
    return l;
}

/* Whether the record brings its own tiles. */
static bool Whole(uint32 r)
{
    Left left = {0};
    return LookOf(r, &left).tiles != 0;
}

/* Not every entry with a record is one to fight: $05 shoots from the walls
 * of the towers and has no HP, $12 are rocks to push (Mu's cave), $30 has no
 * EXP either. Bosses stay. */
static bool Fights(int type)
{
    return type != 0x05 && type != 0x12 && type != 0x30 && !IsBoss(type);
}

/* Those that never show up away from home: $15 (Zue) and $29 (Norfest) stay
 * hidden in any other room, but it counts them, and its door would never open.
 * $38 (Sylvain Castle) is a riddle, not a fight: four ladies around Ark, and he
 * has to hit the right one three times. Two of these at once cannot be solved. */
static bool Travels(int type) { return type != 0x15 && type != 0x29 && type != 0x38; }

/* Entries with six bytes more: $FF has a script and a number there (what the
 * enemy leaves, once?), that stays with the new one. $C0 is something else.
 * An even first byte: its tiles are in the other half. */
static bool Movable(const Enemy *e)
{
    return Fights(e->type) && e->vanilla[0] != 0xC0 && (*RomPtr(e->at) & 1);
}

/* An entry without a sprite record of its own has that of the one before. */
static void ReadList(int map, uint32 table, uint32 first)
{
    Left left = {0};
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
                if (own >> 16 == 0x82 || own >> 16 == 0x83) {
                    const Left before = left;
                    const Look l = LookOf(own, &left);
                    if (me >= 0 && Movable(&s_enemy[me])) {
                        s_gone[map] |= l.full;
                        s_gone_colours[map] |= l.fills;
                    } else if (s_stays < MAX_STAY) {
                        s_stay[s_stays++] = (Stay){map, l, before, (t & 1) != 0};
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
        if ((e->vanilla[0] & 0xC0) == 0xC0 || Bound(e->record) || !Whole(e->record))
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

static uint32 ModelOf(int type) { return s_enemy[s_like[type] - 1].record; }

/* What a kind takes of a room: the blocks it loads now, the palettes it fills or
 * shows. 0-2 and 7 are not the enemies'. */
static void Takes(int type, uint8 *blocks, uint8 *colours)
{
    Left left = {0};
    const Look l = LookOf(ModelOf(type), &left);
    *blocks = Cover(l.shows ? l.shows : l.full);
    *colours = (uint8)(l.fills | (l.colours & 0x78));
}

/* What stays in a map, the same way. False: something there shows tiles or colours
 * that only an enemy brings which would go ($04 in towers 3 and 4). */
static bool Staying(int map, uint8 *blocks, uint8 *colours)
{
    uint8 need = 0, have = 0, fill = 0, use = 0, borrows = 0;
    for (int i = 0; i < s_stays; i++) {
        const Stay *s = &s_stay[i];
        if (s->map != map || (!s->enemies && !s->look.tiles))
            continue;
        fill |= s->look.fills;
        use |= s->look.colours & 0x78;
        if (!s->look.fills)
            borrows |= s->look.colours & 0x78;
        if (s->enemies) {
            have |= s->look.full;
            need |= s->look.shows;
        }
    }
    *colours = fill | use;
    *blocks = 0;
    for (int i = 0; i < s_stays; i++)
        if (s_stay[i].map == map && s_stay[i].enemies)
            *blocks |= Cover(s_stay[i].look.full & need);
    s_kept[map] = need;
    return !(need & ~have & s_gone[map]) && !(borrows & ~fill & s_gone_colours[map]);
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
    uint8 blocks, colours, b, c;
    if (!Staying(map, &blocks, &colours))
        return 0;
    for (int t = 1; t < TYPES; t++)
        if (s_like[t] && Fights(t) && Travels(t))
            pool[k++] = t;
    int room = FRAMES_ROOM - FramesStaying(map);
    while (k && n < KINDS) {
        const int at = (int)(Next(rng) % (unsigned)k), t = pool[at];
        pool[at] = pool[--k];
        Takes(t, &b, &c);
        if (FrameBytes(ModelOf(t)) > room || (b & blocks) || (c & colours))
            continue;
        blocks |= b;
        colours |= c;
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

/* Writes the lists of objects anew with other enemies. spec as TERRA_ENEMY_SWAP has it. The
 * lists are the original ones before (TerraEnemyReset). */
static void Apply(const char *spec)
{
    const bool all = !strncmp(spec, "all:", 4), list = getenv("TERRA_ENEMY_LIST") != NULL;
    const unsigned seed = all ? (unsigned)strtoul(spec + 4, NULL, 10) : 0;
    int swapped = 0;
    static bool done[MAPS];
    memset(done, 0, sizeof done);
    memset(s_changed, 0, sizeof s_changed);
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
            if (list) {
                if (!here)
                    fprintf(stderr, "[terra] enemizer map %d:", map);
                fprintf(stderr, " %02X>%02X", s_enemy[i].type, t);
            }
            Become(i, t);
            here++;
        }
        if (list && here)
            fputc('\n', stderr);
        if (here) {
            PutRecords(map);
            s_changed[map] = all;
        }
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

/* While a record is loaded in a map with other enemies, its tiles part names only
 * the blocks that are needed. Everywhere else it is the original. */
static uint32 s_cut;
static uint8 s_whole[3];

static void Uncut(void)
{
    if (s_cut)
        memcpy(RomPtr(s_cut), s_whole, 3);
    s_cut = 0;
}

/* The record is about to be loaded for this object: shortens its tiles part to the blocks that
 * the room needs, as more kinds of enemies than before share the video memory. */
static void Cut(CpuState *cpu, uint32 record, int object)
{
    const int map = cpu->ram[0x47E] | cpu->ram[0x47F] << 8;
    if (map >= MAPS || !s_changed[map])
        return;
    const bool enemies = cpu->ram[(uint16)(object + 9)] & 1;
    Left left = {0};
    Look l = {0};
    uint8 need = 0;
    for (int i = 0; i < s_stays && !l.record; i++) {
        const Stay *s = &s_stay[i];
        if (s->map != map || s->look.record != record || s->enemies != enemies)
            continue;
        l = s->look;
        need = s_kept[map];
        if (enemies && !l.tiles) {      /* it goes by the one before, as in the original */
            Set(cpu, 0xC9, s->left.c9);
            Set(cpu, 0xCB, s->left.cb);
        }
        if (enemies && !l.fills) {
            Set(cpu, 0xC5, s->left.c5);
            Set(cpu, 0xC7, s->left.c7);
        }
    }
    if (!enemies)
        return;
    if (!l.record) {
        l = LookOf(record, &left);
        need = l.shows;
    }
    need = Cover(need & l.full);
    if (!l.tiles || !need || need == l.full)
        return;
    uint8 *p = RomPtr(l.tiles);
    int skip = 0, blocks = 0;
    for (int k = p[1] / 16; !(need >> k & 1); k++)
        skip++;
    for (int k = 0; k < 8; k++)
        blocks += need >> k & 1;
    if (p[1] & 15)
        return;
    const int rest = (p[2] & 0x7F) - 8 * skip;
    memcpy(s_whole, p, 3);
    s_cut = l.tiles;
    p[0] = (uint8)(p[0] + 16 * skip);
    p[1] = (uint8)(p[1] + 16 * skip);
    p[2] = (uint8)((p[2] & 0x80) | (rest < 8 * blocks ? rest : 8 * blocks));
}

uint32 TerraEnemyLoad(CpuState *cpu, uint32 pc24)
{
    static int last;
    (void)pc24;
    if (!Get(cpu, 0xBD) || snes_frame_counter - last > 60 || snes_frame_counter < last)
        s_loads = 0;
    last = snes_frame_counter;
    Uncut();
    const uint32 record = Get(cpu, 0x66) | (uint32)(Get(cpu, 0x68) & 0xFF) << 16;
    s_loading = Get(cpu, 0x66) ? record : 0;
    for (int i = 0; s_loading && i < s_loads; i++)
        if (s_loaded[i].record == record) {
            for (int k = 0; k < 4; k++)
                Set(cpu, kHas[k], s_loaded[i].has[k]);
            Set(cpu, 0x66, 0);
            s_loading = 0;
        }
    if (s_loading)
        Cut(cpu, s_loading, cpu->X);
    return 0;
}

uint32 TerraEnemyLoaded(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    Uncut();
    if (s_loading && s_loads < (int)(sizeof s_loaded / sizeof s_loaded[0])) {
        s_loaded[s_loads].record = s_loading;
        for (int k = 0; k < 4; k++)
            s_loaded[s_loads].has[k] = Get(cpu, kHas[k]);
        s_loads++;
    }
    s_loading = 0;
    return 0;
}

/* ---- off the ground --------------------------------------------------------
 *
 * Some enemies come from rooms with thick walls. A hit can push them through a
 * thin one, and they do not find back: a door that waits for them stays shut. So
 * who has been off the ground for a while returns to where it was last on it.
 * Ground is what the enemy stood on as it came, or what Ark has walked on. Only for
 * those that are there from the start, not for shots.
 *
 * The thief $35 runs off with the gems and is gone, but still counted ($0498).
 * With nobody left to fight, nothing is counted either. */
#define OBJECTS     0x1000
#define OBJECT_SIZE 0x40
#define OBJECTS_MAX 64
#define NOBODY      120             /* frames */
#define AWAY        240             /* frames, some jump or hide for a while */

static struct { int type, ground, x, y, away; } s_seen[OBJECTS_MAX];

static int RamWord(int at) { return g_ram[at] | g_ram[at + 1] << 8; }

/* The attributes of the map tile under someone's feet, -1: outside. */
static int Ground(int x, int y)
{
    const int width = RamWord(0x826) >> 4, height = RamWord(0x82A) >> 4;
    const int tx = x >> 4, ty = (y - 1) >> 4;
    if (y < 1 || tx >= width || ty >= height || width * height > 0x2000)
        return -1;
    return RamWord(0xA000 + 2 * (ty * width + tx)) >> 9 & 0x7F;
}

/* Enemies that got to ground where Ark never walks, over a cliff or into water, go back to
 * where they last stood well: a room that wants all of them dead could not be finished. If all are
 * gone but still counted, the counter is set to none. */
static void Return(void)
{
    static int map = -1, on, frames, last, since, nobody;
    static bool somebody;
    int here = 0;
    static bool walked[0x80];
    const int now = RamWord(0x47E);
    const bool loaded = snes_frame_counter != last && snes_frame_counter != last + 1;
    last = snes_frame_counter;
    if (now != map || loaded) {
        map = now;
        frames = 0;
        on = -1;
        since = nobody = 0;
        somebody = false;
        memset(walked, 0, sizeof walked);
        memset(s_seen, 0, sizeof s_seen);
    }
    if (map >= MAPS || !s_changed[map])
        return;
    const int ark = Ground(RamWord(0x966), RamWord(0x968));
    frames = ark == on ? frames + 1 : 0;
    on = ark;
    if (ark >= 0 && frames > 60)        /* longer than a jump */
        walked[ark] = true;
    since++;
    for (int i = 0; i < OBJECTS_MAX; i++) {
        const int o = OBJECTS + i * OBJECT_SIZE, x = RamWord(o), y = RamWord(o + 2);
        const int type = RamWord(0x11022 + o), hp = RamWord(0x1102A + o);
        here += type >= 0xBCC3 && RamWord(o + 0x0E);    /* $80:A8B4 clears that of a free one */
        if (type < 0xBCC3 || !hp || hp >= 0x8000 || x == 0xFFFF) {
            s_seen[i].type = 0;
            continue;
        }
        const int ground = Ground(x, y);
        if (s_seen[i].type != type) {
            if (since > 60)
                continue;
            s_seen[i].type = type;
            s_seen[i].ground = ground;
            s_seen[i].x = x;
            s_seen[i].y = y;
            s_seen[i].away = 0;
        } else if (ground == s_seen[i].ground || (ground >= 0 && walked[ground])) {
            s_seen[i].x = x;
            s_seen[i].y = y;
            s_seen[i].away = 0;
        } else if (++s_seen[i].away > AWAY) {
            uint8 *p = g_ram + o;
            p[0] = (uint8)s_seen[i].x;
            p[1] = (uint8)(s_seen[i].x >> 8);
            p[2] = (uint8)s_seen[i].y;
            p[3] = (uint8)(s_seen[i].y >> 8);
            s_seen[i].away = 0;
            fprintf(stderr, "[terra] enemizer: %04X is back at %d, %d\n", o, s_seen[i].x, s_seen[i].y);
            fflush(stderr);
        }
    }
    somebody |= here != 0;
    nobody = here ? 0 : nobody + 1;
    if (somebody && nobody > NOBODY && RamWord(0x498)) {
        fprintf(stderr, "[terra] enemizer: nobody left, %d still counted\n", RamWord(0x498));
        fflush(stderr);
        g_ram[0x498] = g_ram[0x499] = 0;
    }
}

/* ---- which ones ------------------------------------------------------------ */

bool g_terra_enemies;
static bool s_testing, s_stale = true;
static char s_test[64], s_now[64];

static void Restore(void)
{
    Uncut();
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
    if (!s_stale && !strcmp(want, s_now)) {
        if (s_swapped)
            Return();
        return;
    }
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
    memset(s_gone, 0, sizeof s_gone);
    memset(s_gone_colours, 0, sizeof s_gone_colours);
    s_stays = 0;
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
