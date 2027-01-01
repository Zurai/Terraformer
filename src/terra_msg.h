#ifndef TERRA_MSG_H
#define TERRA_MSG_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * What the randomizer says, in text boxes (terra_box.h). The player chooses
 * how much of it: nothing, only items that the game has no text box for (the
 * ends of the towers, the five deeds, crystals, what a game starts with), or
 * hints as well (why a place is shut, what the goal still needs).
 */
enum { TERRA_MSG_NONE, TERRA_MSG_ITEMS, TERRA_MSG_ALL, TERRA_MSG_MODES };
extern int g_terra_messages;

/* Something Ark got that no text box of the game names. */
void TerraMsgItem(const char *text);
/* Why something does not work, or what is still missing. */
void TerraMsgHint(const char *text);

#ifdef __cplusplus
}
#endif

#endif
