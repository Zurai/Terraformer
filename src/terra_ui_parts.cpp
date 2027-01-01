/* The overlay: how it looks and what its pages are made of, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace ui {

const char kFontPath[] = "assets/fonts/LatoLatin-Regular.ttf";
const float kBaseFontPx = 18.0f;

/* ── Look ──────────────────────────────────────────────────────────────── */

ImVec4 Rgb(int r, int g, int b, float a)
{
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

/* Dark like SoH, with the channel's orange as the accent. */
static void BuildStyle(ImGuiStyle &style)
{
    ImGui::StyleColorsDark(&style);
    style.WindowRounding = 4.0f;
    style.PopupRounding = 4.0f;
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;
    style.WindowBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(10.0f, 6.0f);
    style.WindowPadding = ImVec2(10.0f, 8.0f);

    const ImVec4 orange = Rgb(0xF2, 0x8C, 0x28);
    ImVec4 *c = style.Colors;
    c[ImGuiCol_MenuBarBg]        = Rgb(0x16, 0x16, 0x1A, 0.94f);
    c[ImGuiCol_PopupBg]          = Rgb(0x1C, 0x1C, 0x22, 0.97f);
    c[ImGuiCol_WindowBg]         = Rgb(0x1C, 0x1C, 0x22, 0.95f);
    c[ImGuiCol_Border]           = Rgb(0x3A, 0x3A, 0x44);
    c[ImGuiCol_Header]           = Rgb(0xF2, 0x8C, 0x28, 0.35f);
    c[ImGuiCol_HeaderHovered]    = Rgb(0xF2, 0x8C, 0x28, 0.55f);
    c[ImGuiCol_HeaderActive]     = Rgb(0xF2, 0x8C, 0x28, 0.75f);
    c[ImGuiCol_CheckMark]        = orange;
    c[ImGuiCol_SliderGrab]       = orange;
    c[ImGuiCol_SliderGrabActive] = Rgb(0xFF, 0xA8, 0x50);
    c[ImGuiCol_Button]           = Rgb(0xF2, 0x8C, 0x28, 0.40f);
    c[ImGuiCol_ButtonHovered]    = Rgb(0xF2, 0x8C, 0x28, 0.65f);
    c[ImGuiCol_ButtonActive]     = Rgb(0xF2, 0x8C, 0x28, 0.85f);
    c[ImGuiCol_FrameBgHovered]   = Rgb(0xF2, 0x8C, 0x28, 0.25f);
    c[ImGuiCol_FrameBgActive]    = Rgb(0xF2, 0x8C, 0x28, 0.40f);
    c[ImGuiCol_NavCursor]        = orange;
    c[ImGuiCol_Separator]        = Rgb(0x3A, 0x3A, 0x44);
    c[ImGuiCol_TitleBg]          = Rgb(0x16, 0x16, 0x1A);
    c[ImGuiCol_TitleBgActive]    = Rgb(0x7A, 0x45, 0x12);
    c[ImGuiCol_FrameBg]          = Rgb(0x34, 0x34, 0x3E);
}

float WantedScale(int pixel_height)
{
    if (g_settings.scale_pct > 0)
        return g_settings.scale_pct / 100.0f;
    /* Readable on a 1080p stream: 1.0 at 720 lines, in quarter steps. */
    float scale = std::clamp(pixel_height / 720.0f, 1.0f, 3.0f);
    return std::round(scale * 4.0f) / 4.0f;
}

/* Builds the font atlas and the style for a scale. */
void MakeLook(float scale)
{
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();
    ImFont *font = nullptr;
    const char *base = SDL_GetBasePath();
    std::string path = std::string(base ? base : "") + kFontPath;
    if (FILE *f = std::fopen(path.c_str(), "rb")) {
        std::fclose(f);
        font = io.Fonts->AddFontFromFileTTF(path.c_str(), std::round(kBaseFontPx * scale));
    }
    if (!font) {
        ImFontConfig cfg;
        cfg.SizePixels = std::round(13.0f * scale);
        io.Fonts->AddFontDefault(&cfg);
    }
    ImGuiStyle style;
    BuildStyle(style);
    style.ScaleAllSizes(scale);
    ImGui::GetStyle() = style;
}

/* ── Menu: the parts of a page ─────────────────────────────────────────── */

std::string g_query;
const char *g_path;
bool g_path_shown;

bool Matches(const char *text)
{
    std::string low(text ? text : "");
    for (char &c : low)
        c = (char)std::tolower((unsigned char)c);
    return low.find(g_query) != std::string::npos;
}

bool Shown(const char *label, const char *tip)
{
    if (g_query.empty())
        return true;
    if (!Matches(label) && !Matches(tip))
        return false;
    if (!g_path_shown) {
        ImGui::SeparatorText(g_path);
        g_path_shown = true;
    }
    return true;
}

void Group(const char *title)
{
    if (g_query.empty())
        ImGui::SeparatorText(title);
}

/* Columns of a page; one below the other where the window is narrow. */
bool BeginColumns(int count)
{
    if (!g_query.empty())
        return false;
    const int fit = (int)(ImGui::GetContentRegionAvail().x / (ImGui::GetFontSize() * 19.0f));
    return ImGui::BeginTable("##columns", std::clamp(fit, 1, count), ImGuiTableFlags_SizingStretchSame) &&
           (ImGui::TableNextColumn(), true);
}

void NextColumn(bool columns)
{
    if (columns)
        ImGui::TableNextColumn();
}

void EndColumns(bool columns)
{
    if (columns)
        ImGui::EndTable();
}

void Tip(const char *text)
{
    if (text && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", text);
}

bool Check(const char *label, bool *value, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    const bool changed = ImGui::Checkbox(label, value);
    Tip(tip);
    return changed;
}

/* The label stands above, as the fields have the width of the column. */
void Above(const char *label, const char *tip)
{
    ImGui::TextUnformatted(label);
    Tip(tip);
    ImGui::SetNextItemWidth(std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 18.0f));
}

bool Pick(const char *label, int *value, const char *const *items, int count, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    ImGui::PushID(label);
    Above(label, tip);
    const bool changed = ImGui::Combo("##pick", value, items, count);
    Tip(tip);
    ImGui::PopID();
    return changed;
}

bool Slide(const char *label, int *value, int low, int high, const char *format, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    ImGui::PushID(label);
    Above(label, tip);
    const bool changed = ImGui::SliderInt("##slide", value, low, high, format, ImGuiSliderFlags_AlwaysClamp);
    Tip(tip);
    ImGui::PopID();
    return changed;
}

bool Action(const char *label, const char *tip, bool enabled)
{
    if (!Shown(label, tip))
        return false;
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::Button(label, ImVec2(std::min(ImGui::GetContentRegionAvail().x,
                                                              ImGui::GetFontSize() * 18.0f), 0.0f));
    ImGui::EndDisabled();
    Tip(tip);
    return pressed;
}

/* Plain words, not in the search. */
void Note(const char *format, ...)
{
    if (!g_query.empty())
        return;
    va_list args;
    va_start(args, format);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextV(format, args);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    va_end(args);
}

} // namespace ui
