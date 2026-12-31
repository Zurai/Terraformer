/* The King of Birds and his price, see terra_king.h. */

#include "terra_king.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "types.h"

#define FLAG_THANKED  0x043     /* Ark has what the King gives for the wind */

/* COP 47: no King if just one of the two is so, $404 Freedom has grown, $258 he is free. */
#define KING          0x989440u
static const uint8 kGone[] = {0x02, 0x47, 0x04, 0x14, 0x58, 0x02}, kStays[] = {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA};

/* The price: COP 5E, has Ark that much, COP 5D, take it, and what the man says. */
static const struct { uint32 addr; uint8 vanilla[4], ours[4]; } kPrice[] = {
    {0x96A080, {0x02, 0x5E, 0x00, 0x50}, {0x02, 0x5E, 0x00, 0x10}},
    {0x96A088, {0x02, 0x5D, 0x00, 0x50}, {0x02, 0x5D, 0x00, 0x10}},
    {0x96A144, {0x68, 0x6E, 0x63, 0x63}, {0x64, 0x6E, 0x63, 0x63}},
};
#define PRICES (int)(sizeof kPrice / sizeof kPrice[0])

static bool s_on, s_known, s_stays;

static void Stay(bool on)
{
    if (s_known && on != s_stays) {
        memcpy(RomPtr(KING), on ? kStays : kGone, sizeof kGone);
        s_stays = on;
    }
}

void TerraKingInit(void)
{
    const bool on = TerraSeedActive();
    if (!s_known) {
        bool same = memcmp(RomPtr(KING), kGone, sizeof kGone) == 0;
        for (int i = 0; i < PRICES; i++)
            same = same && memcmp(RomPtr(kPrice[i].addr), kPrice[i].vanilla, sizeof kPrice[i].vanilla) == 0;
        if (!same) {
            fprintf(stderr, "[terra] King of Birds: unexpected bytes, left alone\n");
            fflush(stderr);
            return;
        }
        s_known = true;
    }
    for (int i = 0; i < PRICES; i++)
        memcpy(RomPtr(kPrice[i].addr), on ? kPrice[i].ours : kPrice[i].vanilla, sizeof kPrice[i].ours);
    s_on = on;
    if (!on)
        Stay(false);
}

void TerraKingPoll(void)
{
    if (s_on)
        Stay(!TerraFlag(FLAG_THANKED));
}
