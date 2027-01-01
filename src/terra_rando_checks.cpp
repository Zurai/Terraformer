/* Seed generator: what the trackers ask while the game runs, see TerraRandoChecks in terra_rando.h. */

#include "terra_rando_internal.h"

namespace rando {

/* For the tracker: the flag of the game that says it is so, and what it is if a
 * place waits for it. stage: a town as it grows, named at its shops. */
const struct { Need is; int flag; const char *town; bool stage = false; } kFactFlag[] = {
    {IS_BELL, 0x207, "Bell's thanks"}, {IS_LOIRE, 0x078, "Loire after the election", true},
    {IS_LOIRE2, 0x079, "The largest Loire", true}, {IS_FREEDOM, 0x404, "The grown Freedom", true},
    {IS_FREEDOM2, 0x405, "The largest Freedom", true}, {IS_LITZ, 0x415, "The grown Litz", true},
    {IS_BURNT, 0x0EB, "Nirlake after the fire", true}, {IS_NIRLAKE, 0x0EC, "The new Nirlake", true},
    {IS_SUNCOAST, 0x416, "The grown Suncoast", true}, {IS_PLANNED, 0x0E4, "Will's plans"},
    {IS_FLYING, 0x0B5, ""}, {IS_RESCUED, 0x12B, ""}, {IS_SERVED, 0x0D9, ""}, {IS_SOLD, 0x0DC, ""},
    {IS_DRESSED, 0x2A5, ""}, {IS_FED, 0x20E, ""},
    {IS_LATER, 0x25E, "Opens after a gift of the mermaids, or when Freedom grows"},
    {IS_LATER2, 0x25E, "Opens in the grown Freedom, after a gift of the mermaids"},
    {IS_YUNKOU, 0x12B, "Opens once Will is saved in the Great Lakes"},
    {IS_BIRD, 0x258, "Buy the King of Birds at the black market of the grown Freedom, for 1000 gems"},
    {IS_FAMILY, 0x201, ""},
};
const struct { Need is; int flag; const char *what; } kStep[] = {
    {IS_BELL, 0x202, "ask Bell in Freedom"}, {IS_BELL, 0x203, "tell Amanda in Nirlake"},
    {IS_LOIRE, 0x3E1, "a visit to Storkolm with the Dog Whistle"},
    {IS_LOIRE, 0x06E, "take the Portrait to the King in Loire Castle"},
    {IS_LOIRE, 0x081, "the vote in Loire"},
    {IS_LOIRE2, 0x078, "the election in Loire"}, {IS_LOIRE2, 0x20F, "Eddy's light in the grown Freedom"},
    {IS_LOIRE2, 0x0D9, "Wine for the woman in the pub of Freedom"},
    {IS_LOIRE2, 0x0DB, "Matis's Painting for Rich"}, {IS_LOIRE2, 0x0DC, "tell Matis about Rich"},
    {IS_LOIRE2, 0x0E3, "talk to Pierre"}, {IS_LOIRE2, 0x2A5, "Fancy Clothes for the ladies in Freedom"},
    {IS_FREEDOM, 0x09B, "Eddy's experiment"}, {IS_FREEDOM, 0x209, "Bell's thanks"},
    {IS_FREEDOM, 0x09C, "a look at the children's house"},
    {IS_FREEDOM2, 0x404, "the grown Freedom"}, {IS_FREEDOM2, 0x20F, "Eddy's light"},
    {IS_FREEDOM2, 0x22A, "Bell's telephone"}, {IS_FREEDOM2, 0x12B, "Will in the Great Lakes"},
    {IS_FREEDOM2, 0x0B5, "Will's airplane"},
    {IS_LITZ, 0x0DF, "the Tin Sheet for the sailor"}, {IS_LITZ, 0x20C, "Tinned Sardines for Stoma in Freedom"},
    {IS_LITZ, 0x20E, "tell the sailor about Stoma"}, {IS_LITZ, 0x0B6, "the Crystal for the glassmaker"},
    {IS_LITZ, 0x09D, "the sailor with the Royal Letter in Freedom's harbour"},
    {IS_BURNT, 0x0EA, "the burger of the cook in Nirlake: ground beef, in a bun"},
    {IS_BURNT, 0x207, "Bell's message for Amanda in Nirlake"},
    {IS_BURNT, 0x511, "the old chest in Nirlake"},
    {IS_NIRLAKE, 0x0EB, "the fire in Nirlake"}, {IS_NIRLAKE, 0x20F, "Eddy's light in the grown Freedom"},
    {IS_NIRLAKE, 0x210, "a letter for Rich"}, {IS_NIRLAKE, 0x211, "a letter for Matis"},
    {IS_NIRLAKE, 0x212, "a letter for Marily"}, {IS_NIRLAKE, 0x213, "a letter for Eddy"},
    {IS_NIRLAKE, 0x214, "a letter for Bell"}, {IS_NIRLAKE, 0x215, "a letter for Pierre"},
    {IS_NIRLAKE, 0x216, "a letter for the winemaker"}, {IS_NIRLAKE, 0x217, "a letter for the sailor in Litz"},
    {IS_NIRLAKE, 0x218, "a letter for Will"},
    {IS_SUNCOAST, 0x20F, "Eddy's light in the grown Freedom"}, {IS_SUNCOAST, 0x20D, "Airfield Plans for the mayor"},
    {IS_SUNCOAST, 0x20B, "Tasty Meat for Stoma in Freedom"}, {IS_SUNCOAST, 0x250, "the tourist office in Loire"},
    {IS_SUNCOAST, 0x251, "the tourist office in Freedom"}, {IS_SUNCOAST, 0x252, "the tourist office in Nirlake"},
    {IS_PLANNED, 0x12B, "Will in the Great Lakes"}, {IS_PLANNED, 0x0B5, "Will's airplane"},
    {IS_PLANNED, 0x0E4, "Will's first flight"},
};

/* terra_checks.c says what NEED_MU is in a seed without that item. */
const char kOnMu[] = "On Mu, the ship gets there. In seeds where Mu is no item it rises in a cave of the Underworld, once tower 5 is cleared";

/* More places, for the tracker only: the generator puts nothing that counts
 * there. Either the story has a say (flag: what must have happened; hint: how
 * that comes about), or it is not proven that the way is free (sure: false). */
const struct { char kind; int key, door; Need need; int flag; bool sure; const char *hint; } kQuest[] = {
    {'r', 0x05F, 73, 0, 0x24A, true, "Prize of the maze"},
    {'r', 0x05D, 83, NEED_HUMANS, 0x248, true, "Prize of the game in the cave"},
    {'r', 0x05E, 189, NEED_HUMANS, 0x249, true,
     "Prize of the eating contest. First the story of the King: Storkolm with the Dog Whistle, the Portrait for him, a night in the inn of Loire. After that a visit to Toll, and nothing may be left in Loire Castle"},
    {'r', 0x05C, 956, 0, 0x24B, true, "Prize of Cream-a-Cat"},
    {'r', 0x05B, kNeotokio, 0, 0x24C, true, "Prize of the noodle contest"},
    {'r', 0x055, 120, NEED_HUMANS, 0x2B1, true,
     "Nine logs for the man at the bridge, he takes them all at once. Then leave, and it stands. The logs come from Gumin Forest, unless they are items of the seed (4 and 5)"},
    {'r', 0x050, 968, 0, 0x201, true,
     "Talk to the family, give the Pretty Flower to the silent girl at the nomads and talk to the family again. Then to the woman next to the girl's place, and once more to the family. The flower girl in Loire has the flower, unless it is an item of the seed"},
    {'c', 0x0EA, 730, NEED_MU, 0x11F, true, kOnMu}, {'c', 0x0EB, 730, NEED_MU, 0x11F, true, kOnMu},
    {'c', 0x013, kLumina, NEED_LEAVES | NEED_DEWDROP | NEED_ANIMALS, 0x3D8, true,
     "Lumina grows once nothing is left in the Ra Tree"},
    {'r', kShoeRock, 1054, NEED_HUMANS | NEED_SHOES, 0, true,
     "Up the stairs in the middle and past the guards. Use the Speed Shoes at the door between the statues"},
    {'g', kAirshipSite, kLabtower, 0, kAboard, true, "In the airship, behind the last switch. Nothing leads back from there"},
};

const struct { int at, door; } kAlso[] = {{0xD19C, 910}, {0xD19C, 942}};
/* Every town that sells from a list of several, for the location tracker: with this fact. In
 * Nirlake nobody sells between the fire and the new town. */
const struct { int at, door; Need fact; } kSoldIn[] = {
    {0xD19C, 843, 0}, {0xD19C, 910, 0}, {0xD19C, 942, 0},
    {0xD2A2, 1004, 0}, {0xD2A2, 843, IS_FREEDOM}, {0xD2A2, 910, IS_LITZ}, {0xD2A2, 942, IS_NIRLAKE},
};

/* Overworld checks that come only after a fight: the bosses, and Lily's room in
 * the Ra Tree, whose chest and find are there once she is saved. A seed counts
 * on the first weapon in Crysta; the tracker wants it in Ark's hand. */
const std::set<std::pair<char, int>> kFight = {
    {'e', 0x1}, {'g', kGrassPin}, {'e', 0x2}, {'e', 0x4}, {'e', 0x5}, {'g', kHornPin},
    {'c', 0x08C}, {'r', 0x0D},
    {'c', kLogChest}, {'c', kLogChest + 1},         /* Gumin Forest, who beats them gets it */
    {'g', kNana}, {'g', kWaterPin}, {'c', 0x0FF},   /* Mermaid Tower, the Big Fish */
};
/* Full of enemies; Ark might run past them without a weapon. */
const std::set<int> kEnemies = {kLumina, kGrecliff, 350, kEklemata, kLouran, kNorfest, kSylvain, kLakes,
                                kNeotokio, kLab, kLabtower, kAstarica};

/* For the map tracker: where Ark goes in to get to this place. */
static int SpotOf(const Place &p)
{
    static const int kTowerDoor[] = {kCrysta, 256, 263, 270, 277, 284, 298, 299};   /* 6 and 7: Mu's and Polynesia's rooms */
    if (p.region != kRegionSurface) {
        int n = 0;
        if (p.kind == kTower)
            n = p.key;
        else if (p.map >= 257)
            n = p.map < 263 ? 1 : p.map < 270 ? 2 : p.map < 277 ? 3 : p.map < 284 ? 4 : 5;
        return DoorSpot(true, kTowerDoor[n]);
    }
    if (p.need & NEED_MU)
        return DoorSpot(false, 717);
    int door = p.kind == kRock && p.key == kBridgeRock ? 0 : p.door ? p.door : p.shore;
    for (const auto &q : kQuest)
        if (!door && q.kind == kKindLetter[p.kind] && q.key == p.key)
            door = q.door;
    return DoorSpot(false, door);
}

/* ---- what one call knows ------------------------------------------------- */

/* The places and the shops are those of every possible seed and made once. */
static std::vector<Slot> &AllSlots()
{
    static std::vector<Slot> slots = Slots();
    return slots;
}

static const std::vector<Place> &AllPlaces()
{
    static const std::vector<Place> all = [] {
        TerraRandoSettings s;
        TerraRandoDefaults(&s);
        s.starstones = 5;
        s.time_bombs = TERRA_BOMBS_SINGLE;
        for (Slot &slot : AllSlots())       /* any of them, the seed says which */
            slot.check = true;
        return Places(s, AllSlots(), "");
    }();
    return all;
}

/* Of every one of AllPlaces. */
static const std::vector<int> &AllSpots()
{
    static const std::vector<int> spots = [] {
        std::vector<int> at;
        for (const Place &p : AllPlaces())
            at.push_back(SpotOf(p));
        return at;
    }();
    return spots;
}

/* What Ark has and where he gets with it. */
struct View {
    const TerraRandoNow *now;
    const std::vector<char> &in;    /* tiles of the overworld */
    bool below;                     /* he gets to the Underworld */
    bool armed;                     /* he has any weapon */
    Need have;                      /* items, and what follows from them */
    Need done = 0;                  /* what has happened in the towns */

    /* The seed names its gates; one from before Sylvain Castle had one does not. */
    Need Gate(int door) const
    {
        const unsigned deeds = now->gate ? now->gate(door) : ~0u;
        return deeds != ~0u ? Need(deeds) : GateOf(door);
    }
    bool Opened(int door, Need need) const
    {
        need |= Gate(door);
        if (door == kCrysta)
            return below;
        return !(need & ~have) && ReachDoor(in, door);
    }
    bool Tower(int n) const
    {
        return below && now->has(kBox) && now->has(kCrySpear) &&
               (now->open_towers || n == 1 || now->flag(0x0FF + 2 * (n - 1)));
    }
};

/* The items as NEED_ bits. */
static Need HaveOf(const TerraRandoNow *now)
{
    Need have = 0;
    for (const auto &k : kKeyItem)
        if (now->has(k.item))
            have |= k.need;
    for (int item : {kPlane, kMu, kPolynesia, kLogs4, kLogs5, kFlower, kRevival | 1, kRevival | 2, kRevival | 3, kRevival | 4, kRevival | 5})
        if (now->has(item))
            have |= NeedBit(item);
    for (const auto &t : kTownItem)
        if (now->has(t.item))
            have |= t.need;
    if (now->flag(0x0E9) || now->flag(0x2B1))       /* the man has the logs; the bridge stands */
        have |= NEED_LOGS;
    if (now->flag(0x06B))       /* the King has it, or is about to */
        have |= NEED_PORTRAIT;
    return have;
}

/* Where Ark gets on the overworld: from the place where the game began, and
 * from the portal, if he can use it. Kept while nothing of that has changed.
 * *below: he gets to the Underworld. */
static const std::vector<char> &Reached(const TerraRandoNow *now, Need have, bool *below_now)
{
    unsigned up = 0;
    for (int n = 1; n <= 5; n++)
        if (now->has(kOurs | n))
            up |= 1u << n;
    static std::vector<char> in;
    static bool below;
    static unsigned long long known = ~0ull;
    const Way way = {up, now->has(kShip), now->has(kPortal), (have & NEED_HUMANS) != 0,
                     (have & NEED_PLANE) && (!now->airfields_wait || (have & NEED_PLANS)),
                     (have & NEED_HUMANS) && (have & NEED_LOGS) == NEED_LOGS, (have & NEED_PLANTS) != 0,
                     (have & NEED_BIRDS) && (have & NEED_WIND), now->jetty};
    const unsigned long long state = (unsigned long long)g_world_version << 60 |
                                     (unsigned long long)(now->start + 1) << 40 |
                                     (unsigned long long)(now->portal + 1) << 20 | way.Key();
    if (state != known) {
        known = state;
        below = Travel(now->start, now->portal, way, &in);
    }
    *below_now = below;
    return in;
}

static bool Armed(const TerraRandoNow *now)
{
    bool armed = now->has(kCrySpear) || now->has(kAnyWeapon);
    for (int item = 0x80; item < 0xA0; item++)
        armed |= now->has(item);
    return armed;
}

/* What has happened in the towns, and what would once Ark has seen to it. */
static void LookAtTowns(View *v)
{
    const TerraRandoNow *now = v->now;
    Need done = 0;
    for (const auto &f : kFactFlag)
        if (now->flag(f.flag) || (f.is == IS_BURNT && now->flag(0x0EC)))
            done |= f.is;
    if (!(done & IS_FREEDOM))           /* its flag is the mermaids' alone, the shop is in the new town */
        done &= ~IS_LATER2;
    /* A grown shop sells on what is left of the older ones (kOlder in terra_shop.c). */
    if (done & IS_FREEDOM)
        done |= IS_LATER;
    if (done & IS_FREEDOM2)
        done |= IS_LATER2;
    for (const Fact &f : kFact)         /* towns that are there at once, with no flag for each thing */
        if (now->towns == TERRA_RANDO_TOWNS_FULL && f.towns == kFull && f.need == NEED_HUMANS && (v->have & NEED_HUMANS))
            done |= f.is;
    v->have |= done;
    v->have |= Facts(v->have, now->towns, [&](int door) { return ReachDoor(v->in, door); }, now->shuffled,
                     [&](int door) { return v->Gate(door); });
    v->done = now->diligent ? v->have : done;
}

/* ---- hints --------------------------------------------------------------- */

static std::map<Need, std::string> s_hints;    /* of the last call, its checks point to them */

/* What is still to do for this, one line each. A step that is a stage of its own, the fire in
 * Nirlake say, has its steps below it. */
static std::string StepsTo(const TerraRandoNow *now, Need is, int depth)
{
    std::string out;
    for (const auto &step : kStep) {
        if (step.is != is || now->flag(step.flag))
            continue;
        out += "\n" + std::string(2 * depth, ' ') + step.what;
        for (const auto &f : kFactFlag)
            if (f.stage && f.flag == step.flag && f.is != is && depth < 3)
                out += StepsTo(now, f.is, depth + 1);
    }
    return out;
}

static const char *HintFor(const TerraRandoNow *now, Need fact, const char *town)
{
    std::string &text = s_hints[fact];
    if (text.empty()) {
        const std::string todo = StepsTo(now, fact, 1);
        text = town + (!todo.empty() ? ". Still to do:" + todo
                       : std::string(fact == IS_BURNT || fact == IS_NIRLAKE ? ". All done, it comes once Ark has left Nirlake" : ""));
    }
    return text.c_str();
}

/* ---- one place after the other ------------------------------------------- */

/* Whether Ark gets there, whatever else it takes. */
static bool IsOpen(const View &v, const Place &p)
{
    bool open = false;
    if (p.region == kRegionStart)
        open = v.below;
    else if (p.kind == kTower)
        open = v.Tower(std::min(p.key, 5));
    else if (p.kind == kShopWare && p.region == kRegionUnder)
        open = v.Tower(1);
    else if (p.region == kRegionUnder)
        open = v.Tower(p.map < 263 ? 1 : p.map < 270 ? 2 : p.map < 277 ? 3 : p.map < 284 ? 4 : 5);
    else if (p.door)
        open = v.Opened(p.door, p.inside);
    if (v.now->start >= 0 && v.now->start == g_mu_sea && MuChest(p))
        open = true;        /* a game that began on Mu: Ark stands at them */
    if (p.region == kRegionUnder && (p.need & ~v.have))
        open = false;
    return open;
}

/* A ware that several towns sell: all of them, and one of them that is open if its own is not. */
static void LookAtShops(const View &v, const Place &p, TerraRandoCheck *c, bool *open)
{
    const ListFact *list = AllSlots()[p.key - 1].list;
    for (const auto &a : kAlso)
        if (!*open && a.at == list->at && v.Opened(a.door, 0)) {
            *open = true;       /* it is sold there, and shown there */
            c->room = a.door;
            c->spot = DoorSpot(false, a.door);
        }
    int n = 0;
    for (const auto &a : kSoldIn) {
        if (a.at != list->at || (a.fact & ~v.done) || n == TERRA_SOLD_IN ||
            (a.door == 942 && (v.done & IS_BURNT) && !(v.done & IS_NIRLAKE)))
            continue;
        c->sold[n].door = a.door;
        c->sold[n].spot = DoorSpot(false, a.door);
        c->sold[n++].open = v.Opened(a.door, 0);
    }
}

/* The stage of its town that it waits for. True: something has to happen first. */
static bool IsLater(const View &v, const Place &p, TerraRandoCheck *c)
{
    bool later = false;
    for (const auto &f : kFactFlag) {
        if ((p.need & f.is & ~v.done) && f.town[0]) {
            later = true;
            c->hint = HintFor(v.now, f.is, f.town);
        }
        if (p.kind == kShopWare && (p.need & f.is) && f.stage)
            c->stage = f.town;
    }
    if (p.kind == kTower && p.key > 5 && !v.now->flag(0x109)) {
        later = true;
        c->hint = "Opens once tower 5 is cleared";
    }
    return later;
}

/* The places of kQuest have a say of their own. */
static void LookAtQuests(const View &v, TerraRandoCheck *c)
{
    for (const auto &q : kQuest) {
        if (q.kind != c->kind || q.key != c->key)
            continue;
        c->hint = q.hint;
        const int brings = q.door == kBridge ? kLogs4 : q.kind == 'r' && q.key == kFamilyRock ? kFlower : 0;
        if (brings && v.now->shuffled(brings))
            break;              /* a place like others, with what the seed has */
        if (v.Opened(q.door, q.need))
            c->state = q.flag && !v.now->flag(q.flag) ? TERRA_CHECK_QUEST
                     : q.sure ? TERRA_CHECK_OPEN : TERRA_CHECK_UNSURE;
    }
}

/* What changes as long as Ark has no weapon at all. */
static void LookAtFights(const Place &p, TerraRandoCheck *c)
{
    if (c->state == TERRA_CHECK_SHUT || p.kind == kShopWare)
        return;
    if (p.region == kRegionSurface && kFight.count({c->kind, c->key})) {
        c->state = TERRA_CHECK_SHUT;
        c->hint = "Behind a fight, and Ark has no weapon";
    } else if (c->state == TERRA_CHECK_OPEN &&
               (p.region == kRegionUnder || (p.region == kRegionSurface && kEnemies.count(p.door) && !(p.kind == kGift && p.key == kGoblet)))) {
        c->state = TERRA_CHECK_RISKY;
        c->hint = "Check might need a weapon, but is reachable (Not considered in logic yet)";
    }
}

/* spot: its entrance on the world map. */
static TerraRandoCheck CheckOf(const View &v, const Place &p, int spot)
{
    TerraRandoCheck c = {kKindLetter[p.kind], p.key, TERRA_CHECK_SHUT, "", spot};
    bool open = IsOpen(v, p);
    if (p.kind == kShopWare)
        LookAtShops(v, p, &c, &open);
    const bool later = IsLater(v, p, &c);
    if (open && later)
        c.state = TERRA_CHECK_QUEST;
    else if (open)       /* Astarica without the goal is as the story has it */
        c.state = p.door == kAstarica && !v.now->stars ? TERRA_CHECK_UNSURE : TERRA_CHECK_OPEN;
    if (open && p.kind == kShopWare && AllSlots()[p.key - 1].list->at == 0xD084 && !v.now->flag(0x3D9)) {
        c.state = TERRA_CHECK_QUEST;
        c.hint = "Lumina grows once nothing is left in the Ra Tree";
    }
    LookAtQuests(v, &c);
    /* Dragoon Castle has no gate: the logic waits for the humans, its door does not. */
    if (c.state == TERRA_CHECK_SHUT && p.door == kDragoon && !(v.have & NEED_HUMANS) &&
        v.Opened(p.door, p.inside & ~NEED_HUMANS)) {
        c.state = TERRA_CHECK_UNSURE;
        c.hint = "Reachable, but the logic counts on it only once the Humans are back";
    }
    if (!v.armed)
        LookAtFights(p, &c);
    return c;
}

} // namespace rando

using namespace rando;

/* Each call translates what Ark has into the bits of Need, asks Travel where he gets on the
 * overworld (kept while nothing of that has changed) and then asks every place. */
extern "C" int TerraRandoChecks(const TerraRandoNow *now, TerraRandoCheck *out, int max, bool *labtower)
{
    *labtower = false;
    if (g_rom.empty())
        return 0;
    const std::vector<Place> &all = AllPlaces();
    const std::vector<int> &spots = AllSpots();

    const Need have = HaveOf(now);
    bool below;
    const std::vector<char> &in = Reached(now, have, &below);
    View v = {now, in, below, Armed(now), have};
    LookAtTowns(&v);
    s_hints.clear();

    int count = 0;
    for (const Place &p : all) {
        if (count == max)
            break;
        out[count++] = CheckOf(v, p, spots[&p - all.data()]);
    }
    *labtower = v.Opened(kLabtower, 0);
    return count;
}
