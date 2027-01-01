/* Pictures of whole areas, see terra_area.h. */

#include "terra_area.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <string>

extern "C" {
#include "common_rtl.h"
#include "terra_places.h"
#include "terra_rando.h"
#include "terra_state.h"
}

namespace {

enum { TILE = 16, GAP = 3, MOST = 80, FIRST_ROOM = 10 };

struct Link {
    int from, to;                   /* maps */
    float x0, y0, x1, y1;           /* the door there and where Ark comes out, tiles of the maps */
};

typedef std::vector<std::pair<int, int>> Marks;

/* Not a town: behind a door that leads to one room or another both belong to it. */
bool Dungeon(int map)
{
    return (map >= 300 && map < 700) || (map >= 1054 && map < 1077);
}

/* There it is a wall that opens, not a house to come: what is behind it stays on the
 * map. 250 to 299 are the towers and Astarica. */
bool Grows(int map)
{
    return !Dungeon(map) && !(map >= 250 && map < 300);
}

/* Cuts off the wall around a room: tiles that make up most of its edge. */
void Cut(TerraRoom *room, const Marks &marks)
{
    const int w = room->w, h = room->h;
    std::vector<uint64_t> tile((size_t)w * h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint64_t sum = 14695981039346656037ull;
            for (int row = 0; row < TILE; row++) {
                const uint32_t *p = &room->bare[(size_t)(y * TILE + row) * w * TILE + x * TILE];
                for (int i = 0; i < TILE; i++)
                    sum = (sum ^ p[i]) * 1099511628211ull;
            }
            tile[(size_t)y * w + x] = sum;
        }
    std::map<uint64_t, int> edge;
    int all = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (!x || !y || x == w - 1 || y == h - 1) {
                edge[tile[(size_t)y * w + x]]++;
                all++;
            }
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    auto grow = [&](int x, int y) {
        x0 = std::min(x0, x);
        y0 = std::min(y0, y);
        x1 = std::max(x1, x);
        y1 = std::max(y1, y);
    };
    std::vector<char> wall((size_t)w * h);
    for (size_t i = 0; i < wall.size(); i++) {
        const auto e = edge.find(tile[i]);
        wall[i] = e != edge.end() && e->second * 100 >= all * 8;
    }
    /* A few tiles by themselves are leftovers of the game's makers. */
    for (int start = 0; start < w * h; start++) {
        if (wall[(size_t)start])
            continue;
        std::vector<int> part = {start};
        wall[(size_t)start] = 1;
        for (size_t i = 0; i < part.size(); i++) {
            const int x = part[i] % w, y = part[i] / w;
            const int next[4][2] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
            for (const auto &n : next)
                if (n[0] >= 0 && n[1] >= 0 && n[0] < w && n[1] < h && !wall[(size_t)n[1] * w + n[0]]) {
                    wall[(size_t)n[1] * w + n[0]] = 1;
                    part.push_back(n[1] * w + n[0]);
                }
        }
        if (part.size() >= 30)
            for (int i : part)
                grow(i % w, i / w);
    }
    if (x1 < 0)
        return;
    for (const auto &m : marks)
        if (m.first >= room->left && m.second >= room->top && m.first < room->left + w && m.second < room->top + h)
            grow(m.first - room->left, m.second - room->top);
    x0 = std::max(x0 - 1, 0);
    y0 = std::max(y0 - 1, 0);
    x1 = std::min(x1 + 1, w - 1);
    y1 = std::min(y1 + 1, h - 1);
    const int nw = x1 - x0 + 1, nh = y1 - y0 + 1;
    std::vector<uint32_t> px((size_t)nw * nh * TILE * TILE);
    for (int y = 0; y < nh * TILE; y++)
        std::memcpy(&px[(size_t)y * nw * TILE], &room->px[(size_t)(y0 * TILE + y) * w * TILE + x0 * TILE],
                    (size_t)nw * TILE * sizeof(uint32_t));
    room->px.swap(px);
    room->left += x0;
    room->top += y0;
    room->w = nw;
    room->h = nh;
}

/* Gives every room its place on the picture. The first lies where it is; then always the next
 * one that has a door to what is there already: of all corners where it touches nothing, the one
 * that keeps its doors close together and the picture small and not too long. */
void Lay(std::vector<TerraAreaRoom> &rooms, const std::vector<Link> &links)
{
    const size_t n = rooms.size();
    std::map<int, size_t> of;
    for (size_t i = 0; i < n; i++)
        of[rooms[i].map] = i;
    struct Door { size_t to; float x, y, there_x, there_y; };   /* tiles of the two maps */
    std::vector<std::vector<Door>> doors(n);
    for (const Link &l : links) {
        doors[of[l.from]].push_back({of[l.to], l.x0, l.y0, l.x1, l.y1});
        doors[of[l.to]].push_back({of[l.from], l.x1, l.y1, l.x0, l.y0});
    }
    std::vector<size_t> laid = {0};
    std::vector<char> done(n);
    done[0] = 1;
    int x0 = 0, y0 = 0, x1 = rooms[0].w, y1 = rooms[0].h;
    while (laid.size() < n) {
        size_t next = n;
        for (size_t i = 0; i < laid.size() && next == n; i++)
            for (const Door &d : doors[laid[i]])
                if (!done[d.to]) {
                    next = d.to;
                    break;
                }
        if (next == n)
            for (next = 0; done[next];)
                next++;
        TerraAreaRoom &room = rooms[next];
        struct Want { float x, y; };        /* where the corner would have to be */
        std::vector<Want> wants;
        for (const Door &d : doors[next])
            if (done[d.to]) {
                const TerraAreaRoom &o = rooms[d.to];
                wants.push_back({(float)(o.x - o.left) + d.there_x - (d.x - (float)room.left),
                                 (float)(o.y - o.top) + d.there_y - (d.y - (float)room.top)});
            }
        if (wants.empty())
            wants.push_back({(float)x0, (float)(y1 + GAP)});
        std::vector<int> xs, ys;
        for (const Want &w : wants) {
            xs.push_back((int)std::lround(w.x));
            ys.push_back((int)std::lround(w.y));
        }
        for (size_t i : laid) {
            const TerraAreaRoom &o = rooms[i];
            xs.insert(xs.end(), {o.x - room.w - GAP, o.x + o.w + GAP});
            ys.insert(ys.end(), {o.y - room.h - GAP, o.y + o.h + GAP});
        }
        float best = 1e9f;
        for (int x : xs)
            for (int y : ys) {
                if (std::any_of(laid.begin(), laid.end(), [&](size_t i) {
                        const TerraAreaRoom &o = rooms[i];
                        return x < o.x + o.w + GAP && o.x < x + room.w + GAP && y < o.y + o.h + GAP && o.y < y + room.h + GAP;
                    }))
                    continue;
                float cost = 0.0f;
                for (const Want &w : wants)
                    cost += std::hypot((float)x - w.x, (float)y - w.y) / (float)wants.size();
                const int w = std::max(x1, x + room.w) - std::min(x0, x), h = std::max(y1, y + room.h) - std::min(y0, y);
                cost += 0.25f * (float)(w - (x1 - x0) + h - (y1 - y0));
                cost += 0.15f * std::max(0.0f, (float)std::max(w, h) - 1.3f * (float)std::min(w, h));
                if (cost < best) {
                    best = cost;
                    room.x = x;
                    room.y = y;
                }
            }
        done[next] = 1;
        laid.push_back(next);
        x0 = std::min(x0, room.x);
        y0 = std::min(y0, room.y);
        x1 = std::max(x1, room.x + room.w);
        y1 = std::max(y1, room.y + room.h);
    }
    for (TerraAreaRoom &room : rooms) {
        room.x -= x0;
        room.y -= y0;
    }
}

} // namespace

std::vector<TerraRandoExit> TerraAreaExits(int map)
{
    std::vector<TerraRandoExit> out((size_t)TerraRandoExits(map, nullptr, 0));
    if (!out.empty())
        TerraRandoExits(map, out.data(), (int)out.size());
    /* What the randomizer changed, as the red Lumina that stays while the Ra Tree has
     * items. A door that leads elsewhere now, the portal, still is that of its area. */
    const auto word = [](uint32_t at) { return RomPtr(at)[0] | RomPtr(at)[1] << 8; };
    for (TerraRandoExit &e : out) {
        const bool plain = e.flag < 0;
        if (word(e.at + (plain ? 4 : 2)) != e.dest)
            continue;
        if (!plain)
            e.flag = word(e.at);
        e.ax = word(e.at + (plain ? 8 : 6));
        e.ay = word(e.at + (plain ? 10 : 8));
    }
    return out;
}

int TerraAreaDoor(const std::vector<TerraRandoExit> &exits, size_t *i)
{
    const size_t first = *i;
    size_t open = exits.size(), k = first;
    for (; k < exits.size() && exits[k].door == exits[first].door; k++)
        if (open == exits.size() && (exits[k].flag <= 0 || TerraFlag(exits[k].flag) != exits[k].inverse))
            open = k;
    *i = open < exits.size() ? open : k - 1;    /* a closed one: where it will lead */
    return exits[*i].dest;
}

bool TerraAreaGrown(const TerraAreaPicture &picture)
{
    return std::any_of(picture.plots.begin(), picture.plots.end(), [](int flag) { return TerraFlag(flag); });
}

TerraAreaPicture TerraAreaDraw(int first, bool alone, int here)
{
    if (here && !Dungeon(here)) {
        TerraAreaPicture there = TerraAreaDraw(here, alone, 0);
        return there.rooms.empty() ? TerraAreaDraw(first, alone, 0) : there;
    }
    TerraAreaPicture out;
    std::vector<int> maps = {first};
    std::set<int> known = {first}, bad;
    std::vector<Link> links;
    std::map<int, Marks> marks;
    const std::string area = TerraPlaceAreaOf(first);
    for (size_t m = 0; m < maps.size() && !alone; m++) {
        const std::vector<TerraRandoExit> exits = TerraAreaExits(maps[m]);
        const std::vector<TerraRoomPlot> plots = TerraRoomPlots(maps[m]);     /* all: they are drawn */
        for (const TerraRoomPlot &p : plots)
            out.plots.push_back(p.flag);
        for (size_t i = 0; i < exits.size(); i++) {
            size_t at = i;
            if (!Dungeon(maps[m])) {
                TerraAreaDoor(exits, &at);
                while (i + 1 < exits.size() && exits[i + 1].door == exits[i].door)
                    i++;
            }
            const TerraRandoExit &e = exits[at];
            const int to = e.dest;
            if (to < FIRST_ROOM || to == maps[m] || area != TerraPlaceAreaOf(to))
                continue;
            if (Grows(maps[m]) && std::any_of(plots.begin(), plots.end(), [&](const TerraRoomPlot &p) {
                    return e.x >= p.x && e.x < p.x + p.w && e.y >= p.y && e.y < p.y + p.h;
                }))
                continue;
            if (!known.count(to)) {
                if (maps.size() >= MOST)
                    continue;
                known.insert(to);
                maps.push_back(to);
            }
            links.push_back({maps[m], to, (float)e.x + (float)(e.w - 1) * 0.5f, (float)e.y + (float)(e.h - 1) * 0.5f,
                             (float)e.ax / TILE, (float)e.ay / TILE});
            marks[maps[m]].push_back({e.x + (e.w - 1) / 2, e.y + (e.h - 1) / 2});
            marks[to].push_back({e.ax / TILE, e.ay / TILE});
        }
        if (m + 1 == maps.size() && here && known.insert(here).second)
            maps.push_back(here);
        /* At the end those with a check that no door leads to, but a scene or a lift. */
        for (int i = 0; m + 1 == maps.size() && Dungeon(first) && i < kPlaceNames; i++) {
            int map, x, y;
            if (TerraRandoRoomOf(kPlaceName[i].kind, kPlaceName[i].key, 0, &map, &x, &y) && Dungeon(map) &&
                maps.size() < MOST && area == TerraPlaceAreaOf(map) && known.insert(map).second)
                maps.push_back(map);
        }
    }
    for (int map : maps) {
        TerraAreaRoom room;
        room.map = map;
        if (!TerraRoomDraw(map, alone, &room)) {
            bad.insert(map);
            continue;
        }
        if (!alone)
            Cut(&room, marks[map]);
        std::vector<uint32_t>().swap(room.bare);
        out.rooms.push_back(std::move(room));
    }
    links.erase(std::remove_if(links.begin(), links.end(), [&](const Link &l) { return bad.count(l.from) || bad.count(l.to); }),
                links.end());
    if (out.rooms.empty())
        return out;
    Lay(out.rooms, links);
    std::map<int, const TerraAreaRoom *> of;
    for (const TerraAreaRoom &room : out.rooms) {
        of[room.map] = &room;
        out.w = std::max(out.w, room.x + room.w);
        out.h = std::max(out.h, room.y + room.h);
    }
    for (const Link &l : links) {
        const TerraAreaRoom &a = *of[l.from], &b = *of[l.to];
        const TerraAreaLine line = {(float)(a.x - a.left) + l.x0 + 0.5f, (float)(a.y - a.top) + l.y0 + 0.5f,
                                    (float)(b.x - b.left) + l.x1 + 0.5f, (float)(b.y - b.top) + l.y1 + 0.5f};
        auto close = [](float x0, float y0, float x1, float y1) { return std::fabs(x0 - x1) + std::fabs(y0 - y1) < 8.0f; };
        if (std::none_of(out.lines.begin(), out.lines.end(), [&](const TerraAreaLine &o) {    /* the way back */
                return close(o.x0, o.y0, line.x1, line.y1) && close(o.x1, o.y1, line.x0, line.y0);
            }))
            out.lines.push_back(line);
    }
    return out;
}
