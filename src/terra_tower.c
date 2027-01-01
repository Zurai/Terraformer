/* Tower ends, continents and the portal as items, see terra_tower.h. */

#include "terra_tower.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_gear.h"
#include "terra_maps.h"
#include "terra_msg.h"
#include "terra_revive.h"
#include "terra_rock.h"
#include "terra_pack.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_state.h"
#include "terra_world.h"
#include "types.h"

#define MAP_OVERWORLD  2
#define MAP_UNDERWORLD 3
#define MAP_FLIGHT     5

typedef struct Tower {
    uint32 jump;          /* COP 14 to map 262 at the top (the COP byte) */
    int top_map[2];       /* maps that script runs on */
    int flag;             /* tower flag, set by the souls scene */
    int x, y;             /* Underworld arrival of the souls scene */
} Tower;

/* $D0:96A7 ... : COP 14 06 01 00 66 78 00 A8 00 (map 262, x 120, y 168).
 * Flags and arrivals from the souls scenes' end, $C7:F6F8 + 17 * (n-1):
 * COP 07 <flag|$8000>, COP 14 03 00 01 10 <x> <y>. */
static const Tower kTowers[6] = {
    {0},
    {0xD096A7u, {261, 261}, 0x101, 208, 816},
    {0xD09CD7u, {268, 268}, 0x103,  80, 608},
    {0xD0A11Eu, {275, 275}, 0x105, 480, 160},
    {0xD0A304u, {282, 283}, 0x107, 736, 208},
    {0xD0A702u, {291, 291}, 0x109, 880, 688},
};

static const char *const kContinent[8] = {
    "", "Eurasia", "South America", "Africa", "North America", "Australia", "Mu", "Polynesia",
};

/* "Towers" 6 and 7 are two rooms off the Underworld where the game raises an
 * island once tower 5 is done ($97:BD55, the same script in both). */
typedef struct Isle {
    int map, done;        /* the room; our flag: it gave its item */
    int asked;            /* ours, from the script to TerraTowerPoll */
    int risen[2];         /* the way in, the land on the overworld ($DA:0000) */
    uint32 once;          /* COP 48, nobody there any more once the island is */
    int x, y;             /* Underworld arrival of its scene */
    const char *name;
} Isle;
static const Isle kIsle[2] = {
    {298, 0x7CA, 0x7CC, {0x11F, 0x40E}, 0x97BD6Du, 656, 704, "Mu's cave"},
    {299, 0x7CB, 0x7CD, {0x120, 0x40D}, 0x97BD7Bu, 688, 480, "Polynesia's temple"},
};
#define ISLE_SCENE 0x97BD9Fu   /* where it begins, the rest of the script is for it alone */
#define ISLE_CODE  0x97F790u   /* unused bytes behind terra_box.c's */

#define HAS_BOX_FLAG   0x0FE
#define SHIP_FLAG      0x0F4
/* The airplane is no item: it stands wherever there is an airfield. These are
 * the conditions $09 (Near East, Freedom) and $0F (Suncoast) of the tiles that
 * draw them, $DA:0000. */
#define ITEM_PLANS     0x57
#define AIRFIELDS_FLAG 0x409
#define SUNCOAST_FLAG  0x40F

static uint8 s_saved[6][10];
static bool s_patched;
static int s_last_map = -1;
static bool s_new_seed;       /* the continents of the last one may still count */

static void Put16(uint8 *p, int v)
{
    p[0] = (uint8)v;
    p[1] = (uint8)(v >> 8);
}

#define FLAG_DEV          0x7A0     /* + DevIndex: given by the save editor */

static int DevIndex(uint16 item)
{
    static const uint16 kItem[] = {0x4001, 0x4002, 0x4003, 0x4004, 0x4005, TERRA_ITEM_PORTAL,
        TERRA_ITEM_BOX, TERRA_ITEM_SHIP, TERRA_ITEM_PLANE, TERRA_ITEM_BOMBS,
        0x4031, 0x4032, 0x4033, 0x4034, 0x4035, 0x4006, 0x4007, TERRA_ITEM_LOGS4, TERRA_ITEM_LOGS5};
    for (int i = 0; i < (int)(sizeof kItem / sizeof kItem[0]); i++)
        if (kItem[i] == item)
            return i;
    return -1;
}

/* 1 collected, 0 not yet, -1 the seed does not place it. */
static int Placed(uint16 item)
{
    int key;
    if (TerraSeedHas(item))
        return 1;
    switch (TerraSeedPlacedAt(item, &key)) {
    case TERRA_PLACE_TOWER:
        return TerraTowerDone(key);
    case TERRA_PLACE_ROCK:
        return TerraRockTaken(key);
    case TERRA_PLACE_EVENT:
        return TerraReviveDone(key);
    case TERRA_PLACE_SHOP:
        return TerraShopSold(key);
    case TERRA_PLACE_CHEST:
        return TerraFlag(key + 0x500);   /* chest opened flag */
    case TERRA_PLACE_GIFT:
        return TerraRunDone('g', key);
    default:
        return -1;
    }
}

static int Collected(uint16 item)
{
    const int i = DevIndex(item);
    return i >= 0 && TerraFlag(FLAG_DEV + i) ? 1 : Placed(item);
}

/* What the game itself keeps for these; the others count by their place. */
static int StoryFlags(uint16 item, int *flag)
{
    static const int kAlive[6] = {0, 0x15E, 0x15F, 0x040, 0x160, 0x161};
    if (item == TERRA_ITEM_BOX)
        return flag[0] = HAS_BOX_FLAG, 1;
    if (item == TERRA_ITEM_SHIP)
        return flag[0] = SHIP_FLAG, 1;
    if (item == TERRA_ITEM_PLANE)
        return flag[0] = AIRFIELDS_FLAG, flag[1] = SUNCOAST_FLAG, 2;
    if ((item & 0xFFF8u) == TERRA_ITEM_REVIVAL)
        return flag[0] = kAlive[item & 7], 1;
    if ((item & 0xFFFEu) == (TERRA_ITEM_CONTINENT | 6))
        return flag[0] = kIsle[item & 1].risen[0], flag[1] = kIsle[item & 1].risen[1], 2;
    return 0;
}

TerraDevState TerraDevItemState(uint16_t item)
{
    int flag[2], key;
    const int i = DevIndex(item);
    if (i < 0)
        return TERRA_DEV_NONE;
    if (TerraFlag(FLAG_DEV + i))
        return TERRA_DEV_GIVEN;
    if (Placed(item) == 1)
        return TERRA_DEV_FOUND;
    const int n = StoryFlags(item, flag);
    if (n)
        return TerraFlag(flag[0]) && TerraFlag(flag[n - 1]) ? TERRA_DEV_FOUND : TERRA_DEV_OFF;
    /* Continents, portal and bombs exist only where the seed places them. */
    if (TerraSeedPlacedAt(item, &key) == TERRA_PLACE_NONE)
        return TERRA_DEV_NONE;
    if ((item & 0xFFF8u) == TERRA_ITEM_CONTINENT && !s_patched)
        return TERRA_DEV_NONE;
    return TERRA_DEV_OFF;
}

void TerraDevItemSet(uint16_t item, bool on)
{
    int flag[2];
    const TerraDevState state = TerraDevItemState(item);
    if (on ? state != TERRA_DEV_OFF : state != TERRA_DEV_GIVEN)
        return;
    TerraSetFlag(FLAG_DEV + DevIndex(item), on);
    const int n = StoryFlags(item, flag);
    if (on) {
        TerraGiveItem("Save editor", item);
        for (int i = 0; i < n; i++)
            TerraSetFlag(flag[i], true);
    } else if (Placed(item) != 1) {
        for (int i = 0; i < n; i++)
            TerraSetFlag(flag[i], false);
    }
}

bool TerraTowerDone(int n)
{
    return TerraFlag(n > 5 ? kIsle[n - 6].done : kTowers[n].flag);
}

int TerraItemCollected(uint16_t item)
{
    return Collected(item);
}

bool TerraTowerActive(void)
{
    return s_patched;
}

const char *TerraContinentName(int n)
{
    return n >= 1 && n <= 7 ? kContinent[n] : "";
}

bool TerraContinentPresent(int n)
{
    if (n > 5)
        return TerraFlag(kIsle[n - 6].risen[0]);
    return !s_patched || Collected((uint16)(TERRA_ITEM_CONTINENT | (unsigned)n)) != 0;
}

const char *TerraOurItemName(uint16_t item)
{
    if (item == TERRA_ITEM_PORTAL)
        return "Portal";
    if (item == TERRA_ITEM_BOX)
        return "Box";
    if (item == TERRA_ITEM_SHIP)
        return "Ship";
    if (item == TERRA_ITEM_PLANE)
        return "Airplane";
    if (item == TERRA_ITEM_BOMBS)
        return "7 Time Bombs";
    if (item == TERRA_ITEM_LOGS4 || item == TERRA_ITEM_LOGS5)
        return item == TERRA_ITEM_LOGS4 ? "4 Logs" : "5 Logs";
    if (item == TERRA_ITEM_MAGIROCK)
        return "Magirock";
    if (item == TERRA_ITEM_WEAPON)
        return "Progressive Weapon";
    if (item == TERRA_ITEM_ARMOR)
        return "Progressive Armor";
    if ((item & 0xFFF8u) == TERRA_ITEM_CONTINENT)
        return TerraContinentName(item & 7);
    if ((item & 0xFFF8u) == TERRA_ITEM_REVIVAL)
        return TerraReviveName(item & 7);
    return "?";
}

const char *TerraOurItemTextName(uint16_t item)
{
    static char name[24];
    if ((item & 0xFFF8u) == TERRA_ITEM_REVIVAL) {
        snprintf(name, sizeof name, "the %s", TerraOurItemName(item));
        return name;
    }
    if (item == TERRA_ITEM_PORTAL)
        return "the Portal";
    if (item == TERRA_ITEM_BOX)
        return "the Box";
    if (item == TERRA_ITEM_SHIP)
        return "the Ship";
    if (item == TERRA_ITEM_PLANE)
        return "the Airplane";
    return TerraOurItemName(item);
}

static int s_cave_x = 208, s_cave_y = 141;

/* The portal opens once the land it comes out on is there, else Ark would
 * step out into the sea. */
static bool PortalLandPresent(void)
{
    const int n = TerraWorldContinentAt(s_cave_x, s_cave_y);
    return n == 0 || TerraContinentPresent(n);
}

const char *TerraOurItemMessage(uint16_t item)
{
    static char msg[96];
    if (item == TERRA_ITEM_PORTAL && PortalLandPresent())
        snprintf(msg, sizeof msg, "The portal is open!");
    else if (item == TERRA_ITEM_PORTAL)
        snprintf(msg, sizeof msg, "Portal: opens with %s",
                 TerraContinentName(TerraWorldContinentAt(s_cave_x, s_cave_y)));
    else if (item == TERRA_ITEM_MAGIROCK)
        snprintf(msg, sizeof msg, "You found a Magirock.");
    else if (item == TERRA_ITEM_BOX)
        snprintf(msg, sizeof msg, "You found the box! SELECT opens it.");
    else if (item == TERRA_ITEM_SHIP)
        snprintf(msg, sizeof msg, "You found the ship!");
    else if (item == TERRA_ITEM_PLANE)
        snprintf(msg, sizeof msg, "You found the airplane! A on an airfield starts it.");
    else if (item == TERRA_ITEM_BOMBS)
        snprintf(msg, sizeof msg, "You found the Time Bombs for the airship!");
    else if (item == TERRA_ITEM_LOGS4 || item == TERRA_ITEM_LOGS5)
        snprintf(msg, sizeof msg, "You found %s for the bridge at Colorado!", TerraOurItemName(item));
    else if ((item & 0xFFF8u) == TERRA_ITEM_REVIVAL)
        snprintf(msg, sizeof msg, "%s", TerraReviveMessage(item & 7));
    else
        snprintf(msg, sizeof msg, "%s rose from the sea!", TerraOurItemName(item));
    return msg;
}

/* ---- portal ------------------------------------------------------------
 *
 * Vanilla: the Underworld exit at (41,36) leads to 295 once $074 is set (the
 * elder's speech after tower 5); the guardian there also wants $247
 * (farewell to Elle); then 513 -> chapter text 297 ($06F) -> 296 (wake-up
 * scene, $15D) -> overworld. The way down opens only late ($2AF), and after
 * it 513 never sends Ark up again ($1AF is never cleared). With the portal
 * placed by the seed:
 *   - $074 follows the item (the elder's speech no longer opens it),
 *   - the exit leads straight onto the overworld where 296 lets out,
 *   - walking back into that cave leads straight down again,
 *   - collecting it sets the story flags of the scenes this skips.
 * A "portal" line in the seed moves the way out to another tile, where a cave
 * mouth is drawn (on foot the cave in South America can only be reached from
 * part of the Americas). The old cave then leads down as well.
 */
#define MAP_CAVE           296         /* behind the cave mouth, while it is closed */
#define PORTAL_FLAG        0x074
#define PORTAL_ALT         0x81F046u   /* conditional exit of map 3 at (41,36) */
#define PORTAL_TILE_X      208         /* the cave on the overworld (tile $65): */
#define PORTAL_TILE_Y      141         /* 296 lets Ark out there, he walks a step down */
#define PORTAL_UNDER_X     656         /* below the Underworld entrance, as */
#define PORTAL_UNDER_Y     592         /* 295's own way out leaves Ark */
#define OW_TILE_X          0x0962u     /* player tile on the overworld, */
#define OW_TILE_Y          0x0964u     /* as the exit check reads it ($CD:87C4) */

static uint8 s_portal_saved[10];
static bool s_portal_patched;
static bool s_portal_armed;

static bool InCave(void)
{
    const int x = g_ram[OW_TILE_X], y = g_ram[OW_TILE_Y];
    return (x == s_cave_x && y == s_cave_y) || (x == PORTAL_TILE_X && y == PORTAL_TILE_Y);
}

static void PortalPatch(bool on)
{
    if (on && TerraSeedPortal(&s_cave_x, &s_cave_y)) {
        TerraWorldSetCave(s_cave_x, s_cave_y);
    } else {
        s_cave_x = PORTAL_TILE_X;
        s_cave_y = PORTAL_TILE_Y;
        TerraWorldSetCave(-1, 0);
    }
    if (s_portal_patched) {   /* the seed may have moved it */
        memcpy(RomPtr(PORTAL_ALT), s_portal_saved, 10);
        s_portal_patched = false;
    }
    uint8 *p = RomPtr(PORTAL_ALT);
    if (on) {
        /* flag $0074, map $0127, dir 0, b490 $66, x 248, y 448 */
        if (p[0] != 0x74 || p[1] != 0x00 || p[2] != 0x27 || p[3] != 0x01) {
            fprintf(stderr, "[terra] portal: unexpected exit data at $81:F046, left alone\n");
            fflush(stderr);
            return;
        }
        memcpy(s_portal_saved, p, 10);
        Put16(p + 2, MAP_OVERWORLD);
        p[4] = 0x00;
        p[5] = 0x55;   /* as 296's own exit onto the overworld */
        Put16(p + 6, s_cave_x * 16);
        Put16(p + 8, (s_cave_y + 1) * 16);
        s_portal_patched = true;
        fprintf(stderr, "[terra] portal: Underworld exit leads straight to the overworld\n");
        fflush(stderr);
    }
}

static void PortalCollected(void)
{
    TerraSetFlag(0x247, true);   /* farewell to Elle */
    TerraSetFlag(0x06F, true);   /* chapter text after the portal shown */
    TerraSetFlag(0x15D, true);   /* wake-up scene in 296 seen */
}

static void PortalPoll(int map)
{
    static int last_map = -1;
    static bool wait_landing;   /* came up through the portal, not landed yet */
    const int prev = last_map;
    last_map = map;
    const int got = Collected(TERRA_ITEM_PORTAL);
    if (got < 0 || !s_portal_patched)
        return;
    if (!got && map == MAP_CAVE && prev != MAP_CAVE)
        TerraMsgHint("Closed: find the portal first", 5000);
    const bool open = got == 1 && PortalLandPresent();
    if (TerraFlag(PORTAL_FLAG) != open)
        TerraSetFlag(PORTAL_FLAG, open);
    if (got != 1 || map != MAP_OVERWORLD) {
        s_portal_armed = false;
        return;
    }
    if (prev != MAP_OVERWORLD)
        wait_landing = prev == MAP_UNDERWORLD;   /* only the portal leads 3 -> 2 */
    /* While the overworld loads, the tile still holds the old map's values;
     * after the portal Ark lands in the cave and walks a step out of it.
     * So: arm once Ark landed in the cave and then stood outside it;
     * walking back into the cave then leads down. */
    const bool in_cave = InCave();
    if (wait_landing) {
        if (in_cave)
            wait_landing = false;
        return;
    }
    if (!in_cave) {
        s_portal_armed = true;
    } else if (s_portal_armed) {
        s_portal_armed = false;
        TerraMapsWarpToAt(MAP_UNDERWORLD, PORTAL_UNDER_X, PORTAL_UNDER_Y, 0, 0x55);
    }
}

/* The story may give ship and airplane, too: never take them away. */
static void VehiclePoll(void)
{
    if (Collected(TERRA_ITEM_SHIP) == 1 && !TerraFlag(SHIP_FLAG))
        TerraSetFlag(SHIP_FLAG, true);
    /* The setting wants the plans first. Will's own scene ($8C:CB65) opens the airfields, too. */
    const bool wait = TerraSeedAirfieldsWait() && Collected(ITEM_PLANS) != 1 && !TerraInvCount(ITEM_PLANS);
    if (wait) {
        if (TerraFlag(AIRFIELDS_FLAG))
            TerraSetFlag(AIRFIELDS_FLAG, false);
        if (TerraFlag(SUNCOAST_FLAG))
            TerraSetFlag(SUNCOAST_FLAG, false);
    } else if (Collected(TERRA_ITEM_PLANE) == 1 && !(TerraFlag(AIRFIELDS_FLAG) && TerraFlag(SUNCOAST_FLAG))) {
        TerraSetFlag(AIRFIELDS_FLAG, true);
        TerraSetFlag(SUNCOAST_FLAG, true);
    }
    for (int i = 0; i < 2; i++)
        if (Collected((uint16)(TERRA_ITEM_CONTINENT | (unsigned)(6 + i))) == 1)
            for (int k = 0; k < 2; k++)
                if (!TerraFlag(kIsle[i].risen[k]))
                    TerraSetFlag(kIsle[i].risen[k], true);
}

static void OurItemCollected(uint16 item)
{
    if (item == TERRA_ITEM_PORTAL)
        PortalCollected();
    else if (item == TERRA_ITEM_BOX)
        TerraSetFlag(HAS_BOX_FLAG, true);   /* the story takes it away later */
    else if (item == TERRA_ITEM_MAGIROCK)
        TerraRockAdd(1);
}

void TerraOurItemFromChest(uint16_t item)
{
    /* Its name was in the chest's own text. */
    if ((item & 0xFFF8u) != TERRA_ITEM_CONTINENT && item != TERRA_ITEM_MAGIROCK)
        TerraMsgHint(TerraOurItemMessage(item), 5000);
    OurItemCollected(item);
}

/* ---- the rooms of Mu and Polynesia -------------------------------------- */

/* Instead of the scene: the text, our flag, and out to the Underworld, as it
 * ends in the game. Whoever waits there goes by our flag, not by the island. */
static void IslePatch(bool on)
{
    static bool patched;
    static const uint8 kScene[4] = {0x02, 0x2A, 0xF0, 0xFF};
    if (on == patched)
        return;
    uint8 *scene = RomPtr(ISLE_SCENE);
    if (on) {
        bool good = memcmp(scene, kScene, 4) == 0;
        for (int i = 0; i < 2; i++) {
            const uint8 *p = RomPtr(kIsle[i].once);
            good &= p[0] == 0x02 && p[1] == 0x48 && (p[2] | p[3] << 8) == (kIsle[i].risen[0] | 0x8000);
        }
        if (!good) {
            fprintf(stderr, "[terra] Mu and Polynesia: unexpected bytes, left alone\n");
            fflush(stderr);
            return;
        }
        uint8 code[64] = {0x02, 0x1B, (uint8)TERRA_BOX_TOWER_TEXT, (uint8)(TERRA_BOX_TOWER_TEXT >> 8), 0x02, 0x1F,
                          0x02, 0x0A};     /* if this is the map of the second one goto */
        int n = 12;
        Put16(code + 8, kIsle[1].map);
        for (int i = 0; i < 2; i++) {
            if (i)
                Put16(code + 10, (int)(ISLE_CODE & 0xFFFF) + n);
            const uint8 part[17] = {0x02, 0x07, (uint8)kIsle[i].asked, (uint8)(kIsle[i].asked >> 8 | 0x80),
                                    0x02, 0x14, MAP_UNDERWORLD, 0x00, 0x00, 0x55,
                                    (uint8)kIsle[i].x, (uint8)(kIsle[i].x >> 8), (uint8)kIsle[i].y, (uint8)(kIsle[i].y >> 8),
                                    0x02, 0xBC, 0x6B};
            memcpy(code + n, part, sizeof part);
            n += (int)sizeof part;
        }
        memcpy(RomPtr(ISLE_CODE), code, (size_t)n);
        const uint8 to_us[4] = {0x5C, (uint8)ISLE_CODE, (uint8)(ISLE_CODE >> 8), (uint8)(ISLE_CODE >> 16)};
        memcpy(scene, to_us, 4);
    } else {
        memcpy(scene, kScene, 4);
    }
    for (int i = 0; i < 2; i++)
        Put16(RomPtr(kIsle[i].once) + 2, (on ? kIsle[i].done : kIsle[i].risen[0]) | 0x8000);
    patched = on;
    fprintf(stderr, "[terra] Mu and Polynesia %s\n", on ? "are items" : "vanilla");
    fflush(stderr);
}

/* ---- tower ends -------------------------------------------------------- */

/* Of the same seed, but maybe with other continents, and on the overworld. */
void TerraTowerStateLoaded(void)
{
    s_new_seed |= s_patched;
}

void TerraTowerInit(void)
{
    int key;
    PortalPatch(TerraSeedHas(TERRA_ITEM_PORTAL) ||
                TerraSeedPlacedAt(TERRA_ITEM_PORTAL, &key) != TERRA_PLACE_NONE);

    TerraWorldSetDocks(TerraSeedDocks(), TerraSeedDockCount());
    uint16 isle;
    IslePatch(TerraSeedTower(6, &isle) && TerraSeedTower(7, &isle));

    const bool want = TerraSeedTowerCount() > 0;
    for (int n = 1; n <= 5; n++) {
        uint8 *p = RomPtr(kTowers[n].jump);
        if (want && !s_patched) {
            memcpy(s_saved[n], p, 10);
            if (p[0] != 0x02 || p[1] != 0x14 || p[2] != 0x06 || p[3] != 0x01) {
                fprintf(stderr, "[terra] tower %d: no COP 14 to map 262 at $%06X, left alone\n", n,
                        (unsigned)kTowers[n].jump);
                fflush(stderr);
                continue;
            }
            /* COP 14 <map> <dir> <b490> <x> <y> as the souls scene uses it,
             * behind a text box: there is none in the Underworld. */
            uint8 jump[10] = {0x02, 0x14};
            Put16(jump + 2, MAP_UNDERWORLD);
            jump[4] = 0x01;
            jump[5] = 0x10;
            Put16(jump + 6, kTowers[n].x);
            Put16(jump + 8, kTowers[n].y);
            TerraBoxTowerCode(n, jump, p);
        } else if (!want && s_patched) {
            memcpy(p, s_saved[n], 10);
        }
    }
    if (want != s_patched) {
        fprintf(stderr, "[terra] tower ends %s\n", want ? "lead back to the Underworld" : "vanilla");
        fflush(stderr);
    }
    s_patched = want;
    s_new_seed = true;
}

static int Bcd(int v)
{
    int out = 0, mul = 1;
    for (; v; v >>= 4, mul *= 10)
        out += (v & 15) * mul;
    return out;
}

static const char *TowerName(int n)
{
    static char name[16];
    if (n > 5)
        return kIsle[n - 6].name;
    snprintf(name, sizeof name, "Tower %d", n);
    return name;
}

static bool s_says_aside;

/* Shown by the script of the tower top while Ark holds the item up, before it is his. */
void TerraTowerShow(const char *from, uint16_t item)
{
    char msg[96];
    item = TerraGearNext(item);
    if (TERRA_ITEM_IS_OURS(item))
        snprintf(msg, sizeof msg, "%s", TerraOurItemMessage(item));
    else if (item & TERRA_ITEM_GEMS)
        snprintf(msg, sizeof msg, "%s: %d gems", from, Bcd(item & 0x7FFF));
    else
        snprintf(msg, sizeof msg, "%s: %s", from, TerraItemName(item));
    /* A potion that will make room for it goes into the same box. */
    const char *aside = TERRA_ITEM_IS_OURS(item) || (item & TERRA_ITEM_GEMS) ? NULL : TerraPackWould(item);
    s_says_aside = aside != NULL;
    if (aside) {
        const size_t n = strlen(msg);
        snprintf(msg + n, sizeof msg - n, ". %s set aside for now.", aside);
    }
    TerraBoxTowerText(msg);
    const int picture = item & TERRA_ITEM_GEMS ? item : TerraShopPicture(item);
    TerraBoxTowerPicture(picture ? picture : TERRA_ITEM_GEMS);
}

/* The rooms of Mu and Polynesia have only the text. */
static void TowerText(int n)
{
    uint16 item;
    if (TerraSeedTower(n, &item))
        TerraTowerShow(TowerName(n), item);
}

static bool s_silent;             /* a text of the game's has said it */

void TerraGiveItemSilent(const char *from, uint16_t item)
{
    s_silent = true;
    TerraGiveItem(from, item);
    s_silent = false;
    if (s_says_aside && TerraPackAside())
        TerraPackTold();
    s_says_aside = false;
}

void TerraDevItemGive(uint16_t item)
{
    s_silent = true;
    TerraDevItemSet(item, true);
    s_silent = false;
}

void TerraGiveItem(const char *from, uint16_t item)
{
    char msg[96];
    bool kept = false;      /* which has told him */
    item = TerraGearNext(item);
    if (TERRA_ITEM_IS_OURS(item)) {
        /* Nothing for the inventory: the place's flag is what counts. */
        snprintf(msg, sizeof msg, "%s", TerraOurItemMessage(item));
        OurItemCollected(item);
    } else if (item & TERRA_ITEM_GEMS) {
        int gems = Bcd(item & 0x7FFF);
        TerraSetGems(TerraGems() + gems);
        snprintf(msg, sizeof msg, "%s: %d gems", from, gems);
    } else if (item < TERRA_ITEM_COUNT) {
        int have = TerraInvCount(item);
        if (have < TerraInvMaxCount(item) && TerraInvSet(item, have + 1))
            snprintf(msg, sizeof msg, "%s: %s", from, TerraItemName(item));
        else {
            snprintf(msg, sizeof msg, "%s: %s (no room)", from, TerraItemName(item));
            kept = TerraPackKeep(item);
        }
    } else {
        snprintf(msg, sizeof msg, "%s: unknown item $%04X", from, item);
    }
    if (!s_silent && !kept)
        TerraMsgItem(msg, 5000);
    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "place %s item=%04X (%s)\n", from, item, msg);
        fflush(log);
    }
}

static void GiveTowerItem(int n)
{
    uint16 item;
    if (TerraSeedTower(n, &item))
        TerraGiveItemSilent(TowerName(n), item);
}

void TerraTowerPoll(void)
{
    const int map = TerraMapsCurrent();
    if (map != s_last_map && s_patched && map == MAP_UNDERWORLD) {
        /* The patched jump at a tower top is the only way from there
         * straight to the Underworld. */
        for (int n = 1; n <= 5; n++) {
            const Tower *t = &kTowers[n];
            if ((s_last_map == t->top_map[0] || s_last_map == t->top_map[1]) && !TerraFlag(t->flag)) {
                TerraSetFlag(t->flag, true);
                GiveTowerItem(n);
            }
        }
    }
    if (map != s_last_map)
        s_says_aside = false;
    if (s_patched)              /* all the time: what he uses up there makes room */
        for (int n = 1; n <= 5; n++)
            if (map == kTowers[n].top_map[0] || map == kTowers[n].top_map[1])
                TowerText(n);
    for (int i = 0; i < 2; i++) {
        if (map != s_last_map && map == kIsle[i].map)
            TowerText(6 + i);
        if (!TerraFlag(kIsle[i].asked))
            continue;
        TerraSetFlag(kIsle[i].asked, false);
        if (!TerraFlag(kIsle[i].done)) {
            TerraSetFlag(kIsle[i].done, true);
            GiveTowerItem(6 + i);
        }
    }
    s_last_map = map;
    PortalPoll(map);
    VehiclePoll();
    TerraWorldPoll(map);

    /* Sink or raise continents while the overworld is not on screen, so
     * it reads the new tiles the next time it loads. Only a save state can
     * make that too late; it has its own tiles around Ark, and what is drawn
     * from now on is right. */
    if ((s_new_seed || (s_patched && map != MAP_OVERWORLD && map != MAP_FLIGHT)) &&
        TerraWorldReady()) {
        unsigned mask = 0;
        s_new_seed = false;
        for (int n = 1; n <= 5; n++)
            if (!TerraContinentPresent(n))
                mask |= 1u << n;
        TerraWorldUseSeed();
        TerraWorldSetSunk(mask);
    }
}
