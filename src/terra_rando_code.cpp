/* Seed generator: the code of a seed (terra_rando.h), see terra_rando_internal.h. */

#include "terra_rando_internal.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace rando {

const char kSymbol[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
enum { VERSION_BITS = 8, NUMBER_BITS = 36, START_BITS = 8, GEM_BITS = 13, SHOP_BITS = 10, CHECK_SYMBOLS = 2 };

namespace {

struct Bits {
    std::vector<bool> bit;
    size_t at = 0;              /* reading: behind the end everything is 0 */
    void Put(uint64_t value, int n)
    {
        while (n--)
            bit.push_back(value >> n & 1);
    }
    uint64_t Get(int n)
    {
        uint64_t value = 0;
        for (; n--; at++)
            value = value << 1 | (at < bit.size() && bit[at]);
        return value;
    }
};

} // namespace

/* Of the settings that are neither a switch nor listed here; 0 = none. */
static int *SmallSetting(TerraRandoSettings *s, int i, int *bits, int *last)
{
    *bits = 2;
    *last = 2;
    switch (i) {
    case SET_PRICES: return &s->shop_prices;
    case SET_BOMBS: return &s->time_bombs;
    case SET_SCALE: *last = 3; return &s->scale_enemies;
    }
    *bits = 3;
    *last = 5;
    return i == SET_CONTINENTS ? &s->start_continents : i == SET_STARS ? &s->starstones : nullptr;
}

const char *const kRandomStart[] = {"off", "underworld", "all"};
enum { RANDOM_STARTS = 3 };

/* What can be excluded by itself. */
static std::vector<int> Heads()
{
    std::vector<int> out;
    for (int i = 0; i < kPlaceNames; i++)
        if (TerraPlaceHead(i) == i)
            out.push_back(i);
    return out;
}

/* As a list or one bit for each, whichever is shorter. */
static void PutExcluded(Bits *to, const TerraRandoSettings &s)
{
    const std::vector<int> heads = Heads();
    std::vector<int> out;
    for (size_t k = 0; k < heads.size(); k++)
        if (s.excluded[heads[k]])
            out.push_back((int)k);
    to->Put(!out.empty(), 1);
    if (out.empty())
        return;
    const bool list = SHOP_BITS * (out.size() + 1) < heads.size();
    to->Put(list, 1);
    if (list) {
        to->Put(out.size(), SHOP_BITS);
        for (int k : out)
            to->Put((uint64_t)k, SHOP_BITS);
    } else {
        for (int head : heads)
            to->Put(s.excluded[head], 1);
    }
}

static bool GetExcluded(Bits *from, TerraRandoSettings *s)
{
    const std::vector<int> heads = Heads();
    if (!from->Get(1))
        return true;
    if (from->Get(1)) {
        for (size_t n = from->Get(SHOP_BITS); n--;) {
            const size_t k = from->Get(SHOP_BITS);
            if (k >= heads.size())
                return false;
            Exclude(s, heads[k]);
        }
    } else {
        for (int head : heads)
            if (from->Get(1))
                Exclude(s, head);
    }
    return true;
}

static std::string CheckSymbols(const std::string &symbols)
{
    uint64_t h = Hash(symbols);
    h ^= h >> 32;
    h ^= h >> 16;
    return {kSymbol[h >> 5 & 31], kSymbol[h & 31]};
}

/* A number of a seed as it stands in a code, -1: it is none. */
static int64_t NumberOf(const std::string &seed)
{
    if (seed.empty() || seed.size() > 11 || (seed[0] == '0' && seed.size() > 1) ||
        seed.find_first_not_of("0123456789") != std::string::npos)
        return -1;
    const int64_t n = std::strtoll(seed.c_str(), nullptr, 10);
    return n >> NUMBER_BITS ? -1 : n;
}

/* The symbols alone; "" if something else is in it. */
static std::string Symbols(const std::string &text)
{
    std::string out;
    for (char c : text) {
        if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n')
            continue;
        c = (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
        c = c == 'I' || c == 'L' ? '1' : c == 'O' ? '0' : c;
        if (!c || !std::strchr(kSymbol, c))
            return "";
        out += c;
    }
    return out;
}

} // namespace rando

using namespace rando;

extern "C" void TerraRandoNumber(const char *name, char out[TERRA_NUMBER_SIZE])
{
    int64_t n = NumberOf(name);
    if (n < 0) {
        const uint64_t h = Hash(name);
        n = (int64_t)((h ^ h >> NUMBER_BITS) & ((1ull << NUMBER_BITS) - 1));
    }
    std::snprintf(out, TERRA_NUMBER_SIZE, "%s", std::to_string(n).c_str());
}

extern "C" bool TerraRandoCode(const TerraRandoSettings *settings, const char *seed, char out[TERRA_CODE_SIZE])
{
    TerraRandoSettings s = *settings;
    const int64_t number = NumberOf(seed);
    out[0] = 0;
    if (number < 0)
        return false;
    TerraRandoNormalize(&s);
    Bits bits;
    bits.Put(TERRA_RANDO_VERSION, VERSION_BITS);
    bits.Put((uint64_t)number, NUMBER_BITS);
    for (int i = 0; i < SET_COUNT; i++) {
        int width, last;
        if (const bool *on = SettingSwitch(&s, i)) {
            bits.Put(*on, 1);
        } else if (const int *small = SmallSetting(&s, i, &width, &last)) {
            bits.Put((uint64_t)*small, width);
        } else if (i == SET_GEMS) {
            bits.Put(s.start_gems != 0, 1);
            if (s.start_gems)
                bits.Put((uint64_t)s.start_gems, GEM_BITS);
        } else if (i == SET_EXCLUDED) {
            PutExcluded(&bits, s);
        } else {
            size_t at = 0;
            while (at < RANDOM_STARTS && std::strcmp(kRandomStart[at], s.start) != 0)
                at++;
            if (at == RANDOM_STARTS)
                while (at < RANDOM_STARTS + g_starts.size() && g_starts[at - RANDOM_STARTS].id != s.start)
                    at++;
            if (at == RANDOM_STARTS + g_starts.size() || at >> START_BITS)
                return false;
            bits.Put(at, START_BITS);
        }
    }
    std::string symbols;
    while (bits.at < bits.bit.size())
        symbols += kSymbol[bits.Get(5)];
    symbols += CheckSymbols(symbols);
    std::string text = "TF";
    for (size_t i = 0; i < symbols.size(); i++)
        text += std::string(i % 5 ? "" : "-") + symbols[i];
    if (text.size() >= TERRA_CODE_SIZE)
        return false;
    std::snprintf(out, TERRA_CODE_SIZE, "%s", text.c_str());
    return true;
}

extern "C" int TerraRandoCodeRead(const char *code, TerraRandoSettings *settings, char seed[TERRA_NUMBER_SIZE],
                                  int *version)
{
    std::string symbols = Symbols(code);
    if (symbols.compare(0, 2, "TF") == 0)       /* no code of ours begins so before version 211 */
        symbols.erase(0, 2);
    if (symbols.size() <= CHECK_SYMBOLS + (VERSION_BITS + NUMBER_BITS) / 5)
        return TERRA_CODE_BAD;
    const std::string body = symbols.substr(0, symbols.size() - CHECK_SYMBOLS);
    if (CheckSymbols(body) != symbols.substr(body.size()))
        return TERRA_CODE_BAD;
    Bits bits;
    for (char c : body)
        bits.Put((uint64_t)(std::strchr(kSymbol, c) - kSymbol), 5);
    *version = (int)bits.Get(VERSION_BITS);
    if (*version != TERRA_RANDO_VERSION)
        return TERRA_CODE_VERSION;
    TerraRandoSettings s = TerraRandoSettings();
    const std::string number = Format("%lld", (long long)bits.Get(NUMBER_BITS));
    for (int i = 0; i < SET_COUNT; i++) {
        int width, last;
        if (bool *on = SettingSwitch(&s, i)) {
            *on = bits.Get(1);
        } else if (int *small = SmallSetting(&s, i, &width, &last)) {
            *small = (int)bits.Get(width);
            if (*small > last)
                return TERRA_CODE_BAD;
        } else if (i == SET_GEMS) {
            s.start_gems = bits.Get(1) ? (int)bits.Get(GEM_BITS) : 0;
            if (s.start_gems > 7999)
                return TERRA_CODE_BAD;
        } else if (i == SET_EXCLUDED) {
            if (!GetExcluded(&bits, &s))
                return TERRA_CODE_BAD;
        } else {
            const size_t at = bits.Get(START_BITS);
            if (at >= RANDOM_STARTS + g_starts.size())
                return TERRA_CODE_BAD;
            std::snprintf(s.start, sizeof s.start, "%s",
                          at < RANDOM_STARTS ? kRandomStart[at] : g_starts[at - RANDOM_STARTS].id.c_str());
        }
    }
    /* One game, one code: whatever is written differently was not made here. */
    char again[TERRA_CODE_SIZE];
    if (!TerraRandoCode(&s, number.c_str(), again) || Symbols(again + 2) != symbols)
        return TERRA_CODE_BAD;
    *settings = s;
    std::snprintf(seed, TERRA_NUMBER_SIZE, "%s", number.c_str());
    return TERRA_CODE_OK;
}
