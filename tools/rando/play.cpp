/*
 * Plays seeds by what the location tracker says (TerraRandoChecks): takes
 * every place that is open, then looks again with what it found there, until
 * nothing is left. Every important item and the way to the airship must come
 * into reach. Beside verify.py, which knows nothing of the tracker.
 *
 * Usage: terra_play ROM COUNT [SETTING VALUE]...     cmake --build <build> --target terra_play
 * Writes play.seed and play-spoiler.txt into the current folder.
 */

#include "terra_rando.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

static std::set<int> s_has, s_flags;
static std::set<int> s_placed;
static bool Shuffled(int item) { return s_placed.count(item) != 0; }
static int s_weapons;           /* progressive ones; the third is the RocSpear */
static bool Has(int item) { return s_has.count(item) != 0 || (item == 0x83 && s_weapons >= 3); }
static bool Flag(int flag) { return s_flags.count(flag) != 0; }

static const std::set<int> kKeys = {0x33, 0x35, 0x36, 0x3E, 0x3F, 0x43, 0x48, 0x49, 0x4A, 0x4B, 0x4C,
                                    0x7C, 0x7D, 0x7E, 0x81, 0x32, 0xBF, 0x83, 0x37, 0x38, 0x39, 0x3A};

/* What a seed must let Ark find; not the gear, the gems and the Magirocks. */
static bool Important(int item)
{
    return kKeys.count(item) || (item > 0x4000 && item < 0x4040 && (item < 0x4020 || item > 0x4022));
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return std::fprintf(stderr, "usage: terra_play ROM COUNT [SETTING VALUE]...\n"), 2;
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<uint8_t> rom((std::istreambuf_iterator<char>(file)), {});
    if (!TerraRandoInit(rom.data(), rom.size(), nullptr))
        return std::fprintf(stderr, "not the ROM this randomizer knows\n"), 2;
    TerraRandoSettings s;
    TerraRandoDefaults(&s);
    for (int i = 3; i + 1 < argc; i += 2)
        if (!TerraRandoSettingSet(&s, argv[i], argv[i + 1]))
            return std::fprintf(stderr, "unknown setting: %s %s\n", argv[i], argv[i + 1]), 2;

    typedef std::pair<char, int> Key;
    const int count = std::atoi(argv[2]);
    int bad = 0;
    long rounds = 0;
    std::map<Key, int> shut;        /* places that never opened -> in how many seeds */
    for (int n = 0; n < count; n++) {
        const std::string name = "play" + std::to_string(n);
        char error[200];
        if (!TerraRandoGenerate(&s, name.c_str(), "play.seed", "play-spoiler.txt", error, sizeof error)) {
            std::printf("%s: %s\n", name.c_str(), error);
            bad++;
            continue;
        }
        s_has.clear();
        s_flags = {0x3D8, 0x3D9};   /* the Ra Tree is empty: Lumina grows */
        s_weapons = 0;
        std::map<Key, int> place;
        std::set<int> &placed = s_placed;
        placed.clear();
        TerraRandoNow now = {Has, Flag, -1, -1, false, false, TERRA_RANDO_TOWNS_QUESTS, Shuffled, true};
        std::ifstream seed("play.seed");
        for (std::string line, word; std::getline(seed, line);) {
            std::istringstream in(line);
            int a = 0, b = 0;
            if (!(in >> word))
                continue;
            in >> std::hex;
            if (word == "chest" || word == "rock" || word == "gift" || word == "event" || word == "tower" ||
                word == "shop") {
                in >> a >> b;
                place[Key(word[0], a)] = b;
                placed.insert(b);
            } else if (word == "have") {
                in >> a;
                s_has.insert(a);
            } else if (word == "town") {
                in >> word;
                now.towns = word == "full" ? TERRA_RANDO_TOWNS_FULL : TERRA_RANDO_TOWNS_VOTE;
            } else if (word == "stars") {
                now.stars = true;
            } else if (word == "skip") {
                in >> word;
                now.open_towers |= word == "towers";
                now.airfields_wait |= word == "airfields";
            } else if (word == "portal") {
                in >> a >> b;
                now.portal = b << 8 | a;
            } else if (word == "start") {
                int v[8] = {};
                for (int &x : v)
                    in >> x;
                if (v[5] == 2)
                    now.start = (v[7] / 16) << 8 | v[6] / 16;
            }
        }
        /* What no item brings comes with the story: life, the plane. */
        for (int item : {0x4001, 0x4002, 0x4003, 0x4004, 0x4005, 0x4006, 0x4007, 0x4010, 0x4011, 0x4012, 0x4013,
                         0x4031, 0x4032, 0x4033, 0x4034, 0x4035, 0x81})
            if (!placed.count(item))
                s_has.insert(item);
        /* A key item that the seed leaves in its own place is no place of the
         * tracker. Ark has it here; when he can get it is for verify.py. */
        for (int item : kKeys)
            if (!placed.count(item) && !(item == 0x83 && placed.count(0x4021)))
                s_has.insert(item);

        if (!placed.count(0x7B))    /* the Speed Shoes, for one crystal in Dragoon Castle */
            s_has.insert(0x7B);

        static TerraRandoCheck all[800];
        std::set<Key> got;
        bool labtower = false;
        int checks = 0;
        for (bool more = true; more; rounds++) {
            more = false;
            checks = TerraRandoChecks(&now, all, 800, &labtower);
            std::vector<int> found;
            for (int i = 0; i < checks; i++) {
                const Key key(all[i].kind, all[i].key);
                if (all[i].state != TERRA_CHECK_OPEN || !place.count(key) || !got.insert(key).second)
                    continue;
                more = true;
                found.push_back(place[key]);
                s_weapons += place[key] == 0x4021;
                if (key.first == 't')
                    s_flags.insert(0xFF + 2 * key.second);
                if (place[key] == 0x4006)
                    s_flags.insert(0x11F);
            }
            s_has.insert(found.begin(), found.end());
        }
        std::set<Key> known;
        for (int i = 0; i < checks; i++) {
            const Key key(all[i].kind, all[i].key);
            known.insert(key);
            if (place.count(key) && all[i].state == TERRA_CHECK_SHUT)
                shut[key]++;
        }
        if (!labtower && s.shuffle_revivals) {
            std::printf("%s: no way to the Labtower\n", name.c_str());
            bad++;
        }
        for (const auto &p : place)
            if (!known.count(p.first) || (Important(p.second) && !got.count(p.first))) {
                std::printf("%s: %X at %c %X %s\n", name.c_str(), p.second, p.first.first, p.first.second,
                            known.count(p.first) ? "out of reach" : "is unknown");
                bad++;
            }
    }
    std::printf("%d seeds, %d errors, %.1f rounds", count, bad, count ? (double)rounds / count : 0.0);
    for (const auto &p : shut)
        std::printf("%s %c%X(%d)", &p == &*shut.begin() ? "; never open:" : "", p.first.first, p.first.second, p.second);
    std::printf("\n");
    return bad != 0;
}
