/* Seed generator: plays a seed to see that it can be won, and the levels of the enemies by it. See
 * terra_rando_internal.h. */

#include "terra_rando_internal.h"

#include <cstdlib>

namespace rando {

static std::set<int> s_found;
/* In which round each area opened when the seed was played last, by kLevelArea; -1: never. */
static int s_opened[TERRA_LEVEL_AREAS];

/* Plays the seed by what the tracker says. A ware that costs Magirocks counts
 * as bought once nothing else is open and there are enough for all of them that
 * Ark could buy instead. Before that, more of them could still open up. A
 * Magirock where the generator does not know the way (Place.door) is a spare. */
bool Winnable(const std::vector<Place> &places, const Setup &su, Map *map)
{
    static std::vector<TerraRandoCheck> checks(800);
    std::map<std::pair<char, int>, const Place *> left;
    for (const Place &p : places)
        left[{kKindLetter[p.kind], p.key}] = &p;
    auto has = [](int item) { return s_found.count(item) != 0; };
    static bool tower5;
    auto flag = [](int f) { return f == 0x3D8 || f == 0x3D9 || (f == 0x109 && tower5) || (f == 0x11F && s_found.count(kMu)); };
    static const TerraRandoSettings *settings;
    settings = &su.settings;
    auto shuffled = [](int item) { return Shuffled(*settings, item); };
    TerraRandoNow now = {has, flag, su.Above() ? Outside(*su.start) : -1, su.portal, true, su.settings.starstones > 0,
                         Towns(su.settings), shuffled, true, nullptr, su.settings.airfields_need_plans,
                         su.settings.greenland_jetty};
    s_found = std::set<int>(su.have.begin(), su.have.end());
    s_found.insert(su.up.begin(), su.up.end());
    for (int item : {kPortal, kBox, kShip, kPlane, kRevival | 1, kRevival | 2, kRevival | 3, kRevival | 4, kRevival | 5})
        if (std::none_of(places.begin(), places.end(), [&](const Place &p) { return p.item == item; }))
            s_found.insert(item);
    tower5 = false;
    std::fill(std::begin(s_opened), std::end(s_opened), -1);
    int rocks = 0, round = 0;
    for (bool more = true; more; round++) {
        more = false;
        /* Not all from the start: what is behind them may pay for a ware. */
        for (bool keys = !su.settings.shuffle_key_items; keys;) {
            keys = false;
            Bag bag;
            bag.airfields_wait = su.settings.airfields_need_plans;
            bag.jetty = su.settings.greenland_jetty;
            for (int item : s_found)
                bag.Add(item);
            const Need home = KeysAtHome(su.settings, bag, map->With(bag.Moves()));
            for (const auto &k : kKeyItem)
                if (home & k.need)
                    keys |= s_found.insert(k.item).second;
        }
        bool labtower;
        const int n = TerraRandoChecks(&now, checks.data(), (int)checks.size(), &labtower);
        std::vector<const Place *> found, wares;
        int cost = 0;
        for (int i = 0; i < n; i++) {
            const auto at = left.find({checks[i].kind, checks[i].key});
            if (at == left.end())
                continue;
            if (checks[i].state != TERRA_CHECK_OPEN)
                continue;
            (at->second->rocks ? wares : found).push_back(at->second);
            cost += at->second->rocks;
        }
        for (const Place *p : found)
            rocks += p->item == kMagirock && (p->region != kRegionSurface || p->door);
        if (found.empty() && rocks >= cost) {
            for (const Place *p : wares)
                rocks -= p->rocks;
            found = wares;
        }
        for (const Place *p : found) {
            const TerraPlaceName *name = p->kind == kShopWare ? nullptr : TerraPlaceNameOf(kKindLetter[p->kind], p->key);
            const int area = name ? TerraLevelAreaOf(name->area) : -1;
            if (area >= 0 && s_opened[area] < 0)
                s_opened[area] = round;
            left.erase({kKindLetter[p->kind], p->key});
            s_found.insert(p->item);
            tower5 |= p->kind == kTower && p->key == 5;
            more = true;
        }
    }
    const std::vector<int> town = TownItems(su.settings);
    for (const auto &l : left) {
        const int item = l.second->item;
        const bool quest = std::any_of(std::begin(kTownItem), std::end(kTownItem),
                                       [&](const auto &t) { return t.item == item; });
        if ((quest ? std::count(town.begin(), town.end(), item) != 0 : NeedBit(item) != 0) || item == kStarstone || item == kTimeBomb || item == kTimeBombs ||
            ((item & kOurs) && item < kMagirock))
            return false;
    }
    return true;
}

/* EXP of a usual enemy, as kCurve in terra_scale.c. */
static int EnemyExp(int level)
{
    static const int kExp[][2] = {{1, 2}, {2, 4}, {4, 7}, {8, 10}, {11, 14}, {13, 19}, {15, 23}, {17, 25},
                                  {20, 32}, {23, 50}, {25, 75}, {28, 98}, {33, 110}, {37, 150}, {50, 400}};
    for (size_t i = 1; i < std::size(kExp); i++)
        if (level <= kExp[i][0])
            return kExp[i - 1][1] + (kExp[i][1] - kExp[i - 1][1]) * (level - kExp[i - 1][0]) / (kExp[i][0] - kExp[i - 1][0]);
    return kExp[std::size(kExp) - 1][1];
}

/* What Ark needs for a level, $8D:B92A: BCD, 11 bytes for each. */
static int ExpFor(int level)
{
    const int at = 0x8DB92A + 11 * (level - 1);
    return (int)std::strtol(Format("%X", W(at) | B(at + 2) << 16).c_str(), nullptr, 10);
}

/* The levels of the enemies in every area: as many as Ark will have when he gets there, if
 * he goes where the seed opens the way, by the EXP of what stood in the areas before. Often
 * several open at once; chance says which of them is the easy one. played: s_opened is that
 * of this seed, else the areas follow each other as in the vanilla game. */
void SetLevels(Setup *su, const std::string &key, bool played)
{
    const int kAirship = TERRA_LEVEL_AREAS - 2, kGaia = TERRA_LEVEL_AREAS - 1;
    const int kLast = 40, kWidest = 4;
    std::vector<int> order;
    for (int i = 0; i < kAirship; i++)
        order.push_back(i);
    Rng rng("levels|" + key);
    if (played)
        rng.Shuffle(order);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        auto when = [&](int i) { return !played ? kLevelArea[i].low : s_opened[i] < 0 ? 999 : s_opened[i]; };
        return when(a) < when(b);
    });
    int level = 1, exp = 0;
    su->levels.clear();
    for (int area : order) {
        const int from = level;
        for (int n = kLevelArea[area].enemies * 4 / 5; n > 0; n--) {    /* nobody meets all of them */
            exp += EnemyExp(level + 1);
            while (level < kLast && exp >= ExpFor(level + 1))
                level++;
        }
        su->levels.push_back({area, from, std::clamp(level + 1, from + 2, from + kWidest)});
    }
    su->levels.push_back({kAirship, level, level + 3});
    su->levels.push_back({kGaia, level + 2, level + 4});
}

} // namespace rando
