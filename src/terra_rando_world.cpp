/* Seed generator: the overworld, see terra_rando_internal.h. */

#include "terra_rando_internal.h"

#include <cstdlib>
#include <cstring>

namespace rando {

/* With the humans the game opens mountain passes: to Louran, into Persia, and
 * the bridge to the Lab (condition 0 of the tile swaps at $9A:0000). */
const struct { int x, y; } kPass[] = {{102, 91}, {51, 97}, {67, 87}, {67, 88}};

/* The airfields: runway tiles ($90-$9F) that the game draws under conditions
 * $09 and $0F, and where Ark gets off ($99:FADA). Near East, Freedom,
 * Suncoast. */
const struct { int x, y, length; } kRunway[] = {{69, 78, 5}, {206, 98, 5}, {124, 161, 5}};

const std::set<int> kAustralianIslands = {708, 709};

const Dock kNewDock[] = {
    {215, 133, true},                       /* north coast by the portal cave */
    {199, 132, false}, {192, 126, false},   /* Central America */
    {201, 107, false},                      /* Freedom, beside the airfield */
    {216, 60, false},                       /* Greenland, with "greenland_jetty" */
    {32, 100, false},                       /* Litz */
    {73, 112, false}, {87, 116, false},     /* Indus, India */
    {63, 123, false},                       /* East Africa */
};
bool InGreenland(const Dock &d) { return d.x == 216 && d.y == 60; }
/* The gulls between South America and Greenland, once the birds and the wind are back: where
 * Ark comes out of their stopovers (1046, 1048). The gate of the birds is on the way in. With
 * the humans they fly on to all other places, which the logic does not count on. */
const int kGullSouth = 166 * 256 + 209, kGullGreenland = 43 * 256 + 225;

/* ---- overworld ----------------------------------------------------------- */

World g_world;
int g_world_version = kWorldNow;

static bool IsWater(int v)
{
    return v == 0xAA || v == 0xAB || v == 0xA6 || v == 0xA7 || v == 0xAE || v == 0xAF ||
           v == 0xC6 || v == 0xC7 || v == 0xCE || v == 0xCF || (v >= 0xB2 && v < 0xC0);
}

/* South of the Mediterranean and west of the Red Sea. From row 121 on the Horn
 * of Africa touches Arabia: in rows 121-123 the mouth of the Red Sea is at
 * x 61 and Arabia's tip east of it, from row 124 on there is only the Horn.
 * Before world 2 the line ran at x 72 there too and cut off Arabia's tip. */
static bool IsAfrica(int x, int y)
{
    if (y >= 124)
        return x < 72;
    if (y >= 121)
        return x < (g_world_version >= 2 ? 62 : 72);
    if (y >= 117)
        return x < 61;
    if (y >= 106)
        return x < 56 + (y - 106) * 3 / 10;
    return y >= 101 && x < 56 && !(x < 35 && y <= 102);     /* but Spain */
}

/* Every land tile gets one of the five continents, as the towers revive them;
 * Antarctica has no tower. tools/re/worldmap.py tells how. */
void FindContinents()
{
    const std::vector<uint8_t> &tile = g_world.tile;
    std::vector<int> label(0x10000, 0);
    std::vector<std::vector<int>> piece(1);
    for (int start = 0; start < 0x10000; start++) {
        if (IsWater(tile[start]) || label[start])
            continue;
        const int n = (int)piece.size();
        piece.push_back({start});
        label[start] = n;
        for (size_t i = 0; i < piece[n].size(); i++) {
            const int x = piece[n][i] & 255, y = piece[n][i] >> 8;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    if (y + dy < 0 || y + dy > 255)
                        continue;
                    const int t = At(x + dx, y + dy);
                    if (!IsWater(tile[t]) && !label[t]) {
                        label[t] = n;
                        piece[n].push_back(t);
                    }
                }
            }
        }
    }
    int eurafrica = 0, americas = 0, antarctica = 0;
    for (int n = 1; n < (int)piece.size(); n++) {
        if (piece[n].size() > piece[eurafrica].size()) {
            americas = eurafrica;
            eurafrica = n;
        } else if (piece[n].size() > piece[americas].size()) {
            americas = n;
        }
        if (!antarctica && *std::min_element(piece[n].begin(), piece[n].end()) >= 210 * 256)
            antarctica = n;
    }
    std::vector<uint8_t> &c = g_world.continent;
    c.assign(0x10000, 0);
    for (int t : piece[eurafrica])
        c[t] = IsAfrica(t & 255, t >> 8) ? 3 : 1;
    for (int t : piece[americas]) {
        const int x = t & 255, y = t >> 8;
        c[t] = y >= 127 || (y >= 125 && x >= 193) ? 2 : 4;
    }
    for (int t : piece[label[At(110, 165)]])
        c[t] = 5;
    /* Two islands count as Australia's (maps "Island NNW of Australia"). */
    for (const Exit &e : Exits(kOverworld))
        if (kAustralianIslands.count(e.dest))
            for (int t : piece[label[At(e.x, e.y)]])
                c[t] = 5;
    /* every other tile takes the nearest of these */
    std::vector<int> queue;
    for (int t = 0; t < 0x10000; t++)
        if (c[t])
            queue.push_back(t);
    for (size_t i = 0; i < queue.size(); i++) {
        const int x = queue[i] & 255, y = queue[i] >> 8;
        const int next[4][2] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
        for (const auto &n : next) {
            if (n[1] < 0 || n[1] > 255 || c[At(n[0], n[1])])
                continue;
            c[At(n[0], n[1])] = c[queue[i]];
            queue.push_back(At(n[0], n[1]));
        }
    }
    /* and an island goes with most of its own */
    for (int n = 1; n < (int)piece.size(); n++) {
        if (n == eurafrica || n == americas)
            continue;
        int count[6] = {0};
        for (int t : piece[n])
            count[c[t]]++;
        const int most = (int)(std::max_element(count, count + 6) - count);
        for (int t : piece[n])
            c[t] = (uint8_t)most;
    }
    for (int t = 0; t < 0x10000; t++)
        if (!label[t] || label[t] == antarctica)
            c[t] = 0;
}

void LoadWorld()
{
    g_world.tile.resize(0x10000);
    for (int t = 0; t < 0x10000; t++)
        g_world.tile[t] = g_rom[t < 0x8000 ? 0x190000 + t : 0x1B8000 + t - 0x8000];
    g_world.door.assign(0x10000, 0);
    g_world.taken.assign(0x10000, 0);
    for (const Exit &e : Exits(kOverworld)) {
        if (e.dest == kFlight)
            continue;           /* a runway, no door */
        for (int y = std::max(0, e.y - 1); y <= std::min(255, e.y + e.h); y++) {
            for (int x = e.x - 1; x <= e.x + e.w; x++) {
                g_world.taken[At(x, y)] = 1;
                if (x >= e.x && x < e.x + e.w && y >= e.y && y < e.y + e.h) {
                    g_world.door[At(x, y)] = 1;
                    g_world.door_tiles[e.dest].push_back(At(x, y));
                }
            }
        }
    }
    FindContinents();

    /* 14 bytes: x, y, w, h, button (word), map (word), ...; with "down" Ark
     * boards. Two lie on islands that only the story raises. */
    g_world.docks.assign(std::begin(kNewDock), std::end(kNewDock));
    for (int a = 0x99FAF3; B(a) != 0xFF; a += 14)
        if (W(a + 4) == 0x0400 && W(a + 6) == 0 && (g_world.tile[At(B(a), B(a + 1))] & 0xFE) != 0xAA)
            g_world.docks.push_back({B(a), B(a + 1), false});
}

/* Tiles in reach on foot, nearest first; steps gets how far (-1: not). Tiles
 * below $A0 can be walked on ($80:C471). */
static std::vector<int> Walk(int from, int without, std::vector<int> *steps)
{
    std::vector<int> queue = {from};
    steps->assign(0x10000, -1);
    (*steps)[from] = 0;
    for (size_t i = 0; i < queue.size(); i++) {
        const int x = queue[i] & 255, y = queue[i] >> 8;
        const int next[4][2] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
        for (const auto &n : next) {
            if (n[1] < 0 || n[1] > 255)
                continue;
            const int t = At(n[0], n[1]);
            if ((*steps)[t] >= 0 || t == without || g_world.door[t] || g_world.tile[t] >= 0xA0)
                continue;
            (*steps)[t] = (*steps)[queue[i]] + 1;
            queue.push_back(t);
        }
    }
    return queue;
}

/* The Mermaid Tower stands in the open sea, the ship sails right into it: the
 * water south of its entrance. */
const int kTowerSea = 159 << 8 | 253;

/* Tiles Ark gets to with these continents (bit n = continent n), with the
 * ship also by sea, with the humans through the passes, with the airplane from
 * one airfield to the others, with the humans and all logs over the bridge at
 * Colorado, which is built from the east, with the plants through Guiana
 * between South and North America, with the birds and the wind by gull between
 * South America and Greenland. jetty: the ship lands in Greenland, too. */
std::vector<char> Reach(int from, unsigned up, bool ship, bool humans, bool plane, bool bridge,
                        bool vine, bool gull, bool jetty)
{
    std::vector<char> in(0x10000, 0), dock(0x10000, 0), pass(0x10000, 0), runway(0x10000, 0);
    if (plane)
        for (const auto &r : kRunway)
            for (int i = 0; i < r.length; i++)
                runway[At(r.x, r.y + i)] = 1;
    for (const Dock &d : g_world.docks)
        dock[At(d.x, d.y)] = jetty || !InGreenland(d);
    if (from == g_mu_sea)
        dock[from] = 1;     /* Mu's own jetty: the ship waits there once he has it */
    if (humans)
        for (const auto &p : kPass)
            pass[At(p.x, p.y)] = 1;
    auto dry = [&](int t) { return !g_world.continent[t] || (up >> g_world.continent[t] & 1); };
    std::vector<int> queue = {from};
    in[from] = 1;
    auto go = [&](int t) {
        if (!in[t] && dry(t) && !g_world.door[t] && (g_world.tile[t] < 0xA0 || dock[t] || pass[t] || runway[t])) {
            in[t] = 1;
            queue.push_back(t);
        }
    };
    for (size_t i = 0; i < queue.size(); i++) {
        const int t = queue[i], x = t & 255, y = t >> 8;
        go(At(x + 1, y));
        go(At(x - 1, y));
        if (y < 255)
            go(At(x, y + 1));
        if (y > 0)
            go(At(x, y - 1));
        if (ship && dock[t]) {
            ship = false;       /* one voyage goes everywhere */
            in[kTowerSea] = 1;
            for (const Dock &d : g_world.docks)
                if (jetty || !InGreenland(d))
                    go(At(d.x, d.y));
        }
        if (bridge && t == kBankEast)
            go(kBankWest);
        if (vine && (t == kGuianaEast || t == kGuianaWest))
            go(kGuianaEast + kGuianaWest - t);
        if (gull && (t == kGullSouth || t == kGullGreenland))
            go(kGullSouth + kGullGreenland - t);
        if (plane && runway[t]) {
            plane = false;
            for (const auto &r : kRunway)
                go(At(r.x, r.y));
        }
    }
    return in;
}

/* A door with a tile next to it that Ark gets to. */
bool ReachDoor(const std::vector<char> &in, int map)
{
    const auto door = g_world.door_tiles.find(map);
    if (door == g_world.door_tiles.end())
        return false;
    for (int t : door->second) {
        const int x = t & 255, y = t >> 8;
        if (in[At(x + 1, y)] || in[At(x - 1, y)] || in[At(x, std::min(y + 1, 255))] ||
            in[At(x, std::max(y - 1, 0))])
            return true;
    }
    return false;
}

/* Tiles Ark gets to from the place where the game began (-1: the Underworld), and
 * from the portal's cave once he can use it. -> he gets to the Underworld */
bool Travel(int start, int portal, const Way &way, std::vector<char> *in)
{
    const int cave = portal >= 0 ? std::min(portal + 256, 0xFFFF) : kCaveDoor;
    auto from = [&](int tile) {
        const int c = g_world.continent[tile];
        if (c && !(way.up >> c & 1))
            return;
        const std::vector<char> more = Reach(tile, way.up, way.ship, way.humans, way.plane, way.bridge, way.vine,
                                             way.gull, way.jetty);
        for (size_t t = 0; t < more.size(); t++)
            (*in)[t] |= more[t];
    };
    in->assign(0x10000, 0);
    if (start >= 0)
        from(start);
    if (!way.portal || (start >= 0 && !(*in)[cave]))
        return start < 0;
    from(cave);
    return true;
}

/* Tile for the cave mouth of the portal near a start: best in a mountain,
 * else on open ground where it blocks no way. -1: no room. */
int PortalTile(int from)
{
    static const std::set<int> kMountain = {
        0xC3, 0xC4, 0xC5, 0xC9, 0xCB, 0xCC, 0xCD, 0xD3, 0xD4, 0xD5, 0xD6, 0xD8, 0xD9,
        0xE0, 0xE1, 0xE8, 0xE9};
    static const std::set<int> kPlain = {
        0x00, 0x03, 0x0B, 0x1A, 0x1B, 0x22, 0x23, 0x2C, 0x2D, 0x31, 0x35, 0x39, 0x60};
    static const std::set<int> kForest = {0x28, 0x29, 0x2A, 0x2B, 0x34, 0x38, 0x3A, 0x02};
    struct Spot { int cost, tile; bool ground; };
    std::vector<int> steps, after;
    const std::vector<int> reach = Walk(from, -1, &steps);
    std::vector<Spot> spots;
    for (int step : reach) {
        const int n = steps[step], cave = step - 256;   /* Ark walks out to the south */
        if (n < 2 || n > 24 || cave < 0 || g_world.taken[cave] || g_world.taken[step])
            continue;
        if (g_world.continent[from] && g_world.continent[cave] != g_world.continent[from])
            continue;                                   /* would sink with its continent */
        const int tile = g_world.tile[cave];
        if (kMountain.count(tile)) {
            spots.push_back({n, cave, false});
        } else if (steps[cave] >= 0) {
            const bool near_start = std::abs((cave & 255) - (from & 255)) < 2;
            spots.push_back({n + (kPlain.count(tile) ? 8 : kForest.count(tile) ? 16 : 99) +
                             (near_start ? 200 : 0), cave, true});
        }
    }
    std::sort(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) {
        return a.cost != b.cost ? a.cost < b.cost
             : (a.tile & 255) != (b.tile & 255) ? (a.tile & 255) < (b.tile & 255) : a.tile < b.tile;
    });
    int best = -1, least = 0;
    for (const Spot &s : spots) {
        const int lost = s.ground ? (int)(reach.size() - 1 - Walk(from, s.tile, &after).size()) : 0;
        if (lost == 0 && s.cost < 200)
            return s.tile;
        if (best < 0 || lost < least) {     /* tiny islands: what cuts off least */
            best = s.tile;
            least = lost;
        }
    }
    return best;
}

/* Where a door is on its world map: the middle of its tiles, of the first ones if it
 * has more than one. */
int DoorSpot(bool below, int door)
{
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    for (const Exit &e : Exits(below ? kUnderworld : kOverworld)) {
        if (e.dest != door)
            continue;
        if (x1 < 0) {
            x0 = x1 = e.x;
            y0 = y1 = e.y;
        } else if (std::abs(e.x - x0) > 3 || std::abs(e.y - y0) > 3) {
            continue;
        }
        x0 = std::min(x0, e.x);
        y0 = std::min(y0, e.y);
        x1 = std::max(x1, e.x + e.w - 1);
        y1 = std::max(y1, e.y + e.h - 1);
    }
    return x1 < 0 ? -1 : TERRA_SPOT(below, (x0 + x1) / 2, (y0 + y1) / 2);
}

} // namespace rando

using namespace rando;

extern "C" void TerraRandoWorld(int version)
{
    if (version == g_world_version)
        return;
    g_world_version = version;
    if (!g_world.tile.empty())
        FindContinents();
}

extern "C" void TerraRandoContinents(uint8_t *mask)
{
    if (g_world.continent.empty())
        std::memset(mask, 0, 0x10000);
    else
        std::memcpy(mask, g_world.continent.data(), 0x10000);
}
