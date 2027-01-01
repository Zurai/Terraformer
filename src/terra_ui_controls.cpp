/* The overlay: keys and buttons, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include "terra_keys.h"

extern "C" {
#include "keybinds.h"
#include "terra_pad.h"
}

namespace ui {

int g_wait, g_wait_button;

/* The same button in keybinds.ini. */
static int KeyIndex(const char *button)
{
    for (int i = 0; i < keybinds_button_count(); i++)
        if (SDL_strcasecmp(keybinds_button_name(i), button) == 0)
            return i;
    return -1;
}

void StopWaiting()
{
    g_wait = WAIT_NONE;
    TerraPadCapture(false);
}

static void StartWaiting(int what, int button)
{
    StopWaiting();
    g_wait = what;
    g_wait_button = button;
    TerraPadCapture(what == WAIT_PAD || what == WAIT_PADKEY);
}

void SetKey(int button, SDL_Scancode code)
{
    const int index = KeyIndex(kTerraPadButton[button]);
    if (index < 0)
        return;
    for (int i = 0; code && i < keybinds_button_count(); i++)
        if (i != index && keybinds_get_button(1, i) == code) /* the two change places */
            keybinds_set_button(1, i, keybinds_get_button(1, index));
    keybinds_set_button(1, index, code);
    keybinds_save();
}

/* One binding: click to set it, x to take it away. 1: set, -1: take away. */
static int Chip(const char *text, bool waiting, bool down, const ImVec4 &color)
{
    int what = 0;
    const float w = ImGui::GetFontSize() * 5.8f;
    ImGui::PushStyleColor(ImGuiCol_Button, down ? Rgb(0xF2, 0x8C, 0x28, 0.9f) : color);
    if (ImGui::Button(waiting ? "press ..." : text[0] ? text : "-", ImVec2(w, 0.0f)))
        what = 1;
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemSpacing.x * 0.3f);
    ImGui::PushID("x");
    ImGui::BeginDisabled(!text[0]);
    if (ImGui::Button("x"))
        what = -1;
    ImGui::EndDisabled();
    ImGui::PopID();
    ImGui::PopStyleColor();
    return what;
}

void ControlsPage()
{
    static const ImVec4 kKey = Rgb(0x6A, 0x50, 0x3C), kPad = Rgb(0x2E, 0x48, 0x80);
    if (const char *token = g_wait == WAIT_PAD ? TerraPadCaptured() : nullptr) {
        if (g_wait == WAIT_PAD)
            TerraPadBind(g_wait_button, token);
        StopWaiting();
    }
    const bool columns = BeginColumns(2);
    Group("Controller");
    if (g_query.empty()) {
        if (TerraPadName()[0])
            ImGui::Text("%s", TerraPadName());
        else
            ImGui::TextDisabled("None connected");
        Note("Plug in or switch on whenever you like. The one you press a button on plays, "
             "the keyboard works beside it.");
    }
    int zone = TerraPadDeadzone();
    if (Slide("Dead zone of the stick", &zone, 0, 60, "%d %%",
              "How far the stick moves before Ark does. Higher if he walks by himself."))
        TerraPadSetDeadzone(zone);
    if (Action("Keyboard to the defaults", nullptr)) {
        keybinds_reset_player(1);
        keybinds_save();
    }
    if (Action("Controller to the defaults", nullptr))
        TerraPadDefaults();

    NextColumn(columns);
    Group("Buttons of the Super Nintendo");
    if (g_query.empty() && ImGui::BeginTable("buttons", 3, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("");
        ImGui::TableSetupColumn("Keyboard");
        ImGui::TableSetupColumn("Controller");
        ImGui::TableHeadersRow();
        const bool *keys = SDL_GetKeyboardState(nullptr);
        for (int i = 0; i < TERRA_PAD_BUTTONS; i++) {
            const int key = KeyIndex(kTerraPadButton[i]);
            const SDL_Scancode code = key < 0 ? SDL_SCANCODE_UNKNOWN : keybinds_get_button(1, key);
            ImGui::PushID(i);
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::Text("%s  ", kTerraPadButton[i]);
            ImGui::TableNextColumn();
            ImGui::PushID("key");
            int what = Chip(code ? SDL_GetScancodeName(code) : "", g_wait == WAIT_KEY && g_wait_button == i,
                            code && keys[code], kKey);
            if (what > 0)
                StartWaiting(WAIT_KEY, i);
            else if (what < 0)
                SetKey(i, SDL_SCANCODE_UNKNOWN);
            ImGui::PopID();
            ImGui::TableNextColumn();
            ImGui::PushID("pad");
            const char *token = TerraPadBinding(i);
            what = Chip(TerraPadLabel(token), g_wait == WAIT_PAD && g_wait_button == i,
                        token[0] && TerraPadIsDown(token), kPad);
            if (what > 0)
                StartWaiting(WAIT_PAD, i);
            else if (what < 0)
                TerraPadBind(i, "");
            ImGui::PopID();
            ImGui::PopID();
        }
        ImGui::EndTable();
        Note("Click one and press what it should be; Escape leaves it as it is. "
             "The stick always walks, too.");
    }
    EndColumns(columns);
}

/* The hotkeys of the program (terra_keys.h) and the buttons of the controller
 * that do the same. */
void ShortcutsPage()
{
    static const ImVec4 kKey = Rgb(0x6A, 0x50, 0x3C), kPad = Rgb(0x2E, 0x48, 0x80);
    static const int kPadOf[] = {TERRA_PADKEY_MENU, TERRA_PADKEY_STATES, TERRA_PADKEY_BUG}; /* as TERRA_KEY_... */
    const bool all = g_query.empty();
    if (const char *token = g_wait == WAIT_PADKEY ? TerraPadCaptured() : nullptr) {
        TerraPadSetKey(g_wait_button, token);
        SaveSettings();
        StopWaiting();
    }
    if (all)
        Note("Click one and press the new key or button; Escape leaves it as it is. "
             "A key that another one had changes places with it.");
    if (!ImGui::BeginTable("hotkeys", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
        return;
    ImGui::TableSetupColumn("");
    ImGui::TableSetupColumn("Keyboard");
    ImGui::TableSetupColumn("Controller");
    ImGui::TableHeadersRow();
    for (int i = 0; i < TerraKeyCount(); i++) {
        if (!all && !Matches(TerraKeyLabel(i)))
            continue;
        ImGui::PushID(i);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s  ", TerraKeyLabel(i));
        ImGui::TableNextColumn();
        ImGui::PushID("key");
        const char *text = TerraKeyText(i);
        int what = Chip(text, g_wait == WAIT_HOTKEY && g_wait_button == i, false, kKey);
        if (what > 0)
            StartWaiting(WAIT_HOTKEY, i);
        else if (what < 0) {
            TerraKeyClear(i);
            SaveSettings();
        }
        ImGui::PopID();
        ImGui::TableNextColumn();
        if (i < IM_ARRAYSIZE(kPadOf)) {
            const int which = kPadOf[i];
            const char *token = TerraPadKey(which);
            ImGui::PushID("pad");
            what = Chip(TerraPadLabel(token), g_wait == WAIT_PADKEY && g_wait_button == which,
                        token[0] && TerraPadIsDown(token), kPad);
            if (what > 0)
                StartWaiting(WAIT_PADKEY, which);
            else if (what < 0) {
                TerraPadSetKey(which, "");
                SaveSettings();
            }
            ImGui::PopID();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
    if (all && ImGui::Button("Hotkeys to the defaults")) {
        TerraKeyDefaults();
        TerraPadSetKey(TERRA_PADKEY_MENU, "R3");
        TerraPadSetKey(TERRA_PADKEY_STATES, "L3");
        TerraPadSetKey(TERRA_PADKEY_BUG, "");
        SaveSettings();
    }
    if (all)
        Note("Select + R on the controller opens the save state menu, too; Select + right stick rewinds.");
}

} // namespace ui
