#ifndef TERRA_CHECKLIST_H
#define TERRA_CHECKLIST_H

#include "terra_rando.h"

/*
 * The checks by name (terra_places.h), in the overlay:
 *  - the page of the menu that excludes checks from new games, two lists side by
 *    side as in Ship of Harkinian; a shop is one entry with all its wares
 *  - the window that gives a check another name. The location tracker opens it as
 *    well, also while the menu is closed. The game stands still until it is done.
 */

/* Draws the page; true if r was changed. */
bool ChecklistPage(TerraRandoSettings *r);
int ChecklistExcluded(const TerraRandoSettings *r);     /* a shop counts once */

/* place: the line in kPlaceName. */
void ChecklistRename(int place);
/* The window is open, or the key that closed it is still down: keys and mouse
 * are the overlay's, the game waits. */
bool ChecklistRenaming(void);
/* middle: of the picture. Every frame while ChecklistRenaming. */
void ChecklistRenameDraw(float middle_x, float middle_y, float width);

#endif
