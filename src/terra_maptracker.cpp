/* Map tracker, see terra_maptracker.h. */

#include "desktop/sdl_compat.h"     /* before SDL.h: the old names */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cstring>
#include <future>
#include <map>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"
#include "terra_maptracker.h"
#include "terra_area.h"
#include "terra_tracker.h"

extern "C" {
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "terra_checks.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_select.h"
#include "terra_ui.h"
#include "terra_world.h"
}

namespace {

enum { ABOVE, BELOW, WORLDS };

/* The part of each map that is shown, in tiles. */
const struct World {
    const char *name;
    int x, y, w, h;                 /* shown */
    int across;                     /* tiles in a row of the whole */
    uint32_t meta, chars, colors;
    int fill;                       /* the tile beyond its edge */
} kWorld[WORLDS] = {
    {"Overworld", 12, 24, 244, 224, 256, 0xF2CFE0, 0xE88000, 0xF3EBA6, 0xAB},
    {"Underworld", 0, 0, 64, 64, 64, 0xF2E4F4, 0xE6E278, 0xF3ED26, 0xA7},
};
const uint32_t kBelowTiles = 0xD80000;
enum { TILE = 16, META = 0x400, CHARS = 0x4000, AROUND = 16 };

/* What is shown in place of a world closer up: an area, all of it on one picture or
 * floor by floor. */
struct Floor {
    const char *name;
    int map, second;                /* second: the other half of the same picture, or 0 */
};
struct Area {
    std::string name;
    int world;
    float x, y;                     /* the entrance, tiles, its middle */
    int door_x, door_y;             /* one tile of it */
    std::vector<Floor> floors;      /* none: one picture */
    int first;                      /* the floor one comes in on */
};
const struct {
    int door;                       /* the map outside */
    int first;
    std::vector<Floor> floors;
} kFloors[] = {
    {256, 0, {{"1F", 257, 0}, {"2F", 258, 0}, {"3F", 259, 0}, {"4F", 260, 0}, {"5F", 261, 0}}},
    {263, 0, {{"1F", 264, 0}, {"2F", 265, 0}, {"3F", 266, 0}, {"4F", 267, 0}, {"5F", 268, 0}}},
    {270, 1, {{"B1", 276, 0}, {"1F", 271, 0}, {"2F", 272, 0}, {"3F", 273, 0}, {"4F", 274, 0}, {"5F", 275, 0}}},
    {277, 2, {{"B2", 278, 0}, {"B1", 279, 0}, {"1F", 280, 0}, {"2F", 281, 0}, {"3F", 282, 0}, {"Boss", 283, 0}}},
    {284, 0, {{"1F", 285, 0}, {"2F", 286, 0}, {"3F", 287, 0}, {"4F", 288, 0}, {"5F", 289, 290}, {"Boss", 291, 0}}},
};
const float kClose[WORLDS] = {30.0f, 14.5f};    /* so few tiles across, and an area opens */
const float kNear = 2.0f;           /* tiles from its entrance */

const ImU32 kGreen = IM_COL32(56, 190, 70, 255), kYellow = IM_COL32(245, 205, 40, 255),
            kRed = IM_COL32(214, 48, 44, 255), kGray = IM_COL32(110, 110, 118, 255),
            kOrange = IM_COL32(0xF2, 0x8C, 0x28, 255);

SDL_Window *s_window;
SDL_GLContext s_gl;
ImGuiContext *s_ctx;
bool s_changed;                     /* a setting, to be saved */
Uint64 s_moved;                     /* when the window last was, 0: saved */
float s_scale;                      /* of the font, 0: none yet */

/* The contexts of this window, and those from before when it is done. */
struct Scope {
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    SDL_GLContext gl = SDL_GL_GetCurrentContext();
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    const bool ok = SDL_GL_MakeCurrent(s_window, s_gl);
    Scope() { ImGui::SetCurrentContext(s_ctx); }
    ~Scope()
    {
        ImGui::SetCurrentContext(ctx);
        SDL_GL_MakeCurrent(window, gl);
    }
};

/* ---- the maps ------------------------------------------------------------ */

struct Texture {
    GLuint id;
    std::vector<uint8_t> tiles;     /* what it shows */
    unsigned sunk;
    int w;
    GLuint around;                  /* sea or lava, for what is left of the window */
} s_texture[WORLDS];

uint32_t Color(uint32_t at)
{
    const uint8_t *p = RomPtr(at);
    const int word = p[0] | p[1] << 8;
    const int r = (word & 31) * 255 / 31, g = (word >> 5 & 31) * 255 / 31, b = (word >> 10 & 31) * 255 / 31;
    return 0xFF000000u | (uint32_t)(b << 16 | g << 8 | r);
}

/* All 256 tiles of a world, one below the other. */
std::vector<uint32_t> Tiles(const World &world)
{
    std::vector<uint8_t> meta(META), chars(CHARS);
    TerraUnpack(world.meta, meta.data(), meta.size());
    TerraUnpack(world.chars, chars.data(), chars.size());
    uint32_t color[256];
    std::fill(std::begin(color), std::end(color), 0xFF000000u);
    for (int i = 0; i < 96; i++)
        color[32 + i] = Color(world.colors + 2 * i);
    for (int i = 0; i < 16; i++)    /* of the sprites, a few pixels in the Underworld */
        color[128 + i] = Color(0xF3DDB2 + 2 * i);
    std::vector<uint32_t> out(256 * TILE * TILE);
    for (int t = 0; t < 256; t++)
        for (int y = 0; y < TILE; y++)
            for (int x = 0; x < TILE; x++) {
                const int c = meta[t * 4 + (y >> 3) * 2 + (x >> 3)];
                out[(size_t)(t * TILE + y) * TILE + x] = color[chars[c * 64 + (y & 7) * 8 + (x & 7)]];
            }
    return out;
}

/* Two parts of three of shelf sea over it. */
uint32_t Pale(uint32_t c)
{
    const int sea[3] = {28, 92, 200};
    uint32_t out = 0xFF000000u;
    for (int i = 0; i < 3; i++)
        out |= (uint32_t)(((int)(c >> 8 * i & 255) + 2 * sea[i]) / 3) << 8 * i;
    return out;
}

/* format: as the card keeps it, GL_RGB5_A1 is all that the game's colors need. */
void Upload(GLuint *id, int w, int h, const uint32_t *px, GLint format = GL_RGBA, GLint edge = GL_CLAMP_TO_EDGE)
{
#define GL(name) const auto name = (decltype(&::name))SDL_GL_GetProcAddress(#name)
    GL(glGenTextures); GL(glBindTexture); GL(glTexParameteri); GL(glTexImage2D); GL(glPixelStorei);
#undef GL
    const auto mipmaps = (PFNGLGENERATEMIPMAPPROC)SDL_GL_GetProcAddress("glGenerateMipmap");
    if (!*id)
        glGenTextures(1, id);
    glBindTexture(GL_TEXTURE_2D, *id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, edge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, edge);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    if (mipmaps)
        mipmaps(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void MakeTexture(int which)
{
    const World &world = kWorld[which];
    Texture &texture = s_texture[which];
    const uint8_t *tiles = which == BELOW ? RomPtr(kBelowTiles) : TerraWorldTiles();
    const size_t count = (size_t)world.across * world.across;
    const unsigned sunk = which == BELOW ? 0 : TerraWorldSunk();
    if (texture.id && texture.sunk == sunk && texture.w == world.w && !std::memcmp(texture.tiles.data(), tiles, count))
        return;
    texture.tiles.assign(tiles, tiles + count);
    texture.sunk = sunk;
    texture.w = world.w;

    static std::vector<uint32_t> of[WORLDS];
    if (of[which].empty())
        of[which] = Tiles(world);
    const int w = world.w * TILE, h = world.h * TILE;
    std::vector<uint32_t> px((size_t)w * h);
    for (int ty = 0; ty < world.h; ty++)
        for (int tx = 0; tx < world.w; tx++) {
            const int x = world.x + tx, y = world.y + ty;
            const bool in = x >= 0 && y >= 0 && x < world.across && y < world.across;
            int tile = in ? tiles[y * world.across + x] : world.fill;
            if (which == BELOW && tile == 0xAF) /* the dark corners would make a frame in the lava */
                tile = world.fill;
            const uint32_t *from = &of[which][(size_t)tile * TILE * TILE];
            const bool pale = in && sunk && (sunk >> TerraWorldContinentAt(x, y) & 1);
            for (int row = 0; row < TILE; row++, from += TILE) {
                uint32_t *to = &px[(size_t)(ty * TILE + row) * w + tx * TILE];
                std::copy(from, from + TILE, to);
                if (pale)
                    std::transform(to, to + TILE, to, Pale);
            }
        }
    Upload(&texture.id, w, h, px.data());
    if (texture.around)
        return;
    std::vector<uint32_t> all((size_t)AROUND * TILE * AROUND * TILE);
    const uint32_t *from = &of[which][(size_t)world.fill * TILE * TILE];
    for (int y = 0; y < AROUND * TILE; y++)
        for (int x = 0; x < AROUND * TILE; x++)
            all[(size_t)y * AROUND * TILE + x] = from[y % TILE * TILE + x % TILE];
    Upload(&texture.around, AROUND * TILE, AROUND * TILE, all.data(), GL_RGBA, GL_REPEAT);
}

/* The areas, from the exits of both worlds. */
std::vector<Area> s_areas;

void MakeAreas()
{
    if (!s_areas.empty())
        return;
    int map, x, y;
    TerraRandoRoomOf('c', 0, 0, &map, &x, &y);      /* now, not from two threads at once */
    struct Door { int x0, y0, x1, y1; };
    std::vector<Door> doors;
    for (int world = 0; world < WORLDS; world++)
        for (const TerraRandoExit &e : TerraAreaExits(world == BELOW ? 3 : 2)) {
            const char *name = TerraPlaceAreaOf(e.dest);
            if (e.dest < 10 || !name[0])
                continue;
            size_t i = 0;
            for (; i < s_areas.size(); i++)     /* one entrance can have several tiles */
                if (s_areas[i].world == world && s_areas[i].name == name && std::abs(e.x - doors[i].x0) <= 3 &&
                    std::abs(e.y - doors[i].y0) <= 3)
                    break;
            if (i == s_areas.size()) {
                s_areas.push_back({name, world, 0.0f, 0.0f, e.x, e.y, {}, 0});
                doors.push_back({e.x, e.y, e.x, e.y});
                for (const auto &f : kFloors)
                    if (f.door == e.dest) {
                        s_areas[i].floors = f.floors;
                        s_areas[i].first = f.first;
                    }
            }
            doors[i] = {std::min(doors[i].x0, e.x), std::min(doors[i].y0, e.y), std::max(doors[i].x1, e.x + e.w - 1),
                        std::max(doors[i].y1, e.y + e.h - 1)};
            s_areas[i].x = (float)(doors[i].x0 + doors[i].x1 + 1) * 0.5f;
            s_areas[i].y = (float)(doors[i].y0 + doors[i].y1 + 1) * 0.5f;
        }
}

/* The area with an entrance near this tile, -1: none. */
int AreaAt(int world, float x, float y, float least)
{
    int best = -1;
    for (int i = 0; i < (int)s_areas.size(); i++) {
        const float away = std::hypot(s_areas[i].x - x, s_areas[i].y - y);
        if (s_areas[i].world == world && away < least) {
            least = away;
            best = i;
        }
    }
    return best;
}

/* What is behind that entrance now. */
int Behind(const Area &area)
{
    const std::vector<TerraRandoExit> exits = TerraAreaExits(area.world == BELOW ? 3 : 2);
    for (size_t i = 0; i < exits.size(); i++)
        if (exits[i].x == area.door_x && exits[i].y == area.door_y) {
            size_t k = i;
            int map = TerraAreaDoor(exits, &i);
            for (; area.name != TerraPlaceAreaOf(map) && k < exits.size() && exits[k].door == exits[i].door; k++)
                if (area.name == TerraPlaceAreaOf(exits[k].dest)) {     /* there is still a desert over the town */
                    i = k;
                    map = exits[k].dest;
                }
            return map;
        }
    return 0;
}

int s_here_too;                     /* a map to be on the picture as well, 0: none */

/* The picture of the area or floor that is shown. Another thread draws it. */
struct {
    int map;                        /* the first one of it, 0: none */
    int here;                       /* where Ark is, if no door leads there */
    bool ready;
    std::future<TerraAreaPicture> job;
    TerraAreaPicture picture;
    std::vector<GLuint> ids;        /* one a room, 0: not on the card yet */
} s_room;

void DropRoom()
{
    if (s_room.job.valid())
        s_room.job.wait();
    s_room.job = {};
    const auto drop = (decltype(&::glDeleteTextures))SDL_GL_GetProcAddress("glDeleteTextures");
    for (GLuint id : s_room.ids)
        if (id)
            drop(1, &id);
    s_room.ids.clear();
    s_room.picture = {};
    s_room.ready = false;
    s_room.map = 0;
}

void MakeRoom(int map, bool alone)
{
    if (s_room.map != map || s_room.here != s_here_too || (s_room.ready && TerraAreaGrown(s_room.picture))) {
        DropRoom();
        s_room.map = map;
        s_room.here = s_here_too;
        s_room.job = std::async(std::launch::async, TerraAreaDraw, map, alone, alone ? 0 : s_here_too);
    }
    if (!s_room.ready) {
        if (s_room.job.wait_for(std::chrono::milliseconds(alone ? 100 : 0)) != std::future_status::ready)
            return;
        s_room.picture = s_room.job.get();
        s_room.ids.assign(s_room.picture.rooms.size(), 0);
        s_room.ready = true;
    }
    size_t some = 512 * 512;        /* pixels a frame, and at least one room */
    for (size_t i = 0; i < s_room.ids.size() && some; i++) {
        if (s_room.ids[i])
            continue;
        TerraAreaRoom &room = s_room.picture.rooms[i];
        Upload(&s_room.ids[i], room.w * TILE, room.h * TILE, room.px.data(), GL_RGB5_A1);
        some -= std::min(some, room.px.size());
        std::vector<uint32_t>().swap(room.px);
    }
}

/* Where a tile of a map is on the picture. */
bool InRoom(int map, float x, float y, float *px, float *py)
{
    if (map == 290)                 /* tower 5: the right half of 289 */
        map = 289;
    for (const TerraAreaRoom &room : s_room.picture.rooms)
        if (room.map == map) {
            /* what was cut off, as the dark chimney with the Black Opal, is at the edge */
            x = x < 0.0f ? (float)room.w * 0.5f : std::clamp(x - (float)room.left, 0.5f, (float)room.w - 0.5f);
            y = y < 0.0f ? (float)room.h * 0.5f : std::clamp(y - (float)room.top, 0.5f, (float)room.h - 0.5f);
            *px = (float)room.x + x;
            *py = (float)room.y + y;
            return true;
        }
    return false;
}

/* ---- the boxes ----------------------------------------------------------- */

struct Box {
    int spot;                       /* in an area: kInside and more */
    float x, y;                     /* the middle, tiles */
    std::vector<int> checks;        /* those of TerraCheckAt that are left */
    std::string title;              /* the areas behind this entrance */
    std::string name;               /* on the map */
    int all, done, skipped, open, maybe;    /* maybe: with something to do first, or not sure */
    bool here;                      /* Ark is in one of the areas */
    ImVec2 at, true_at;             /* on the screen, the middle: where it stands and where the entrance is */
    ImU32 color;
};
std::vector<Box> s_box[WORLDS];
int s_open_checks[WORLDS];
const int kInside = 1 << 24;
int s_area = -1, s_floor;           /* shown in place of a world; -1: none */
int s_entry;                        /* the map behind its entrance */
std::vector<Box> s_inside;          /* the boxes of that floor */
std::vector<int> s_open_floor;      /* checks in reach on each floor */
int s_pinned = -1;                  /* the spot whose list stays open */
int s_here;                         /* the world with the area Ark is in, -1: not known */

void ClearBoxes()
{
    s_here = -1;
    for (int w = 0; w < WORLDS; w++) {
        s_box[w].clear();
        s_open_checks[w] = 0;
    }
    s_inside.clear();
    s_open_floor.assign(s_area < 0 ? 0 : s_areas[s_area].floors.size(), 0);
}

void Add(Box &box, int i)
{
    const TerraCheck &c = *TerraCheckAt(i);
    box.all++;
    box.done += c.done;
    if (c.done)
        return;
    box.checks.push_back(i);
    box.skipped += c.skipped;
    box.open += !c.skipped && c.state == TERRA_CHECK_OPEN;
    box.maybe += !c.skipped && (c.state == TERRA_CHECK_QUEST || c.state == TERRA_CHECK_UNSURE);
}

/* Gives it its color. False: the player does not want to see it. */
bool Finish(Box &box)
{
    const int left = (int)box.checks.size() - box.skipped;
    box.color = !left ? kGray : box.open == left ? kGreen : box.open + box.maybe ? kYellow : kRed;
    return box.spot == s_pinned ||          /* an open list stays, a click in it can be taken back */
           (box.color == kGray ? g_tracker.map_done : box.color != kRed || g_tracker.map_red);
}

/* Which floor of the area a map is, -1: none. */
int FloorOf(const Area &area, int map)
{
    for (size_t f = 0; f < area.floors.size(); f++)
        if (map && (area.floors[f].map == map || area.floors[f].second == map))
            return (int)f;
    return -1;
}

/* Where a check is in the area that is shown. 0: elsewhere, 1: in it, but nobody knows
 * where, 2: there, on this floor of it. */
int Find(int i, int *floor, float *px, float *py)
{
    const Area &area = s_areas[s_area];
    const TerraCheck &c = *TerraCheckAt(i);
    const TerraPlaceName &p = c.name ? *c.name : kPlaceName[c.place];
    int map, x, y;
    bool known = false, ours = false;
    *floor = -1;
    for (int n = 0; TerraRandoRoomOf(p.kind, p.key, n, &map, &x, &y); n++) {
        known = true;
        ours |= area.name == TerraPlaceAreaOf(map);
        *floor = FloorOf(area, map);
        if (area.floors.empty() ? InRoom(map, x < 0 ? -1.0f : (float)x + 0.5f, y < 0 ? -1.0f : (float)y + 0.5f, px, py)
                                : *floor >= 0) {
            if (*floor == s_floor)
                InRoom(map, (float)x + 0.5f, (float)y + 0.5f, px, py);
            return 2;
        }
    }
    if (c.spot < 0 || (known && !ours) ||
        AreaAt(TERRA_SPOT_BELOW(c.spot), (float)TERRA_SPOT_X(c.spot) + 0.5f, (float)TERRA_SPOT_Y(c.spot) + 0.5f, 3.0f) != s_area)
        return 0;
    *floor = area.floors.empty() ? -1 : area.first;
    return 1;
}

/* Those of the area that is shown. */
void MakeInside()
{
    if (s_area < 0 || !s_room.ready)
        return;
    const Area &area = s_areas[s_area];
    std::map<int, Box> by;
    for (int i = 0; i < TerraChecksCount(); i++) {
        const TerraCheck &c = *TerraCheckAt(i);
        int floor;
        float x = 0.0f, y = 0.0f;
        const int found = Find(i, &floor, &x, &y);
        if (!found)
            continue;
        if (floor >= 0) {
            s_open_floor[floor] += !c.done && !c.skipped && c.state == TERRA_CHECK_OPEN;
            if (floor != s_floor)
                continue;
        }
        const int spot = kInside | (found == 1 ? 0xFFFFFF : (int)y << 12 | (int)x);
        Box &box = by[spot];
        box.spot = spot;
        box.x = x;
        box.y = y;
        box.title = found == 1 ? area.name + ", not on this map" : floor >= 0 ? area.name + ", " + area.floors[floor].name : area.name;
        if (box.name.empty())
            box.name = found == 1 ? "Not on this map" : c.group[0] ? c.group : c.label;
        Add(box, i);
    }
    for (auto &b : by)
        if (Finish(b.second))
            s_inside.push_back(std::move(b.second));
}

void MakeBoxes()
{
    std::map<int, Box> by;
    const std::string here = TerraChecksHere();
    for (int i = 0; i < TerraChecksCount(); i++) {
        const TerraCheck &c = *TerraCheckAt(i);
        if (c.spot < 0)
            continue;
        Box &box = by[c.spot];
        box.spot = c.spot;
        box.x = TERRA_SPOT_X(c.spot) + 0.5f;
        box.y = TERRA_SPOT_Y(c.spot) + 0.5f;
        if ((", " + box.title + ", ").find(", " + std::string(c.area) + ", ") == std::string::npos)
            box.title += (box.title.empty() ? "" : ", ") + std::string(c.area);
        if (box.name.empty()) {     /* of the wilds the place itself: "Mu, lower chest" */
            box.name = std::strncmp(c.area, "Wilds", 5) ? c.area : c.label;
            box.name.resize(std::min(box.name.size(), box.name.find(", ")));
        }
        box.here |= here == c.area;
        Add(box, i);
    }
    ClearBoxes();
    for (auto &b : by) {
        Box &box = b.second;
        const int which = TERRA_SPOT_BELOW(box.spot);
        s_open_checks[which] += box.open;
        if (box.here)
            s_here = which;
        if (Finish(box))
            s_box[which].push_back(std::move(box));
    }
    MakeInside();
}

/* Boxes that would cover each other move apart. */
void Spread(std::vector<Box> &boxes, float size)
{
    const float room = size + 1.0f;
    for (int turn = 0; turn < 40; turn++) {
        bool moved = false;
        for (size_t i = 0; i < boxes.size(); i++)
            for (size_t k = i + 1; k < boxes.size(); k++) {
                ImVec2 &a = boxes[i].at, &b = boxes[k].at;
                const float dx = b.x - a.x, dy = b.y - a.y;
                const float ox = room - std::fabs(dx), oy = room - std::fabs(dy);
                if (ox <= 0.01f || oy <= 0.01f)
                    continue;
                moved = true;
                if (ox < oy) {
                    const float by = (dx < 0.0f ? -ox : ox) * 0.5f;
                    a.x -= by;
                    b.x += by;
                } else {
                    const float by = (dy < 0.0f ? -oy : oy) * 0.5f;
                    a.y -= by;
                    b.y += by;
                }
            }
        if (!moved)
            break;
    }
}

/* ---- the list of a box --------------------------------------------------- */

ImU32 StateColor(const TerraCheck &c)
{
    return c.skipped ? IM_COL32(125, 125, 132, 255)
         : c.state == TERRA_CHECK_OPEN ? IM_COL32(110, 225, 120, 255)
         : c.state == TERRA_CHECK_QUEST ? IM_COL32(120, 190, 240, 255)
         : c.state == TERRA_CHECK_UNSURE ? IM_COL32(240, 210, 90, 255) : IM_COL32(235, 105, 95, 255);
}

int Rank(const TerraCheck &c)
{
    return c.skipped ? 4 : c.state == TERRA_CHECK_OPEN ? 0 : c.state == TERRA_CHECK_QUEST ? 1
         : c.state == TERRA_CHECK_UNSURE ? 2 : 3;
}

void Head(const Box &box)
{
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kOrange), "%s", box.title.c_str());
    const int left = (int)box.checks.size() - box.skipped;
    if (left)
        ImGui::Text("%d of %d in reach", box.open, left);
    else
        ImGui::TextUnformatted(box.skipped ? "The rest is skipped" : "Nothing left here");
    if (box.done) {
        ImGui::SameLine();
        ImGui::TextDisabled("(%d done)", box.done);
    }
    ImGui::Separator();
}

void Mark(const TerraCheck &c)
{
    const float fs = ImGui::GetFontSize();
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (!c.skipped && (c.state == TERRA_CHECK_QUEST || c.state == TERRA_CHECK_UNSURE))
        draw->AddText(ImVec2(at.x + fs * 0.2f, at.y), StateColor(c), c.state == TERRA_CHECK_QUEST ? "!" : "?");
    else
        draw->AddRectFilled(ImVec2(at.x + fs * 0.12f, at.y + fs * 0.32f), ImVec2(at.x + fs * 0.52f, at.y + fs * 0.72f),
                            StateColor(c));
    ImGui::Dummy(ImVec2(fs * 0.7f, fs));
    ImGui::SameLine(0.0f, fs * 0.1f);
}

/* While the mouse is over the box: what can be reached first, a shop in one line,
 * and no longer than the window is high. */
void Hover(const Box &box)
{
    struct Row { const TerraCheck *c; int wares; };
    std::vector<Row> rows;
    for (int i : box.checks) {
        const TerraCheck *c = TerraCheckAt(i);
        auto same = std::find_if(rows.begin(), rows.end(), [&](const Row &r) {
            return c->group[0] && !std::strcmp(r.c->group, c->group) && !std::strcmp(r.c->area, c->area) &&
                   Rank(*r.c) == Rank(*c);
        });
        if (same == rows.end())
            rows.push_back({c, 1});
        else
            same->wares++;
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return Rank(*a.c) < Rank(*b.c); });

    const float fs = ImGui::GetFontSize(), line = ImGui::GetTextLineHeightWithSpacing();
    const float high = ImGui::GetMainViewport()->Size.y - line * 6.0f;
    float used = 0.0f;
    if (!ImGui::BeginTooltip())
        return;
    Head(box);
    ImGui::PushTextWrapPos(fs * 24.0f);
    for (size_t r = 0; r < rows.size(); r++) {
        const TerraCheck &c = *rows[r].c;
        const bool hint = c.hint[0] && !c.skipped && c.state != TERRA_CHECK_OPEN;
        const float own = line + (hint ? ImGui::CalcTextSize(c.hint, nullptr, false, fs * 23.0f).y : 0.0f);
        if (used + own > high) {
            ImGui::TextDisabled("and %d more", (int)(rows.size() - r));
            break;
        }
        used += own;
        Mark(c);
        ImGui::PushStyleColor(ImGuiCol_Text, StateColor(c));
        if (c.group[0] && rows[r].wares > 1)
            ImGui::Text("%s (%d wares)", c.group, rows[r].wares);
        else
            ImGui::TextUnformatted(c.group[0] ? c.group : c.label);
        ImGui::PopStyleColor();
        if (hint) {
            ImGui::Indent(fs * 0.8f);
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextUnformatted(c.hint);
            ImGui::PopStyleColor();
            ImGui::Unindent(fs * 0.8f);
        }
    }
    ImGui::PopTextWrapPos();
    ImGui::Separator();
    ImGui::TextDisabled("Click: keep this list open");
    ImGui::EndTooltip();
}

/* Every single check, to click on. */
void Pinned(const Box &box, ImVec2 low, ImVec2 high, float size)
{
    const float fs = ImGui::GetFontSize(), width = std::min(fs * 22.0f, high.x - low.x);
    const bool left = box.at.x + size + width > high.x;     /* no room on the right */
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, (high.y - low.y) * 0.8f));
    static ImVec2 was;
    ImVec2 at(left ? box.at.x - size - width : box.at.x + size, box.at.y - fs * 2.0f);
    at.x = std::clamp(at.x, low.x, std::max(low.x, high.x - width));
    at.y = std::clamp(at.y, low.y, std::max(low.y, high.y - was.y));
    ImGui::SetNextWindowPos(at);
    if (ImGui::Begin("##pinned", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav)) {
        ImGui::PushTextWrapPos(0.0f);
        Head(box);
        const char *group = "";
        const float gap = ImGui::GetStyle().ItemSpacing.y;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
        for (int i : box.checks) {
            const TerraCheck &c = *TerraCheckAt(i);
            if (c.group[0] && std::strcmp(c.group, group))
                ImGui::TextColored(ImVec4(0.72f, 0.72f, 0.80f, 1.0f), "%s", c.group);
            group = c.group;
            const float in = c.group[0] ? fs * 0.9f : 0.0f, wide = ImGui::GetContentRegionAvail().x;
            const ImVec2 row = ImGui::GetCursorScreenPos();
            const float tall = ImGui::CalcTextSize(c.label, nullptr, false, std::max(wide - in - fs * 0.9f, 1.0f)).y + gap;
            ImGui::PushID(i);
            const bool clicked = ImGui::InvisibleButton("##check", ImVec2(std::max(wide, 1.0f), tall));
            ImGui::PopID();
            if (ImGui::IsItemHovered()) {
                ImGui::GetWindowDrawList()->AddRectFilled(row, ImVec2(row.x + wide, row.y + tall),
                                                          IM_COL32(0xF2, 0x8C, 0x28, 60), 3.0f);
                if (ImGui::BeginTooltip()) {
                    ImGui::PushTextWrapPos(fs * 20.0f);
                    if (c.hint[0])
                        ImGui::TextUnformatted(c.hint);
                    ImGui::TextDisabled("%s", c.skipped ? "Click: no longer skipped" : "Click: skip");
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }
            }
            const ImVec2 below = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(row.x + in, row.y + std::floor(gap * 0.5f)));
            Mark(c);
            ImGui::PushStyleColor(ImGuiCol_Text, StateColor(c));
            ImGui::TextUnformatted(c.label);
            ImGui::PopStyleColor();
            ImGui::SetCursorScreenPos(below);
            if (clicked)
                TerraCheckSkip(i, !c.skipped);
        }
        ImGui::PopStyleVar();
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        ImGui::PopTextWrapPos();
    }
    was = ImGui::GetWindowSize();
    ImGui::End();
}

/* ---- the window ---------------------------------------------------------- */

struct View {
    float zoom = 1.0f;              /* 1: all of the map */
    float x = 0.5f, y = 0.5f;       /* what is in the middle, parts of the map */
} s_view[WORLDS], s_view_inside;
int s_shown = ABOVE;
Uint64 s_switched;                  /* when the map last gave way to an area or came back */

/* Where Ark is on the world maps, in tiles. */
struct {
    bool known;
    float x, y;
} s_ark[WORLDS], s_ark_inside;

void Switch(int area, int floor)
{
    s_area = area;
    s_floor = floor;
    s_here_too = 0;
    s_view_inside = View();
    s_pinned = -1;
    s_inside.clear();
    s_open_floor.assign(area < 0 ? 0 : s_areas[area].floors.size(), 0);
    s_switched = SDL_GetTicks();
}

bool Open(int area)
{
    s_entry = Behind(s_areas[area]);
    if (!s_entry)
        return false;
    const int floor = FloorOf(s_areas[area], TerraMapsCurrent());
    Switch(area, floor < 0 ? s_areas[area].first : floor);
    return true;
}

/* Opens the area whose entrance is near this tile of the world that is shown. */
bool Enter(float x, float y)
{
    MakeAreas();
    const int area = AreaAt(s_shown, x, y, kNear);
    return area >= 0 && Open(area);
}

/* Of the areas with this name the one Ark went into: the nearest to where he was last seen outside. */
int AreaOf(const char *name, int world, float x, float y)
{
    MakeAreas();
    int best = -1;
    float least = 0.0f;
    for (int i = 0; i < (int)s_areas.size(); i++) {
        const Area &a = s_areas[i];
        const float away = std::hypot(a.x - x, a.y - y) + (a.world == world ? 0.0f : 1000.0f);
        if (a.name == name && (best < 0 || away < least)) {
            least = away;
            best = i;
        }
    }
    return best;
}

/* How far to zoom in until areas open. */
float Close(int world)
{
    return (float)kWorld[world].w / kClose[world];
}

/* Back to the world, a little further away than where areas open. */
void Leave()
{
    const World &world = kWorld[s_shown];
    View &view = s_view[s_shown];
    view.zoom = Close(s_shown) / 1.3f;
    view.x = (s_areas[s_area].x - (float)world.x) / (float)world.w;
    view.y = (s_areas[s_area].y - (float)world.y) / (float)world.h;
    Switch(-1, 0);
}

/* Looks where Ark is; when he gets to the other world, the map does as well. */
void Follow(bool playing)
{
    static int was = -1;
    const int map = TerraMapsCurrent();
    static int was_floor = -1;
    s_ark[ABOVE].known = s_ark[BELOW].known = s_ark_inside.known = false;
    if (!playing) {
        was = was_floor = -1;
        return;
    }
    const float x = (g_ram[0x966] | g_ram[0x967] << 8) / 16.0f, y = (g_ram[0x968] | g_ram[0x969] << 8) / 16.0f;
    const int floor = s_area < 0 ? -1 : FloorOf(s_areas[s_area], map);
    if (floor >= 0) {
        if (floor != was_floor && was_floor >= 0 && g_tracker.map_follow && floor != s_floor) {
            s_floor = floor;
            s_view_inside = View();
            s_pinned = -1;
        }
    }
    if (s_area >= 0 && s_room.ready && map >= 10)
        s_ark_inside.known = InRoom(map, x, y, &s_ark_inside.x, &s_ark_inside.y);
    if (s_area >= 0 && s_room.ready && map >= 10 && !s_ark_inside.known && s_areas[s_area].floors.empty() &&
        s_areas[s_area].name == TerraPlaceAreaOf(map))
        s_here_too = map;
    was_floor = floor;
    /* Only when he gets somewhere else: what was opened by hand stays till then. */
    static std::string was_in;
    static struct { int world; float x, y; } outside = {-1, 0.0f, 0.0f};
    const bool world_map = map == 2 || map == 3 || map == 5;
    if (world_map)
        outside = {map == 3 ? BELOW : ABOVE, x, y};
    if (world_map || map >= 10) {
        const std::string in = world_map ? "" : TerraPlaceAreaOf(map);
        if (in != was_in && g_tracker.map_follow && g_tracker.map_inside) {
            const int area = in.empty() ? -1 : AreaOf(in.c_str(), outside.world < 0 ? s_here : outside.world, outside.x, outside.y);
            if (area < 0 || !Open(area)) {
                if (s_area >= 0)
                    Switch(-1, 0);
            } else {
                s_shown = s_areas[area].world;
            }
        }
        was_in = in;
    }
    int now = s_here;
    if (map == 2 || map == 3 || map == 5) {
        now = map == 3 ? BELOW : ABOVE;
        s_ark[now] = {true, x, y};
    }
    if (now < 0 || now == was)
        return;
    was = now;
    if (g_tracker.map_follow && s_shown != now) {
        if (s_area >= 0 && s_areas[s_area].world != now)
            Switch(-1, 0);
        s_shown = now;
    }
}

/* Text with a dark edge, to be read on any ground. */
void Outlined(ImDrawList *draw, float fs, ImVec2 at, ImU32 color, const char *text)
{
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            if (dx || dy)
                draw->AddText(ImGui::GetFont(), fs, ImVec2(at.x + dx, at.y + dy), IM_COL32(0, 0, 0, 220), text);
    draw->AddText(ImGui::GetFont(), fs, at, color, text);
}

/* The worlds, or the floors of an area that has more than one. */
void Bar(bool playing)
{
    const bool floors = s_area >= 0 && s_areas[s_area].floors.size() > 1;
    for (int f = 0; floors && f < (int)s_areas[s_area].floors.size(); f++) {
        char text[64];
        const int open = s_open_floor[f];
        if (open)
            std::snprintf(text, sizeof text, "%s (%d)###floor%d", s_areas[s_area].floors[f].name, open, f);
        else
            std::snprintf(text, sizeof text, "%s###floor%d", s_areas[s_area].floors[f].name, f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(s_floor == f ? ImGuiCol_ButtonActive : ImGuiCol_FrameBg));
        if (ImGui::Button(text) && f != s_floor) {
            s_floor = f;
            s_view_inside = View();
            s_pinned = -1;
            s_inside.clear();
            s_ark_inside.known = false;     /* until the next look */
        }
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("%s: %d checks in reach", s_areas[s_area].name.c_str(), open);
        ImGui::SameLine();
    }
    for (int w = 0; !floors && w < WORLDS; w++) {
        char text[64];
        std::snprintf(text, sizeof text, "%s (%d)###%d", kWorld[w].name, s_open_checks[w], w);
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(s_shown == w ? ImGuiCol_ButtonActive : ImGuiCol_FrameBg));
        if (ImGui::Button(text)) {
            if (s_area >= 0)
                Switch(-1, 0);
            s_shown = w;
            s_pinned = -1;
        }
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("%d checks in reach", s_open_checks[w]);
        ImGui::SameLine();
    }
    int done = 0;
    for (int i = 0; i < TerraChecksCount(); i++)
        done += TerraCheckAt(i)->done;
    char text[64] = "No game is running";
    if (playing && TerraSeedActive())
        std::snprintf(text, sizeof text, "%d of %d done", done, TerraChecksCount());
    else if (playing)
        std::snprintf(text, sizeof text, "This game has no seed");
    const float x = ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(text).x;
    if (x > ImGui::GetCursorPosX()) {
        ImGui::SetCursorPosX(x);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", text);
    } else {
        ImGui::NewLine();
    }
}

void Canvas()
{
    const bool inside = s_area >= 0;
    if (inside) {
        const std::vector<Floor> &floors = s_areas[s_area].floors;
        MakeRoom(floors.empty() ? s_entry : floors[s_floor].map, !floors.empty());
    } else if (s_room.map && (!s_room.job.valid() ||
                              s_room.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) {
        DropRoom();
    }
    const World &shown = kWorld[s_shown];
    struct { int x, y, w, h; } world = {shown.x, shown.y, shown.w, shown.h};
    if (inside)
        world = {0, 0, std::max(s_room.picture.w, 16), std::max(s_room.picture.h, 16)};
    View &view = inside ? s_view_inside : s_view[s_shown];
    std::vector<Box> &boxes = inside ? s_inside : s_box[s_shown];
    const auto &ark = inside ? s_ark_inside : s_ark[s_shown];
    static Uint64 made;             /* the tiles change while continents rise */
    if (!inside && (!s_texture[s_shown].id || SDL_GetTicks() - made >= 250)) {
        made = SDL_GetTicks();
        MakeTexture(s_shown);
    }
    const float fs = ImGui::GetFontSize();
    const ImVec2 low = ImGui::GetCursorScreenPos(), room = ImGui::GetContentRegionAvail();
    if (room.x < 32.0f || room.y < 32.0f)
        return;
    const ImVec2 high(low.x + room.x, low.y + room.y), mid(low.x + room.x * 0.5f, low.y + room.y * 0.5f);
    const ImGuiIO &io = ImGui::GetIO();
    const float fit = std::min(room.x / world.w, room.y / world.h);     /* of a tile */

    ImGui::InvisibleButton("##map", room, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const bool over = ImGui::IsItemHovered(), held = ImGui::IsItemActive(), let_go = ImGui::IsItemDeactivated();
    static bool dragged;
    if (ImGui::IsItemActivated())
        dragged = false;
    const bool settled = SDL_GetTicks() - s_switched >= 300;    /* one long turn of the wheel does not go on inside */
    if (over && settled && inside && io.MouseWheel < 0.0f && view.zoom <= 1.0f) {
        Leave();
        return;
    }
    if (over && settled && io.MouseWheel != 0.0f) {     /* what is under the mouse stays there */
        const float before = fit * view.zoom, zoom = std::clamp(view.zoom * std::pow(1.25f, io.MouseWheel), 1.0f,
                                                                       inside ? std::max(4.0f, world.w / 12.0f) : 14.0f * world.w / kWorld[s_shown].w);
        const float after = fit * zoom, mx = io.MousePos.x - mid.x, my = io.MousePos.y - mid.y;
        view.x += (mx / before - mx / after) / world.w;
        view.y += (my / before - my / after) / world.h;
        view.zoom = zoom;
        if (!inside && io.MouseWheel > 0.0f && zoom >= Close(s_shown) &&
            Enter(world.x + view.x * world.w + mx / after, world.y + view.y * world.h + my / after))
            return;
    }
    const float tile = fit * view.zoom;
    if (held && (dragged || ImGui::IsMouseDragging(ImGuiMouseButton_Left) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle))) {
        dragged = true;
        view.x -= io.MouseDelta.x / (tile * world.w);
        view.y -= io.MouseDelta.y / (tile * world.h);
    }
    /* No further than the edge. */
    const float half_x = room.x * 0.5f / (tile * world.w), half_y = room.y * 0.5f / (tile * world.h);
    view.x = half_x >= 0.5f ? 0.5f : std::clamp(view.x, half_x, 1.0f - half_x);
    view.y = half_y >= 0.5f ? 0.5f : std::clamp(view.y, half_y, 1.0f - half_y);
    const ImVec2 from(mid.x - view.x * world.w * tile, mid.y - view.y * world.h * tile);
    auto place = [&](float x, float y) { return ImVec2(from.x + (x - world.x) * tile, from.y + (y - world.y) * tile); };

    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(low, high, true);
    if (!inside && (half_x > 0.5f || half_y > 0.5f))    /* the window has another shape than the map */
        draw->AddImage((ImTextureID)(intptr_t)s_texture[s_shown].around, low, high,
                       ImVec2((low.x - from.x) / (tile * AROUND), (low.y - from.y) / (tile * AROUND)),
                       ImVec2((high.x - from.x) / (tile * AROUND), (high.y - from.y) / (tile * AROUND)));
    if (!inside)
        draw->AddImage((ImTextureID)(intptr_t)s_texture[s_shown].id, from,
                       ImVec2(from.x + world.w * tile, from.y + world.h * tile));
    for (size_t i = 0; inside && i < s_room.ids.size(); i++) {
        const TerraAreaRoom &r = s_room.picture.rooms[i];
        if (s_room.ids[i])
            draw->AddImage((ImTextureID)(intptr_t)s_room.ids[i], place((float)r.x, (float)r.y),
                           place((float)(r.x + r.w), (float)(r.y + r.h)));
    }
    if (inside)
        for (const TerraAreaLine &l : s_room.picture.lines) {
            draw->AddLine(place(l.x0, l.y0), place(l.x1, l.y1), IM_COL32(0, 0, 0, 120), 3.0f);
            draw->AddLine(place(l.x0, l.y0), place(l.x1, l.y1), IM_COL32(255, 190, 90, 170), 1.2f);
        }
    if (inside && !s_room.ready)
        Outlined(draw, fs, ImVec2(mid.x - fs * 2.0f, mid.y), IM_COL32(200, 200, 200, 255), "One moment");

    const float size = std::floor(fs * (inside || s_shown == BELOW ? 1.5f : 1.0f + 0.25f * std::min(view.zoom - 1.0f, 2.0f)));
    for (Box &box : boxes)
        box.at = box.true_at = box.spot == (kInside | 0xFFFFFF) ? ImVec2(low.x + fs * 0.5f + size * 0.5f, low.y + fs * 2.0f + size * 0.5f)
                                                                : place(box.x, box.y);
    Spread(boxes, size);
    const Box *hovered = nullptr, *pinned = nullptr;
    const float h = size * 0.5f;
    for (const Box &box : boxes) {
        if (std::fabs(box.at.x - box.true_at.x) + std::fabs(box.at.y - box.true_at.y) > size * 0.6f) {
            draw->AddLine(box.at, box.true_at, IM_COL32(0, 0, 0, 200), 3.0f);   /* to where it really is */
            draw->AddLine(box.at, box.true_at, IM_COL32(255, 255, 255, 220), 1.0f);
            draw->AddCircleFilled(box.true_at, 2.5f, IM_COL32(255, 255, 255, 255));
        }
        if (over && !dragged && std::fabs(io.MousePos.x - box.at.x) <= h && std::fabs(io.MousePos.y - box.at.y) <= h)
            hovered = &box;
        if (box.spot == s_pinned)
            pinned = &box;
    }
    for (const Box &box : boxes) {
        const ImVec2 a(std::floor(box.at.x - h), std::floor(box.at.y - h)), b(a.x + size, a.y + size);
        const float edge = std::max(1.0f, std::floor(fs / 9.0f));
        if (box.here)
            draw->AddRectFilled(ImVec2(a.x - edge * 2.0f, a.y - edge * 2.0f), ImVec2(b.x + edge * 2.0f, b.y + edge * 2.0f),
                                IM_COL32(90, 235, 255, 255));
        draw->AddRectFilled(a, b, IM_COL32(0, 0, 0, 255));
        draw->AddRectFilled(ImVec2(a.x + edge, a.y + edge), ImVec2(b.x - edge, b.y - edge), box.color);
        if (&box == hovered || &box == pinned)
            draw->AddRect(ImVec2(a.x - 1.0f, a.y - 1.0f), ImVec2(b.x + 1.0f, b.y + 1.0f), IM_COL32(255, 255, 255, 255), 0.0f, 0, 2.0f);
        if (box.open) {
            char text[8];
            std::snprintf(text, sizeof text, "%d", box.open);
            const float ts = size * (box.open > 9 ? 0.68f : 0.8f);
            const ImVec2 wide = ImGui::GetFont()->CalcTextSizeA(ts, FLT_MAX, 0.0f, text);
            draw->AddText(ImGui::GetFont(), ts, ImVec2(std::floor(box.at.x - wide.x * 0.5f), std::floor(box.at.y - wide.y * 0.5f)),
                          IM_COL32(0, 0, 0, 255), text);
        }
    }

    /* The names, as many as there is room for: those with something in reach first. */
    if (g_tracker.map_names) {
        std::vector<ImVec4> taken;
        std::vector<const Box *> order;
        for (const Box &box : boxes) {
            taken.push_back(ImVec4(box.at.x - h, box.at.y - h, box.at.x + h, box.at.y + h));
            order.push_back(&box);
        }
        auto rank = [](const Box *box) { return box->here || box->spot == (kInside | 0xFFFFFF) ? 2 : box->open + box->maybe > 0; };
        std::stable_sort(order.begin(), order.end(), [&](const Box *a, const Box *b) { return rank(a) > rank(b); });
        const float ns = std::floor(fs * 0.85f);
        for (const Box *box : order) {
            const ImVec2 wide = ImGui::GetFont()->CalcTextSizeA(ns, FLT_MAX, 0.0f, box->name.c_str());
            const ImVec2 spots[] = {ImVec2(box->at.x - wide.x * 0.5f, box->at.y + h + 1.0f),
                                    ImVec2(box->at.x + h + 4.0f, box->at.y - wide.y * 0.5f),
                                    ImVec2(box->at.x - h - 4.0f - wide.x, box->at.y - wide.y * 0.5f),
                                    ImVec2(box->at.x - wide.x * 0.5f, box->at.y - h - 1.0f - wide.y)};
            for (const ImVec2 &p : spots) {
                const ImVec4 r(p.x - 1.0f, p.y, p.x + wide.x + 1.0f, p.y + wide.y);
                if (r.x < low.x || r.z > high.x || r.y < low.y || r.w > high.y ||
                    std::any_of(taken.begin(), taken.end(), [&](const ImVec4 &t) {
                        return r.x < t.z && r.z > t.x && r.y < t.w && r.w > t.y;
                    }))
                    continue;
                taken.push_back(r);
                Outlined(draw, ns, ImVec2(std::floor(p.x), std::floor(p.y)), IM_COL32(255, 255, 255, 255), box->name.c_str());
                break;
            }
        }
    }
    if (ark.known) {
        const ImVec2 at = place(ark.x, ark.y);
        const float r = fs * (0.54f + 0.10f * std::sin((float)ImGui::GetTime() * 4.0f));
        draw->AddCircle(at, r, IM_COL32(0, 0, 0, 255), 0, 4.0f);
        draw->AddCircle(at, r, IM_COL32(90, 235, 255, 255), 0, 2.0f);
    }
    if (inside)
        Outlined(draw, std::floor(fs * 1.2f), ImVec2(low.x + fs * 0.5f, low.y + fs * 0.3f), kOrange, s_areas[s_area].name.c_str());
    const float since = (SDL_GetTicks() - s_switched) / 200.0f;
    if (s_switched && since < 1.0f)
        draw->AddRectFilled(low, high, IM_COL32(0x0C, 0x0C, 0x10, (int)(255 * (1.0f - since))));
    draw->PopClipRect();

    if (let_go && dragged && !inside && view.zoom >= Close(s_shown)) {
        dragged = false;
        if (Enter(world.x + view.x * world.w, world.y + view.y * world.h))
            return;
    }
    if (let_go && !dragged)
        s_pinned = hovered && hovered->spot != s_pinned ? hovered->spot : -1;
    if (let_go)
        dragged = false;
    if (over && !hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        view = View();
    if (pinned && s_pinned == pinned->spot)
        Pinned(*pinned, low, high, size);
    if (hovered && hovered != pinned && !held)
        Hover(*hovered);
}

void Draw(bool playing)
{
    static Uint64 looked;
    const Uint64 now = SDL_GetTicks();
    if (!looked || now - looked >= 250) {
        looked = now;
        if (!g_tracker.checks && playing)       /* else the location tracker does it */
            TerraChecksUpdate();
    }
    if (playing && TerraSeedActive())
        MakeBoxes();
    else
        ClearBoxes();
    Follow(playing);

    const ImGuiViewport *all = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(all->Pos);
    ImGui::SetNextWindowSize(all->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0x0C, 0x0C, 0x10, 255));
    const bool open = ImGui::Begin("##world", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);          /* not for the lists */
    if (open) {
        Bar(playing);
        Canvas();
    }
    ImGui::End();
}

/* ---- opening and closing ------------------------------------------------- */

/* Where it was, if there still is a screen; else beside the game. */
void Place(SDL_Window *game)
{
    const int *r = g_tracker.map_window;
    const SDL_Rect want = {r[0], r[1], std::clamp(r[2], 200, 8000), std::clamp(r[3], 200, 8000)};
    SDL_Rect screen, both;
    const SDL_DisplayID display = r[2] > 0 ? SDL_GetDisplayForRect(&want) : 0;
    if (display && SDL_GetDisplayUsableBounds(display, &screen) && SDL_GetRectIntersection(&want, &screen, &both) &&
        both.w > 80 && both.h > 40 && want.y >= screen.y) {
        SDL_SetWindowSize(s_window, want.w, want.h);
        SDL_SetWindowPosition(s_window, want.x, want.y);
        return;
    }
    int x, y, w, h;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(game), &screen) || !SDL_GetWindowPosition(game, &x, &y) ||
        !SDL_GetWindowSize(game, &w, &h))
        return;
    const int most = std::max(480, std::min(900, screen.h * 9 / 10));
    const int side = std::clamp(screen.x + screen.w - (x + w) - 24, 480, most);
    SDL_SetWindowSize(s_window, side, side);
    SDL_SetWindowPosition(s_window, std::min(x + w + 12, screen.x + screen.w - side - 12),
                          std::clamp(y, screen.y + 32, std::max(screen.y + 32, screen.y + screen.h - side)));
}

bool Open(SDL_Window *game)
{
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    SDL_GLContext gl = SDL_GL_GetCurrentContext();
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    s_window = SDL_CreateWindow("Terraformer - Map tracker", 800, 800,
                                SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
    s_gl = s_window ? SDL_GL_CreateContext(s_window) : nullptr;
    if (s_gl) {
        SDL_GL_SetSwapInterval(0);              /* the game waits for the screen, not this */
        SDL_SetWindowMinimumSize(s_window, 240, 240);
        Place(game);
        s_ctx = ImGui::CreateContext();
        ImGui::SetCurrentContext(s_ctx);
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        ImGui_ImplSDL3_InitForOpenGL(s_window, s_gl);
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, nullptr, 0);
        ImGui_ImplOpenGL3_Init("#version 150");
        s_scale = 0.0f;
        if (!(SDL_GetWindowFlags(game) & SDL_WINDOW_HIDDEN)) {
            SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");      /* the game stays in front */
            SDL_ShowWindow(s_window);
            SDL_ResetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN);
        }
    }
    ImGui::SetCurrentContext(ctx);
    SDL_GL_MakeCurrent(window, gl);
    if (!s_gl)
        MapTrackerClose();
    return s_gl != nullptr;
}

/* Developer switch TERRA_MAP_TOUR=<file>: what the mouse does in this window, one
 * step a line: "move x y", "down", "up", "wheel n", "wait frames", "world 0|1",
 * "floor n" (from the lowest, 0), "enter x y" (the area at this tile), "inside" (the
 * rooms and checks on its map, to stderr, once it is drawn), "shot <bmp>", "list" (the boxes, to stderr). */
void Tour(int w, int h)
{
    static const char *const path = std::getenv("TERRA_MAP_TOUR");
    static FILE *f = path ? std::fopen(path, "rb") : nullptr;
    static int wait = 30;
    if (!f || !TerraChecksCount() || --wait > 0)
        return;
    char line[256], file[200];
    float x, y;
    int n;
    if (!std::fgets(line, sizeof line, f)) {
        std::fclose(f);
        f = nullptr;
        return;
    }
    wait = 2;
    ImGuiIO &io = ImGui::GetIO();
    if (std::sscanf(line, "move %f %f", &x, &y) == 2) {
        io.AddMousePosEvent(x, y);
    } else if (!std::strncmp(line, "down", 4) || !std::strncmp(line, "up", 2)) {
        io.AddMouseButtonEvent(0, line[0] == 'd');
    } else if (std::sscanf(line, "wheel %f", &x) == 1) {
        io.AddMouseWheelEvent(0.0f, x);
    } else if (std::sscanf(line, "wait %d", &n) == 1) {
        wait = n;
    } else if (std::sscanf(line, "world %d", &n) == 1) {
        if (s_area >= 0)
            Switch(-1, 0);
        s_shown = n == BELOW ? BELOW : ABOVE;
    } else if (std::sscanf(line, "floor %d", &n) == 1) {
        if (s_area >= 0)
            s_floor = std::clamp(n, 0, (int)s_areas[s_area].floors.size() - 1);
    } else if (std::sscanf(line, "enter %f %f", &x, &y) == 2) {
        if (s_area >= 0)
            Switch(-1, 0);
        std::fprintf(stderr, "[area] enter %.0f %.0f: %s\n", x, y, Enter(x, y) ? s_areas[s_area].name.c_str() : "nothing");
    } else if (!std::strncmp(line, "inside", 6) && s_area >= 0) {
        if (!s_room.ready || std::count(s_room.ids.begin(), s_room.ids.end(), 0u)) {
            std::fseek(f, -(long)std::strlen(line), SEEK_CUR);      /* again, when it is drawn */
            return;
        }
        std::fprintf(stderr, "[area] %s: map %d, %d rooms, %d x %d, %d ms\n", s_areas[s_area].name.c_str(), s_entry,
                     (int)s_room.picture.rooms.size(), s_room.picture.w, s_room.picture.h, (int)(SDL_GetTicks() - s_switched));
        for (const TerraAreaRoom &room : s_room.picture.rooms)
            std::fprintf(stderr, "[area]   room %d at %d,%d %d x %d\n", room.map, room.x, room.y, room.w, room.h);
        for (const TerraAreaLine &l : s_room.picture.lines)
            std::fprintf(stderr, "[area]   line %.1f,%.1f to %.1f,%.1f\n", l.x0, l.y0, l.x1, l.y1);
        for (const Box &box : s_inside)
            for (int i : box.checks)
                std::fprintf(stderr, "[area]   %s %.0f,%.0f %s\n", box.spot == (kInside | 0xFFFFFF) ? "?" : "at", box.x, box.y,
                             TerraCheckAt(i)->label);
    } else if (!std::strncmp(line, "list", 4)) {
        for (int i = 0; i < TerraChecksCount(); i++) {
            const TerraCheck &c = *TerraCheckAt(i);
            std::fprintf(stderr, "[map] %d %3d %3d state %d done %d skipped %d | %s | %s | %s\n", c.spot < 0 ? -1 : TERRA_SPOT_BELOW(c.spot),
                         TERRA_SPOT_X(c.spot), TERRA_SPOT_Y(c.spot), (int)c.state, c.done, c.skipped, c.area, c.group, c.label);
        }
    } else if (std::sscanf(line, "shot %199s", file) == 1) {
        typedef void(APIENTRY * ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
        const ReadPixels read = (ReadPixels)SDL_GL_GetProcAddress("glReadPixels");
        SDL_Surface *shot = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ABGR8888);
        if (read && shot) {
            read(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, shot->pixels);
            SDL_FlipSurface(shot, SDL_FLIP_VERTICAL);
            SDL_SaveBMP(shot, file);
        }
        SDL_DestroySurface(shot);
    }
}

} // namespace

/* ---- interface ----------------------------------------------------------- */

void MapTrackerClose(void)
{
    if (s_gl) {
        Scope scope;
        DropRoom();
    }
    if (s_ctx) {
        Scope scope;
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext(s_ctx);
        s_ctx = nullptr;
    }
    if (s_gl)                       /* and with it the textures */
        SDL_GL_DestroyContext(s_gl);
    if (s_window)
        SDL_DestroyWindow(s_window);
    s_gl = nullptr;
    s_window = nullptr;
    s_moved = 0;
    for (Texture &texture : s_texture)
        texture.id = 0;
    Switch(-1, 0);
}

bool MapTrackerFrame(SDL_Window *game, bool playing)
{
    if (!g_tracker.map) {
        if (s_window)
            MapTrackerClose();
    } else if (!s_window && !Open(game)) {
        std::fprintf(stderr, "[terra] map tracker: no window: %s\n", SDL_GetError());
        g_tracker.map = false;
        return true;
    }
    const Uint64 now = SDL_GetTicks();
    if (s_window && s_moved && now - s_moved > 1000) {
        s_moved = 0;
        int x, y, w, h;
        if (!(SDL_GetWindowFlags(s_window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED)) &&
            SDL_GetWindowPosition(s_window, &x, &y) && SDL_GetWindowSize(s_window, &w, &h)) {
            const int r[4] = {x, y, w, h};
            s_changed |= !std::equal(r, r + 4, g_tracker.map_window);
            std::copy(r, r + 4, g_tracker.map_window);
        }
    }
    const bool changed = s_changed;
    s_changed = false;

    static Uint64 last;
    if (!s_window || now - last < 30 || (SDL_GetWindowFlags(s_window) & SDL_WINDOW_MINIMIZED))
        return changed;
    last = now;
    Scope scope;
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(s_window, &w, &h);
    if (!scope.ok || w <= 0 || h <= 0)
        return changed;
    const float scale = std::clamp(SDL_GetWindowDisplayScale(s_window), 1.0f, 3.0f) * 0.9f;
    if (std::fabs(scale - s_scale) > 0.01f) {
        TerraUiLook(scale);
        if (s_scale > 0.0f)
            ImGui_ImplOpenGL3_DestroyFontsTexture();
        s_scale = scale;
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    Draw(playing);
    ImGui::Render();
#define GL(name) const auto name = (decltype(&::name))SDL_GL_GetProcAddress(#name)
    GL(glViewport); GL(glClearColor); GL(glClear);
#undef GL
    glViewport(0, 0, w, h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    Tour(w, h);
    SDL_GL_SwapWindow(s_window);
    return changed;
}

bool MapTrackerEvent(SDL_Event *e, SDL_Window *game)
{
    if (!s_window)
        return false;
    const SDL_WindowID ours = SDL_GetWindowID(s_window), games = game ? SDL_GetWindowID(game) : 0;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (e->key.windowID == ours)
            e->key.windowID = games;
        return false;
    case SDL_EVENT_TEXT_INPUT:
        if (e->text.windowID == ours)
            e->text.windowID = games;
        return false;
    case SDL_EVENT_MOUSE_MOTION:
        if (e->motion.windowID != ours)
            return false;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e->button.windowID != ours)
            return false;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (e->wheel.windowID != ours)
            return false;
        break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (e->window.windowID == ours) {
            g_tracker.map = false;
            s_changed = true;
            return true;
        }
        if (e->window.windowID == games) {      /* SDL ends the program only with its last window */
            SDL_Event quit = {};
            quit.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&quit);
        }
        return false;
    default:
        if (e->type < SDL_EVENT_WINDOW_FIRST || e->type > SDL_EVENT_WINDOW_LAST || e->window.windowID != ours)
            return false;
        if (e->type == SDL_EVENT_WINDOW_MOVED || e->type == SDL_EVENT_WINDOW_RESIZED)
            s_moved = SDL_GetTicks();
        break;
    }
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(s_ctx);
    ImGui_ImplSDL3_ProcessEvent(e);
    ImGui::SetCurrentContext(ctx);
    return true;
}
