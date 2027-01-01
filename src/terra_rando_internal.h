#ifndef TERRA_RANDO_INTERNAL_H
#define TERRA_RANDO_INTERNAL_H

/*
 * What the parts of the seed generator share. Nothing else includes this, the way in is
 * terra_rando.h. What a function does stands where it is defined.
 *
 *   terra_rando.cpp            the way in, and how a seed is made from beginning to end;
 *                              the logic in words is at its top
 *   terra_rando_data.h         items, maps, what a place can need
 *   terra_rando_rom.cpp        tables of the ROM: chests, exits, crystals, shops, names
 *   terra_rando_world.cpp      the overworld: continents, and where Ark gets
 *   terra_rando_start.cpp      where a game can begin, and what it begins with
 *   terra_rando_settings.cpp   the settings by name, and what excludes what
 *   terra_rando_code.cpp       the code of a seed
 *   terra_rando_places.cpp     every place that can hold an item, and what it needs
 *   terra_rando_logic.cpp      what Ark has, and which places are open with it
 *   terra_rando_fill.cpp       puts the items into the places
 *   terra_rando_play.cpp       plays a seed to see that it can be won; levels of the enemies
 *   terra_rando_text.cpp       the seed file and the spoiler log
 *   terra_rando_checks.cpp     the same logic for the trackers, while the game runs
 */

#include "terra_rando.h"
#include "terra_rando_data.h"
#include "terra_places.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace rando {

/* ---- terra_rando_rom.cpp ------------------------------------------------- */

extern std::vector<uint8_t> g_rom;      /* empty: none that we know */
extern const char *(*g_map_name)(int);

inline int B(int addr) { return g_rom[addr & 0x3FFFFF]; }
inline int W(int addr) { return B(addr) | B(addr + 1) << 8; }

std::string Format(const char *fmt, ...);
uint64_t Hash(const std::string &text);

/* Our own random numbers, because the ones of <random> differ between compilers. */
struct Rng {
    uint64_t state;
    explicit Rng(const std::string &name) : state(Hash(name)) {}
    uint64_t Next()   /* splitmix64 */
    {
        uint64_t z = state += 0x9E3779B97F4A7C15ull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    int Below(size_t n) { return (int)(Next() % n); }
    template <class T> void Shuffle(std::vector<T> &v)
    {
        for (size_t i = v.size(); i > 1; i--)
            std::swap(v[i - 1], v[Below(i)]);
    }
};

std::string ItemName(int item);
std::string MapName(int map);

struct Chest { int map, x, y, type, item, flag; };
std::vector<Chest> Chests();

/* flag -1: always open. */
struct Exit { int x, y, w, h, dest, dir, b490, ax, ay, flag; bool inverse; int at; };
std::vector<Exit> Exits(int map, int most = 256);

/* The crystals (script $84:DD38): number -> the first place it stands. */
struct Rock { int n, map, x, y; };
std::vector<Rock> Rocks(bool twice = false);     /* also where one stands again */

/* "shopsanity": the lists of wares ($99:D04D on) and where they are sold; the
 * first address, the door and what it takes as in kKnown. grown: only in a town
 * that has grown or late in the story. Some are sold in more than one town, this
 * is the one the generator counts on (kAlso: the others). A town that grows sells
 * on what is left of its older lists (terra_shop.c). Louran stays by day until
 * its shop is empty (terra_revive.c). */
struct ListFact { int at, door; Need need; bool grown; };

/* Every place in a list of wares, numbered from 1 on as they lie in the ROM. */
struct Ware { int addr, item, price, limit; };
struct Slot {
    int n;
    Ware was;
    const ListFact *list;
    bool magic;
    bool check;             /* a place of the seed; of the ware it was: */
    Ware now;
    bool gone = false;      /* no longer for sale (ThinOut) */
};
std::vector<Slot> Slots();

/* ---- terra_rando_world.cpp ----------------------------------------------- */

/* A jetty: the ship lies south or north of this tile. The game has some
 * ($99:FAF3); these are ours, where a piece of land had none. */
struct Dock { int x, y; bool north; };

struct World {
    std::vector<uint8_t> tile, continent;
    std::vector<char> door;     /* leads somewhere: no way across */
    std::vector<char> taken;    /* these and their neighbours */
    std::vector<Dock> docks;
    std::map<int, std::vector<int>> door_tiles;     /* by the map behind */
};
extern World g_world;

/* How the land is split into continents: seed files from before "world 2"
 * keep the old border of Africa and Asia (IsAfrica). */
const int kWorldNow = 2;
extern int g_world_version;

inline int At(int x, int y) { return y * 256 + (x & 255); }
bool InGreenland(const Dock &d);
void LoadWorld();
void FindContinents();

const int kCaveDoor = 142 * 256 + 208;      /* in front of the portal cave */

std::vector<char> Reach(int from, unsigned up, bool ship, bool humans = false, bool plane = false, bool bridge = false,
                        bool vine = false, bool gull = false, bool jetty = false);
bool ReachDoor(const std::vector<char> &in, int map);

/* What of the world Ark has: continents (bit n = continent n) and how he moves. */
struct Way {
    unsigned up;
    bool ship, portal, humans, plane, bridge, vine, gull, jetty;
    unsigned Key() const
    {
        return up | ship | portal << 6 | humans << 7 | plane << 8 | bridge << 9 | vine << 10 |
               gull << 11 | jetty << 12;
    }
};

bool Travel(int start, int portal, const Way &way, std::vector<char> *in);
int PortalTile(int from);
int DoorSpot(bool below, int door);

/* ---- terra_rando_settings.cpp -------------------------------------------- */

enum {
    SET_START, SET_SPEAR, SET_BOX, SET_PORTAL, SET_NEAR, SET_CONTINENTS, SET_GEMS, SET_WORLD, SET_JETTY,
    SET_REVIVALS, SET_KEYS, SET_QUESTS, SET_WEAPONS, SET_ARMOR, SET_STRONG, SET_STARS, SET_DRYVALE, SET_BOMBS, SET_GIFTS,
    SET_MAGIROCKS, SET_GROWTH, SET_TOWN_QUESTS, SET_AIRFIELDS, SET_TOWNS_FULL, SET_LOIRE, SET_SHOPS, SET_RINGS, SET_RING_COST, SET_RING_GEMS, SET_PRICES, SET_TOWERS, SET_SCENES, SET_SCALE, SET_EXCLUDED, SET_COUNT
};

extern const char *const kSettingName[SET_COUNT];
extern const char *const kBombMode[3];
extern const char *const kScaleMode[4];
bool *SettingSwitch(TerraRandoSettings *s, int i);
std::string SettingsText(const TerraRandoSettings &s);
std::string SeedKey(const TerraRandoSettings &s, const std::string &seed);
void Exclude(TerraRandoSettings *s, int place);

/* ---- terra_rando_start.cpp ----------------------------------------------- */

struct Start {
    std::string id, label;
    bool inside;
    int owner;      /* the map behind the entrance */
    int map, x, y, dir, b490, out_map, out_x, out_y;
    int region;     /* continent; 0: the Underworld or Antarctica */
};
extern std::vector<Start> g_starts;
extern Start g_mu;      /* map 0: none */
extern int g_mu_sea;    /* the tile outside it, where the ship waits; -1: none */
void FindStarts();
const Start *StartById(const std::string &id);
int Outside(const Start &s);

/* One seed's frame. */
struct Setup {
    TerraRandoSettings settings;
    const Start *start;         /* null: Ark's bed */
    std::vector<int> have;      /* items in the inventory */
    std::vector<int> up;        /* continents that are there without being found */
    int portal;                 /* tile of the way out, -1: the cave */
    bool voyage;                /* starts on the overworld, the cave is far */
    std::vector<int> dropped = {};      /* items that made room for the fillers of excluded places */
    bool mu = false;            /* starts on Mu: the ship goes into one of its chests */
    struct Levels { int area, from, to; };
    std::vector<Levels> levels = {};    /* with "scale 3", in the order Ark gets there */
    bool Has(int item) const
    {
        return std::count(have.begin(), have.end(), item) || std::count(up.begin(), up.end(), item);
    }
    bool Above() const { return start && start->out_map == kOverworld; }
};

void ToMu(Setup *su);
bool HasCoast(const Start &s, bool jetty, bool revivals, bool quest = false);
Setup MakeSetup(const TerraRandoSettings &settings, const std::string &key,
                const std::function<bool(const Start &)> &good);

/* ---- terra_rando_places.cpp ---------------------------------------------- */

enum Kind { kTower, kChest, kRock, kGift, kEvent, kShopWare };
enum Region { kRegionStart, kRegionUnder, kRegionSurface };
const char *const kRegionName[] = {"Start", "Underworld", "Surface"};

struct Place {
    Kind kind;
    int key;
    Region region;
    std::string name;
    int vanilla, item;      /* item -1: still empty */
    int shore;              /* kShoreChest, kShoreRock: the map there, or 0 */
    int door = 0;           /* kKnown: the map behind the entrance, or 0 */
    Need need = 0;
    int map = 0;            /* chests and crystals */
    int price = 0;          /* shops: gems, BCD */
    int rocks = 0;          /* and Magirocks */
    bool picky = false;     /* no fillers */
    bool calm = false;      /* Ark needs no weapon to get there */
    bool excluded = false;  /* by the player: just a filler */
    Need inside = 0;        /* need without the entrance's kGate: the tracker takes the seed's.
                               Last: places are made with their fields in order */
};

const char kKindLetter[] = "tcrges";     /* of every Kind */
bool MuChest(const Place &p);
int Bcd(int v);
std::vector<Slot> Stock(const TerraRandoSettings &settings, const std::string &key);
std::vector<Place> Places(const TerraRandoSettings &settings, const std::vector<Slot> &slots, const std::string &key_of_seed);
std::vector<int> Bombs(const TerraRandoSettings &s);

/* ---- terra_rando_logic.cpp ----------------------------------------------- */

/* How one thing leads to another. towns: in which ways for towns to grow (bits
 * 1 << TERRA_RANDO_TOWNS_...); doors: where Ark has to get to; item: only while
 * the seed has not shuffled this, so that it is where the game has it. */
enum { kGrow = 1 << TERRA_RANDO_TOWNS_QUESTS | 1 << TERRA_RANDO_TOWNS_VOTE, kFull = 1 << TERRA_RANDO_TOWNS_FULL,
       kAny = kGrow | kFull };
const struct Fact { Need is; int towns; Need need; int doors[4]; int item; } kFact[] = {
    {IS_BELL, kGrow, 0, {843, 942}, 0},
    {IS_RESCUED, kAny, NEED_LAKES | NEED_ANCHOR, {kLakes}, 0},
    {IS_FLYING, kAny, IS_RESCUED, {942}, 0},
    {IS_PLANNED, kAny, IS_FLYING, {}, 0},                /* Will draws them as soon as he flies */
    {IS_SERVED, kAny, NEED_WINE, {843}, 0},
    {IS_SOLD, kAny, NEED_PAINTING, {1098, 190}, 0},
    {IS_DRESSED, kAny, NEED_CLOTHES, {843}, 0},
    {IS_FED, kAny, NEED_TIN | NEED_SARDINES, {910, 843}, 0},
    /* Storkolm, the Portrait for the King, the night in the inn, the vote. */
    {IS_LOIRE, kGrow, NEED_PORTRAIT | NEED_BELL | NEED_WHISTLE, {kNorfest, kCastle, 113, 190}, 0},
    {IS_LOIRE2, 1 << TERRA_RANDO_TOWNS_QUESTS, IS_LOIRE | IS_FREEDOM | IS_SERVED | IS_SOLD | IS_DRESSED, {}, 0},
    {IS_LOIRE2, 1 << TERRA_RANDO_TOWNS_VOTE, IS_LOIRE, {}, 0},
    {IS_FREEDOM, kGrow, IS_BELL, {843}, 0},
    {IS_FREEDOM2, kGrow, IS_FREEDOM | IS_FLYING, {843}, 0},
    {IS_LITZ, kGrow, IS_FED | NEED_CRYSTAL, {910, 938}, 0},
    {IS_BURNT, kGrow, IS_BELL, {942}, 0},
    /* Eddy and Bell read their letters only in the largest Freedom, Marily in her boutique. */
    {IS_NIRLAKE, kGrow, IS_BURNT | IS_LOIRE2 | IS_FREEDOM2 | IS_SERVED | IS_FED | NEED_LETTERS, {190, 910, 942, 1098}, 0},
    {IS_SUNCOAST, kGrow, IS_NIRLAKE | IS_PLANNED | NEED_PLANS | NEED_MEAT, {1004, 843}, 0},
    {IS_BELL | IS_LOIRE | IS_LOIRE2 | IS_FREEDOM | IS_FREEDOM2 | IS_LITZ | IS_BURNT | IS_NIRLAKE | IS_SUNCOAST |
     IS_LATER | IS_LATER2 | IS_YUNKOU, kFull, NEED_HUMANS, {}, 0},
    {IS_LATER, kGrow, 0, {kMermaids}, 0}, {IS_LATER, kGrow, IS_FREEDOM, {}, 0},
    {IS_LATER2, kGrow, IS_FREEDOM, {kMermaids}, 0}, {IS_LATER2, kGrow, IS_FREEDOM2, {}, 0},
    {IS_YUNKOU, kGrow, IS_RESCUED, {}, 0},
    {IS_BIRD, kAny, IS_FREEDOM, {843}, 0},
    {IS_FAMILY, kAny, NEED_FLOWER, {136, 968}, 0},      /* to and fro between the nomads and Yunkou */
    {NEED_PORTRAIT, kAny, NEED_BELL | NEED_WHISTLE, {kNorfest}, kPortrait},
    {NEED_TIN, kAny, 0, {942}, kTinSheet},
    {NEED_SARDINES, kAny, NEED_TIN, {910}, kSardines},
    {NEED_WINE, kAny, IS_LOIRE, {190}, kWine},
    {NEED_CLOTHES, kAny, IS_LOIRE, {190}, kClothes},
    {NEED_PAINTING, kAny, IS_LOIRE, {190}, kPainting},
    {NEED_PLANS, kAny, IS_PLANNED, {942}, kPlans},
    {NEED_MEAT, kAny, 0, {1004}, kMeat},
    {NEED_LETTERS, kAny, IS_BURNT, {942}, kLetters},
    {NEED_CRYSTAL, kAny, 0, {144}, kCaravanCrystal},
};

/* What becomes true with this. at: can Ark get to a door (and do something
 * there)? shuffled: is it an item of the seed? gate: what shuts the door (GateOf). */
template <class At, class Shuffled, class Gate> Need Facts(Need have, int towns, At at, Shuffled shuffled, Gate gate)
{
    const Need before = have;
    auto there = [&](int door) { return !door || (!(gate(door) & ~have) && at(door)); };
    for (bool more = true; more;) {
        more = false;
        for (const Fact &f : kFact) {
            if (!(f.towns >> towns & 1) || !(f.is & ~have) || (f.need & ~have) || (f.item && shuffled(f.item)) ||
                !std::all_of(std::begin(f.doors), std::end(f.doors), there))
                continue;
            have |= f.is;
            more = true;
        }
    }
    return have & ~before;
}

int Towns(const TerraRandoSettings &s);
bool Shuffled(const TerraRandoSettings &s, int item);
std::vector<int> TownItems(const TerraRandoSettings &s);
Need NeedBit(int item);
Need GateOf(int door);

/* Where Ark gets with what he has; remembered, many tries ask the same. */
struct Seen { bool below; std::set<int> doors; };
class Map {
public:
    Map(const Setup &su) : start_(su.Above() ? Outside(*su.start) : -1), portal_(su.portal) {}
    const Seen &With(const Way &way)
    {
        const auto at = seen_.find(way.Key());
        if (at != seen_.end())
            return at->second;
        Seen &s = seen_[way.Key()];
        s.below = Travel(start_, portal_, way, &in_);
        for (const auto &door : g_world.door_tiles)
            if (ReachDoor(in_, door.first))
                s.doors.insert(door.first);
        return s;
    }
private:
    int start_, portal_;
    std::vector<char> in_;
    std::map<unsigned, Seen> seen_;
};

/* What Ark has: the NEED_ bits and how he gets around. */
struct Bag {
    Need have = 0;
    unsigned up = 0;
    bool ship = false, portal = false, box = false, spear = false;
    bool airfields_wait = false;    /* "airfields_need_plans" */
    bool jetty = false;             /* "greenland_jetty" */
    void Add(int item)
    {
        have |= NeedBit(item);
        if (item > kOurs && item <= kOurs + 5)
            up |= 1u << (item - kOurs);
        ship |= item == kShip;
        portal |= item == kPortal;
        box |= item == kBox;
        spear |= item == kCrySpear;
    }
    Way Moves() const
    {
        return {up, ship, portal, (have & NEED_HUMANS) != 0,
                (have & NEED_PLANE) && (!airfields_wait || (have & NEED_PLANS)),
                (have & NEED_HUMANS) && (have & NEED_LOGS) == NEED_LOGS, (have & NEED_PLANTS) != 0,
                (have & NEED_BIRDS) && (have & NEED_WIND), jetty};
    }
};

bool Open(const Place &p, const Bag &bag, const Seen &seen);
Bag Beginning(const Setup &su);
int FreePlaces(const std::vector<Place> &places, const Setup &su);
Need KeysAtHome(const TerraRandoSettings &s, const Bag &bag, const Seen &seen);

/* ---- terra_rando_fill.cpp ------------------------------------------------ */

bool Fits(const Place &p, int item);
void Cheapen(std::vector<Place> *places, const TerraRandoSettings &s);
bool Fill(std::vector<Place> *places, Setup *setup, Map *map, const std::string &key);

/* ---- terra_rando_play.cpp ------------------------------------------------ */

bool Winnable(const std::vector<Place> &places, const Setup &su, Map *map);
void SetLevels(Setup *su, const std::string &key, bool played);

/* ---- terra_rando_text.cpp ------------------------------------------------ */

std::string SeedText(const std::vector<Place> &places, const std::vector<Slot> &slots,
                     const Setup &su, const std::string &seed);
std::string SpoilerText(const std::vector<Place> &places, const Setup &su, const std::string &seed);
bool SaveText(const char *path, const std::string &text);

} // namespace rando

#endif
