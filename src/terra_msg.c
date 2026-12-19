/* Messages of the randomizer, see terra_msg.h. */

#include "terra_msg.h"

#include "terra_box.h"

int g_terra_messages = TERRA_MSG_ITEMS;

void TerraMsgItem(const char *text, int ms)
{
    (void)ms;
    if (g_terra_messages >= TERRA_MSG_ITEMS)
        TerraBoxSay(text);
}

void TerraMsgHint(const char *text, int ms)
{
    (void)ms;
    if (g_terra_messages >= TERRA_MSG_ALL)
        TerraBoxSay(text);
}
