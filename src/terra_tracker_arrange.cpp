/* The player puts the items where they shall be, over the picture, see terra_tracker_internal.h. */

#include "terra_tracker_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

extern "C" {
#include "desktop/display_aspect.h"
#include "terra_wide.h"
}

namespace tracker {

static const char *CellName(int item)
{
    return item == BEST_WEAPON ? "Best weapon in the pack" : item == BEST_ARMOR ? "Best armor in the pack" : NameOf(item);
}

/* All that can be put into a cell. */
static std::vector<int> AllItems()
{
    std::vector<int> out = GroupItems(TRACK_OURS);
    out.insert(out.end(), std::begin(kKeys), std::end(kKeys));
    out.push_back(BEST_WEAPON);
    out.push_back(BEST_ARMOR);
    for (int g = 0; g < TRACK_OURS; g++) {
        const std::vector<int> items = GroupItems(g);
        out.insert(out.end(), items.begin(), items.end());
    }
    return out;
}

static TrackerSpot *SpotOf(int item)
{
    for (TrackerSpot &spot : TrackerLayoutNow().spots)
        if (spot.item == item)
            return &spot;
    return nullptr;
}

/* A place of the window as one of a spot. */
static void SetSpot(TrackerSpot *spot, const ImVec4 &picture, float x, float y)
{
    spot->x = std::clamp((int)std::lround((x - picture.x - picture.z * 0.5f) * 1000.0f / picture.w), -1500, 1500);
    spot->y = std::clamp((int)std::lround((y - picture.y) * 1000.0f / picture.w), 0, 1000);
}

/* A block on the right: what opens the way, and the best gear. */
void Arrange(const ImVec4 &picture)
{
    Grid grid;
    grid.items = GroupItems(TRACK_OURS);
    grid.items.insert(grid.items.end(), std::begin(kKeys), std::end(kKeys));
    grid.items.push_back(BEST_WEAPON);
    grid.items.push_back(BEST_ARMOR);
    const int count = (int)grid.items.size();
    grid.across = Square(count);
    grid.down = (count + grid.across - 1) / grid.across;
    const float icon = IconOver(picture, TrackerLayoutNow().size), step = icon + GapOf(icon), edge = std::floor(picture.w * 0.0125f);
    const ImVec2 size = SizeOf(grid, icon);
    TrackerLayoutNow().spots.clear();
    for (int i = 0; i < count; i++) {
        TrackerSpot spot = {grid.items[i], 0, 0, 0};
        SetSpot(&spot, picture, picture.x + picture.z - edge - size.x + (float)(i % grid.across) * step,
                picture.y + (picture.w - size.y) * 0.4f + (float)(i / grid.across) * step);
        TrackerLayoutNow().spots.push_back(spot);
    }
}

/* The best gear is a weapon or an armor that says so. */
static void EditorIcon(ImDrawList *draw, ImVec2 at, float size, int item)
{
    Icon(draw, at, size, item == BEST_WEAPON ? 0x80 : item == BEST_ARMOR ? 0xA0 : item, true);
    if (item == BEST_WEAPON || item == BEST_ARMOR)
        Number(draw, at, size, "best");
}

/* Where the game has its own things, for rooms without them: pixels from the middle of
 * the picture and from its top. */
static const struct { const char *name; float x0, y0, x1, y1; } kDisplay[] = {
    {"Level", -97, 6, -78, 32}, {"Item", -74, 6, -54, 32}, {"Life", 47, 6, 105, 32}, {"Gems", 64, 200, 122, 216},
    {"Text", -118, 149, 120, 218},
};

static void DrawDisplay(ImDrawList *draw, const ImVec4 &picture)
{
    const float sx = picture.z / (float)(g_picture_w - 2 * Black()), sy = picture.w / 224.0f, fs = ImGui::GetFontSize();
    const ImU32 color = IM_COL32(120, 220, 255, 220);
    for (const auto &part : kDisplay) {
        const ImVec2 a(picture.x + picture.z * 0.5f + part.x0 * sx, picture.y + part.y0 * sy);
        const ImVec2 b(picture.x + picture.z * 0.5f + part.x1 * sx, picture.y + part.y1 * sy);
        draw->AddRectFilled(a, b, IM_COL32(0x0C, 0x0C, 0x10, 70));
        draw->AddRect(a, b, color, 0.0f, 0, std::max(1.0f, std::floor(fs * 0.08f)));
        for (int d = 1; d >= 0; d--)
            draw->AddText(ImVec2(a.x + fs * 0.2f + d, a.y + d), d ? IM_COL32(0, 0, 0, 255) : color, part.name);
    }
}

/* What the player is doing. */
static struct {
    std::vector<int> chosen;        /* items */
    bool moving, choosing;
    bool snap = true, display = true;
    int held;                       /* the item that the mouse has */
    ImVec2 grip;                    /* from its corner to the mouse */
    bool moved;
    ImVec2 from;                    /* where the frame began */
} s_edit;

static bool IsChosen(int item)
{
    return std::find(s_edit.chosen.begin(), s_edit.chosen.end(), item) != s_edit.chosen.end();
}

/* The mouse has it from now on. */
static void Take(int item, ImVec2 at)
{
    s_edit.moving = true;
    s_edit.moved = false;
    s_edit.held = item;
    s_edit.grip = at;
}

static void Drop(const std::vector<int> &items)
{
    std::vector<TrackerSpot> &spots = TrackerLayoutNow().spots;
    spots.erase(std::remove_if(spots.begin(), spots.end(), [&](const TrackerSpot &spot) {
                    return std::find(items.begin(), items.end(), spot.item) != items.end();
                }), spots.end());
    s_edit.chosen.clear();
}

/* The items that are nowhere yet, and what else there is to do. *over_list: the mouse is over it.
 * True: something was changed. */
static bool DrawList(const ImVec4 &picture, bool *open, bool *over_list)
{
    bool changed = false;
    const float fs = ImGui::GetFontSize();
    const ImGuiIO &io = ImGui::GetIO();
    std::vector<TrackerSpot> &spots = TrackerLayoutNow().spots;
    const ImVec4 room = TrackerPicture();
    ImGui::SetNextWindowPos(ImVec2(room.x + room.z * 0.5f, room.y + room.w * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.35f));
    ImGui::SetNextWindowSize(ImVec2(std::min(fs * 24.0f, room.z * 0.6f), std::min(fs * 19.0f, room.w * 0.6f)), ImGuiCond_Appearing);
    if (ImGui::Begin(TerraWideEnabled() ? "Items in 16:9 - drag them onto the picture###list"
                                       : "Items - drag them onto the picture###list", nullptr, ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::Button("Done"))
            *open = false;
        ImGui::SameLine();
        if (ImGui::Button("Start again")) {
            Arrange(picture);
            s_edit.chosen.clear();
            changed = true;
        }
        ImGui::SetItemTooltip("All that opens the way through a seed, in one block.");
        ImGui::SameLine();
        if (ImGui::Button("Take all out")) {
            spots.clear();
            s_edit.chosen.clear();
            changed = true;
        }
        ImGui::Checkbox("Snap to others", &s_edit.snap);
        ImGui::SetItemTooltip("Items line up with those nearby. Shift: not now.");
        ImGui::SameLine();
        ImGui::Checkbox("Show the game's display", &s_edit.display);
        ImGui::SetNextItemWidth(fs * 9.0f);
        ImGui::SliderInt("Size of the icons", &TrackerLayoutNow().size, kOverLeast, kOverMost, "%d", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Drag on the picture to choose several. The wheel changes the size of one or of those chosen, "
                            "a right click takes them out.");
        ImGui::PopTextWrapPos();
        const float size = std::floor(fs * 1.8f), gap = std::floor(fs * 0.15f), width = ImGui::GetContentRegionAvail().x;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
        float x = 0.0f;
        for (int item : AllItems()) {
            if (SpotOf(item))
                continue;
            if (x > 0.0f && x + size <= width)
                ImGui::SameLine();
            else
                x = 0.0f;
            x += size + gap;
            ImGui::PushID(item);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##item", ImVec2(size, size));
            if (ImGui::IsItemHovered()) {
                ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + size, at.y + size), IM_COL32(0xF2, 0x8C, 0x28, 70), 3.0f);
                ImGui::SetTooltip("%s", CellName(item));
            }
            EditorIcon(ImGui::GetWindowDrawList(), at, size, item);
            if (ImGui::IsItemActivated()) {     /* out of the list, under the mouse */
                const float half = IconOver(picture, TrackerLayoutNow().size) * 0.5f;
                spots.push_back({item, 0, 0, 0});
                SetSpot(&spots.back(), picture, io.MousePos.x - half, io.MousePos.y - half);
                s_edit.chosen = {item};
                Take(item, ImVec2(half, half));
            }
            ImGui::PopID();
        }
        ImGui::PopStyleVar();
        *over_list = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    }
    ImGui::End();
    return changed;
}

/* A click, the right button or the wheel. under: the item under the mouse, 0: none. */
static bool Press(const ImVec4 &picture, int under)
{
    bool changed = false;
    const bool hovered = ImGui::IsWindowHovered();
    const ImGuiIO &io = ImGui::GetIO();
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (under) {
            if (!IsChosen(under))
                s_edit.chosen = {under};
            const ImVec4 at = SpotAt(picture, *SpotOf(under));
            Take(under, ImVec2(io.MousePos.x - at.x, io.MousePos.y - at.y));
        } else {
            s_edit.chosen.clear();
            s_edit.choosing = true;
            s_edit.from = io.MousePos;
        }
    }
    if (hovered && under && !s_edit.moving) {
        const std::vector<int> these = IsChosen(under) ? s_edit.chosen : std::vector<int>{under};
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            Drop(these);
            changed = true;
        } else if (io.MouseWheel != 0.0f) {
            for (int item : these)
                if (TrackerSpot *spot = SpotOf(item))
                    spot->size = std::clamp((spot->size ? spot->size : TrackerLayoutNow().size) + (io.MouseWheel > 0.0f ? 1 : -1),
                                            kOverLeast, kOverMost);
            changed = true;
        } else {
            ImGui::SetTooltip("%s", CellName(under));
        }
    }
    return changed;
}

/* To the edges of others, and one gap beside them. line: where, to be shown. */
static void Snap(const ImVec4 &picture, const ImVec4 &at, float &x, float &y, ImVec2 &line)
{
    const float reach = std::max(4.0f, picture.w * 0.012f), gap = GapOf(at.z), x0 = x, y0 = y;
    float best_x = reach, best_y = reach;
    const auto try_x = [&](float to, float mark) {
        if (std::fabs(to - x0) < best_x) {
            best_x = std::fabs(to - x0);
            x = to;
            line.x = mark;
        }
    };
    const auto try_y = [&](float to, float mark) {
        if (std::fabs(to - y0) < best_y) {
            best_y = std::fabs(to - y0);
            y = to;
            line.y = mark;
        }
    };
    for (const TrackerSpot &spot : TrackerLayoutNow().spots) {
        if (spot.item == s_edit.held || IsChosen(spot.item))
            continue;
        const ImVec4 o = SpotAt(picture, spot);
        const bool close = std::fabs(o.x - x0) < 3.0f * o.z + at.z && std::fabs(o.y - y0) < 3.0f * o.z + at.z;
        if (!close)
            continue;
        try_x(o.x, o.x);
        try_x(o.x + o.z + gap, o.x + o.z);
        try_x(o.x - at.z - gap, o.x);
        try_y(o.y, o.y);
        try_y(o.y + o.z + gap, o.y + o.z);
        try_y(o.y - at.z - gap, o.y);
    }
}

/* What the mouse has goes along with it, and so do the others that are chosen. */
static bool Move(ImDrawList *draw, const ImVec4 &picture, bool over_list)
{
    const ImVec2 low(picture.x, picture.y), high(picture.x + picture.z, picture.y + picture.w);
    const ImGuiIO &io = ImGui::GetIO();
    std::vector<TrackerSpot> &spots = TrackerLayoutNow().spots;
    const ImVec4 at = SpotAt(picture, *SpotOf(s_edit.held));
    float x = io.MousePos.x - s_edit.grip.x, y = io.MousePos.y - s_edit.grip.y;
    ImVec2 line(-1.0f, -1.0f);
    s_edit.moved |= std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y) > 0.0f;
    if (s_edit.moved && s_edit.snap && !io.KeyShift)
        Snap(picture, at, x, y, line);
    if (s_edit.moved) {
        x = std::clamp(x, low.x, high.x - at.z);
        y = std::clamp(y, low.y, high.y - at.z);
        const TrackerSpot was = *SpotOf(s_edit.held);
        SetSpot(SpotOf(s_edit.held), picture, x, y);
        const int by_x = SpotOf(s_edit.held)->x - was.x, by_y = SpotOf(s_edit.held)->y - was.y;
        for (int item : s_edit.chosen)
            if (item != s_edit.held)
                if (TrackerSpot *spot = SpotOf(item)) {
                    spot->x += by_x;
                    spot->y += by_y;
                }
    }
    if (line.x >= 0.0f)
        draw->AddLine(ImVec2(line.x, low.y), ImVec2(line.x, high.y), IM_COL32(0xF2, 0x8C, 0x28, 120));
    if (line.y >= 0.0f)
        draw->AddLine(ImVec2(low.x, line.y), ImVec2(high.x, line.y), IM_COL32(0xF2, 0x8C, 0x28, 120));
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        return false;
    s_edit.moving = false;
    if (over_list) {                        /* back into the list */
        Drop(IsChosen(s_edit.held) ? s_edit.chosen : std::vector<int>{s_edit.held});
    } else {
        for (TrackerSpot &spot : spots) {   /* none stays outside of the picture */
            const ImVec4 now = SpotAt(picture, spot);
            if (IsChosen(spot.item))
                SetSpot(&spot, picture, now.x, now.y);
        }
    }
    return true;
}

static void DrawSpots(ImDrawList *draw, const ImVec4 &picture, int under, bool over_list)
{
    const std::vector<TrackerSpot> &spots = TrackerLayoutNow().spots;
    for (const TrackerSpot &spot : spots) {
        const ImVec4 at = SpotAt(picture, spot);
        if (IsChosen(spot.item) || spot.item == under)
            draw->AddRectFilled(ImVec2(at.x - 1.0f, at.y - 1.0f), ImVec2(at.x + at.z + 1.0f, at.y + at.w + 1.0f),
                                IM_COL32(0xF2, 0x8C, 0x28, IsChosen(spot.item) ? 130 : 70), 3.0f);
        if (!(s_edit.moving && over_list && spot.item == s_edit.held))
            EditorIcon(draw, ImVec2(at.x, at.y), at.z, spot.item);
    }
    if (s_edit.moving && over_list && SpotOf(s_edit.held)) {      /* above the list */
        const ImVec4 at = SpotAt(picture, *SpotOf(s_edit.held));
        EditorIcon(ImGui::GetForegroundDrawList(), ImVec2(at.x, at.y), at.z, s_edit.held);
    }
}

/* The mouse draws a frame, and what it touches is chosen. */
static void Choose(ImDrawList *draw, const ImVec4 &picture)
{
    const float unit = picture.w / 1000.0f;
    const ImGuiIO &io = ImGui::GetIO();
    const ImVec2 a(std::min(s_edit.from.x, io.MousePos.x), std::min(s_edit.from.y, io.MousePos.y));
    const ImVec2 b(std::max(s_edit.from.x, io.MousePos.x), std::max(s_edit.from.y, io.MousePos.y));
    draw->AddRectFilled(a, b, IM_COL32(0xF2, 0x8C, 0x28, 40));
    draw->AddRect(a, b, IM_COL32(0xF2, 0x8C, 0x28, 200));
    s_edit.chosen.clear();
    for (const TrackerSpot &spot : TrackerLayoutNow().spots) {
        const ImVec4 at = SpotAt(picture, spot);
        if (at.x < b.x && at.x + at.z > a.x && at.y < b.y && at.y + at.w > a.y && b.x - a.x + b.y - a.y > unit * 4.0f)
            s_edit.chosen.push_back(spot.item);
    }
    s_edit.choosing = ImGui::IsMouseDown(ImGuiMouseButton_Left);
}

} // namespace tracker

using namespace tracker;

bool TrackerArrange(bool *open)
{
    const ImVec4 picture = Picture();
    g_arranging = true;
    MakeTexture();

    bool over_list = false;
    bool changed = DrawList(picture, open, &over_list);

    /* The picture. */
    ImGui::SetNextWindowPos(ImVec2(picture.x, picture.y));
    ImGui::SetNextWindowSize(ImVec2(picture.z, picture.w));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##arrange", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(3);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const bool hovered = ImGui::IsWindowHovered();
    int under = 0;                      /* the item under the mouse, the last drawn is on top */
    for (const TrackerSpot &spot : TrackerLayoutNow().spots) {
        const ImVec4 at = SpotAt(picture, spot);
        if (hovered && ImGui::IsMouseHoveringRect(ImVec2(at.x, at.y), ImVec2(at.x + at.z, at.y + at.w)))
            under = spot.item;
    }
    changed |= Press(picture, under);
    if (s_edit.moving && !SpotOf(s_edit.held))
        s_edit.moving = false;
    if (s_edit.moving)
        changed |= Move(draw, picture, over_list);
    if (s_edit.display)
        DrawDisplay(draw, picture);
    DrawSpots(draw, picture, under, over_list);
    if (s_edit.choosing)
        Choose(draw, picture);
    ImGui::End();
    if (!*open)
        s_edit.moving = s_edit.choosing = false;
    return changed;
}
