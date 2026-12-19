/* Bug reports, see terra_bug.h. */

#include "terra_bug.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include "terra_rando.h"

extern "C" {
#include "terra_checks.h"
#include "terra_maps.h"
#include "terra_pad.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"
bool RtlSaveSnapshot(const char *filename);
extern uint8_t g_ram[0x20000];
}

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

namespace {

const int kTrail = 12;
int s_trail[kTrail];            /* maps, the current one last */
int s_trail_count;
SDL_Surface *s_picture;

int Word(int at)
{
    return g_ram[at] | g_ram[at + 1] << 8;
}

void Add(std::string &out, const char *format, ...)
{
    char line[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof line, format, args);
    va_end(args);
    out += line;
    out += '\n';
}

std::string Stamp(SDL_Time time, const char *format)
{
    SDL_DateTime d;
    char out[64] = "unknown";
    if (SDL_TimeToDateTime(time, &d, true))
        std::snprintf(out, sizeof out, format, d.year, d.month, d.day, d.hour, d.minute, d.second);
    return out;
}

/* When the running program was built: tells two builds of a version apart. */
std::string Built()
{
    const char *base = SDL_GetBasePath();
    SDL_PathInfo info;
    if (base && SDL_GetPathInfo((std::string(base) + "TerranigmaSNESRecomp.exe").c_str(), &info))
        return Stamp(info.modify_time, "%04d-%02d-%02d %02d:%02d:%02d");
    return "unknown";
}

std::string MapText(int map)
{
    std::string out = std::to_string(map);
    const char *name = TerraMapsName(map);
    if (name[0])
        out += std::string(" ") + name;
    return out;
}

std::string ItemText(int item)
{
    char id[16];
    std::snprintf(id, sizeof id, " ($%02X)", item);
    return std::string(TerraItemName(item)) + id;
}

std::string Report(const char *text, SDL_Time now)
{
    std::string out;
    Add(out, "---");
    Add(out, "tags: [bug, terranigma]");
    Add(out, "status: offen");
    Add(out, "date: %s", Stamp(now, "%04d-%02d-%02d").c_str());
    Add(out, "---");
    Add(out, "");
    Add(out, "# Bug %s", Stamp(now, "%04d-%02d-%02d %02d:%02d:%02d").c_str());
    Add(out, "");
    out += text;
    Add(out, "");
    Add(out, "");
    Add(out, "![Screenshot](screenshot.png)");
    Add(out, "");
    Add(out, "## Build and seed");
    Add(out, "- Version %s, generator %d, built %s", SNES_GAME_VERSION, TERRA_RANDO_VERSION, Built().c_str());
    if (TerraSeedActive())
        Add(out, "- Seed \"%s\", number %08X (%s, copy in seed.txt)", TerraSeedName(),
            (unsigned)TerraSeedId(), TerraSeedPath());
    else
        Add(out, "- No seed (normal game)");

    const int map = TerraMapsCurrent();
    Add(out, "");
    Add(out, "## Where");
    Add(out, "- Map %s", MapText(map).c_str());
    Add(out, "- Area: %s", TerraChecksHere());
    /* $0966/$0968: the player in pixels, $0962/$0964 in tiles on the world map */
    Add(out, "- Ark at x %d, y %d (tile %d, %d)", Word(0x966), Word(0x968), Word(0x966) >> 4, Word(0x968) >> 4);
    if (map == 2 || map == 3 || map == 5)
        Add(out, "- World map tile %d, %d", g_ram[0x962], g_ram[0x964]);
    std::string trail;
    for (int i = 0; i < s_trail_count; i++)
        if (s_trail[i] > 1) /* 0, 1: boot and title screen */
            trail += (trail.empty() ? "" : " -> ") + MapText(s_trail[i]);
    Add(out, "- Way here: %s", trail.c_str());

    Add(out, "");
    Add(out, "## Ark");
    Add(out, "- Level %d, HP %d of %d, gems %d", g_ram[0x656], Word(0x657), Word(0x65D), TerraGems());
    Add(out, "- Weapon: %s, armor: %s", Word(0x64A) ? ItemText(Word(0x64A) & 0xFF).c_str() : "none",
        Word(0x64C) ? ItemText(Word(0x64C) & 0xFF).c_str() : "none");
    std::string items;
    for (int i = 1; i < TERRA_ITEM_COUNT; i++) {
        const int n = TerraInvCount(i);
        if (n <= 0 || !TerraItemName(i)[0])
            continue;
        items += (items.empty() ? "" : ", ") + ItemText(i) + (n > 1 ? " x" + std::to_string(n) : "");
    }
    out += "- Inventory: " + (items.empty() ? std::string("empty") : items) + "\n";
    if (TerraSeedActive()) {
        static const uint16_t kOurs[] = {0x4001, 0x4002, 0x4003, 0x4004, 0x4005, TERRA_ITEM_PORTAL,
            TERRA_ITEM_BOX, TERRA_ITEM_SHIP, TERRA_ITEM_PLANE, TERRA_ITEM_BOMBS,
            0x4031, 0x4032, 0x4033, 0x4034, 0x4035};
        std::string found;
        for (uint16_t item : kOurs)
            if (TerraItemCollected(item) == 1)
                found += (found.empty() ? "" : ", ") + std::string(TerraOurItemName(item));
        out += "- Randomizer items found: " + (found.empty() ? std::string("none") : found) + "\n";
        int done, all;
        TerraRunChecks(&done, &all);
        Add(out, "- Checks done: %d of %d, deaths %u", done, all, (unsigned)TerraRunGet()->deaths);
    }
    char time[32];
    TerraRunTime(time, sizeof time);
    Add(out, "- Play time: %s, controller: %s", time, TerraPadName()[0] ? TerraPadName() : "keyboard");

    Add(out, "");
    Add(out, "## Last flag changes (newest first)");
    const int changes = TerraFlagChangeCount();
    for (int i = 0; i < changes && i < 25; i++) {
        const TerraFlagChange *c = TerraFlagChangeAt(i);
        if (c->flag < 0)
            Add(out, "- %s map %d: %d flags at once", c->time, c->map, c->count);
        else
            Add(out, "- %s map %d: $%03X %s %s", c->time, c->map, c->flag, c->on ? "on" : "off",
                TerraFlagName(c->flag));
    }
    std::string set;
    for (int i = 0; i < TERRA_FLAG_COUNT; i++)
        if (TerraFlag(i)) {
            char id[8];
            std::snprintf(id, sizeof id, "%s%03X", set.empty() ? "" : " ", i);
            set += id;
        }
    Add(out, "");
    Add(out, "## Flags set");
    out += set + "\n";
    return out;
}

bool Write(const std::string &path, const void *data, size_t size)
{
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f)
        return false;
    const bool ok = std::fwrite(data, 1, size, f) == size;
    return std::fclose(f) == 0 && ok;
}

} // namespace

extern "C" void TerraBugPicture(int x, int y, int w, int h, int win_w, int win_h)
{
    SDL_DestroySurface(s_picture);
    s_picture = nullptr;
    x = SDL_clamp(x, 0, win_w);
    y = SDL_clamp(y, 0, win_h);
    w = SDL_min(w, win_w - x);
    h = SDL_min(h, win_h - y);
    typedef void(APIENTRY * ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
    typedef void(APIENTRY * PixelStore)(GLenum, GLint);
    const ReadPixels read = (ReadPixels)SDL_GL_GetProcAddress("glReadPixels");
    const PixelStore store = (PixelStore)SDL_GL_GetProcAddress("glPixelStorei");
    if (!read || !store || w <= 0 || h <= 0)
        return;
    /* No alpha: what the window has there would make the picture see-through. */
    SDL_Surface *shot = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGB24);
    if (!shot)
        return;
    store(GL_PACK_ALIGNMENT, 4);  /* as SDL aligns the rows */
    read(x, win_h - y - h, w, h, GL_RGB, GL_UNSIGNED_BYTE, shot->pixels);
    SDL_FlipSurface(shot, SDL_FLIP_VERTICAL);
    s_picture = shot;
}

extern "C" void TerraBugWrite(const char *text, char *msg, size_t size)
{
    SDL_Time now = 0;
    SDL_GetCurrentTime(&now);
    const std::string name = Stamp(now, "%04d-%02d-%02d_%02d-%02d-%02d");
    SDL_CreateDirectory("bugs");
    std::string id = name;
    SDL_PathInfo info;
    for (int n = 2; SDL_GetPathInfo(("bugs/" + id).c_str(), &info) && n < 100; n++)
        id = name + "_" + std::to_string(n);
    const std::string dir = "bugs/" + id + "/";
    SDL_CreateDirectory(("bugs/" + id).c_str());

    const std::string report = Report(text, now);
    if (!Write(dir + "report.md", report.data(), report.size())) {
        std::snprintf(msg, size, "Bug report: could not write to bugs/");
        return;
    }
    const bool picture = s_picture && SDL_SavePNG(s_picture, (dir + "screenshot.png").c_str());
    SDL_DestroySurface(s_picture);
    s_picture = nullptr;
    const bool state = RtlSaveSnapshot((dir + "state.sav").c_str());
    Write(dir + "wram.bin", g_ram, sizeof g_ram);
    if (TerraSeedActive())
        SDL_CopyFile(TerraSeedPath(), (dir + "seed.txt").c_str());
    SDL_CopyFile("randomizer.ini", (dir + "randomizer.ini").c_str());

    std::string first(text, std::strcspn(text, "\r\n"));
    if (FILE *f = std::fopen("bugs/index.md", "ab")) {
        std::fprintf(f, "- [ ] [%s](%s/report.md) Map %s: %s\n", id.c_str(), id.c_str(),
                     std::to_string(TerraMapsCurrent()).c_str(), first.c_str());
        std::fclose(f);
    }
    std::snprintf(msg, size, "Bug report saved%s%s", picture ? "" : " without picture",
                  state ? "" : " without save state");
}

extern "C" void TerraBugPoll(void)
{
    const int map = TerraMapsCurrent();
    if (map < 0 || (s_trail_count && s_trail[s_trail_count - 1] == map))
        return;
    if (s_trail_count == kTrail)
        std::memmove(s_trail, s_trail + 1, sizeof s_trail[0] * --s_trail_count);
    s_trail[s_trail_count++] = map;
}
