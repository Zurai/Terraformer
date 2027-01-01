/* The items over the picture, see terra_tracker_internal.h. */

#include "terra_tracker_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

extern "C" {
#include "desktop/display_aspect.h"
}

namespace tracker {

/* ---- over the picture ---------------------------------------------------- */

ImVec4 g_over;                      /* where they are, in ImGui's units; no width: nowhere */
bool g_drag;                        /* the mouse moves them */
bool g_preview;
bool g_arranging;                   /* the player moves them now, that draws them too */

bool Over()
{
    return g_tracker.items && g_tracker.items_place == TRACK_OVER;
}

/* The game keeps so many pixels black on both sides, but for 16:9. */
int Black()
{
    return g_picture_w > 256 ? 0 : 8;
}

/* What is seen of the game's picture, in ImGui's units. */
ImVec4 Picture()
{
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    if (g_picture.w <= 0.0f)
        return TrackerPicture();
    const float black = g_picture.z * (float)Black() / (float)g_picture_w;
    return ImVec4((g_picture.x + black) / scale.x, g_picture.y / scale.y, (g_picture.z - 2.0f * black) / scale.x,
                  g_picture.w / scale.y);
}

float IconOver(const ImVec4 &picture, int lines)
{
    return std::max(8.0f, std::floor(lines * picture.w / kLines));
}

/* Where an item stands: x, y, size. In a narrower picture those at the sides move in. */
ImVec4 SpotAt(const ImVec4 &picture, const TrackerSpot &spot)
{
    const float size = IconOver(picture, spot.size ? spot.size : TrackerLayoutNow().size);
    const float x = picture.x + picture.z * 0.5f + spot.x * picture.w / 1000.0f, y = picture.y + spot.y * picture.w / 1000.0f;
    return ImVec4(std::floor(std::clamp(x, picture.x, std::max(picture.x, picture.x + picture.z - size))),
                  std::floor(std::clamp(y, picture.y, std::max(picture.y, picture.y + picture.w - size))), size, size);
}

void PaintSpots(ImDrawList *draw)
{
    const ImVec4 picture = Picture();
    for (int pass = 0; pass < 2; pass++)        /* the dark behind all of them first */
        for (const TrackerSpot &spot : TrackerLayoutNow().spots) {
            const int item = Now(spot.item);
            const ImVec4 at = SpotAt(picture, spot);
            const float pad = std::floor(at.z * 0.12f);
            if (!item)
                continue;
            if (pass)
                Paint(draw, ImVec2(at.x, at.y), at.z, item);
            else if (TrackerLayoutNow().back)
                draw->AddRectFilled(ImVec2(at.x - pad, at.y - pad), ImVec2(at.x + at.z + pad, at.y + at.z + pad),
                                    IM_COL32(0x0C, 0x0C, 0x10, TrackerLayoutNow().back * 255 / 100));
        }
}

/* Over the picture. The mouse moves them, the wheel changes their size. */
bool DrawOver(bool menu)
{
    const ImVec4 picture = Picture();
    const float line = picture.w / kLines, icon = IconOver(picture, TrackerLayoutNow().size);
    const float pad = std::floor(icon * 0.25f), edge = std::floor(line * 3.0f);
    const Grid grid = MakeGrid(TrackerLayoutNow().columns);
    const ImVec2 inner = SizeOf(grid, icon), size(inner.x + 2.0f * pad, inner.y + 2.0f * pad);
    const ImVec2 room(std::max(0.0f, picture.z - size.x - 2.0f * edge), std::max(0.0f, picture.w - size.y - 2.0f * edge));
    const ImVec2 at(std::floor(picture.x + edge + room.x * TrackerLayoutNow().at[0] / 1000.0f),
                    std::floor(picture.y + edge + room.y * TrackerLayoutNow().at[1] / 1000.0f));
    static ImVec2 grip;             /* from their corner to the mouse */
    bool changed = false;
    g_over = ImVec4(at.x, at.y, size.x, size.y);
    MakeTexture();
    ImGui::SetNextWindowPos(at);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    if (ImGui::Begin("##over", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoScrollWithMouse | (menu ? ImGuiWindowFlags_NoInputs : 0))) {
        ImGuiIO &io = ImGui::GetIO();
        const bool hovered = ImGui::IsWindowHovered();
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            g_drag = true;
            grip = ImVec2(io.MousePos.x - at.x, io.MousePos.y - at.y);
        }
        g_drag &= !menu;
        if (g_drag) {
            const float x = io.MousePos.x - grip.x - picture.x - edge, y = io.MousePos.y - grip.y - picture.y - edge;
            if (ImGui::IsMousePosValid() && room.x > 0.0f)
                TrackerLayoutNow().at[0] = std::clamp((int)std::lround(x * 1000.0f / room.x), 0, 1000);
            if (ImGui::IsMousePosValid() && room.y > 0.0f)
                TrackerLayoutNow().at[1] = std::clamp((int)std::lround(y * 1000.0f / room.y), 0, 1000);
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                g_drag = false;
                changed = true;
            }
        } else if (hovered && io.MouseWheel != 0.0f) {
            TrackerLayoutNow().size = std::clamp(TrackerLayoutNow().size + (io.MouseWheel > 0.0f ? 1 : -1), kOverLeast, kOverMost);
            changed = true;
        }
        ImDrawList *draw = g_preview ? ImGui::GetForegroundDrawList()
                         : menu    ? ImGui::GetBackgroundDrawList() : ImGui::GetWindowDrawList();
        const ImVec2 end(at.x + size.x, at.y + size.y);
        if (TrackerLayoutNow().back)
            draw->AddRectFilled(at, end, IM_COL32(0x0C, 0x0C, 0x10, TrackerLayoutNow().back * 255 / 100), pad);
        if (hovered || g_drag || g_preview)     /* so far does it go */
            draw->AddRect(at, end, IM_COL32(0xF2, 0x8C, 0x28, 200), pad, 0, std::max(1.0f, std::floor(line * 0.5f)));
        PaintGrid(draw, grid, ImVec2(at.x + pad, at.y + pad), icon, !g_drag && !g_preview);
    } else {
        g_drag = false;
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    g_preview = false;
    return changed;
}

} // namespace tracker

using namespace tracker;

void TrackerPreview(void)
{
    g_preview = true;
}
