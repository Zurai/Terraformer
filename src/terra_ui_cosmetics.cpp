/* The overlay: the colors of Ark and his spear, and the music, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ui {

const struct ArkPalette { const char *name; uint32_t color[TERRA_PARTS]; } kArkPalettes[] = {
    {"Forest", {0x2E8B3A, 0xC8A050, 0x9A6228}}, {"Ocean",  {0x1E64D0, 0x48C8D8, 0xF0D890}},
    {"Frost",  {0x90C8F8, 0xF0F8FF, 0x78A8E8}}, {"Ember",  {0xE03010, 0x584048, 0xF06020}},
    {"Royal",  {0x6A30C0, 0xF0C030, 0x6A4430}}, {"Rose",   {0xE85A90, 0xFFD0E0, 0xF8D890}},
    {"Gold",   {0xD89018, 0xF8E080, 0xF8F0D0}}, {"Night",  {0x304080, 0x6888D8, 0x585868}},
    {"Toxic",  {0x7ACC20, 0x7048A0, 0xB8F040}}, {"Shadow", {0x484858, 0x8A48C8, 0xC8C8D8}},
    {"Mint",   {0x30B890, 0xF0F0E0, 0xF08850}}, {"Mono",   {0x707078, 0xD8D8E0, 0xA0A0A8}},
};

/* Every pixel a square, 0 is left out. */
static void DrawPixels(const uint32_t *pixels, int w, int h, float left, float top, float size)
{
    ImDrawList *draw = ImGui::GetWindowDrawList();
    for (int y = 0; y < h; y++, pixels += w)
        for (int x = 0, end; x < w; x = end) {
            for (end = x + 1; end < w && pixels[end] == pixels[x]; end++) {}
            if (pixels[x])
                draw->AddRectFilled(ImVec2(left + x * size, top + y * size),
                                    ImVec2(left + end * size, top + (y + 1) * size), pixels[x]);
        }
}

/* Ark from all sides. */
static void ArkPicture()
{
    uint32_t pixels[TERRA_ARK_H][TERRA_ARK_W];
    if (!TerraLookPicture(0, pixels))
        return;
    const float gap = ImGui::GetFontSize() * 0.6f;
    const int units = TERRA_ARK_VIEWS * TERRA_ARK_W;
    const float room = std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 18.0f);
    const float size = std::max(1.0f, std::floor((room - gap * (TERRA_ARK_VIEWS + 1)) / units));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 all(size * units + gap * (TERRA_ARK_VIEWS + 1), size * TERRA_ARK_H + gap * 2.0f);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, ImVec2(at.x + all.x, at.y + all.y), IM_COL32(0x4C, 0x68, 0x58, 0xFF), 4.0f);
    for (int view = 0; view < TERRA_ARK_VIEWS && TerraLookPicture(view, pixels); view++) {
        const float left = std::floor(at.x + gap + view * (size * TERRA_ARK_W + gap)), top = std::floor(at.y + gap);
        DrawPixels(pixels[0], TERRA_ARK_W, TERRA_ARK_H, left, top, size);
    }
    ImGui::Dummy(all);
}

/* Every attack over and over, in the colors that he and his spear have now. */
static void SpearPicture()
{
    static const char *const kNames[TERRA_MOVES] = {"Thrust", "Many thrusts", "Dash", "Jump", "Dash and jump"};
    static uint32_t pixels[TERRA_MOVE_H][TERRA_MOVE_W];
    if (!TerraLookMove(0, 0, pixels))
        return;
    const float gap = ImGui::GetFontSize() * 0.4f, line = ImGui::GetTextLineHeight();
    /* As many in a row as are still large, else three. */
    const float room = ImGui::GetContentRegionAvail().x, best = std::max(2.0f, std::floor(ImGui::GetFontSize() / 9.0f));
    const auto fits = [&](int n) { return std::floor((room - gap * (n - 1)) / (n * TERRA_MOVE_W)); };
    int across = 3;
    for (int n : {2, 3, (int)TERRA_MOVES})
        if (fits(n) >= std::max(2.0f, best - 1.0f))
            across = n;
    const float size = std::clamp(fits(across), 1.0f, best);
    const ImVec2 at = ImGui::GetCursorScreenPos(), box(size * TERRA_MOVE_W, size * TERRA_MOVE_H + line);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const int now = (int)(SDL_GetTicks() / 20 % 1000000);
    for (int i = 0; i < TERRA_MOVES; i++) {
        const float x = at.x + i % across * (box.x + gap), y = at.y + i / across * (box.y + gap);
        draw->AddRectFilled(ImVec2(x, y), ImVec2(x + box.x, y + box.y), IM_COL32(0x4C, 0x68, 0x58, 0xFF), 4.0f);
        TerraLookMove(i, now % TerraLookMoveTicks(i), pixels);
        DrawPixels(pixels[0], TERRA_MOVE_W, TERRA_MOVE_H, x, y, size);
        const float name = ImGui::CalcTextSize(kNames[i]).x;
        draw->AddText(ImVec2(x + std::max(0.0f, (box.x - name) / 2.0f), y + size * TERRA_MOVE_H - line * 0.2f),
                      IM_COL32(0xFF, 0xFF, 0xFF, 0xFF), kNames[i]);
    }
    const int rows = (TERRA_MOVES + across - 1) / across;
    ImGui::Dummy(ImVec2(across * box.x + (across - 1) * gap, rows * box.y + (rows - 1) * gap));
}

static void Split(uint32_t color, float rgb[3])
{
    for (int i = 0; i < 3; i++)
        rgb[i] = (color >> (16 - 8 * i) & 255) / 255.0f;
}

static uint32_t Joined(const float rgb[3])
{
    uint32_t color = 0;
    for (int i = 0; i < 3; i++)
        color = color << 8 | (uint32_t)std::lround(std::clamp(rgb[i], 0.0f, 1.0f) * 255.0f);
    return color;
}

static bool ArkColor(const char *label, uint32_t *color, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    float rgb[3];
    Split(*color, rgb);
    ImGui::PushID(label);
    Above(label, tip);
    const bool changed = ImGui::ColorEdit3("##color", rgb, ImGuiColorEditFlags_PickerHueWheel);
    ImGui::PopID();
    if (changed)
        *color = Joined(rgb);
    return changed;
}

/* The wheel stays open on the page, so that it never lies over the attacks beside it. */
static bool SpearWheel(uint32_t *color)
{
    static float rgb[3];        /* kept: a gray has no hue, and the wheel would jump */
    if (Joined(rgb) != *color)
        Split(*color, rgb);
    ImGui::BeginGroup();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
    const bool changed = ImGui::ColorPicker3("##spear", rgb, ImGuiColorEditFlags_PickerHueWheel |
        ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHex);
    ImGui::EndGroup();
    if (changed)
        *color = Joined(rgb);
    return changed;
}

/* A button with the three colors; true: pressed. */
static bool ArkPaletteButton(const ArkPalette &p, float width)
{
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
    const bool pressed = ImGui::Button(p.name, ImVec2(width, 0.0f));
    ImGui::PopStyleVar();
    const ImVec2 low = ImGui::GetItemRectMin(), high = ImGui::GetItemRectMax();
    const float edge = (high.y - low.y) * 0.22f, box = high.y - low.y - edge * 2.0f;
    for (int i = 0; i < TERRA_PARTS; i++) {
        const float x = high.x - edge - (TERRA_PARTS - i) * box;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, low.y + edge), ImVec2(x + box, high.y - edge),
            IM_COL32(p.color[i] >> 16 & 255, p.color[i] >> 8 & 255, p.color[i] & 255, 255));
    }
    return pressed;
}

void CosmeticsPage()
{
    static const char *const kLooks[TERRA_LOOKS] = {"His own", "Those of his armor", "Custom"};
    static bool unsaved;
    bool changed = false;
    uint32_t *color = g_settings.ark_colors;

    Group("Ark");
    const bool columns = BeginColumns(2);
    changed |= Pick("Colors of Ark's clothes", &g_settings.ark_look, kLooks, TERRA_LOOKS,
                    "Armor: every armor has its own colors for trousers, shoulders and boots.\n"
                    "Custom: the colors that you pick, whatever he wears.");
    const bool custom = g_settings.ark_look == TERRA_LOOK_CUSTOM;
    if (g_query.empty())
        ArkPicture();   /* on the left, where the color wheels do not cover it */
    if (custom || !g_query.empty()) {
        ImGui::BeginDisabled(!custom);
        changed |= ArkColor("Trousers and headband", &color[TERRA_PART_TROUSERS],
                            "A click on the field shows all colors. The darker shades follow from it.");
        changed |= ArkColor("Shoulders, gloves and boots", &color[TERRA_PART_SHOULDERS], "The sash, too.");
        changed |= ArkColor("Hair and vest", &color[TERRA_PART_HAIR],
                            "They share their colors in the game's pictures, so both change.");
        if (Action("Random colors", "Three colors by chance.")) {
            static const bool seeded = (std::srand((unsigned)SDL_GetPerformanceCounter()), true);
            (void)seeded;
            for (int i = 0; i < TERRA_PARTS; i++) {
                float rgb[3];
                ImGui::ColorConvertHSVtoRGB(std::rand() % 360 / 360.0f, 0.25f + std::rand() % 70 / 100.0f,
                                            0.55f + std::rand() % 45 / 100.0f, rgb[0], rgb[1], rgb[2]);
                color[i] = (uint32_t)(rgb[0] * 255) << 16 | (uint32_t)(rgb[1] * 255) << 8 | (uint32_t)(rgb[2] * 255);
            }
            changed = true;
        }
        if (Action("Ark's own colors", "Back to those of the game, to start from them.")) {
            std::copy(kTerraArkColors, kTerraArkColors + TERRA_PARTS, color);
            changed = true;
        }
        ImGui::EndDisabled();
    }
    NextColumn(columns);
    if (g_query.empty() && custom) {
        ImGui::TextUnformatted("Ready-made");
        const float gap = ImGui::GetStyle().ItemSpacing.x;
        const float room = std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 18.0f);
        for (int i = 0; i < IM_ARRAYSIZE(kArkPalettes); i++) {
            if (i % 2)
                ImGui::SameLine();
            if (ArkPaletteButton(kArkPalettes[i], (room - gap) / 2.0f)) {
                std::copy(kArkPalettes[i].color, kArkPalettes[i].color + TERRA_PARTS, color);
                changed = true;
            }
        }
    }
    EndColumns(columns);

    static const char *const kSpears[TERRA_SPEARS] = {"As weapon", "Custom"};
    Group("Spear");
    bool spear = Pick("Color of the spear", &g_settings.spear, kSpears, TERRA_SPEARS,
                      "As weapon: every weapon has its own color, as in the game.\n"
                      "Custom: the color that you pick, whatever weapon he holds.");
    if (!g_query.empty()) {
        ImGui::BeginDisabled(g_settings.spear != TERRA_SPEAR_CUSTOM);
        spear |= ArkColor("Spear", &g_settings.spear_color,
                          "A click on the field shows all colors. The darker and lighter shades follow from it.");
        ImGui::EndDisabled();
    } else {
        if (g_settings.spear == TERRA_SPEAR_CUSTOM) {
            spear |= SpearWheel(&g_settings.spear_color);
            ImGui::SameLine(0.0f, ImGui::GetFontSize());
        }
        SpearPicture();
    }

    if (changed || spear) {
        TerraLookSet(g_settings.ark_look, color);
        TerraLookSpearSet(g_settings.spear, g_settings.spear_color);
        unsaved = true;
    }
    if (unsaved && !ImGui::IsAnyItemActive()) { /* not for every step of a drag */
        SaveSettings();
        unsaved = false;
    }

    static const char *const kMusic[TERRA_MUSIC_MODES] = {"As in the game", "Shuffled", "Random"};
    Group("Music");
    bool other = Pick("Music", &g_settings.music, kMusic, TERRA_MUSIC_MODES,
                      "Other tracks of the game instead of the right ones, for bosses and scenes, too.\n"
                      "Shuffled: each track has one that always stands for it in this game.\n"
                      "Random: a new one whenever the music changes.\n"
                      "Short tunes and silence stay. The track that plays goes on until the next door.");
    if (Action("Shuffle the music again", "Other tracks than now. Players with the same seed no longer hear the same.",
               g_settings.music == TERRA_MUSIC_SHUFFLED)) {
        g_settings.music_number = (uint32_t)SDL_GetPerformanceCounter() % 1000000u;
        other = true;
    }
    if (other) {
        TerraMusicSet(g_settings.music, g_settings.music_number);
        SaveSettings();
    }
}

} // namespace ui
