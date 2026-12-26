#ifndef TERRA_DISCORD_H
#define TERRA_DISCORD_H

#include <stdbool.h>

/*
 * Discord shows what is played (Rich Presence): the game's name, the area Ark is in, the
 * Starstones and the time of the run.
 *
 * The Discord program on the same computer listens on a named pipe, \\.\pipe\discord-ipc-0
 * to -9. Every message is an opcode and a length, 4 bytes each, and JSON. No account data
 * and no sign-in are involved, and nothing goes anywhere but to that program. A thread of
 * its own does it, so the game never waits; without Discord it looks again now and then.
 *
 * What is shown as the name and the picture belongs to the application on
 * discord.com/developers with the number in terra_discord.cpp (public, no secret).
 *
 * Runs of the tools (hidden window, TERRA_TEST_LOAD) show nothing. Dev switch
 * TERRA_DISCORD: 0 never, 1 also there, and what is sent goes to the log.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* The setting. Off: Discord stops showing the game at once. */
void TerraDiscordSetEnabled(bool on);
/* Once per frame. */
void TerraDiscordPoll(void);
/* The game ends. */
void TerraDiscordStop(void);

#ifdef __cplusplus
}
#endif

#endif
