/* The settings of the randomizer and the codes of seeds (src/terra_rando.h), as far as
 * they work without a ROM: TerraRandoInit is never called here. */

#include "terra_rando.h"

#include <cstring>
#include <string>

#include "check.h"

static std::string Get(const TerraRandoSettings &s, const char *name)
{
    static char value[TERRA_RANDO_VALUE];
    for (int i = 0; i < TerraRandoSettingCount(); i++)
        if (std::strcmp(TerraRandoSettingName(i), name) == 0) {
            TerraRandoSettingGet(&s, i, value, sizeof value);
            return value;
        }
    return "no such setting";
}

/* What a setting says of itself can be read again: randomizer.ini depends on it. */
static void AllSettings()
{
    TerraRandoSettings s;
    TerraRandoDefaults(&s);
    CHECK(TerraRandoSettingCount() > 20);
    for (int i = 0; i < TerraRandoSettingCount(); i++) {
        static char value[TERRA_RANDO_VALUE], again[TERRA_RANDO_VALUE];
        TerraRandoSettingGet(&s, i, value, sizeof value);
        CHECK(TerraRandoSettingSet(&s, TerraRandoSettingName(i), value));
        TerraRandoSettingGet(&s, i, again, sizeof again);
        CHECK(std::strcmp(value, again) == 0);
    }
    CHECK(!TerraRandoSettingSet(&s, "no_such_setting", "yes"));
    CHECK(!TerraRandoSettingSet(&s, "start_gems", "8000"));
    CHECK(!TerraRandoSettingSet(&s, "shuffle_world", "perhaps"));
    CHECK(Get(s, "start_gems") == "0");
}

/* randomizer.ini is read before the ROM. A start chosen there was lost that way once. */
static void StartBeforeRom()
{
    TerraRandoSettings s;
    TerraRandoDefaults(&s);
    CHECK(TerraRandoSettingSet(&s, "random_start", "o190"));
    CHECK(Get(s, "random_start") == "o190");
    CHECK(TerraRandoSettingSet(&s, "random_start", "190"));
    CHECK(Get(s, "random_start") == "190");
    CHECK(!TerraRandoSettingSet(&s, "random_start", "o"));
    CHECK(!TerraRandoSettingSet(&s, "random_start", "19x"));
    CHECK(!TerraRandoSettingSet(&s, "random_start", ""));
    CHECK(Get(s, "random_start") == "190");
}

static void Codes()
{
    TerraRandoSettings s, got;
    char number[TERRA_NUMBER_SIZE], same[TERRA_NUMBER_SIZE], read[TERRA_NUMBER_SIZE], code[TERRA_CODE_SIZE];
    TerraRandoDefaults(&s);
    TerraRandoNumber("a name", number);
    TerraRandoNumber(number, same);
    CHECK(number[0] && std::strcmp(number, same) == 0);

    CHECK(TerraRandoSettingSet(&s, "start_gems", "1234"));
    CHECK(TerraRandoCode(&s, number, code));
    int version = 0;
    CHECK(TerraRandoCodeRead(code, &got, read, &version) == TERRA_CODE_OK);
    CHECK(version == TERRA_RANDO_VERSION);
    CHECK(std::strcmp(read, number) == 0);
    CHECK(Get(got, "start_gems") == "1234");

    /* Typed by hand: small letters, no dashes. */
    std::string typed;
    for (const char *c = code; *c; c++)
        if (*c != '-')
            typed += (char)(*c >= 'A' && *c <= 'Z' ? *c - 'A' + 'a' : *c);
    CHECK(TerraRandoCodeRead(typed.c_str(), &got, read, &version) == TERRA_CODE_OK);

    /* One wrong character is noticed, wherever it is. */
    for (size_t i = 3; code[i]; i++) {
        if (code[i] == '-')
            continue;
        std::string wrong = code;
        wrong[i] = wrong[i] == '7' ? '8' : '7';
        CHECK(TerraRandoCodeRead(wrong.c_str(), &got, read, &version) != TERRA_CODE_OK);
    }
    CHECK(TerraRandoCodeRead("", &got, read, &version) == TERRA_CODE_BAD);
    CHECK(TerraRandoCodeRead("TF-", &got, read, &version) == TERRA_CODE_BAD);
    CHECK(!TerraRandoCode(&s, "not a number", code) && !code[0]);
}

int main()
{
    AllSettings();
    StartBeforeRom();
    Codes();
    return CHECK_RESULT();
}
