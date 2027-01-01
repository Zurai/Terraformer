/* Seed generator: puts the items into the places, see terra_rando_internal.h. */

#include "terra_rando_internal.h"

#include <climits>
#include <cstdlib>

namespace rando {

/* Gems, Magirocks, Bulbs and P. Cures. */
static bool Filler(int item)
{
    return (item & kGems) || item == kMagirock || (item >= 0x10 && item <= 0x13);
}

/* A "fair" price is 100 to 1000 Gems. What the seed needs costs 100 to 300: Ark may have
 * to buy it when all he can do for money is to fight, with little to fight with. */
const int kNeededMost = 300;
void Cheapen(std::vector<Place> *places, const TerraRandoSettings &s)
{
    if (s.shop_prices != TERRA_PRICES_FAIR)
        return;
    for (Place &p : *places) {
        const bool needed = NeedBit(p.item) || p.item == kPortal || p.item == kShip || p.item == kBox ||
                            p.item == kCrySpear || p.item == kStarstone || p.item == kTimeBomb ||
                            p.item == kTimeBombs || (p.item > kOurs && p.item <= kOurs + 5);
        if (p.kind != kShopWare || !needed)
            continue;
        const int tens = std::atoi(Format("%X", p.price).c_str()) / 10;     /* 10 to 100 */
        if (p.price)
            p.price = Bcd(10 * (10 + (tens - 10) * (kNeededMost / 10 - 10) / 90));
    }
}

/* What an excluded place may hold. */
const int kCure = 0x13, kSmallMoney = 0x500;
static bool Small(int item)
{
    return item == kFillers[0] || item == kCure || ((item & kGems) && (item & ~kGems) <= kSmallMoney);
}

/* What a weapon or an armor is in this seed. The first weapon, the RocSpear and
 * the cape are things of their own. */
static int Gear(const TerraRandoSettings &s, int item)
{
    if (s.progressive_weapons && item >= 0x80 && item < 0xA0 && item != kCrySpear && item != kRocSpear)
        return kAnyWeapon;
    if (s.progressive_armor && item >= 0xA0 && item < 0xC0 && item != kCape)
        return kAnyArmor;
    return item;
}

/* Whoever gives something hands over an item, no money. */
bool Fits(const Place &p, int item)
{
    if (p.excluded && !Small(item))
        return false;
    if (p.picky && !p.excluded && Filler(item))
        return false;
    if (p.kind == kRock && p.key == kShoeRock && item == kSpeedShoes)
        return false;
    if (p.kind == kShopWare && ((item & kGems) || (p.rocks && item == kMagirock)))
        return false;       /* nobody buys money */
    return p.kind != kGift || !(item & kGems);
}

static bool Remove(std::vector<int> *pool, int item)
{
    auto at = std::find(pool->begin(), pool->end(), item);
    if (at == pool->end())
        return false;
    pool->erase(at);
    return true;
}

/* Of the places where open says so: are the Magirocks enough for all that cost
 * some? So it does not matter what Ark buys first. */
template <class Open> bool RocksPay(const std::vector<Place> &places, Open open)
{
    int have = 0, cost = 0;
    for (const Place &p : places)
        if ((p.rocks || p.item == kMagirock) && open(p)) {
            cost += p.rocks;
            have += p.item == kMagirock;
        }
    return have >= cost;
}

static bool Put(std::vector<Place> *places, int item, Region last, Rng *rng)
{
    std::vector<Place *> spots;
    const bool pay = RocksPay(*places, [&](const Place &p) { return p.region <= last && !p.need; });
    for (Place &p : *places)
        if (p.item < 0 && p.region <= last && !p.need && Fits(p, item) && (pay || !p.rocks))
            spots.push_back(&p);
    if (spots.empty())
        return false;
    spots[rng->Below(spots.size())]->item = item;
    return true;
}

/* Without the revivals, the way to the portal cave: one item after the other goes where Ark gets
 * with those before it. An item may only come next if something is left to
 * search with it. What leads on but finds no place, he has from the start. */
static void FillVoyage(std::vector<Place> *places, Setup *su, Rng *rng)
{
    const int from = Outside(*su->start);
    std::vector<int> left;
    for (int item : {kPortal, kShip, kOurs | 1, kOurs | 2, kOurs | 3, kOurs | 4, kOurs | 5})
        if (!su->Has(item))
            left.push_back(item);
    std::set<int> have(su->have.begin(), su->have.end());
    have.insert(su->up.begin(), su->up.end());

    /* empty places in reach; -1: Ark is down in the Underworld */
    auto search = [&](int with, std::vector<Place *> *spots) {
        auto has = [&](int item) { return item == with || have.count(item); };
        unsigned up = 0;
        for (int n = 1; n <= 5; n++)
            if (has(kOurs | n))
                up |= 1u << n;
        const std::vector<char> in = Reach(from, up, has(kShip), false, false, false, false, false,
                                           su->settings.greenland_jetty);
        if (has(kPortal) && in[kCaveDoor])
            return -1;
        int count = 0;
        for (Place &p : *places) {
            if (p.item < 0 && !p.excluded && p.shore && ReachDoor(in, p.shore)) {
                count++;
                if (spots)
                    spots->push_back(&p);
            }
        }
        return count;
    };
    for (;;) {
        std::vector<Place *> spots;
        const int now = search(0, &spots);
        if (now < 0)
            return;
        std::vector<int> next, gift;
        for (int item : left) {
            const int then = search(item, nullptr);
            if (then < 0 || then > now)
                gift.push_back(item);
            /* one place fewer; what has to fit anyway may take it */
            const bool must = item == kPortal || item == kShip || item == (kOurs | 2);
            if (now > 0 && (then < 0 || then > now || (then > 1 && (must || now > 3))))
                next.push_back(item);
        }
        int item;
        if (!next.empty()) {
            item = next[rng->Below(next.size())];
            spots[rng->Below(spots.size())]->item = item;
        } else {
            /* The ship first: it is what every way there has in common. */
            if (std::count(left.begin(), left.end(), kShip))
                item = kShip;
            else if (gift.size() > 1 || (gift.size() == 1 && gift[0] != kPortal))
                do
                    item = gift[rng->Below(gift.size())];
                while (item == kPortal);
            else
                item = std::count(left.begin(), left.end(), kOurs | 2) ? kOurs | 2 : kPortal;
            (item == kShip || item == kPortal ? su->have : su->up).push_back(item);
        }
        have.insert(item);
        Remove(&left, item);
    }
}

/* The box and the CrySpear may lie anywhere: Ark starts far from Crysta, and what
 * can be reached without them is known. */
static bool FreeGear(const Setup &su)
{
    return su.Above() && su.settings.shuffle_revivals;
}

/* A ware is picked less often than another place, 2 to 5: more than a third of
 * all places is for sale, but what counts is to be found, not bought. Of the 57 things
 * that all settings together ask for, about twelve are in shops then. */
const int kShopWeight = 2, kFoundWeight = 5;

/* Everything that opens something: the continents, the portal, ship and
 * airplane, what brings life back, the key items, and what the goal asks for.
 * Each goes where Ark gets without it, when he has everything else that is
 * still to place and whatever that opens. */
static bool FillWorld(std::vector<Place> *places, std::vector<int> *pool, const Setup &su, Map *map, Rng *rng)
{
    std::vector<int> left = {kRevival | 1, kRevival | 2, kRevival | 3, kRevival | 4, kRevival | 5, kPlane};
    for (int item : {kMu, kPolynesia})
        if (!su.Has(item))      /* a start on Mu has it */
            left.push_back(item);
    for (int item : {kPortal, kShip, kOurs | 1, kOurs | 2, kOurs | 3, kOurs | 4, kOurs | 5})
        if (!su.Has(item))
            left.push_back(item);
    for (int item : {kBox, kCrySpear})
        if (FreeGear(su) && !su.Has(item))
            left.push_back(item);
    if (su.settings.shuffle_key_items)
        for (const auto &k : kKeyItem)
            left.push_back(k.item);
    if (su.settings.starstones)
        left.insert(left.end(), std::size(kStar), kStarstone);
    const std::vector<int> bombs = Bombs(su.settings);
    left.insert(left.end(), bombs.begin(), bombs.end());
    const std::vector<int> town = TownItems(su.settings);
    left.insert(left.end(), town.begin(), town.end());
    if (su.settings.shuffle_quest_items)
        left.insert(left.end(), {kLogs4, kLogs5, kFlower});
    /* What needs no item of the seed: key items in their own places, and what
     * Ark can do for the towns. */
    auto own = [&](const Bag &bag, const Seen &seen) {
        Need more = 0;
        if (!(bag.box && bag.spear))
            return more;
        more = Facts(bag.have, Towns(su.settings), [&](int door) { return seen.doors.count(door) != 0; },
                     [&](int item) { return Shuffled(su.settings, item); }, GateOf);
        return more | KeysAtHome(su.settings, bag, seen);
    };
    rng->Shuffle(left);
    /* What is placed late ends up near the start, and without the ship Ark gets so
     * little done that it nearly always would. So in three of four seeds it goes first (from the back),
     * to any place that he can get to with all the rest. */
    if (su.Above() && rng->Below(4) < 3)
        std::stable_partition(left.begin(), left.end(), [](int item) { return item != kShip; });
    std::vector<char> got(places->size());
    while (!left.empty()) {
        const int item = left.back();
        left.pop_back();
        Bag bag = Beginning(su);
        for (int other : left)
            bag.Add(other);
        std::fill(got.begin(), got.end(), 0);
        const Seen *seen;
        for (bool more = true; more;) {
            more = false;
            seen = &map->With(bag.Moves());
            const Need mine = own(bag, *seen) & ~bag.have;
            bag.have |= mine;
            more = mine != 0;
            for (size_t i = 0; i < places->size(); i++) {
                const Place &p = (*places)[i];
                if (p.item >= 0 && !got[i] && Open(p, bag, *seen)) {
                    got[i] = 1;
                    bag.Add(p.item);
                    more = true;
                }
            }
        }
        std::vector<Place *> spots;
        const bool pay = RocksPay(*places, [&](const Place &p) {
            return Open(p, bag, *seen);
        });
        for (Place &p : *places)
            if (p.item < 0 && Fits(p, item) && (pay || !p.rocks) && Open(p, bag, *seen))
                spots.push_back(&p);
        if (spots.empty() || !Remove(pool, item))
            return false;
        std::vector<Place *> lots;
        for (Place *p : spots)
            lots.insert(lots.end(), p->kind == kShopWare ? kShopWeight : kFoundWeight, p);
        lots[rng->Below(lots.size())]->item = item;
    }
    return true;
}

/* The item of the pool that the seed misses least, so that a filler gets its
 * place; -1: all are needed. */
static int Spare(const std::vector<int> &pool, Rng *rng)
{
    auto rank = [&](int item) {
        if (item & kGems)
            return item & ~kGems;           /* small money first */
        const int most = 0x10000;
        if (Filler(item))
            return item == kMagirock ? most + 1 : most;
        if (item > 0 && item < 0x10)        /* rings and pins */
            return most + 2;
        if (item >= 0x14 && item <= 0x1A)   /* potions */
            return most + 3;
        if (item == kAnyArmor || item == kAnyWeapon ||
            (item >= 0x80 && item < 0xC0 && item != kCrySpear && item != kRocSpear && item != kCape))
            return most + 4;
        return INT_MAX;
    };
    std::vector<int> least;
    for (int item : pool) {
        if (!least.empty() && rank(item) < rank(least[0]))
            least.clear();
        if (least.empty() || rank(item) == rank(least[0]))
            least.push_back(item);
    }
    return least.empty() || rank(least[0]) == INT_MAX ? -1 : least[rng->Below(least.size())];
}

/* The excluded places get the small fillers of the pool. If there are too few
 * of them, more are made, and other items leave the seed. */
static bool FillExcluded(std::vector<Place> *places, std::vector<int> *pool, Setup *su, const std::string &key)
{
    Rng rng("excluded|" + key);
    su->dropped.clear();
    std::vector<Place *> spots;
    for (Place &p : *places)
        if (p.excluded)
            spots.push_back(&p);
    rng.Shuffle(spots);         /* gifts and shops first, they take no money */
    std::stable_partition(spots.begin(), spots.end(),
                          [](const Place *p) { return !Fits(*p, kGems | 0x100); });
    for (Place *p : spots) {
        std::vector<int> fit;
        for (int item : *pool)
            if (Fits(*p, item))
                fit.push_back(item);
        if (!fit.empty()) {
            p->item = fit[rng.Below(fit.size())];
            Remove(pool, p->item);
            continue;
        }
        const int spare = Spare(*pool, &rng);
        if (spare < 0)
            return false;
        Remove(pool, spare);
        su->dropped.push_back(spare);
        const int n = rng.Below(10);
        p->item = n < 4 && Fits(*p, kGems | 0x100) ? kGems | (1 + n % 3) << 8 : n < 8 ? kFillers[0] : kCure;
    }
    return true;
}

/* Gives every place an item; on a voyage it may add to what Ark has. */
bool Fill(std::vector<Place> *places, Setup *setup, Map *map, const std::string &key)
{
    Rng rng("fill|" + key);
    if (setup->mu) {
        std::vector<Place *> spots;
        for (Place &p : *places)
            if (MuChest(p) && !p.excluded)
                spots.push_back(&p);
        if (!spots.empty())     /* else he has it, as the logic says */
            spots[rng.Below(spots.size())]->item = kShip;
    }
    if (setup->voyage && !setup->settings.shuffle_revivals)
        FillVoyage(places, setup, &rng);
    const Setup &su = *setup;
    std::vector<int> pool;
    for (const Place &p : *places)
        pool.push_back(Gear(su.settings, p.vanilla));
    if (su.settings.shuffle_world) {
        for (int item : kExtra)
            if (std::none_of(places->begin(), places->end(), [&](const Place &p) { return p.vanilla == item; }))
                pool.push_back(Gear(su.settings, item));
        pool.push_back(kPortal);    /* has no place of its own */
        if (su.voyage || su.settings.shuffle_revivals)
            pool.push_back(kShip);
        if (su.settings.shuffle_revivals)
            pool.push_back(kPlane);
        const std::vector<int> bombs = Bombs(su.settings);
        pool.insert(pool.end(), bombs.begin(), bombs.end());
        std::vector<int> there = su.have;
        there.insert(there.end(), su.up.begin(), su.up.end());
        const bool ship_put = std::any_of(places->begin(), places->end(), [](const Place &p) { return p.item == kShip; });
        for (int item : there)
            if (!(item & kGems) && !(item == kShip && ship_put) && !Remove(&pool, item))
                return false;
        for (int i = 0; pool.size() < places->size(); i++)
            pool.push_back(kFillers[i % 2]);
        while (pool.size() > places->size()) {      /* a few small money chests give way */
            int least = 0xFFFF;
            for (int item : pool)
                if (item & kGems)
                    least = std::min(least, item);
            if (!Remove(&pool, least))
                return false;
        }
        if (!FillExcluded(places, &pool, setup, key))
            return false;
        for (const Place &p : *places)
            if (p.item >= 0 && !p.excluded && !Remove(&pool, p.item))
                return false;
        auto placed = [&](int item) {
            return std::any_of(places->begin(), places->end(), [&](const Place &p) { return p.item == item; });
        };
        for (int item : {kBox, kCrySpear})
            if (!FreeGear(su) && !su.Has(item) && (!Put(places, item, kRegionStart, &rng) || !Remove(&pool, item)))
                return false;
        if (std::any_of(places->begin(), places->end(), [](const Place &p) { return p.rocks; })) {
            /* Where the Magirocks are says what can be bought. */
            std::vector<Place *> spots;
            for (Place &p : *places)
                if (p.item < 0 && Fits(p, kMagirock))
                    spots.push_back(&p);
            rng.Shuffle(spots);
            for (Place *p : spots)
                if (Remove(&pool, kMagirock))
                    p->item = kMagirock;
        }
        if (su.settings.shuffle_revivals) {
            if (!FillWorld(places, &pool, su, map, &rng))
                return false;
        } else {
            std::vector<int> rest = {kPortal, kOurs | 1, kOurs | 2, kOurs | 3, kOurs | 4, kOurs | 5, kMu, kPolynesia};
            if (su.voyage)
                rest.push_back(kShip);
            rng.Shuffle(rest);
            for (int item : rest)
                if (!su.Has(item) && !placed(item) && (!Put(places, item, kRegionUnder, &rng) || !Remove(&pool, item)))
                    return false;
        }
    } else if (!FillExcluded(places, &pool, setup, key)) {
        return false;
    }
    /* Gifts first, they take the fewest items; then the shops. What one turn
     * could not take must not be the first choice of the next. */
    for (int turn = 0; turn < 3; turn++) {
        rng.Shuffle(pool);
        for (Place &p : *places) {
            if (p.item >= 0 || turn != (p.kind == kGift ? 0 : p.kind == kShopWare ? 1 : 2))
                continue;
            auto at = std::find_if(pool.begin(), pool.end(), [&](int item) { return Fits(p, item); });
            if (at == pool.end())
                return false;
            p.item = *at;
            pool.erase(at);
        }
    }
    return pool.empty();
}

} // namespace rando
