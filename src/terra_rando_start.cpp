/* Seed generator: where a game can begin and what Ark has then, see terra_rando_internal.h. */

#include "terra_rando_internal.h"

#include <cstdlib>
#include <cstring>

namespace rando {

/* No start, after a new game at every one of them. */
const std::set<int> kSkipStart = {
    295,        /* the portal room */
    298, 299,   /* secret rooms */
    540,        /* Mermaid Tower: no way off the rocks without the boat */
    551,        /* Lab: its entrance lies in a lake */
};
const std::set<int> kSkipInside = {
    73,         /* maze: Ark cannot turn back */
    83,         /* Safarium: begins in the middle of a scene */
    156,        /* Loire Castle: Ark stands on the guard, who blocks the way out */
};
/* The game puts Ark on a post of the chickens' pen: one step up and he is locked in.
 * Two tiles to the right the way is open (the entrance: terra_skip.c). */
const int kChicken = 118, kChickenX = 0xA0;
/* People in there, though no gate of ours keeps Ark out: the chickens' farmer, Lhasa,
 * Dragoon Castle, the farm. No start by chance while the humans are an item. */
const std::set<int> kPeople = {kChicken, kBridge, 121, 1096};
const std::set<int> kSkipOutside = {938, 939};   /* Ark walks straight into the town */

int g_mu_sea = -1;      /* the tile outside it, where the ship waits (FindStarts) */

/* ---- where a game can begin ----------------------------------------------
 * Every entrance of the two world maps gives two starts, both exactly as the
 * game's own exits arrive: inside (a town, the first room of a dungeon) and
 * outside, in front of it. */

std::vector<Start> g_starts;
Start g_mu;             /* map 0: none */

/* One exit per tile: of conditional ones the one that a new game takes. The
 * overworld has 23 more (hidden areas, Dryvale, Airsrock ...), where no game
 * was started yet. */
static std::vector<Exit> FirstVisit(int map)
{
    std::vector<std::vector<Exit>> tiles;
    for (const Exit &e : Exits(map, 64)) {
        auto t = std::find_if(tiles.begin(), tiles.end(), [&](const std::vector<Exit> &v) {
            return v[0].x == e.x && v[0].y == e.y;
        });
        if (t == tiles.end())
            tiles.push_back({e});
        else
            t->push_back(e);
    }
    std::vector<Exit> out;
    for (const std::vector<Exit> &v : tiles) {
        auto e = std::find_if(v.begin(), v.end(), [](const Exit &x) {
            return x.flag <= 0 || x.inverse;
        });
        out.push_back(e == v.end() ? v[0] : *e);
    }
    return out;
}

/* Some entrances stand on a tile that counts as water: look around. */
static int RegionAt(int tx, int ty)
{
    for (int r = 0; r < 4; r++)
        for (int y = std::max(0, ty - r); y <= std::min(255, ty + r); y++)
            for (int x = tx - r; x <= tx + r; x++)
                if (g_world.continent[At(x, y)])
                    return g_world.continent[At(x, y)];
    return 0;
}

/* Fills g_starts from the exits of the two world maps: for every entrance one start inside and
 * one outside, where Ark can also leave again in a new game. tools/rando/starts.py is the same on
 * its own. */
void FindStarts()
{
    std::map<int, Exit> way_out;
    for (int m = 0; m < kExitMaps; m++)
        if (m != kOverworld && m != kUnderworld && m != kFlight)
            for (const Exit &e : FirstVisit(m))
                if (e.dest == kOverworld || e.dest == kUnderworld)
                    way_out.emplace(m, e);

    g_starts.clear();
    std::set<int> seen;
    std::map<std::string, std::set<int>> owners;
    auto add = [&](const Exit &enter, int world, const Exit &leave) {
        const int m = enter.dest;
        if (kSkipStart.count(m) || !seen.insert(m).second)
            return;
        std::string name = MapName(m);
        for (const char *tail : {" (auto)", " - Entrance"}) {
            const size_t at = name.find(tail);
            if (at != std::string::npos)
                name.erase(at, std::strlen(tail));
        }
        owners[name].insert(m);
        const int region = world == kOverworld ? RegionAt(leave.ax / 16, leave.ay / 16) : 0;
        if (!kSkipInside.count(m))
            g_starts.push_back({Format("%d", m), name, true, m, m, m == kChicken ? kChickenX : enter.ax, enter.ay, enter.dir,
                                enter.b490, world, leave.ax, leave.ay, region});
        if (m != kRaTree && !kSkipOutside.count(m))
            g_starts.push_back({Format("o%d", m), name, false, m, world, leave.ax, leave.ay,
                                leave.dir, leave.b490, world, leave.ax, leave.ay, region});
    };
    for (int world : {kUnderworld, kOverworld})
        for (const Exit &e : FirstVisit(world))
            if (way_out.count(e.dest))      /* else Ark could not leave in a new game */
                add(e, world, way_out[e.dest]);
    for (const Exit &e : Exits(kLumina)) {  /* the Ra Tree is entered from Lumina */
        if (e.dest == kRaTree) {
            add(e, way_out[kLumina].dest, way_out[kLumina]);
            break;
        }
    }
    g_mu = {};
    g_mu_sea = -1;
    for (const Exit &e : Exits(kOverworld)) {
        if (e.dest == kMuMap && way_out.count(kMuMap)) {
            const Exit &leave = way_out[kMuMap];
            g_mu = {Format("%d", kMuMap), MapName(kMuMap), true, kMuMap, kMuMap, e.ax, e.ay, e.dir, e.b490,
                    kOverworld, leave.ax, leave.ay, 0};
            g_mu_sea = At(leave.ax / 16, leave.ay / 16);
        }
    }
    for (Start &s : g_starts) {
        if (owners[s.label].size() > 1)
            s.label += Format(" (%d)", s.owner);
        if (!s.inside)
            s.label = (s.out_map == kUnderworld ? "Underworld, outside " : "Overworld, outside ") +
                      s.label;
    }
}

const Start *StartById(const std::string &id)
{
    for (const Start &s : g_starts)
        if (s.id == id)
            return &s;
    return nullptr;
}

int Outside(const Start &s) { return At(s.out_x / 16, s.out_y / 16); }

/* On Mu Ark has the island and, as far as the logic goes, the ship: it lies
 * right there (Fill). */
void ToMu(Setup *su)
{
    su->mu = true;
    su->have.push_back(kMu);
    su->have.push_back(kShip);
}

/* Ark can get from there to the portal cave: with the revivals by any means, else
 * on foot or by sea. quest: the logs for the bridge are in the seed. */
bool HasCoast(const Start &s, bool jetty, bool revivals, bool quest)
{
    const unsigned up = revivals ? 0x3E : 1u << s.region | 1u << 2;
    return Reach(Outside(s), up, true, revivals, revivals, quest, revivals, revivals, jetty)[kCaveDoor] != 0;
}

/* What is settled before anything is shuffled: where the game begins, what Ark has, which
 * continents are up. key: seed and settings (SeedKey), all chance comes from it. good: whether a
 * start drawn by chance has enough to do. */
Setup MakeSetup(const TerraRandoSettings &settings, const std::string &key,
                const std::function<bool(const Start &)> &good)
{
    Setup su = {settings, nullptr, {}, {}, -1, false};
    const std::string where = settings.start;
    if (where == "all" || where == "underworld") {
        std::vector<const Start *> list;
        for (const Start &s : g_starts) {
            if (settings.shuffle_revivals && s.inside && (kGate.count(s.owner) || kPeople.count(s.owner)))
                continue;       /* nobody is there yet */
            if (s.out_map == kUnderworld || (where == "all" && good(s)))
                list.push_back(&s);
        }
        const bool mu_chest = std::any_of(std::begin(kMuChest), std::end(kMuChest), [&](int key) {
            const TerraPlaceName *name = TerraPlaceNameOf('c', key);
            return name && !settings.excluded[name - kPlaceName];
        });
        if (where == "all" && g_mu.map && mu_chest && !settings.portal_near_start && good(g_mu))
            list.push_back(&g_mu);
        su.start = list[Rng("start|" + key).Below(list.size())];
    } else if (where != "off") {
        su.start = StartById(where);
    }
    if (su.start && su.start->inside && su.start->map == kCrysta)
        su.start = nullptr;
    if (su.start == &g_mu)
        ToMu(&su);

    /* A chosen start deep inland, with nothing to find there, gets the portal. */
    su.voyage = su.Above() && !settings.portal_near_start &&
                (HasCoast(*su.start, settings.greenland_jetty, false) || (settings.shuffle_revivals && good(*su.start)));

    if (settings.start_with_spear)
        su.have.push_back(kCrySpear);
    if (settings.start_with_box)
        su.have.push_back(kBox);
    if (settings.start_with_portal || (su.Above() && !su.voyage))
        su.have.push_back(kPortal);
    if (settings.start_gems)    /* BCD: the decimal digits read as hex */
        su.have.push_back(kGems | (int)std::strtol(Format("%d", settings.start_gems).c_str(), nullptr, 16));

    if (su.Above() && su.start->region)
        su.up.push_back(kOurs | su.start->region);
    std::vector<int> more;
    for (int n = 1; n <= 5; n++)
        if (!su.Has(kOurs | n))
            more.push_back(kOurs | n);
    Rng("continents|" + key).Shuffle(more);
    for (int i = 0; i < settings.start_continents && i < (int)more.size(); i++)
        su.up.push_back(more[i]);

    if (su.Above() && !su.voyage)
        su.portal = PortalTile(Outside(*su.start));
    return su;
}

} // namespace rando

using namespace rando;

extern "C" int TerraRandoStartCount(void) { return (int)g_starts.size(); }
extern "C" const char *TerraRandoStartId(int i) { return g_starts[i].id.c_str(); }
extern "C" const char *TerraRandoStartLabel(int i) { return g_starts[i].label.c_str(); }
