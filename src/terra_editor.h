#ifndef TERRA_EDITOR_H
#define TERRA_EDITOR_H

/* Save Editor window (terra_editor.cpp). Call inside the overlay's ImGui
 * frame; *open goes false when the window is closed. */
void TerraEditorDraw(bool *open);

#endif
