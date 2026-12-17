/* The places of the seed and what Ark gets to, see terra_checks.h. */

#include "terra_checks.h"

#include <stdio.h>
#include <string.h>

#include "terra_gear.h"
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_star.h"
#include "terra_state.h"
#include "terra_tower.h"

#define MAX_CHECKS   320
#define CRYSPEAR     0x81
#define ROCSPEAR     0x83

static TerraCheck s_check[MAX_CHECKS];
static int s_count;
static bool s_goal;
static int s_found[0xC0];

/* ---- skipped ------------------------------------------------------------- */

static bool s_skip[MAX_CHECKS];     /* by the place's line in kPlaceName */
static uint32 s_skip_of;

static bool Path(char *out, size_t size)
{
    if (!TerraSeedId())
        return false;
    snprintf(out, size, "%s/%08X.skip", TERRA_SEED_DIR, (unsigned)TerraSeedId());
    return true;
}

static void SkipLoad(void)
{
    static bool loaded;
    char path[64], kind;
    unsigned key;
    if (loaded && s_skip_of == TerraSeedId())
        return;
    loaded = true;
    s_skip_of = TerraSeedId();
    memset(s_skip, 0, sizeof s_skip);
    FILE *f = Path(path, sizeof path) ? fopen(path, "r") : NULL;
    if (!f)
        return;
    while (fscanf(f, " %c %x", &kind, &key) == 2) {
        const TerraPlaceName *p = TerraPlaceNameOf(kind, (int)key);
        if (p)
            s_skip[p - kPlaceName] = true;
    }
    fclose(f);
}

void TerraCheckSkip(int i, bool skip)
{
    char path[64];
    if (i < 0 || i >= s_count)
        return;
    s_check[i].skipped = skip;
    s_skip[s_check[i].name - kPlaceName] = skip;
    FILE *f = Path(path, sizeof path) ? fopen(path, "w") : NULL;
    if (!f)
        return;
    for (int k = 0; k < kPlaceNames; k++)
        if (s_skip[k])
            fprintf(f, "%c %X\n", kPlaceName[k].kind, (unsigned)kPlaceName[k].key);
    fclose(f);
}

/* ---- now ----------------------------------------------------------------- */

static bool Flag(int flag)
{
    return TerraFlag(flag);
}

static bool Has(int item)
{
    static const int kAlive[6] = {0, 0x15E, 0x15F, 0x040, 0x160, 0x161};
    const int state = TerraItemCollected((uint16)item);
    if (item == ROCSPEAR)
        return TerraGearBreaksRocks();

    if (TerraSeedHas((uint16)item) || state == 1)
        return true;
    if ((item & ~7) == TERRA_ITEM_CONTINENT)
        return TerraContinentPresent(item & 7);
    if (item < 0xC0) {
        if (TerraInvCount(item) > 0 || s_found[item])
            return true;
        return item == CRYSPEAR && state < 0;
    }
    if (state == 0)
        return false;
    /* Not an item of this seed: as the story has it. */
    if ((item & ~7) == TERRA_ITEM_REVIVAL)
        return TerraFlag(kAlive[item & 7]);
    if (item == TERRA_ITEM_PLANE)
        return TerraFlag(0x409);     /* the airfields are open */
    return item == TERRA_ITEM_BOX || item == TERRA_ITEM_SHIP || (item == TERRA_ITEM_PORTAL && TerraFlag(0x074));
}

static bool InSeed(const TerraRandoCheck *c)
{
    uint16 item;
    int price;
    switch (c->kind) {
    case 'c': return TerraSeedChest((uint16)c->key, &item);
    case 'r': return TerraSeedRock(c->key, &item);
    case 't': return TerraSeedTower(c->key, &item);
    case 'e': return TerraSeedEvent(c->key, &item);
    case 's': return TerraSeedShop(c->key, &item, &price);
    default: return TerraSeedGift((uint32)c->key, &item);
    }
}

/* A shop tells what it sells once Ark has looked. */
static void Label(TerraCheck *c)
{
    uint16 item;
    int price;
    if (c->name->kind != 's' || !TerraShopSeen(c->name->key) || !TerraSeedShop(c->name->key, &item, &price))
        snprintf(c->label, sizeof c->label, "%s", c->name->name);
    else if (item & TERRA_ITEM_GEMS)
        snprintf(c->label, sizeof c->label, "%s: %X Gems for %X", c->name->name, item & 0x7FFFu, (unsigned)price);
    else
        snprintf(c->label, sizeof c->label, "%s: %s %X", c->name->name,
                 TERRA_ITEM_IS_OURS(item) ? TerraOurItemName(item) : TerraItemName(item), (unsigned)price);
}

void TerraChecksUpdate(void)
{
    static TerraRandoCheck all[MAX_CHECKS];
    s_count = 0;
    s_goal = false;
    if (!TerraSeedActive())
        return;
    SkipLoad();
    memset(s_found, 0, sizeof s_found);
    TerraRunFoundItems(s_found, 0xC0);

    const TerraStart *start = TerraSeedStart();
    int x, y;
    bool labtower;
    TerraRandoNow now = {Has, Flag, -1, -1, TerraSeedSkipTowers(), TerraSeedStars() > 0};
    if (start && start->out_map == 2)
        now.start = (start->out_y / 16) << 8 | (start->out_x / 16);
    if (TerraSeedPortal(&x, &y))
        now.portal = y << 8 | x;
    const int n = TerraRandoChecks(&now, all, MAX_CHECKS, &labtower);
    s_goal = labtower && TerraSeedStars() && TerraStarMayBoard();

    /* in the order of the names */
    for (int k = 0; k < kPlaceNames; k++)
        for (int i = 0; i < n; i++)
            if (all[i].kind == kPlaceName[k].kind && all[i].key == kPlaceName[k].key && InSeed(&all[i])) {
                const TerraCheck c = {&kPlaceName[k], all[i].state, all[i].hint,
                                      TerraRunDone(all[i].kind, all[i].key), s_skip[k], ""};
                s_check[s_count] = c;
                Label(&s_check[s_count++]);
                break;
            }
}

int TerraChecksCount(void)
{
    return s_count;
}

const TerraCheck *TerraCheckAt(int i)
{
    return i >= 0 && i < s_count ? &s_check[i] : NULL;
}

bool TerraChecksGoal(void)
{
    return s_goal;
}
