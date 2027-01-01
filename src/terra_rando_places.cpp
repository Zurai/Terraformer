/* Seed generator: the places that can hold an item, see terra_rando_internal.h. */

#include "terra_rando_internal.h"

#include <cstdlib>

namespace rando {

const int kKeyItemType = 0x08;

/* The rich man's grave in Louran (terra_grave.c), 500 Gems in the game: a COP 54 of ours. */
const int kGrave = 0xD8F12B;

const char *const kDeed[6] = {"", "Ra Tree - Parasite", "Grecliff - Dark Twins", "Windvale - wind room",
                              "Zue - Stormkeeper", "Eklemata - Dark Morph"};

/* In the lists, but not in the rooms: a chest opens only where the map has its
 * tile ($F0) or one to search (value >> 9 = 4, $87:C7F0), and these have
 * neither in any version of their room. Louran, Safarium, Ra Tree, Astarica. The last three lie in rooms that nothing leads to. */
const std::set<int> kGhostChests = {0x006, 0x00A, 0x0D5, 0x0FE,
                                    0x0AF, 0x0B1, 0x0B3};
/* And a crystal with them: nothing in the game leads to the rooms 385 and 387. */
const int kGhostRock = 0x1B;

/* Surface places whose needs are known: what the place is, the map behind the
 * entrance of the overworld it belongs to, and what Ark must have besides
 * the way there. All are on open paths, without any story; terra_revive.c
 * sees to that in Louran and Loire Castle. */
const struct { char kind; int key, door; Need need; } kKnown[] = {
    {'c', 0x08A, kLumina, 0}, {'c', 0x08B, kLumina, 0},
    {'c', 0x08C, kLumina, 0}, {'c', 0x08D, kLumina, NEED_LEAVES},
    {'c', 0x09A, kLumina, 0}, {'c', 0x09B, kLumina, 0},
    {'c', 0x09C, kLumina, 0}, {'c', 0x0A4, kLumina, 0},
    {'c', 0x0AC, kLumina, 0}, {'c', 0x0B2, kLumina, 0},
    {'c', 0x0D3, kLumina, 0}, {'c', 0x0D4, kLumina, 0},
    {'c', 0x0D6, kLumina, 0},
    {'c', 0x0EC, kLumina, 0}, {'c', 0x0ED, kLumina, 0},
    {'g', kSpring, kLumina, NEED_LEAVES},
    {'e', 1, kLumina, NEED_DEWDROP},    /* no way to him leads through water */
    {'c', 0x013, kLumina, NEED_LEAVES | NEED_DEWDROP | NEED_ANIMALS},   /* the revived Lumina */
    {'c', 0x09D, kGrecliff, 0}, {'c', 0x0A1, kGrecliff, NEED_ROCSPEAR},
    {'c', 0x09E, kGrecliff, NEED_CLAWS}, {'c', 0x0A0, kGrecliff, NEED_CLAWS},
    {'c', 0x0A2, kGrecliff, NEED_CLAWS}, {'c', 0x0A3, kGrecliff, NEED_CLAWS},
    {'c', 0x08E, kGrecliff, 0},         /* the RocSpear's; its rocks are in the cave 340, the way up */
    {'g', kNest, kGrecliff, NEED_ROCSPEAR},
    {'e', 2, kGrecliff, NEED_CLAWS},
    {'e', 3, 76, NEED_BIRDS},           /* from Sanctuar */
    {'c', 0x0D8, 350, 0}, {'c', 0x0D9, 350, 0},
    {'c', 0x0DA, 350, NEED_CLAWS}, {'c', 0x0FA, 350, NEED_CLAWS},
    {'c', 0x09F, 350, NEED_CLAWS | NEED_LEAVES}, {'c', 0x0A5, 350, NEED_CLAWS | NEED_LEAVES},
    {'c', 0x0A6, 350, NEED_CLAWS | NEED_LEAVES}, {'c', 0x0A7, 350, NEED_CLAWS | NEED_LEAVES},
    {'c', 0x0A8, 350, NEED_CLAWS | NEED_LEAVES}, {'c', 0x0D7, 350, NEED_CLAWS | NEED_LEAVES},
    {'e', 4, 350, NEED_CLAWS | NEED_LEAVES},
    {'c', 0x0AE, 370, 0}, {'c', 0x0B0, 370, 0}, {'g', kSnowgrassSite, 370, 0},
    {'c', 0x0A9, 370, NEED_SNOWGRASS}, {'c', 0x0AA, 370, NEED_SNOWGRASS},
    /* Behind the avalanche: from the cave under it only claws lead out (terra_cliff.c). */
    {'c', 0x0AB, 370, NEED_SNOWGRASS | NEED_CLAWS}, {'c', 0x0AD, 370, NEED_SNOWGRASS | NEED_CLAWS},
    {'e', 5, 370, NEED_SNOWGRASS | NEED_CLAWS},
    {'r', 0x049, kLouran, 0},           /* by day */
    {'c', 0x08F, kLouran, 0},           /* Meilin's room */
    {'c', 0x090, kLouran, 0}, {'c', 0x091, kLouran, 0}, {'c', 0x092, kLouran, 0},
    {'c', 0x0BB, kLouran, 0}, {'c', 0x0BC, kLouran, 0},
    {'r', 0x020, kLouran, 0}, {'r', 0x021, kLouran, 0},
    {'c', 0x0BE, kLouran, NEED_SEAL}, {'c', 0x0BF, kLouran, NEED_SEAL},
    {'c', 0x0FB, kLouran, NEED_SEAL}, {'r', 0x01F, kLouran, NEED_SEAL},
    {'r', 0x022, kLouran, NEED_SEAL}, {'r', 0x023, kLouran, NEED_SEAL},
    {'r', 0x024, kLouran, NEED_SEAL}, {'g', kGrave, kLouran, NEED_SEAL},
    {'c', 0x00B, kCastle, 0}, {'r', 0x059, kCastle, 0}, {'r', 0x05A, kCastle, 0},
    {'c', 0x0B4, kNorfest, 0},
    {'c', 0x0C9, kNorfest, NEED_BELL}, {'c', 0x0CA, kNorfest, NEED_BELL},
    {'c', 0x0CC, kNorfest, NEED_BELL}, {'r', 0x01C, kNorfest, NEED_BELL},
    {'r', 0x01D, kNorfest, NEED_BELL}, {'r', 0x01E, kNorfest, NEED_BELL},
    {'c', 0x0CB, kNorfest, NEED_BELL},
    {'c', 0x097, kNorfest, NEED_BELL | NEED_WHISTLE},   /* Storkolm, behind the forest */
    {'c', 0x096, kNorfest, NEED_BELL | NEED_WHISTLE},
    {'c', 0x093, kSylvain, 0}, {'c', 0x094, kSylvain, 0}, {'c', 0x0B5, kSylvain, 0},
    {'c', 0x0B6, kSylvain, 0}, {'c', 0x0B7, kSylvain, 0}, {'c', 0x0B9, kSylvain, 0},
    {'c', 0x0BA, kSylvain, 0}, {'r', 0x025, kSylvain, 0}, {'r', 0x026, kSylvain, 0},
    {'c', 0x0B8, kSylvain, NEED_TOWERKEY}, {'r', 0x027, kSylvain, NEED_TOWERKEY},   /* east tower */
    {'c', 0x095, kSylvain, 0}, {'g', kOpalSite, kSylvain, 0},
    {'g', kSapphireSite, kSylvain, NEED_TOWERKEY},      /* the east tower drains the acid */
    {'g', kTopazSite, kSylvain, NEED_TOWERKEY},
    {'g', kColumbus, kSylvain, NEED_JEWELS},
    {'g', kNana, kMermaids, 0}, {'c', 0x0FF, kMermaids, 0},     /* both behind the Big Fish */
    {'c', 0x0CE, kLakes, NEED_RING},
    {'c', 0x098, kLakes, NEED_LAKES}, {'c', 0x0CD, kLakes, NEED_LAKES},
    {'c', 0x0CF, kLakes, NEED_LAKES}, {'r', 0x028, kLakes, NEED_LAKES},
    {'c', 0x0DB, kLakes, NEED_LAKES | NEED_ANCHOR},
    {'r', 0x04C, kNeotokio, 0},         /* a bedroom; $5B is a prize of the noodle shop */
    {'c', 0x099, kNeotokio, 0},         /* the sewers */
    {'c', 0x0C6, kNeotokio, NEED_SEWERKEY}, {'c', 0x0C7, kNeotokio, NEED_SEWERKEY},
    {'c', 0x0C8, kNeotokio, NEED_SEWERKEY}, {'c', 0x0D1, kNeotokio, NEED_SEWERKEY},
    {'r', 0x029, kNeotokio, NEED_SEWERKEY}, {'r', 0x02A, kNeotokio, NEED_SEWERKEY},
    {'c', 0x0C0, kLab, 0}, {'c', 0x0FC, kLab, 0},
    {'c', 0x0D0, kLabtower, 0}, {'r', 0x02B, kLabtower, 0},
    {'c', 0x0C5, kAstarica, 0}, {'r', 0x00C, kAstarica, 0},
    {'c', 0x00D, 714, 0}, {'c', 0x00E, 714, 0}, {'c', 0x00F, 714, 0}, {'c', 0x010, 910, 0},
    {'c', 0x0DC, 701, 0}, {'c', 0x0DD, 701, 0}, {'c', 0x0DE, 702, 0}, {'c', 0x0DF, 702, 0},
    {'c', kLogChest, kGumin, 0}, {'c', kLogChest + 1, kGumin, 0}, {'r', kBridgeRock, kEastBank, NEED_LOGS},
    {'g', kFlowerSite, 190, 0}, {'r', kFamilyRock, 968, IS_FAMILY},
    {'c', 0x0E0, 703, 0}, {'c', 0x0E1, 707, 0}, {'c', 0x0E2, 707, 0}, {'c', 0x0E3, 708, 0}, {'c', 0x0D2, 708, 0},
    {'c', 0x0E4, 709, NEED_LEAVES}, {'c', 0x0E5, 709, NEED_LEAVES}, {'c', 0x0E7, 713, 0},
    {'c', 0x0E8, 716, 0}, {'c', 0x0E9, 716, 0}, {'c', 0x0EE, 719, 0},
    {'c', 0x0EF, 730, 0}, {'c', 0x0F0, 730, 0}, {'c', 0x0F1, 732, NEED_LEAVES},   /* South Pole, Australia */
    {'c', 0x0EA, 730, NEED_MU}, {'c', 0x0EB, 730, NEED_MU},     /* where the ship gets to the South Pole, it gets to Mu */
    {'r', 0x02C, 723, 0}, {'r', 0x02D, 725, 0}, {'r', 0x02E, 726, 0}, {'r', 0x02F, 727, 0},
    {'r', 0x030, 736, 0},
    {'r', 0x00D, kLumina, NEED_LEAVES}, {'r', 0x00E, kLumina, NEED_LEAVES},
    {'r', 0x00F, kGrecliff, NEED_ROCSPEAR}, {'r', 0x010, kGrecliff, 0},
    {'r', 0x011, kGrecliff, NEED_CLAWS}, {'r', 0x012, kGrecliff, NEED_CLAWS},
    {'r', 0x013, kGrecliff, NEED_ROCSPEAR},
    {'r', 0x014, 350, NEED_CLAWS | NEED_LEAVES}, {'r', 0x015, 350, NEED_CLAWS | NEED_LEAVES},
    {'r', 0x016, 350, NEED_CLAWS | NEED_LEAVES},
    {'r', 0x017, kEklemata, 0}, {'r', 0x018, kEklemata, NEED_SNOWGRASS},
    {'r', 0x019, kEklemata, NEED_SNOWGRASS | NEED_CLAWS}, {'r', 0x01A, kEklemata, NEED_SNOWGRASS},
    {'r', 0x048, 149, 0},               /* an igloo in Penginea */
    {'c', 0x011, 942, 0},               /* old Nirlake, a crystal in the new one (terra_town.c) */
    {'c', 0x00C, 942, 0},               /* Will's house, behind every Nirlake */
    /* Grown towns; Bell's and Tom's crystals move with them (terra_town.c). */
    {'r', 0x054, 843, IS_BELL}, {'r', 0x04E, 843, IS_FREEDOM},
    {'r', 0x04F, 910, IS_LITZ}, {'r', 0x060, 910, IS_LITZ}, {'r', 0x04B, 942, IS_NIRLAKE},
    {'r', 0x063, 76, NEED_BIRDS | IS_BIRD},
    {'c', 0x012, 937, 0},               /* the ship in Litz's harbour */
    {'r', 0x04A, 938, 0}, {'r', 0x057, 956, 0}, {'r', 0x058, 968, 0},
    {'r', 0x056, 1004, IS_SUNCOAST},    /* on the mayor's shelf (1016), and only that of the grown town (1029) is in reach */
    {'r', 0x062, 1036, 0},
    /* Dragoon Castle. The guard lets Ark pass (terra_revive.c), no
     * door on the way asks for the story, and who is caught may come again. */
    {'c', 0x0C1, 1054, NEED_HUMANS}, {'r', 0x04D, 1054, NEED_HUMANS},
    {'c', 0x0C2, 1054, NEED_HUMANS}, {'c', 0x0C3, 1054, NEED_HUMANS},
    {'r', 0x053, 1054, NEED_HUMANS}, {'c', 0x0C4, 1054, NEED_HUMANS},
    {'r', kShoeRock, 1054, NEED_HUMANS | NEED_SHOES},
    {'g', kWaterPin, kMermaids, 0},     /* the mermaids at the entrance, freed with Nana */
    {'g', kWindPin, 76, NEED_BIRDS | NEED_WIND},        /* King of Birds */
    {'g', kGrassPin, kLumina, NEED_DEWDROP | NEED_PLANTS},    /* the Ra Tree's spirit */
    {'g', kBonePin, 121, NEED_HUMANS},  /* Kumari in Lhasa */
    {'g', kHornPin, kLakes, NEED_LAKES | NEED_ANCHOR},  /* on from the last chest, 583 to 588; Hitoderon */
};

/* "growth_checks" off: what comes with grown towns is no place of the seed. */
const std::set<int> kGrownRock = {0x4E, 0x4F, 0x60, 0x4B, 0x63};

/* Chests that a game without any story reaches: the first room behind an
 * entrance of the overworld, on level ground (the room's own collision map).
 * chest flag -> map behind the entrance. */
const std::map<int, int> kShoreChest = {
    {0x00D, 714}, {0x00E, 714}, {0x00F, 714},   /* Mushroom Forest, Eurasia */
    {0x010, 910},                   /* Litz, Eurasia */
    {0x0DD, 701},                   /* Ruins SW of Liotto, South America */
    {0x0DE, 702}, {0x0DF, 702},     /* Trees SE of Sanctuar, North America */
    {0x0E0, 703},                   /* Alaska - forest ruins, North America */
    {0x0EF, 730}, {0x0F0, 730},     /* South Pole, which never sinks */
};
/* The same for crystals. */
const std::map<int, int> kShoreRock = {
    {0x4A, 938},                    /* a house at Freedom's harbour, North America */
};

/* Entrances to places without enemies: towns, harbours, Penginea. */
const std::set<int> kPeaceful = {121, 149, 910, 937, 938, 942, 956, 968, 1004, 1036};

/* What a place may need and still be open without the box. */
const Need kAlive = NEED_PLANTS | NEED_BIRDS | NEED_WIND | NEED_ANIMALS | NEED_HUMANS | NEED_MU | NEED_POLYNESIA;

/* ---- places and shuffle -------------------------------------------------- */

/* One of the two chests on Mu (kMuChest). */
bool MuChest(const Place &p)
{
    return p.kind == kChest && std::count(std::begin(kMuChest), std::end(kMuChest), p.key);
}

int Bcd(int v) { return (int)std::strtol(Format("%d", v).c_str(), nullptr, 16); }

/* "ring_magirocks": there are 73 Magirocks, and 134 rings and pins for sale. So many of
 * them stay, for one Magirock each: Ark can buy them all, and a few Magirocks may lie
 * where the logic does not count on them. Every magic shop keeps its share, the same in
 * every seed and at least one; which wares these are is up to the seed, but of every
 * ring and pin at least one stays. */
const int kMagicWares = 65;
static void ThinOut(std::vector<Slot> *slots, const std::string &key)
{
    std::map<int, int> size, share;     /* by the first ware of the list */
    std::map<const ListFact *, int> first;
    std::vector<Slot *> all;
    std::set<int> kinds;
    for (Slot &s : *slots)
        if (s.magic && s.check) {
            all.push_back(&s);
            kinds.insert(s.was.item);
            size[first.emplace(s.list, s.n).first->second]++;
        }
    const int total = (int)all.size();
    if (total <= kMagicWares)
        return;
    int left = kMagicWares;
    std::vector<std::pair<int, int>> next;      /* who is closest to one more */
    for (const auto &[list, n] : size) {
        share[list] = std::max(1, n * kMagicWares / total);
        left -= share[list];
        next.push_back({share[list] * total - n * kMagicWares, list});
    }
    std::sort(next.begin(), next.end());
    for (int i = 0; i < left; i++)
        share[next[(size_t)i].second]++;

    Rng rng("magic shops|" + key);
    std::set<const Slot *> stay;
    for (std::set<int> have; have.size() < kinds.size();) {     /* rarely more than once */
        rng.Shuffle(all);
        std::map<int, int> room = share;
        have.clear();
        stay.clear();
        for (const bool any : {false, true})
            for (const Slot *s : all)
                if (room[first[s->list]] > 0 && !stay.count(s) && (any || !have.count(s->was.item))) {
                    room[first[s->list]]--;
                    have.insert(s->was.item);
                    stay.insert(s);
                }
    }
    for (Slot *s : all)
        if (!stay.count(s)) {
            s->check = false;
            s->gone = true;
        }
}

/* "shopsanity": what is for sale. All gear is a place of the seed, with
 * "shop_rings" the rings and pins, too. These stay in the magic shops, which take
 * Magirocks; in the others gear and healing items change places, so that every
 * shop has at least one place and nothing twice. A ware keeps its price. */
std::vector<Slot> Stock(const TerraRandoSettings &settings, const std::string &key)
{
    std::vector<Slot> out = Slots();
    if (!settings.shopsanity)
        return out;
    Rng rng("shopsanity|" + key);
    std::map<const ListFact *, int> checks;
    std::map<const ListFact *, std::set<int>> stock;
    std::vector<Slot *> slots;
    for (Slot &s : out) {
        if (s.list->grown && !settings.growth_checks)
            continue;
        const bool crystal = s.was.item == kCaravanCrystal;
        s.check = s.magic ? settings.shop_rings : s.was.item >= 0x80 || (crystal && settings.town_quest_items);
        if (s.magic || (crystal && !s.check))
            continue;
        slots.push_back(&s);
        checks[s.list] += s.check;
        if (!s.check)
            stock[s.list].insert(s.was.item);
    }
    auto swap = [&](Slot *a, Slot *b, int least) {
        if (a->list == b->list)
            return false;
        if (a->check != b->check) {
            if (!a->check)
                std::swap(a, b);        /* the place goes from a to b */
            if (checks[a->list] <= least || stock[a->list].count(b->now.item))
                return false;
            checks[a->list]--;
            checks[b->list]++;
            stock[b->list].erase(b->now.item);
            stock[a->list].insert(b->now.item);
        } else if (!a->check && a->now.item != b->now.item) {
            if (stock[a->list].count(b->now.item) || stock[b->list].count(a->now.item))
                return false;
            stock[a->list].erase(a->now.item);
            stock[b->list].erase(b->now.item);
            stock[a->list].insert(b->now.item);
            stock[b->list].insert(a->now.item);
        }
        std::swap(a->now, b->now);
        std::swap(a->check, b->check);
        return true;
    };
    for (Slot *s : slots)
        while (!checks[s->list]) {
            Slot *from = slots[rng.Below(slots.size())];
            if (from->check)
                swap(from, s, 1);
        }
    for (size_t i = 0; i < slots.size() * 12; i++) {
        Slot *a = slots[rng.Below(slots.size())];
        swap(a, slots[rng.Below(slots.size())], 1);
    }
    if (settings.ring_magirocks)
        ThinOut(&out, key);
    return out;
}

/* The second and later ones of a weapon or an armor make room for this. */
static int Double(Rng *rng)
{
    const int n = rng->Below(10);
    if (n < 4) {
        static const int kHundreds[] = {1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 5};
        return kGems | kHundreds[rng->Below(std::size(kHundreds))] << 8;
    }
    return n < 7 ? 0x10 : n < 9 ? 0x11 : 0x12;
}

/* slots: of the shops (Stock). */
std::vector<Place> Places(const TerraRandoSettings &settings, const std::vector<Slot> &slots, const std::string &key_of_seed)
{
    std::vector<Place> out;
    std::set<int> seen = kGhostChests;
    auto key = [&](int item) {
        if (settings.shuffle_quest_items && std::count(std::begin(kQuestItem), std::end(kQuestItem), item))
            return true;
        if (settings.town_quest_items && item == kTinSheet)
            return true;
        return settings.shuffle_key_items && (item == kSleeplessSeal ||
            std::any_of(std::begin(kKeyItem), std::end(kKeyItem),
                        [&](const auto &k) { return k.item == item && !k.site; }));
    };
    for (const Chest &c : Chests()) {
        /* One place per chest flag (some chests appear on two map variants).
         * Type $40, two contents depending on a flag, is not used in the EU ROM. */
        if (c.flag == 0 || !seen.insert(c.flag).second || (c.type & 0x40) ||
            (c.type == kKeyItemType && !key(c.item)) || (c.map == kGumin && !settings.shuffle_quest_items))
            continue;
        const Region r = c.map == 11 ? kRegionStart
                       : c.map >= 257 && c.map < 292 ? kRegionUnder : kRegionSurface;
        const auto shore = kShoreChest.find(c.flag);
        out.push_back({kChest, c.flag, r, MapName(c.map) + Format(" (%d,%d)", c.x, c.y), c.item, -1,
                       shore == kShoreChest.end() ? 0 : shore->second, 0, 0, c.map});
    }
    if (settings.shuffle_gifts) {
        for (const auto &g : kSafeGifts)
            out.push_back({kGift, g.site, kRegionSurface, "Gift " + ItemName(g.item), g.item, -1, 0});
        out.push_back({kGift, kGrave, kRegionSurface, "Louran - grave", kFillers[1], -1, 0});
    }
    if (settings.shuffle_key_items) {
        for (const auto &k : kKeyItem)
            if (k.site)
                out.push_back({kGift, k.site, k.door ? kRegionSurface : kRegionUnder, k.name, k.item, -1, 0, 0,
                               k.door ? 0 : k.home});
        out.push_back({kGift, kColumbus, kRegionSurface, "Sylvain Castle - Columbus", kHeroPike, -1, 0});
    }
    if (settings.starstones)
        for (const auto &s : kStar)
            out.push_back({kGift, s.site, kRegionSurface, s.name, kStarstone, -1, 0});
    if (settings.starstones && settings.time_bombs != TERRA_BOMBS_OFF) {
        out.push_back({kGift, kAirshipSite, kRegionSurface, "Airship", kFillers[1], -1, 0});
        out.back().picky = true;
    }
    if (settings.shuffle_magirocks)
        for (const Rock &r : Rocks())
            if (r.n != kGhostRock && (settings.growth_checks || !kGrownRock.count(r.n)))
                out.push_back({kRock, r.n, r.map >= 257 && r.map < 292 ? kRegionUnder : kRegionSurface,
                               "Crystal: " + MapName(r.map) + Format(" (%d,%d)", r.x, r.y), kMagirock, -1,
                               kShoreRock.count(r.n) ? kShoreRock.at(r.n) : 0, 0, 0, r.map});
    if (settings.shuffle_quest_items)
        out.push_back({kGift, kFlowerSite, kRegionSurface, "Loire - flower girl", kFlower, -1, 0});
    if (settings.town_quest_items)
        for (const auto &t : kTownGift)
            out.push_back({t.kind == 'e' ? kEvent : kGift, t.key, kRegionSurface, t.name, t.item, -1, 0, t.door, t.need});
    std::set<int> gear;
    for (const Place &p : out)
        if (p.vanilla >= 0x80 && p.vanilla < 0xC0)
            gear.insert(p.vanilla);
    if (settings.shuffle_world)
        gear.insert(std::begin(kExtra), std::end(kExtra));
    Rng doubles("doubles|" + key_of_seed), prices("prices|" + key_of_seed);
    for (const Slot &s : slots) {
        if (!s.check)
            continue;
        /* no gems without the towers */
        Place p = {kShopWare, s.n, s.list->door == kCrysta ? kRegionUnder : kRegionSurface, "",
                   s.now.item, -1, 0, 0, s.list->door == kCrysta ? s.list->need : 0};
        if (s.now.item >= 0x80 && !gear.insert(s.now.item).second)
            p.vanilla = Double(&doubles);
        p.price = settings.shop_prices == TERRA_PRICES_RANDOM ? Bcd(10 * (1 + prices.Below(500)))
                : settings.shop_prices == TERRA_PRICES_FAIR ? Bcd(10 * (10 + prices.Below(91))) : s.now.price;
        if (s.magic && settings.ring_magirocks)
            p.rocks = 1;
        if (s.magic && settings.rings_without_gems)
            p.price = 0;
        out.push_back(p);
    }
    if (settings.shuffle_world) {
        for (int n = 1; n <= 5; n++)
            out.push_back({kTower, n, kRegionUnder, Format("Tower %d - top", n), kOurs | n, -1, 0, 0,
                           n == 5 && settings.shuffle_key_items ? Need(NEED_CAPE) : 0});
        for (int n = 6; n <= 7; n++)    /* Mu's and Polynesia's rooms open after tower 5 */
            out.push_back({kTower, n, kRegionUnder, "", kOurs | n, -1, 0, 0,
                           settings.shuffle_key_items ? Need(NEED_CAPE) : 0});
        for (const auto &c : kSealedChest)
            out.push_back({kChest, c.flag, kRegionStart,
                           MapName(kSealedRoom) + Format(" (%d,%d)", c.x, c.y), c.item, -1, 0});
    }
    if (settings.shuffle_revivals) {
        for (int n = 1; n <= 5; n++)
            out.push_back({kEvent, n, kRegionSurface, kDeed[n], kRevival | n, -1, 0});
        auto know = [&](Place *p, int door, Need need) {
            const auto gate = kGate.find(door);
            p->door = door;
            p->inside = need;
            p->need = need | (gate == kGate.end() ? 0 : gate->second);
        };
        for (Place &p : out) {
            for (const auto &s : kStar)
                if (p.kind == kGift && p.key == s.site)
                    know(&p, s.door, s.need);
            for (const auto &k : kKnown) {
                if ((k.door == kAstarica && !settings.starstones) || (k.kind == 'r' && (k.key == kBridgeRock || k.key == kFamilyRock) && !settings.shuffle_quest_items))
                    continue;
                if (p.key == k.key && p.kind == (k.kind == 'c' ? kChest : k.kind == 'g' ? kGift :
                                                 k.kind == 'r' ? kRock : kEvent))
                    know(&p, k.door, k.need);
            }
            if (p.kind == kShopWare) {
                const ListFact *list = slots[p.key - 1].list;
                if (list->door != kCrysta)
                    know(&p, list->door, list->need);
            }
            if (settings.town_quest_items)
                for (const auto &t : kTownGift)
                    if (p.key == t.key && p.kind == (t.kind == 'e' ? kEvent : kGift))
                        know(&p, t.door, t.need);
            /* Somebody may want to see an item in Ark's hand, and that takes the box. */
            p.calm = p.kind != kShopWare && (p.shore || kPeaceful.count(p.door) || (p.kind == kGift && p.key == kGoblet)) && !(p.need & ~kAlive);
            if (kGate.count(p.shore))
                p.shore = 0;
        }
    }
    for (Place &p : out)
        if (const TerraPlaceName *name = TerraPlaceNameOf(kKindLetter[p.kind], p.key)) {
            p.name = std::string(name->area) + " - " + name->name;
            p.excluded = settings.excluded[name - kPlaceName];
            if (p.excluded)
                p.rocks = 0;    /* nobody saves up for it */
        }
    return out;
}

/* What the Time Bombs add to the items. */
std::vector<int> Bombs(const TerraRandoSettings &s)
{
    if (s.time_bombs == TERRA_BOMBS_OFF)
        return {};
    return s.time_bombs == TERRA_BOMBS_TOGETHER ? std::vector<int>{kTimeBombs}
                                                : std::vector<int>(kBombCount, kTimeBomb);
}

} // namespace rando

using namespace rando;

extern "C" void TerraRandoInGame(const TerraRandoSettings *settings, bool in[TERRA_PLACES_MAX])
{
    std::fill(in, in + TERRA_PLACES_MAX, false);
    if (g_rom.empty())
        return;
    TerraRandoSettings s = *settings;
    TerraRandoNormalize(&s);
    std::vector<Slot> slots = Slots();
    for (Slot &slot : slots)            /* as in Stock: gear can be in any of them */
        slot.check = s.shopsanity && (s.growth_checks || !slot.list->grown) &&
                     (slot.magic ? s.shop_rings : slot.was.item != kCaravanCrystal || s.town_quest_items);
    for (const Place &p : Places(s, slots, ""))
        if (const TerraPlaceName *name = TerraPlaceNameOf(kKindLetter[p.kind], p.key))
            in[name - kPlaceName] = true;
}
