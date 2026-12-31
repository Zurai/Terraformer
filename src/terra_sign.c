/* See terra_sign.h. While a map loads, the game puts a pointer to its name into $7F:0806
 * ($C0:F4AC; the bank in $7F:0808), and the script at $85:8008 shows it. When that is done
 * we give it a text of ours and let it begin again. Both at once do not fit, there are
 * tiles for 8 letters. */
#include "terra_sign.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "terra_places.h"
#include "terra_seed.h"
#include "terra_story.h"

#define SIGN_TEXT 0x95F010u     /* unused bytes ($FF) up to $95:F2BC */
#define SIGN_ROOM 16
#define NAME_END  0xD4
#define POINTER   0x10806u      /* in g_ram: offset, then the bank */
#define BEGIN     0x8008u

static bool s_on = true;

void TerraSignInstall(void)
{
    memset(RomPtr(SIGN_TEXT), NAME_END, SIGN_ROOM);     /* a save state may point here already */
    snes_mod_hook_arm(0x858046u, true);
}

void TerraSignSetLevels(bool on)
{
    s_on = on;
}

uint32 TerraSignOver(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    uint8 *p = g_ram + POINTER;
    const uint32 at = p[0] | p[1] << 8 | (uint32)p[2] << 16;
    int from, to;
    if (!s_on || at == SIGN_TEXT || !p[2] || p[1] < 0x80 || *RomPtr(at) == NAME_END ||
        !TerraSeedLevels(TerraPlaceAreaOf(g_ram[0x47E] | g_ram[0x47F] << 8), &from, &to))
        return 0;
    uint8 text[SIGN_ROOM];
    char levels[16];
    memset(text, NAME_END, sizeof text);
    snprintf(levels, sizeof levels, "Lv %d-%d", from, to);
    const int len = TerraStoryEncode(levels, text, SIGN_ROOM);
    if (len < 0 || len > SIGN_ROOM)
        return 0;
    text[len - 1] = NAME_END;
    memcpy(RomPtr(SIGN_TEXT), text, sizeof text);
    p[0] = (uint8)SIGN_TEXT;
    p[1] = (uint8)(SIGN_TEXT >> 8);
    p[2] = (uint8)(SIGN_TEXT >> 16);
    return (pc24 & 0xFF0000u) | BEGIN;
}
