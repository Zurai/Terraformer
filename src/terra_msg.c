/* Messages at the top edge, see terra_msg.h. */

#include "terra_msg.h"

#include "snes_osd.h"

int g_terra_messages = TERRA_MSG_ITEMS;

void TerraMsgItem(const char *text, int ms)
{
    if (g_terra_messages >= TERRA_MSG_ITEMS)
        snes_osd_push(text, ms);
}

void TerraMsgHint(const char *text, int ms)
{
    if (g_terra_messages >= TERRA_MSG_ALL)
        snes_osd_push(text, ms);
}
