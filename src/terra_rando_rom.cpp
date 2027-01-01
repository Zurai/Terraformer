/* Seed generator: the tables of the ROM, see terra_rando_internal.h. */

#include "terra_rando_internal.h"

#include <cstdarg>
#include <cstdio>

namespace rando {

std::vector<uint8_t> g_rom;
const char *(*g_map_name)(int);

std::string Format(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return buf;
}

/* ---- random numbers ------------------------------------------------------
 * Our own, because the ones of <random> differ between compilers. */

uint64_t Hash(const std::string &text)   /* FNV-1a */
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (unsigned char c : text)
        h = (h ^ c) * 0x100000001B3ull;
    return h;
}

/* ---- names --------------------------------------------------------------- */

static std::string DecodeText(int addr, int depth = 0)
{
    std::string out;
    for (int i = 0; i < 60; i++) {
        const int c = B(addr++);
        if (c == 0xD4 || c == 0)
            break;
        if (c == 0xC9) {
            addr++;
        } else if ((c == 0xE5 || c == 0xE6) && depth == 0) {
            out += DecodeText(0xD20000 | W((c == 0xE5 ? 0xD2C793 : 0xD2D2BB) + 2 * B(addr++)), 1);
        } else if (c >= 0xC0) {
            addr++;
        } else if (c == 0x20) {
            out += ' ';
        } else if (c == 0x6D) {
            out += '!';
        } else if (c == 0x6E) {
            out += ',';
        } else if (c == 0x76) {
            out += '\'';
        } else if (c == 0x7C) {
            out += '-';
        } else if (c == 0x7F) {
            out += '.';
        } else if (c >= 0x63 && c <= 0x6C) {
            out += (char)('0' + c - 0x63);
        } else if (c + 32 < 0x7F) {
            out += (char)(c + 32);
        }
    }
    return out;
}

std::string ItemName(int item)
{
    if (item == kPortal)
        return "Portal";
    if (item == kBox)
        return "Box";
    if (item == kShip)
        return "Ship";
    if (item == kPlane)
        return "Airplane";
    if (item == kTimeBombs)
        return "7 Time Bombs";
    if (item == kLogs4 || item == kLogs5)
        return item == kLogs4 ? "4 Logs" : "5 Logs";
    if (item == kMagirock)
        return "Magirock";
    if (item == kAnyWeapon)
        return "Progressive Weapon";
    if (item == kAnyArmor)
        return "Progressive Armor";
    if (item > kOurs && item <= kOurs + 7)
        return kContinentName[item - kOurs];
    if (item > kRevival && item <= kRevival + 5)
        return kRevived[item - kRevival];
    if (item & kGems)
        return Format("%X Gems", item & 0x7FFF);
    std::string name;   /* runs of spaces collapsed, trimmed */
    for (char c : DecodeText(0xD20000 | W(0xD281A4 + 2 * item)))
        if (c != ' ' || (!name.empty() && name.back() != ' '))
            name += c;
    while (!name.empty() && name.back() == ' ')
        name.pop_back();
    return name.empty() ? Format("item $%02X", item) : name;
}

std::string MapName(int map)
{
    const char *name = g_map_name ? g_map_name(map) : "";
    return name && name[0] ? name : Format("Map %d", map);
}

/* ---- tables of the ROM --------------------------------------------------- */

std::vector<Chest> Chests()
{
    const int table = 0x99D859, empty = 0xE105;
    int first = 0xFFFF;
    for (int i = 0; i < 0x400; i++)
        if (W(table + 2 * i) >= 0x8000)
            first = std::min(first, W(table + 2 * i));
    std::vector<Chest> out;
    for (int m = 0; m < (first - (table & 0xFFFF)) / 2; m++) {
        const int list = W(table + 2 * m);
        if (list == empty)
            continue;
        int a = 0x990000 | list;
        for (int i = 0; i < 64 && B(a) != 0xFF; i++) {
            Chest c = {m, B(a), B(a + 1), B(a + 2), 0, 0};
            const int cond = c.type & 0xC0 ? 2 : 0;
            const int size = c.type & 0x80 ? 9 : c.type & 0x40 ? 11 : 7;
            c.item = W(a + 3 + cond);
            c.flag = W(a + size - 2);
            if (m == kGumin && !c.flag) {
                c.flag = kLogChest + i;
                c.item = i ? kLogs5 : kLogs4;
            }
            out.push_back(c);
            a += size;
        }
    }
    return out;
}

std::vector<Exit> Exits(int map, int most)
{
    std::vector<Exit> out;
    const int list = W(0x818000 + 2 * map);
    if (list < 0x8000)
        return out;
    int a = 0x810000 | list;
    for (int i = 0; i < most && B(a) != 0xFF; i++, a += 12) {
        Exit e = {B(a), B(a + 1), B(a + 2), B(a + 3), W(a + 4), B(a + 6), B(a + 7),
                  W(a + 8), W(a + 10), -1, false, a};
        if (e.dest < 0x8000) {
            out.push_back(e);
            continue;
        }
        int c = 0x810000 | e.dest;
        e.inverse = (e.dir & 0x80) != 0;
        for (int k = 0; k < 32 && W(c) != 0xFFFF; k++, c += 10) {
            e.flag = W(c);
            e.dest = W(c + 2);
            e.dir = B(c + 4);
            e.b490 = B(c + 5);
            e.ax = W(c + 6);
            e.ay = W(c + 8);
            e.at = c;
            out.push_back(e);
            if (e.flag == 0)
                break;
        }
    }
    return out;
}

std::vector<Rock> Rocks(bool twice)
{
    std::vector<Rock> out;
    std::set<int> have;
    for (int m = 0; m < kExitMaps; m++) {
        for (int table : {0x828000, 0x838000}) {
            const int ptr = W(table + 2 * m);
            if (!ptr)
                continue;
            std::set<int> seen;
            std::vector<int> work = {(table & 0xFF0000) | (ptr + 2)};
            for (size_t i = 0; i < work.size(); i++) {
                int a = work[i];
                if (!seen.insert(a).second)
                    continue;
                for (;;) {
                    const int t = B(a);
                    if (t == 0xFA) {            /* other objects if flags are set */
                        int n = 2;
                        while (n < 32 && (W(a - 1 + n) & 0x7000))
                            n += 2;
                        work.push_back((a & 0xFF0000) | W(a + 1 + n));
                        a += 3 + n;
                    } else if (t == 0xFE || t == 0xFB) {
                        a += 5;
                    } else if (t == 0xFD || t < 0x80) {
                        const int script = W(a + 4) | B(a + 6) << 16, n = B(a + 3);
                        if (script == 0x84DD38 && (have.insert(n).second || twice))
                            out.push_back({n, m, B(a + 1), B(a + 2)});
                        /* An actor with these bits brings six bytes more ($C0:F564). */
                        a += t == 0xFD ? 7 : (n & 0xC0) == 0xC0 ? 16 : 10;
                    } else if (t == 0xFC) {     /* before an object: it goes to the front */
                        a++;
                    } else {                    /* $FF: end */
                        break;
                    }
                }
            }
        }
    }
    return out;
}

/* "shopsanity": the lists of wares, see ListFact. */
const ListFact kList[] = {
    {0xD04D, kCrysta, 0, false}, {0xD062, kCrysta, NEED_THREAD, false},   /* terra_quest.c */
    {0xD2BF, kCrysta, 0, false},
    {0xD077, kLumina, 0, false}, {0xD084, kLumina, NEED_LEAVES | NEED_DEWDROP | NEED_PLANTS, false},
    {0xD0AE, 78, 0, false}, {0xD09D, 76, NEED_BIRDS, false}, {0xD2D1, 78, 0, false},    /* Sanctuar */
    {0xD0BB, 83, 0, false}, {0xD2DE, 83, 0, false},         /* Safarium */
    {0xD0CC, 909, 0, false}, {0xD2F3, 909, 0, false},       /* Indus */
    {0xD0E1, kLouran, 0, false},
    {0xD0F6, 144, 0, false}, {0xD103, 144, 0, false},       /* caravan */
    {0xD114, 121, NEED_HUMANS, false},                      /* Lhasa */
    {0xD125, 190, 0, false}, {0xD136, 190, 0, false}, {0xD304, 190, 0, false},          /* Loire */
    {0xD147, 190, IS_LOIRE, true}, {0xD15C, 190, IS_LOIRE, true}, {0xD31D, 190, IS_LOIRE, true},
    {0xD175, 190, IS_LOIRE2, true}, {0xD182, 190, IS_LOIRE2, true}, {0xD34A, 190, IS_LOIRE2, true},
    {0xD18F, 190, IS_LOIRE2, true},
    {0xD2C8, 727, 0, false},                                /* the mage south of Lumina */
    {0xD19C, 843, 0, false}, {0xD1B1, 843, 0, false}, {0xD377, 843, 0, false},          /* Freedom */
    {0xD390, 843, IS_LATER, true}, {0xD1CA, 843, IS_FREEDOM, true}, {0xD1D7, 843, IS_FREEDOM, true},
    {0xD3AD, 843, IS_FREEDOM, true}, {0xD3D2, 843, IS_LATER2, true}, {0xD1E4, 843, IS_FREEDOM2, true},
    {0xD1F5, 843, IS_FREEDOM2, true}, {0xD434, 843, IS_FREEDOM2, true},
    {0xD206, 910, 0, false}, {0xD217, 910, IS_LITZ, true},        /* Litz */
    {0xD262, 942, IS_NIRLAKE, true}, {0xD22C, 956, 0, false},        /* Nirlake, Liotto */
    {0xD249, 968, 0, false}, {0xD471, 968, 0, false}, {0xD4AA, 968, IS_YUNKOU, true},           /* Yunkou */
    {0xD2A2, 1004, 0, false}, {0xD26F, 1004, 0, false}, {0xD278, 1004, IS_SUNCOAST, true}, {0xD3FB, 1004, IS_SUNCOAST, true},
    {0xD28D, 1036, 0, false},                               /* Mosque */
};

std::vector<Slot> Slots()
{
    std::vector<Slot> out;
    std::set<int> magic;
    for (int a = 0x99CE26; W(a) < 0x8000; a += 9)
        if (B(a + 8) == 3)
            magic.insert(W(a + 4));
    int a = 0x99D04D;
    for (size_t k = 0; k < std::size(kList); k++, a++) {
        const ListFact *list = std::find_if(std::begin(kList), std::end(kList),
                                            [&](const ListFact &l) { return l.at == (a & 0xFFFF); });
        if (list == std::end(kList))
            return {};
        for (; B(a) != 0xFF; a += 4) {
            const Ware w = {a, B(a), W(a + 1), B(a + 3)};
            out.push_back({(int)out.size() + 1, w, list, magic.count(list->at) != 0, false, w});
        }
    }
    return out;
}

namespace {

/* Everything the maps have standing around: script, map and tile. Some have no tile:
 * -1, or where their script waits for Ark (COP 0C 7F and a box of tiles). */
struct Actor { int script, map, x, y; };

} // namespace

/* Reads the lists of objects of all maps, the format is in tools/re/script.py. */
static std::vector<Actor> Actors()
{
    std::vector<Actor> out;
    for (int m = 0; m < kExitMaps; m++)
        for (int table : {0x828000, 0x838000}) {
            const int ptr = W(table + 2 * m);
            if (!ptr)
                continue;
            std::set<int> seen;
            std::vector<int> work = {(table & 0xFF0000) | (ptr + 2)};
            for (size_t i = 0; i < work.size(); i++) {
                int a = work[i];
                if (!seen.insert(a).second)
                    continue;
                for (int step = 0; step < 400; step++) {    /* as in Rocks() */
                    const int t = B(a);
                    if (t == 0xFA) {
                        int n = 2;
                        while (n < 32 && (W(a - 1 + n) & 0x7000))
                            n += 2;
                        work.push_back((a & 0xFF0000) | W(a + 1 + n));
                        a += 3 + n;
                    } else if (t == 0xFE || t == 0xFB) {
                        if (t == 0xFE && B(a + 4) >= 0x80) {
                            const int script = (W(a + 2) | B(a + 4) << 16) | 0xC00000;
                            Actor actor = {script, m, -1, -1};
                            for (int i = script; i < script + 0x18; i++)
                                if (B(i) == 0x02 && B(i + 1) == 0x0C && B(i + 2) == 0x7F) {
                                    actor.x = B(i + 3);
                                    actor.y = B(i + 4);
                                    break;
                                }
                            out.push_back(actor);
                        }
                        a += 5;
                    } else if (t == 0xFD || t < 0x80) {
                        out.push_back({(W(a + 4) | B(a + 6) << 16) | 0xC00000, m, B(a + 1), B(a + 2)});
                        a += t == 0xFD ? 7 : (B(a + 3) & 0xC0) == 0xC0 ? 16 : 10;
                    } else if (t == 0xFC) {
                        a++;
                    } else {
                        break;
                    }
                }
            }
        }
    return out;
}

} // namespace rando

using namespace rando;

extern "C" bool TerraRandoRoomOf(char kind, int key, int n, int *map, int *x, int *y)
{
    struct Room { int map, x, y; };
    static std::map<std::pair<char, int>, std::vector<Room>> rooms;
    if (rooms.empty() && !g_rom.empty()) {
        for (const Chest &c : Chests())
            if (c.flag)
                rooms[{'c', c.flag}].push_back({c.map, c.x, c.y});
        for (const Rock &r : Rocks(true))
            rooms[{'r', r.n}].push_back({r.map, r.x, r.y});
        for (const auto &c : kSealedChest)
            rooms[{'c', c.flag}].push_back({kSealedRoom, c.x, c.y});
        /* where the scenes at the top begin */
        const Room top[] = {{261, 31, 20}, {268, 24, 15}, {275, 23, 9}, {282, 23, 33}, {291, 8, 12}};
        for (int t = 1; t <= 5; t++)
            rooms[{'t', t}].push_back(top[t - 1]);
        /* the bosses, see terra_revive.h, and the wind */
        const Room deed[] = {{320, 8, 4}, {333, 15, 24}, {81, 8, 6}, {368, 7, 8}, {395, 8, 4}};
        for (int e = 1; e <= 5; e++)
            rooms[{'e', e}].push_back(deed[e - 1]);
        rooms[{'r', 0x5E}].push_back({189, -1, -1});     /* the castle as the eating contest */
        for (const Slot &s : Slots())
            for (int a = 0x99CE26; W(a) < 0x8000; a += 9)
                if (W(a + 4) == s.list->at)
                    rooms[{'s', s.n}].push_back({W(a), B(a + 6), B(a + 7)});
        /* A gift is in the script of the one who gives it: the last that begins before it. */
        std::vector<Actor> actors = Actors();
        std::stable_sort(actors.begin(), actors.end(), [](const Actor &a, const Actor &b) { return a.script < b.script; });
        for (int i = 0; i < kPlaceNames; i++) {
            const TerraPlaceName &p = kPlaceName[i];
            if (p.kind != 'g')
                continue;
            auto last = std::upper_bound(actors.begin(), actors.end(), p.key,
                                         [](int site, const Actor &a) { return site < a.script; });
            if (last == actors.begin() || p.key - (last - 1)->script > 0x200)
                continue;
            for (const int script = (last - 1)->script; last != actors.begin() && (last - 1)->script == script; --last)
                rooms[{'g', p.key}].push_back({(last - 1)->map, (last - 1)->x, (last - 1)->y});
        }
    }
    const auto at = rooms.find({kind, key});
    if (at == rooms.end() || n < 0 || n >= (int)at->second.size())
        return false;
    const Room &room = at->second[n];
    *map = room.map;
    *x = room.x;
    *y = room.y;
    return true;
}

extern "C" int TerraRandoExits(int map, TerraRandoExit *out, int max)
{
    if (g_rom.empty() || map < 0 || map >= kExitMaps)
        return 0;
    int n = 0, door = -1;
    const Exit *was = nullptr;
    const std::vector<Exit> all = Exits(map);
    for (const Exit &e : all) {
        /* the next one of the same door, or another */
        if (!was || e.flag < 0 || was->flag <= 0 || e.x != was->x || e.y != was->y || e.w != was->w || e.h != was->h)
            door++;
        was = &e;
        if (n < max)
            out[n] = {door, e.x, e.y, e.w, e.h, e.dest, e.ax, e.ay, e.flag, e.inverse, (uint32_t)e.at};
        n++;
    }
    return n;
}

extern "C" int TerraRandoRockIn(int map)
{
    static std::map<int, int> rock;
    if (rock.empty() && !g_rom.empty())
        for (const Rock &r : Rocks(true))
            rock.emplace(r.map, r.n);
    const auto at = rock.find(map);
    return at == rock.end() ? -1 : at->second;
}
