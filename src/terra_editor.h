#ifndef TERRA_EDITOR_H
#define TERRA_EDITOR_H

/* Save Editor window (terra_editor.cpp). Call inside the overlay's ImGui
 * frame; *open goes false when the window is closed. */
void TerraEditorDraw(bool *open);

/* Warp window: every map with an arrival point, by area. Returns the map
 * number when the player picked one (the warp is already queued), else -1. */
int TerraWarpWindowDraw(bool *open);

#endif
