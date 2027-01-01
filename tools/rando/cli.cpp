/*
 * The seed generator of the game (src/terra_rando*.cpp) as a command line
 * tool, for tests and for making seeds outside of the game.
 *
 *   terra_rando ROM --seed NAME [--set NAME=VALUE ...] [--out seed.txt]
 *                   [--spoiler spoiler.txt]
 *   terra_rando ROM --code CODE [--out ...]  the seed and the settings of a code
 *   terra_rando ROM --many N [--set ...]     seeds 1..N to stdout, for verify.py
 *   terra_rando ROM --test-codes N           N random settings to codes and back
 *   terra_rando ROM --list-starts | --list-settings | --continents FILE
 *
 * Build: cmake --build <build> --target terra_rando
 */

#include "terra_rando.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static std::map<int, std::string> s_names;

static const char *MapName(int map)
{
    auto it = s_names.find(map);
    return it == s_names.end() ? "" : it->second.c_str();
}

static void LoadNames(const char *path)
{
    FILE *f = std::fopen(path, "r");
    char line[256];
    while (f && std::fgets(line, sizeof line, f)) {
        line[std::strcspn(line, "\r\n")] = 0;
        char *tab = std::strchr(line, '\t');
        if (line[0] != '#' && tab)
            s_names[std::atoi(line)] = tab + 1;
    }
    if (f)
        std::fclose(f);
}

static std::vector<uint8_t> Read(const char *path)
{
    std::vector<uint8_t> data;
    FILE *f = std::fopen(path, "rb");
    if (!f)
        return data;
    uint8_t buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;)
        data.insert(data.end(), buf, buf + n);
    std::fclose(f);
    return data;
}

static int Fail(const std::string &why)
{
    std::fprintf(stderr, "terra_rando: %s\n", why.c_str());
    return 1;
}

/* Everything about a seed must survive the way through its code, and no slip of the
 * finger may give another seed. */
static int TestCodes(int count)
{
    uint64_t state = 1;
    auto next = [&](int n) {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return (int)((state >> 33) % (uint64_t)n);
    };
    size_t longest = 0, slips = 0, missed = 0, wrong = 0;
    for (int n = 0; n < count; n++) {
        TerraRandoSettings s, back;
        TerraRandoDefaults(&s);
        for (int i = 0; i < TerraRandoSettingCount(); i++) {
            const char *const name = TerraRandoSettingName(i);
            for (const char *v : {"yes", "no", "off", "single", "original", "random", "match"})
                if (next(3) == 0)
                    TerraRandoSettingSet(&s, name, v);
            if (next(2))
                TerraRandoSettingSet(&s, name, std::to_string(next(next(2) ? 6 : 8000)).c_str());
        }
        if (next(2))
            TerraRandoSettingSet(&s, "random_start", TerraRandoStartId(next(TerraRandoStartCount())));
        std::string list;
        for (int k = next(3) ? 0 : next(next(2) ? 8 : 400); k > 0; k--) {
            const TerraPlaceName &p = kPlaceName[TerraPlaceHead(next(kPlaceNames))];
            char one[24];
            std::snprintf(one, sizeof one, "%s%c%X", list.empty() ? "" : ",", p.kind, (unsigned)p.key);
            list += one;
        }
        TerraRandoSettingSet(&s, "excluded_checks", list.empty() ? "none" : list.c_str());
        char number[TERRA_NUMBER_SIZE], seed[TERRA_NUMBER_SIZE] = "", code[TERRA_CODE_SIZE];
        TerraRandoNumber(("test" + std::to_string(n)).c_str(), number);
        int version;
        if (!TerraRandoCode(&s, number, code))
            return Fail("no code for test " + std::to_string(n));
        longest = std::max(longest, std::strlen(code));
        TerraRandoNormalize(&s);
        if (TerraRandoCodeRead(code, &back, seed, &version) != TERRA_CODE_OK || std::strcmp(number, seed) != 0 ||
            TerraRandoSeedId(&s, number) != TerraRandoSeedId(&back, seed))
            return Fail(std::string("comes back as something else: ") + code);
        for (int i = 0; i < TerraRandoSettingCount(); i++) {
            static char a[TERRA_RANDO_VALUE], b[TERRA_RANDO_VALUE];
            TerraRandoSettingGet(&s, i, a, sizeof a);
            TerraRandoSettingGet(&back, i, b, sizeof b);
            if (std::strcmp(a, b) != 0)
                return Fail(std::string(TerraRandoSettingName(i)) + " is another in " + code);
        }
        std::string low = code;                 /* as somebody types it */
        for (char &c : low)
            c = c == '-' ? ' ' : c == '0' ? 'o' : c == '1' ? 'l' : (char)std::tolower((unsigned char)c);
        if (TerraRandoCodeRead(low.c_str(), &back, seed, &version) != TERRA_CODE_OK || std::strcmp(number, seed) != 0)
            return Fail("not read: " + low);
        for (int k = 0; k < 20; k++) {
            std::string bad = code;
            const size_t at = 3 + (size_t)next((int)bad.size() - 3);
            if (bad[at] == '-')
                continue;
            if (next(4) == 0)
                bad.erase(at);
            else
                bad[at] = bad[at] == '7' ? '8' : '7';
            slips++;
            const int got = TerraRandoCodeRead(bad.c_str(), &back, seed, &version);
            missed += got != TERRA_CODE_BAD;
            wrong += got == TERRA_CODE_OK;
        }
    }
    std::printf("%d codes there and back, the longest has %d characters; of %d slips %d got past the check, %d of them gave a seed\n",
                count, (int)longest, (int)slips, (int)missed, (int)wrong);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return Fail("usage: terra_rando ROM --seed NAME | --many N | --list-starts | ...");
    LoadNames(TERRA_MAP_NAMES);
    const std::vector<uint8_t> rom = Read(argv[1]);
    if (!TerraRandoInit(rom.data(), rom.size(), MapName))
        return Fail("not the EU ROM");
    TerraRandoSettings settings;
    TerraRandoDefaults(&settings);
    std::string seed = "1", out = "seed.txt", spoiler = "spoiler.txt";
    int many = 0;
    for (int i = 2; i < argc; i++) {
        const std::string a = argv[i];
        const char *v = i + 1 < argc ? argv[i + 1] : "";
        if (a == "--list-starts") {
            for (int k = 0; k < TerraRandoStartCount(); k++)
                std::printf("%6s  %s\n", TerraRandoStartId(k), TerraRandoStartLabel(k));
            return 0;
        } else if (a == "--list-settings") {
            for (int k = 0; k < TerraRandoSettingCount(); k++) {
                static char value[TERRA_RANDO_VALUE];
                TerraRandoSettingGet(&settings, k, value, sizeof value);
                std::printf("%s = %s\n", TerraRandoSettingName(k), value);
            }
            return 0;
        } else if (a == "--continents") {
            std::vector<uint8_t> mask(0x10000);
            TerraRandoContinents(mask.data());
            FILE *f = std::fopen(v, "wb");
            return f && std::fwrite(mask.data(), 1, mask.size(), f) == mask.size() && !std::fclose(f)
                       ? 0 : Fail("cannot write the file");
        } else if (a == "--set") {
            const std::string pair = v;
            const size_t eq = pair.find('=');
            if (eq == std::string::npos ||
                !TerraRandoSettingSet(&settings, pair.substr(0, eq).c_str(), pair.substr(eq + 1).c_str()))
                return Fail("bad setting " + pair);
        } else if (a == "--test-codes") {
            return TestCodes(std::atoi(v));
        } else if (a == "--code") {
            char number[TERRA_NUMBER_SIZE];
            int version = 0;
            const int got = TerraRandoCodeRead(v, &settings, number, &version);
            if (got != TERRA_CODE_OK)
                return Fail(got == TERRA_CODE_VERSION ? "a code of version " + std::to_string(version) : "no such code");
            seed = number;
        } else if (a == "--seed") {
            seed = v;
        } else if (a == "--out") {
            out = v;
        } else if (a == "--spoiler") {
            spoiler = v;
        } else if (a == "--many") {
            many = std::atoi(v);
        } else {
            return Fail("unknown option " + a);
        }
        i++;
    }
    char error[128];
    for (int n = 1; n <= (many ? many : 1); n++) {
        if (many)
            seed = std::to_string(n);
        if (!TerraRandoGenerate(&settings, seed.c_str(), out.c_str(), spoiler.c_str(), error, sizeof error))
            return Fail("seed " + seed + ": " + error);
        if (many) {
            const std::vector<uint8_t> text = Read(out.c_str());
            std::fwrite(text.data(), 1, text.size(), stdout);
        }
    }
    char code[TERRA_CODE_SIZE];
    if (!many && TerraRandoCode(&settings, seed.c_str(), code))
        std::printf("%s\n", code);
    if (!many)
        std::printf("seed %s (%08X) -> %s\n", seed.c_str(), TerraRandoSeedId(&settings, seed.c_str()), out.c_str());
    return 0;
}
