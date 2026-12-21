/*
 * The seed generator of the game (src/terra_rando.cpp) as a command line
 * tool, for tests and for making seeds outside of the game.
 *
 *   terra_rando ROM --seed NAME [--set NAME=VALUE ...] [--out seed.txt]
 *                   [--spoiler spoiler.txt]
 *   terra_rando ROM --many N [--set ...]     seeds 1..N to stdout, for verify.py
 *   terra_rando ROM --list-starts | --list-settings | --continents FILE
 *
 * Build: cmake --build <build> --target terra_rando
 */

#include "terra_rando.h"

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
    if (!many)
        std::printf("seed %s (%08X) -> %s\n", seed.c_str(), TerraRandoSeedId(&settings, seed.c_str()), out.c_str());
    return 0;
}
