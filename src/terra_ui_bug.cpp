/* The overlay: the window of a bug report (terra_bug.h), see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include <algorithm>
#include <cfloat>
#include <cstring>

#include "terra_bug.h"
#include "terra_tracker.h"

extern "C" {
#include "snes_osd.h"
}

namespace ui {

bool g_bug, g_bug_new;
static bool s_bug_submit;            /* OK: write it */
static char s_bug_text[2000];

/* The game stops, a text field opens; the picture is taken with the next frame,
 * before the overlay draws into it. */
void StartBugReport()
{
    SetOpen(true);
    if (!g_open)
        return;
    g_bug = g_bug_new = true;
    s_bug_submit = false;
    s_bug_text[0] = 0;
}

/* Between two frames of the game: writes what OK sent off, once Enter is let
 * go (else the game would read it as START). */
void BugPoll()
{
    if (!g_bug || !s_bug_submit)
        return;
    const bool *keys = SDL_GetKeyboardState(nullptr);
    if (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER])
        return;
    char msg[160];
    TerraBugWrite(s_bug_text, msg, sizeof msg);
    snes_osd_push(msg, 4000);
    SetOpen(false);
}

/* ImGui breaks no lines: a line that gets too long ends at its last space. */
static int BugWrap(ImGuiInputTextCallbackData *data)
{
    const float width = *(const float *)data->UserData;
    for (int from = 0; from < data->BufTextLen;) {
        const char *line = data->Buf + from;
        const char *end = (const char *)std::memchr(line, '\n', (size_t)(data->BufTextLen - from));
        if (!end)
            end = data->Buf + data->BufTextLen;
        if (ImGui::CalcTextSize(line, end).x > width) {
            int space = -1;
            for (const char *c = line; c < end; c++)
                if (*c == ' ') {
                    if (space >= 0 && ImGui::CalcTextSize(line, c).x > width)
                        break;
                    space = (int)(c - data->Buf);
                }
            if (space >= 0 && space + 1 < (int)(end - data->Buf)) {
                data->Buf[space] = '\n';
                data->BufDirty = true;
                from = space + 1;
                continue;
            }
        }
        from = (int)(end - data->Buf) + 1;
    }
    return 0;
}

void DrawBugWindow()
{
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const float fs = ImGui::GetFontSize();
    const ImVec4 place = TrackerPicture();
    const float w = std::min(fs * 30.0f, place.z * 0.95f);
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + place.x + place.z * 0.5f, vp->Pos.y + place.y + place.w * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
    if (ImGui::Begin("Bug report", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextUnformatted("What went wrong?");
        if (g_bug_new || ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        g_bug_new = false;
        float width = ImGui::GetContentRegionAvail().x - 2 * ImGui::GetStyle().FramePadding.x -
                      ImGui::GetStyle().ScrollbarSize;
        const bool enter = ImGui::InputTextMultiline("##bug", s_bug_text, sizeof s_bug_text,
            ImVec2(-FLT_MIN, fs * 8.0f),
            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackEdit, BugWrap, &width);
        const bool empty = !s_bug_text[std::strspn(s_bug_text, " \r\n\t")];
        ImGui::BeginDisabled(empty || s_bug_submit);
        if (ImGui::Button("OK") || (enter && !empty))
            s_bug_submit = true;
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            SetOpen(false);
        ImGui::TextDisabled("Enter: new line, Ctrl+Enter: OK, Escape: cancel.");
        ImGui::TextDisabled("Saved with a picture, the place and a save state in bugs/.");
    }
    ImGui::End();
}

} // namespace ui
