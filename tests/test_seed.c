/* The reader of seed files (src/terra_seed.h).
 *
 *   test_seed              the tests; writes into the current folder
 *   test_seed FILE         reads this seed file and fails if a line of it is not
 *                          understood: for the seeds of a player after a change
 */

#include "terra_seed.h"

#include <stdlib.h>
#include <string.h>

#include "terra_places.h"

#include "check.h"

#define SEED_FILE "test_seed.txt"

/* TERRA_SEED is how a file is named without the game around it. */
static void UseFile(const char *path)
{
    static char env[1100];
    snprintf(env, sizeof env, "TERRA_SEED=%s", path);
    putenv(env);
}

static void Read(const char *text)
{
    FILE *f = fopen(SEED_FILE, "wb");
    if (!f) {
        perror(SEED_FILE);
        exit(2);
    }
    fputs(text, f);
    fclose(f);
    TerraSeedReload();
}

static void Good(void)
{
    uint16 item = 0;
    Read("# seed My seed\r\n"
         "# code TF-12345\r\n"
         "chest 001 4011   # the box\n"
         "  gift  C8C9C8 7C\n"
         "tower 5 8500\n"
         "event 1 4031\n"
         "rock 0A 4020\n"
         "start 102 a0 b0 0 66 2 10 20\n"
         "have 4010\n"
         "stars 5\n"
         "skip crysta\n"
         "town full\n"
         "shop 1 80 1234 2\n"
         "text 88DEE1 Hello # not a comment\n"
         "a_word_of_a_newer_version 1 2 3\n");
    CHECK(TerraSeedActive());
    CHECK(TerraSeedBadLines() == 0);
    CHECK(strcmp(TerraSeedName(), "My seed") == 0);
    CHECK(strcmp(TerraSeedCode(), "TF-12345") == 0);
    CHECK(TerraSeedChestCount() == 1);
    CHECK(TerraSeedChest(1, &item) && item == TERRA_ITEM_BOX);
    CHECK(!TerraSeedChest(2, &item));
    CHECK(TerraSeedGift(0xC8C9C8, &item) && item == 0x7C);
    CHECK(TerraSeedTower(5, &item) && item == 0x8500);
    CHECK(TerraSeedEvent(1, &item) && item == (TERRA_ITEM_REVIVAL | 1));
    CHECK(TerraSeedRock(0x0A, &item) && item == TERRA_ITEM_MAGIROCK);
    CHECK(TerraSeedStart() && TerraSeedStart()->map == 0x102 && TerraSeedStart()->out_y == 0x20);
    CHECK(TerraSeedHas(TERRA_ITEM_PORTAL));
    CHECK(TerraSeedStars() == 5);
    CHECK(TerraSeedSkipCrysta() && !TerraSeedSkipIntro());
    CHECK(TerraSeedTowns() == TERRA_TOWNS_FULL);
    const TerraShopPlace *shop = TerraSeedShop(1);
    CHECK(shop && shop->item == 0x80 && shop->price == 0x1234 && shop->rocks == 2);
    uint32_t addr = 0;
    CHECK(TerraSeedTextCount() == 1);
    CHECK(strcmp(TerraSeedText(0, &addr), "Hello # not a comment") == 0 && addr == 0x88DEE1);
}

/* Every one of these is left out and counted; the good line beside it stays. */
static void Bad(void)
{
    static const char *const kBad[] = {
        "chest", "chest 1", "chest 1000 1", "chest 1 10001", "chest xyz 1",
        "gift C8C9C8", "gift C8C9C8 10000",
        "tower 0 1", "tower 8 1", "event 0 1", "event 9 1",
        "gate 10 6", "stars 6", "stars 0", "bombs 3", "scale 4",
        "rock 100 1", "rock 1 12345",
        "shop 0 1 1 1", "shop 12C 1 1 1", "shop 1 1 10000 1", "shop 1 1 1 A",
        "ware 1 1 1", "gone 0", "portal 100 1", "dock 1 0 1", "dock 1 1 2",
        "start 102 1 1", "level 14 1 1", "level 1 5 4", "level 1 1 33", "have 10000",
        "skip nothing", "town small", "exclude c FFF", "text 123 no address",
    };
    for (size_t i = 0; i < sizeof kBad / sizeof kBad[0]; i++) {
        char text[128];
        uint16 item = 0;
        snprintf(text, sizeof text, "%s\nchest 002 7C\n", kBad[i]);
        Read(text);
        if (TerraSeedBadLines() != 1)
            fprintf(stderr, "\"%s\": %d bad lines\n", kBad[i], TerraSeedBadLines());
        CHECK(TerraSeedBadLines() == 1);
        CHECK(TerraSeedChestCount() == 1 && TerraSeedChest(2, &item) && item == 0x7C);
    }
}

/* More lines than there is room for must not write past the end. */
static void Full(void)
{
    FILE *f = fopen(SEED_FILE, "wb");
    if (!f) {
        perror(SEED_FILE);
        exit(2);
    }
    for (int i = 0; i < 2000; i++)
        fprintf(f, "gift %X 1\nware 1 1 1 1\ngate 1 1\nhave 1\ndock 1 1 1\ntext 808000 a\n", 0xC00000 + i);
    fclose(f);
    TerraSeedReload();
    CHECK(TerraSeedBadLines() > 0);
    CHECK(TerraSeedWareCount() == TERRA_MAX_WARES);
    CHECK(TerraSeedHaveCount() == TERRA_MAX_HAVE);
    CHECK(TerraSeedDockCount() == TERRA_MAX_DOCKS);
    CHECK(TerraSeedTextCount() == TERRA_MAX_TEXTS);
}

/* Nothing of a seed may be left when the next one is read. */
static void Empty(void)
{
    uint16 item;
    Good();
    Read("");
    CHECK(TerraSeedActive());
    CHECK(TerraSeedChestCount() == 0 && TerraSeedGiftCount() == 0 && TerraSeedTowerCount() == 0);
    CHECK(TerraSeedEventCount() == 0 && TerraSeedShopCount() == 0 && TerraSeedHaveCount() == 0);
    CHECK(!TerraSeedTower(5, &item) && !TerraSeedRock(0x0A, &item) && !TerraSeedStart());
    CHECK(TerraSeedStars() == 0 && TerraSeedTowns() == TERRA_TOWNS_QUESTS && !TerraSeedSkipCrysta());
    CHECK(!TerraSeedName()[0] && !TerraSeedCode()[0]);
    CHECK(TerraSeedTextCount() == 0);

    remove(SEED_FILE);
    TerraSeedReload();
    CHECK(!TerraSeedActive());
}

static int ReadOne(const char *path)
{
    UseFile(path);
    TerraSeedLoad();
    if (!TerraSeedActive())
        fprintf(stderr, "%s: cannot be read\n", path);
    return !TerraSeedActive() || TerraSeedBadLines();
}

int main(int argc, char **argv)
{
    if (argc > 1)
        return ReadOne(argv[1]);
    UseFile(SEED_FILE);
    remove(SEED_FILE);
    TerraSeedLoad();
    CHECK(TerraSeedFixed() && !TerraSeedActive());
    Good();
    Bad();
    Full();
    Empty();
    return CHECK_RESULT();
}
