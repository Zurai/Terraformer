/*
 * Terranigma — game state for the overlay's Save Editor (see terra_state.h).
 */

#include "terra_file.h"
#include "terra_pack.h"
#include "terra_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "common_rtl.h"
#include "types.h"

extern uint8 g_ram[0x20000];

#define INV_BASE      0x18000u   /* $7F:8000 in g_ram */
#define GEMS_ADDR     0x0694u
#define FLAG_BASE     0x06C0u
#define FLAG_BYTES    (TERRA_FLAG_COUNT / 8)
#define MAP_CURRENT   0x047Eu

#define ITEM_NAMES    0xD281A4u
#define CHEST_TABLE   0x99D859u
#define CHEST_EMPTY   0xE105u
#define CHEST_MAPS    1110

static const char kFlagsPath[] = "flags.txt";
static const char kFlagLogPath[] = "flag_log.txt";

/* ---- ROM text ---------------------------------------------------------- */

static int RomByte(uint32 addr24) { return *RomPtr(addr24); }
static int RomWord(uint32 addr24) { return RomByte(addr24) | (RomByte(addr24 + 1) << 8); }

/* $D4-terminated text as in item names: ASCII - 32, a few punctuation
 * codes, $63-$6C digits, C9 xx formatting, E5 xx / E6 xx dictionary words. */
static void DecodeText(uint32 addr, char *out, int cap, int depth)
{
    int n = (int)strlen(out);
    for (int guard = 0; guard < 64 && n < cap - 1; guard++) {
        int c = RomByte(addr);
        if (c == 0xD4 || c == 0x00)
            break;
        if (c == 0xC9) {
            addr += 2;
            continue;
        }
        if ((c == 0xE5 || c == 0xE6) && depth == 0) {
            uint32 dict = c == 0xE5 ? 0xD2C793u : 0xD2D2BBu;
            int word = RomWord(dict + 2u * (uint32)RomByte(addr + 1));
            out[n] = 0;
            DecodeText(0xD20000u | (uint32)word, out, cap, 1);
            n = (int)strlen(out);
            addr += 2;
            continue;
        }
        if (c >= 0xC0) {
            addr += 2;
            continue;
        }
        char ch;
        switch (c) {
        case 0x20: ch = ' '; break;
        case 0x6D: ch = '!'; break;
        case 0x6E: ch = ','; break;
        case 0x76: ch = '\''; break;
        case 0x7C: ch = '-'; break;
        case 0x7F: ch = '.'; break;
        default:
            if (c >= 0x63 && c <= 0x6C) ch = (char)('0' + c - 0x63);
            else if (c + 32 > 0x20 && c + 32 < 0x7F) ch = (char)(c + 32);
            else ch = '?';
        }
        out[n++] = ch;
        addr++;
    }
    out[n] = 0;
}

static char s_item_names[TERRA_ITEM_COUNT][32];
static bool s_items_decoded;

/* Unused ids carry only their number ("Item 27", "151"). */
static bool IsPlaceholder(const char *s)
{
    if (!s[0])
        return true;
    if (strncmp(s, "Item ", 5) == 0)
        s += 5;
    for (; *s; s++)
        if ((*s < '0' || *s > '9') && *s != '?')
            return false;
    return true;
}

static void DecodeItemNames(void)
{
    s_items_decoded = true;
    for (int i = 1; i < TERRA_ITEM_COUNT; i++) {
        char buf[64] = "";
        DecodeText(0xD20000u | (uint32)RomWord(ITEM_NAMES + 2u * (uint32)i), buf, sizeof buf, 0);
        /* collapse runs of spaces, trim */
        char *w = s_item_names[i];
        int len = 0;
        for (const char *r = buf; *r && len < 31; r++) {
            if (*r == ' ' && (len == 0 || w[len - 1] == ' '))
                continue;
            w[len++] = *r;
        }
        while (len && w[len - 1] == ' ')
            len--;
        w[len] = 0;
        if (IsPlaceholder(w))
            w[0] = 0;
    }
}

const char *TerraItemName(int item)
{
    if (item <= 0 || item >= TERRA_ITEM_COUNT)
        return "";
    if (!s_items_decoded)
        DecodeItemNames();
    return s_item_names[item];
}

/* ---- inventory --------------------------------------------------------- */

/* Slot range [start, end) in bytes from $7F:8000, as $8D:9732 picks it. */
static void SlotRange(int item, int *start, int *end)
{
    static const uint8 kFixed[15] = {0x80, 0x8A, 0x82, 0x8C, 0x84, 0x8E, 0x86, 0x90,
                                     0x88, 0x92, 0x94, 0x96, 0x98, 0x9A, 0x9C};
    if (item < 0x10) { *start = kFixed[item - 1]; *end = *start + 2; }
    else if (item < 0x7A) { *start = 0x00; *end = 0x36; }
    else if (item < 0x80) { *start = 0x36 + 2 * (item - 0x7A); *end = *start + 2; }
    else if (item < 0x9C) { *start = 0x48; *end = 0x60; }
    else if (item < 0xA0) { *start = 0x40 + 2 * (item - 0x9C); *end = *start + 2; }
    else if (item < 0xBC) { *start = 0x68; *end = 0x80; }
    else { *start = 0x60 + 2 * (item - 0xBC); *end = *start + 2; }
}

static uint8 *Slot(int offset) { return &g_ram[INV_BASE + (unsigned)offset]; }

int TerraInvMaxCount(int item)
{
    /* Starstones and Time Bombs: in one slot. */
    return item <= 0x1A ? 9 : item == 0x4C ? 5 : item == 0x48 ? 7 : 1;
}

void TerraInvSlots(int item, int *used, int *total)
{
    *used = *total = 0;
    if (item <= 0 || item >= TERRA_ITEM_COUNT)
        return;
    int start, end;
    SlotRange(item, &start, &end);
    *total = (end - start) / 2;
    for (int o = start; o < end; o += 2)
        *used += Slot(o)[0] != 0;
}

int TerraInvCount(int item)
{
    if (item <= 0 || item >= TERRA_ITEM_COUNT)
        return 0;
    int start, end;
    SlotRange(item, &start, &end);
    int n = 0;
    for (int o = start; o < end; o += 2)
        if (Slot(o)[0] == item)
            n += Slot(o)[1];
    return n;
}

bool TerraInvSet(int item, int count)
{
    if (item <= 0 || item >= TERRA_ITEM_COUNT)
        return false;
    if (count > 9) count = 9;
    if (count < 0) count = 0;
    int start, end;
    SlotRange(item, &start, &end);
    const bool list = end - start > 2;

    int at = -1;
    for (int o = start; o < end; o += 2)
        if (Slot(o)[0] == item) { at = o; break; }

    if (count == 0) {
        if (at < 0)
            return true;
        if (list) {
            /* close the gap so the list stays packed */
            memmove(Slot(at), Slot(at + 2), (size_t)(end - at - 2));
            Slot(end - 2)[0] = 0;
            Slot(end - 2)[1] = 0;
        } else {
            Slot(at)[0] = 0;
            Slot(at)[1] = 0;
        }
        return true;
    }
    if (at < 0) {
        for (int o = start; o < end; o += 2)
            if (Slot(o)[0] == 0) { at = o; break; }
        if (at < 0 && TerraPackMakeRoom((uint16)item))
            for (int o = start; o < end; o += 2)
                if (Slot(o)[0] == 0) { at = o; break; }
        if (at < 0)
            return false;
    }
    Slot(at)[0] = (uint8)item;
    Slot(at)[1] = (uint8)count;
    return true;
}

/* ---- gems -------------------------------------------------------------- */

int TerraGems(void)
{
    int v = 0;
    for (int i = 3; i >= 0; i--) {
        int b = g_ram[GEMS_ADDR + (unsigned)i];
        v = v * 100 + (b >> 4) * 10 + (b & 15);
    }
    return v;
}

void TerraSetGems(int gems)
{
    if (gems < 0) gems = 0;
    if (gems > 99999999) gems = 99999999;
    for (int i = 0; i < 4; i++) {
        int two = gems % 100;
        gems /= 100;
        g_ram[GEMS_ADDR + (unsigned)i] = (uint8)(((two / 10) << 4) | (two % 10));
    }
}

/* ---- flags ------------------------------------------------------------- */

static uint8 s_flag_shadow[FLAG_BYTES];
static bool s_shadow_valid;

bool TerraFlag(int flag)
{
    if (flag < 0 || flag >= TERRA_FLAG_COUNT)
        return false;
    return (g_ram[FLAG_BASE + (unsigned)(flag >> 3)] >> (flag & 7)) & 1;
}

void TerraSetFlag(int flag, bool on)
{
    if (flag < 0 || flag >= TERRA_FLAG_COUNT)
        return;
    uint8 *b = &g_ram[FLAG_BASE + (unsigned)(flag >> 3)];
    if (on) *b |= (uint8)(1 << (flag & 7));
    else *b &= (uint8)~(1 << (flag & 7));
    /* Our own changes are not "found" changes. Only this bit: the game may have changed
     * another one of the byte since the last poll. */
    const uint8 bit = (uint8)(1 << (flag & 7));
    uint8 *shadow = &s_flag_shadow[flag >> 3];
    *shadow = (uint8)((*shadow & ~bit) | (*b & bit));
}

typedef struct { char group[32], name[64]; } FlagName;
static FlagName s_flag_names[TERRA_FLAG_COUNT];

static void TrimEnd(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = 0;
}

static void LoadFlagNames(void)
{
    FILE *f = fopen(kFlagsPath, "r");
    if (!f)
        return;
    char line[160];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#')
            continue;
        TrimEnd(line);
        char *end;
        long flag = strtol(line, &end, 16);
        if (end == line || *end != '\t' || flag < 0 || flag >= TERRA_FLAG_COUNT)
            continue;
        char *group = end + 1;
        char *name = strchr(group, '\t');
        if (!name)
            continue;
        *name++ = 0;
        snprintf(s_flag_names[flag].group, sizeof s_flag_names[flag].group, "%s", group);
        snprintf(s_flag_names[flag].name, sizeof s_flag_names[flag].name, "%s", name);
    }
    fclose(f);
}

static void SaveFlagNames(void)
{
    FILE *f = TerraFileBegin(kFlagsPath, "w");
    if (!f)
        return;
    fprintf(f, "# Terranigma story flags: <flag hex><TAB><group><TAB><name>. Edited in\n"
               "# game (Save Editor > Flags) or by hand. Flag n = bit n&7 of $7E:06C0 + n/8.\n");
    for (int i = 0; i < TERRA_FLAG_COUNT; i++)
        if (s_flag_names[i].name[0])
            fprintf(f, "%03X\t%s\t%s\n", i, s_flag_names[i].group, s_flag_names[i].name);
    TerraFileCommit(f, kFlagsPath);
}

const char *TerraFlagName(int flag)
{
    return (flag >= 0 && flag < TERRA_FLAG_COUNT) ? s_flag_names[flag].name : "";
}

const char *TerraFlagGroup(int flag)
{
    return (flag >= 0 && flag < TERRA_FLAG_COUNT) ? s_flag_names[flag].group : "";
}

void TerraSetFlagName(int flag, const char *group, const char *name)
{
    if (flag < 0 || flag >= TERRA_FLAG_COUNT)
        return;
    snprintf(s_flag_names[flag].group, sizeof s_flag_names[flag].group, "%s",
             group && group[0] ? group : "Misc");
    snprintf(s_flag_names[flag].name, sizeof s_flag_names[flag].name, "%s", name ? name : "");
    TrimEnd(s_flag_names[flag].name);
    SaveFlagNames();
}

/* ---- chests ------------------------------------------------------------ */

typedef struct { uint16 flag, map, item; } Chest;
static Chest s_chests[256];
static int s_chest_count = -1;

static void ReadChests(void)
{
    s_chest_count = 0;
    for (int m = 0; m < CHEST_MAPS; m++) {
        int ptr = RomWord(CHEST_TABLE + 2u * (uint32)m);
        if (ptr < 0x8000 || ptr == CHEST_EMPTY)
            continue;
        uint32 a = 0x990000u | (uint32)ptr;
        for (int idx = 0; idx < 64 && RomByte(a) != 0xFF; idx++) {
            int type = RomByte(a + 2), item, flag;
            if (type & 0x80) { item = RomWord(a + 5); flag = RomWord(a + 7); a += 9; }
            else if (type & 0x40) { item = RomWord(a + 5); flag = RomWord(a + 9); a += 11; }
            else { item = RomWord(a + 3); flag = RomWord(a + 5); a += 7; }
            if (s_chest_count < (int)(sizeof s_chests / sizeof s_chests[0]))
                s_chests[s_chest_count++] = (Chest){(uint16)((flag + 0x500) & 0x7FF), (uint16)m, (uint16)item};
        }
    }
}

int TerraChestCount(void)
{
    if (s_chest_count < 0)
        ReadChests();
    return s_chest_count;
}

void TerraChestInfo(int i, int *opened_flag, int *map, int *item)
{
    if (s_chest_count < 0)
        ReadChests();
    if (i < 0 || i >= s_chest_count) {
        *opened_flag = *map = *item = 0;
        return;
    }
    *opened_flag = s_chests[i].flag;
    *map = s_chests[i].map;
    *item = s_chests[i].item;
}

/* ---- flag change log --------------------------------------------------- */

#define CHANGE_RING 64
static TerraFlagChange s_changes[CHANGE_RING];
static int s_change_head, s_change_count;
static FILE *s_flag_log;

static TerraFlagChange *PushChange(void)
{
    s_change_head = (s_change_head + 1) % CHANGE_RING;
    if (s_change_count < CHANGE_RING)
        s_change_count++;
    TerraFlagChange *c = &s_changes[s_change_head];
    memset(c, 0, sizeof *c);
    time_t now = time(NULL);
    strftime(c->time, sizeof c->time, "%H:%M:%S", localtime(&now));
    c->map = g_ram[MAP_CURRENT] | (g_ram[MAP_CURRENT + 1] << 8);
    return c;
}

int TerraFlagChangeCount(void) { return s_change_count; }

const TerraFlagChange *TerraFlagChangeAt(int i)
{
    if (i < 0 || i >= s_change_count)
        return NULL;
    return &s_changes[(s_change_head - i + CHANGE_RING) % CHANGE_RING];
}

void TerraFlagChangesClear(void) { s_change_count = 0; }

void TerraStatePoll(void)
{
    const uint8 *now = &g_ram[FLAG_BASE];
    if (!s_shadow_valid) {
        memcpy(s_flag_shadow, now, FLAG_BYTES);
        s_shadow_valid = true;
        return;
    }
    if (!memcmp(s_flag_shadow, now, FLAG_BYTES))
        return;
    int changed = 0;
    for (int i = 0; i < FLAG_BYTES; i++)
        if (s_flag_shadow[i] != now[i])
            changed += __builtin_popcount(s_flag_shadow[i] ^ now[i]);
    if (changed > 16) {
        TerraFlagChange *c = PushChange();
        c->count = changed;
        c->flag = -1;
        if (s_flag_log)
            fprintf(s_flag_log, "%s  map %4d  %d flags changed at once (save state / new game)\n",
                    c->time, c->map, changed);
    } else {
        for (int i = 0; i < FLAG_BYTES; i++) {
            uint8 diff = (uint8)(s_flag_shadow[i] ^ now[i]);
            for (int bit = 0; diff; bit++, diff >>= 1) {
                if (!(diff & 1))
                    continue;
                TerraFlagChange *c = PushChange();
                c->flag = i * 8 + bit;
                c->on = (now[i] >> bit) & 1;
                c->count = 1;
                if (s_flag_log)
                    fprintf(s_flag_log, "%s  map %4d  flag %03X %s  %s\n", c->time, c->map,
                            c->flag, c->on ? "set  " : "clear", TerraFlagName(c->flag));
            }
        }
    }
    if (s_flag_log)
        fflush(s_flag_log);
    memcpy(s_flag_shadow, now, FLAG_BYTES);
}

void TerraFlagLogSetEnabled(bool on)
{
    if (on && !s_flag_log) {
        s_flag_log = fopen(kFlagLogPath, "a");
        if (s_flag_log) {
            fprintf(s_flag_log, "# flag log started\n");
            fflush(s_flag_log);
        }
    } else if (!on && s_flag_log) {
        fclose(s_flag_log);
        s_flag_log = NULL;
    }
}

bool TerraFlagLogEnabled(void) { return s_flag_log != NULL; }

void TerraStateLoad(void)
{
    LoadFlagNames();
}
