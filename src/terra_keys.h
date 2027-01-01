#ifndef TERRA_KEYS_H
#define TERRA_KEYS_H

/*
 * The hotkeys of the program, all of them changeable (Settings > Shortcuts),
 * stored in randomizer.ini as "Key.<name> = Ctrl+F1".
 *
 * The host looks up its own keys in [KeyMap] of config.ini. The link wraps
 * that lookup (-Wl,--wrap=FindCmdForSdlKey): for the actions listed here
 * only the bindings of this table count, the rest stays with config.ini.
 * The menu and the bug report are the overlay's own and never reach it.
 */

#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

union SDL_Event;

enum {
    TERRA_KEY_MENU, TERRA_KEY_STATES, TERRA_KEY_BUG,    /* the rest: see kKeys */
};

/* The actions: TERRA_KEY_... first, then those of the host. */
int TerraKeyCount(void);
/* What the menu calls action i. */
const char *TerraKeyLabel(int i);
/* "Ctrl+R", "" = none. The buffer is reused by the next call. */
const char *TerraKeyText(int i);
/* This key goes down or up and it is the one of action i. */
bool TerraKeyIs(int i, const union SDL_Event *e);
/* Takes the key that went down as the one of action i; who had it gets what i
 * had. False for a modifier on its own: keep waiting. */
bool TerraKeySet(int i, const union SDL_Event *e);
/* Action i has no key any more. */
void TerraKeyClear(int i);
/* All of them as in a new installation. */
void TerraKeyDefaults(void);

/* A line of randomizer.ini; true if it was one of ours. */
bool TerraKeySettingSet(const char *line);
/* All of them as lines for TerraKeySettingSet. */
void TerraKeySettingsWrite(FILE *f);

/* Opens the save state browser as its key does (for the controller). */
void TerraKeyOpenStates(unsigned window_id);
/* The event TerraKeyOpenStates made: it is the host's. */
bool TerraKeyIsInjected(const union SDL_Event *e);

#ifdef __cplusplus
}
#endif

#endif
