/* Seed generator: what Ark has and which places are open with it, see terra_rando_internal.h. */

#include "terra_rando_internal.h"

namespace rando {

/* Maps whose entrances stay shut until this is revived. */
const std::map<int, Need> kGate = {
    {350, NEED_PLANTS}, {418, NEED_PLANTS},     /* Zue, Norfest */
    {73, NEED_PLANTS | NEED_ANIMALS},           /* the maze */
    {149, NEED_BIRDS},                          /* Penginea */
    {1045, NEED_BIRDS}, {1046, NEED_BIRDS}, {1047, NEED_BIRDS},     /* the gulls */
    {1048, NEED_BIRDS}, {1049, NEED_BIRDS},
    {370, NEED_ANIMALS}, {530, NEED_ANIMALS},   /* Eklemata, Canyon; Safarium's shops need no animals */
    {539, NEED_HUMANS}, {540, NEED_HUMANS},     /* Great Lakes, Mermaid Tower */
    {113, NEED_HUMANS}, {115, NEED_HUMANS}, {136, NEED_HUMANS},     /* Toll, Molly, nomads */
    {140, NEED_HUMANS}, {144, NEED_HUMANS}, {156, NEED_HUMANS},     /* Quatros, caravan, Loire Castle */
    {190, NEED_HUMANS}, {843, NEED_HUMANS}, {910, NEED_HUMANS},     /* Loire, Freedom, Litz */
    {937, NEED_HUMANS}, {938, NEED_HUMANS}, {939, NEED_HUMANS},     /* three harbours */
    {942, NEED_HUMANS}, {956, NEED_HUMANS}, {968, NEED_HUMANS},     /* Nirlake, Liotto, Yunkou */
    {1004, NEED_HUMANS},                        /* Suncoast */
    {984, NEED_HUMANS}, {293, NEED_HUMANS},     /* Neotokio, Astarica: somebody waits at its end */
    {1036, NEED_HUMANS}, {1098, NEED_HUMANS}, {1102, NEED_HUMANS},  /* Mosque, Rich's, tent */
    {97, NEED_HUMANS}, {420, NEED_HUMANS}, {519, NEED_HUMANS},      /* Louran by day, by night, as sand */
    {470, NEED_HUMANS},                         /* Sylvain Castle: new seeds only, the seed file names it */
    {1054, NEED_HUMANS},                        /* Dragoon Castle: as well */
};

/* And where there are plenty, with gems. */
const int kHunting[] = {kLumina, kGrecliff, 350, kEklemata, kLouran, kNorfest, kSylvain, kLakes, kLab, kLabtower};

int Towns(const TerraRandoSettings &s)
{
    return s.towns_fully_grown ? TERRA_RANDO_TOWNS_FULL
         : s.loire_needs_vote ? TERRA_RANDO_TOWNS_VOTE : TERRA_RANDO_TOWNS_QUESTS;
}

/* Is it an item of the seed, or where the game has it? */
bool Shuffled(const TerraRandoSettings &s, int item)
{
    return item == kPortrait || item == kLogs4 || item == kLogs5 || item == kFlower ? s.shuffle_quest_items
         : item == kCaravanCrystal ? s.town_quest_items && s.shopsanity : s.town_quest_items;
}

/* The items for towns that something in the seed asks for. In towns that are
 * there already these are only for who hands out something himself. */
std::vector<int> TownItems(const TerraRandoSettings &s)
{
    std::vector<int> out;
    for (const auto &t : kTownItem) {
        const bool asked = t.item == kPlans && s.airfields_need_plans ? true : s.towns_fully_grown ? std::any_of(std::begin(kTownGift), std::end(kTownGift),
                                                             [&](const auto &g) { return g.need & t.need; })
                                               : s.growth_checks;
        if (s.shuffle_revivals && asked && Shuffled(s, t.item))
            out.push_back(t.item);
    }
    return out;
}

/* Which of the NEED_ bits the items stand for. */
Need NeedBit(int item)
{
    for (const auto &t : kTownItem)
        if (item == t.item)
            return t.need;
    for (const auto &k : kKeyItem)
        if (item == k.item)
            return k.need;
    if (item == kPlane)
        return NEED_PLANE;
    if (item == kLogs4 || item == kLogs5)
        return item == kLogs4 ? NEED_LOGS4 : NEED_LOGS5;
    if (item == kFlower)
        return NEED_FLOWER;
    if (item == kMu || item == kPolynesia)
        return item == kMu ? NEED_MU : NEED_POLYNESIA;
    return item > kRevival && item <= kRevival + 5 ? Need(1) << (item - kRevival) : 0;
}

Need GateOf(int door)
{
    const auto gate = kGate.find(door);
    return gate == kGate.end() ? 0 : gate->second;
}

/* Is this place open? Before Ark has the box and the first weapon only peaceful
 * places count, and shops do once there are enemies with gems in reach. */
bool Open(const Place &p, const Bag &bag, const Seen &seen)
{
    if (p.need & ~bag.have)
        return false;
    const bool fights = bag.box && bag.spear;
    if (p.region != kRegionSurface)
        return seen.below && (fights || p.region == kRegionStart);
    if (!p.door || !seen.doors.count(p.door))
        return false;
    if (p.kind != kShopWare)
        return p.calm || fights;
    return fights && (seen.below || std::any_of(std::begin(kHunting), std::end(kHunting), [&](int door) {
        return seen.doors.count(door) && !(GateOf(door) & ~bag.have);
    }));
}

Bag Beginning(const Setup &su)
{
    Bag bag;
    bag.airfields_wait = su.settings.airfields_need_plans;
    bag.jetty = su.settings.greenland_jetty;
    for (int item : su.have)
        bag.Add(item);
    for (int item : su.up)
        bag.Add(item);
    return bag;
}

/* Places for something important that are open right away. */
int FreePlaces(const std::vector<Place> &places, const Setup &su)
{
    const Bag bag = Beginning(su);
    const Seen seen = Map(su).With(bag.Moves());
    return (int)std::count_if(places.begin(), places.end(), [&](const Place &p) {
        /* On Mu Ark stands at its chests, and nobody is there to fight. */
        return !p.rocks && Fits(p, kShip) && (Open(p, bag, seen) || (su.mu && MuChest(p)));
    });
}

/* Without "shuffle_key_items" they are in their own places, with nothing but the
 * gate and k.home before them: those that Ark gets to with this. */
Need KeysAtHome(const TerraRandoSettings &s, const Bag &bag, const Seen &seen)
{
    Need out = 0;
    if (!s.shuffle_key_items && bag.box && bag.spear)
        for (const auto &k : kKeyItem)
            if ((k.door ? seen.doors.count(k.door) != 0 : seen.below) && !((k.home | GateOf(k.door)) & ~bag.have))
                out |= k.need;
    return out;
}

} // namespace rando
