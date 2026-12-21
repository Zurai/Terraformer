/* Shuffled and random music, see terra_music.h. */

#include "terra_music.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "mod_hook.h"
#include "snes/apu.h"
#include "snes/snes.h"
#include "terra_seed.h"

#define SONG_TABLE   0x99F9EAu
#define SONGS        0x3B       /* 1 to this */
#define DP_SONG      0x72       /* long pointer to the data */
#define MAP_SONG     0x044Eu    /* the same of the last map; a new one loads if it differs */
#define MAP_CURRENT  0x047Eu
#define CHECK_FRAMES 150

/* Endless, 20 seconds or more until they repeat, and not where the sound
 * effects are ($1100 in the chip's memory, as 1E, 36, 38 and 3A). */
static const uint8 kPool[] = {
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F,
    0x10, 0x12, 0x13, 0x14, 0x15, 0x16, 0x18, 0x19, 0x1A, 0x1C, 0x1F,
    0x20, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2A, 0x2B, 0x2C, 0x2D,
    0x30, 0x31, 0x32, 0x33, 0x37,
};
#define POOL (int)(sizeof kPool)

/* 01 silence, 1E and 39 sounds, the others end by themselves within 20 seconds. */
static const uint8 kKept[] = {0x01, 0x0C, 0x17, 0x1D, 0x1E, 0x21, 0x23, 0x34, 0x35, 0x39, 0x3B};

static int s_mode;
static uint32 s_number;
static uint8 s_shuffled[SONGS + 1];
static uint32 s_shuffled_for;       /* the seed it was made from */
static bool s_shuffled_valid;
static int s_drawn_for, s_drawn;    /* random: echo delay and data are of the same song */
static int s_playing;
static uint32 s_dice;
static int s_forced;                /* TERRA_MUSIC=<hex>: always this one */
static FILE *s_log;                 /* TERRA_MUSIC_LOG=1 */
static int s_check;                 /* frames until the log looks at the sound chip */

static uint32 Next(uint32 *state)   /* splitmix32 */
{
    uint32 z = *state += 0x9E3779B9u;
    z = (z ^ z >> 16) * 0x21F0AAADu;
    z = (z ^ z >> 15) * 0x735A2D97u;
    return z ^ z >> 15;
}

static bool Kept(int song)
{
    return song < 1 || song > SONGS || memchr(kKept, song, sizeof kKept) != NULL;
}

static uint32 DataOf(int song)
{
    const uint8 *e = RomPtr(SONG_TABLE + 4u * (uint32)song);
    return e[0] | (uint32)e[1] << 8 | (uint32)e[2] << 16;
}

/* One ring through all of the pool (Sattolo), so that none stands for itself. */
static void Shuffle(void)
{
    const uint32 seed = TerraSeedId() ^ s_number * 0x9E3779B1u;
    if (s_shuffled_valid && seed == s_shuffled_for)
        return;
    s_shuffled_for = seed;
    s_shuffled_valid = true;
    uint32 state = seed;
    uint8 to[POOL];
    memcpy(to, kPool, sizeof to);
    for (int i = POOL - 1; i > 0; i--) {
        const int j = (int)(Next(&state) % (uint32)i);
        const uint8 t = to[i];
        to[i] = to[j];
        to[j] = t;
    }
    for (int song = 0; song <= SONGS; song++)
        s_shuffled[song] = Kept(song) ? (uint8)song : kPool[Next(&state) % POOL];
    for (int i = 0; i < POOL; i++)
        s_shuffled[kPool[i]] = to[i];
}

static int Instead(int song)
{
    if (s_forced && !Kept(song))
        return s_forced;
    if (s_mode == TERRA_MUSIC_ORIGINAL || Kept(song))
        return song;
    if (s_mode == TERRA_MUSIC_SHUFFLED) {
        Shuffle();
        return s_shuffled[song];
    }
    if (s_drawn_for != song) {
        do
            s_drawn = kPool[Next(&s_dice) % POOL];
        while (s_drawn == song || s_drawn == s_playing);
        s_drawn_for = song;
    }
    return s_drawn;
}

uint32 TerraMusicEcho(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    cpu->A = (uint16)((cpu->A & 0xFF00) | Instead(cpu->A & 0xFF));
    return 0;
}

uint32 TerraMusicLoad(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint8 *at = &cpu->ram[(uint16)(cpu->D + DP_SONG)];
    const uint32 data = at[0] | (uint32)at[1] << 8 | (uint32)at[2] << 16;
    int song = SONGS;
    while (song > 0 && DataOf(song) != data)
        song--;
    if (!song)
        return 0;
    s_playing = Instead(song);
    s_drawn_for = 0;
    const uint32 ours = DataOf(s_playing);
    at[0] = (uint8)ours;
    at[1] = (uint8)(ours >> 8);
    at[2] = (uint8)(ours >> 16);
    if (s_log) {
        fprintf(s_log, "map %d: song %02X, plays %02X\n",
                g_ram[MAP_CURRENT] | g_ram[MAP_CURRENT + 1] << 8, song, s_playing);
        fflush(s_log);
        s_check = CHECK_FRAMES;
    }
    return 0;
}

/* For the log, what the sound chip has two seconds later: the notes of that song,
 * its echo delay, and which voices sounded meanwhile. */
void TerraMusicPoll(void)
{
    static int voices;
    if (!s_check || !g_snes || !g_snes->apu)
        return;
    const uint8 *aram = g_snes->apu->ram;
    if (s_check > CHECK_FRAMES - 30)    /* still the end of the old song */
        voices = 0;
    for (int v = 0; v < 8; v++)
        voices |= (dsp_read(g_snes->apu->dsp, (uint8)(v << 4 | 8)) != 0) << v;
    if (--s_check)
        return;
    int wrong = 0, blocks = 0;
    for (uint32 p = DataOf(s_playing);; blocks++) {
        const int size = *RomPtr(p) | *RomPtr(p + 1) << 8, to = *RomPtr(p + 2) | *RomPtr(p + 3) << 8;
        p += 4;
        if (!size || blocks > 20)
            break;
        for (int i = 0; blocks == 2 && i < size; i++)    /* the third one has the notes */
            wrong += aram[(uint16)(to + i)] != *RomPtr(p + (uint32)i);
        p += (uint32)size;
    }
    fprintf(s_log, "  %02X: %d bytes differ, echo %d of %d, voices %02X\n", s_playing, wrong,
            dsp_read(g_snes->apu->dsp, 0x7D) & 15, *RomPtr(SONG_TABLE + 4u * (uint32)s_playing + 3) & 15, voices);
    fflush(s_log);
}

void TerraMusicSet(int mode, uint32 number)
{
    if (mode == s_mode && number == s_number)
        return;
    s_mode = mode;
    s_number = number;
    s_shuffled_valid = false;
    s_drawn_for = 0;
    memset(&g_ram[MAP_SONG], 0, 3);     /* the next map loads its song, even the same */
}

void TerraMusicInstall(void)
{
    s_dice = (uint32)time(NULL);
    const char *forced = getenv("TERRA_MUSIC");
    s_forced = forced ? (int)strtol(forced, NULL, 16) : 0;
    if (s_forced < 1 || s_forced > SONGS)
        s_forced = 0;
    const char *log = getenv("TERRA_MUSIC_LOG");
    if (log && log[0] == '1')
        s_log = fopen("music_log.txt", "w");
    snes_mod_hook_arm(0x86AAA9u, true);
    snes_mod_hook_arm(0x86AC2Cu, true);
}
