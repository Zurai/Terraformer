#ifndef TERRA_PAD_H
#define TERRA_PAD_H

/*
 * Controllers: any of them plays, and it may come and go.
 *
 * The host gives player 1 one seat and fills it when a controller is plugged
 * in, but only with the very one the launcher has stored: the same pad by
 * cable instead of Bluetooth is another one to it, and a virtual pad that was
 * there first (vJoy, DS4Windows) keeps the seat. So the events pass through
 * here first (an SDL event filter): every controller is kept open, the one
 * that is used last plays, and the host sees only that one. A pad takes over
 * when a button is pressed or a stick is pushed while the other rests.
 *
 * The keyboard plays beside the controller. config.ini keeps what the launcher
 * wrote about both.
 */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The twelve buttons of player 1 in the order of "Controls" in config.ini. */
enum { TERRA_PAD_BUTTONS = 12 };
extern const char *const kTerraPadButton[TERRA_PAD_BUTTONS];   /* "Up", ... */

/* When the machine is ready. */
void TerraPadStart(void);
/* Once per turn of the host's loop, before it reads the events. */
void TerraPadPoll(void);

/* The one that plays, or "". */
const char *TerraPadName(void);
/* Grows whenever another one plays. */
unsigned TerraPadChanges(void);

/* What is bound, as in config.ini ("DpadUp", "Lb", "" = nothing), and what the
 * pad in use calls it ("Cross"). */
const char *TerraPadBinding(int button);
/* token: as TerraPadBinding gives it. */
const char *TerraPadLabel(const char *token);
/* Binds it and writes config.ini. The button that had it gets what this one had. */
void TerraPadBind(int button, const char *token);
/* All twelve as in a new installation. */
void TerraPadDefaults(void);
/* Held right now, on the pad in use. */
bool TerraPadIsDown(const char *token);

/* Buttons with a job of the program: they open the overlay, the save state
 * menu and the bug report. "" = none. With Select held they stay the game's. */
enum { TERRA_PADKEY_MENU, TERRA_PADKEY_STATES, TERRA_PADKEY_BUG, TERRA_PADKEYS };
/* which: TERRA_PADKEY_...; never NULL. */
const char *TerraPadKey(int which);
void TerraPadSetKey(int which, const char *token);   /* who had it gets the old one */
bool TerraPadKeyPressed(int which);                  /* since the last call */

/* Waits for the next button of any controller; it reaches nobody else. */
void TerraPadCapture(bool on);
/* What was pressed, or NULL while it still waits. */
const char *TerraPadCaptured(void);

/* How far a stick moves before it counts, in percent. */
int TerraPadDeadzone(void);
/* For the host as well, in config.ini. */
void TerraPadSetDeadzone(int percent);

#ifdef __cplusplus
}
#endif

#endif
