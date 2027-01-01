/* The places of the seed and what Ark gets to, see terra_checks.h. */

#include "terra_checks.h"

#include <stdio.h>
#include <ctype.h>
#include <string.h>

#include "terra_file.h"
#include "terra_gear.h"
#include "terra_maps.h"
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_star.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "terra_world.h"
#include "common_rtl.h"

#define MAX_CHECKS   800
#define MAX_WARES    64
#define CRYSPEAR     0x81
#define ROCSPEAR     0x83
#define CAPE         0xBF

static TerraCheck s_check[MAX_CHECKS];
static int s_count;
static bool s_goal;
static int s_found[0xC0];

/* ---- skipped ------------------------------------------------------------- */

static bool s_skip[MAX_CHECKS];     /* by the place's line in kPlaceName */
static bool s_skip_ware[0x6000];    /* by TerraShopOnce.id */
static uint32 s_skip_of;

static bool Path(char *out, size_t size)
{
    if (!TerraSeedId())
        return false;
    snprintf(out, size, "%s/%08X.skip", TerraSeedRunDir(), (unsigned)TerraSeedId());
    return true;
}

static void SkipLoad(void)
{
    static const char *loaded;      /* from this folder */
    char path[64], kind;
    unsigned key;
    if (loaded == TerraSeedRunDir() && s_skip_of == TerraSeedId())
        return;
    loaded = TerraSeedRunDir();
    s_skip_of = TerraSeedId();
    memset(s_skip, 0, sizeof s_skip);
    memset(s_skip_ware, 0, sizeof s_skip_ware);
    FILE *f = Path(path, sizeof path) ? fopen(path, "r") : NULL;
    if (!f)
        return;
    while (fscanf(f, " %c %x", &kind, &key) == 2) {
        const TerraPlaceName *p = TerraPlaceNameOf(kind, (int)key);
        if (p)
            s_skip[p - kPlaceName] = true;
        else if (kind == 'w' && key < sizeof s_skip_ware)
            s_skip_ware[key] = true;
    }
    fclose(f);
}

void TerraCheckSkip(int i, bool skip)
{
    char path[64];
    if (i < 0 || i >= s_count)
        return;
    for (int k = 0; k < s_count; k++)       /* in every town that sells it */
        if (s_check[k].name == s_check[i].name && s_check[k].ware == s_check[i].ware)
            s_check[k].skipped = skip;
    if (s_check[i].name)
        s_skip[s_check[i].name - kPlaceName] = skip;
    else
        s_skip_ware[s_check[i].ware] = skip;
    FILE *f = Path(path, sizeof path) ? TerraFileBegin(path, "w") : NULL;
    if (!f)
        return;
    for (int k = 0; k < kPlaceNames; k++)
        if (s_skip[k])
            fprintf(f, "%c %X\n", kPlaceName[k].kind, (unsigned)kPlaceName[k].key);
    for (unsigned k = 0; k < sizeof s_skip_ware; k++)
        if (s_skip_ware[k])
            fprintf(f, "w %X\n", k);
    TerraFileCommit(f, path);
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
        return TerraContinentPresent(item & 7) ||
               (item == (TERRA_ITEM_CONTINENT | 6) && state < 0 && Has(CAPE));     /* tower 5 raises it */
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

/* A seed names its gates; one from before a gate was added keeps its open door. */
static unsigned Gate(int map)
{
    return TerraSeedGateCount() ? TerraSeedGate(map) : ~0u;
}

static bool Shuffled(int item)
{
    return TerraItemCollected((uint16)item) >= 0;
}

static bool InSeed(const TerraRandoCheck *c)
{
    uint16 item;
    switch (c->kind) {
    case 'c': return TerraSeedChest((uint16)c->key, &item);
    case 'r': return TerraSeedRock(c->key, &item);
    case 't': return TerraSeedTower(c->key, &item);
    case 'e': return TerraSeedEvent(c->key, &item);
    case 's': return TerraSeedShop(c->key) != NULL;
    default: return TerraSeedGift((uint32)c->key, &item);
    }
}

static void Price(char *out, size_t size, const char *name, int gems, int rocks)
{
    if (rocks && !gems)
        snprintf(out, size, "%s: %d Magirock%s", name, rocks, rocks > 1 ? "s" : "");
    else if (rocks)
        snprintf(out, size, "%s: %X + %d Magirock%s", name, (unsigned)gems, rocks, rocks > 1 ? "s" : "");
    else
        snprintf(out, size, "%s: %X", name, (unsigned)gems);
}

/* The shop's name, and the town as it has to be for it: "Shop (Loire after the
 * election)" in place of "Grown town, shop". */
static void Group(TerraCheck *c, int shop)
{
    char name[sizeof c->group];
    TerraPlaceTitle(shop, false, name, sizeof name);
    if (!c->stage) {
        snprintf(c->group, sizeof c->group, "%s", name);
        return;
    }
    static const char *const kGrown[] = {"Grown town, ", "Largest town, "};
    char *rest = name;
    for (int i = 0; i < 2; i++)
        if (!strncmp(name, kGrown[i], strlen(kGrown[i])))
            rest = name + strlen(kGrown[i]);
    if (rest != name)
        *rest = (char)toupper((unsigned char)*rest);
    snprintf(c->group, sizeof c->group, "%s (%s)", rest, c->stage);
}

/* A shop tells what it sells once Ark has looked. */
static void Label(TerraCheck *c)
{
    const TerraShopPlace *s = c->name->kind == 's' ? TerraSeedShop(c->name->key) : NULL;
    if (!s) {
        snprintf(c->label, sizeof c->label, "%s", c->name->name);
        return;
    }
    Group(c, c->place);
    if (TerraShopSeen(c->name->key))
        Price(c->label, sizeof c->label,
              TERRA_ITEM_IS_OURS(s->item) ? TerraOurItemName(s->item) : TerraItemName(s->item), s->price, s->rocks);
    else
        snprintf(c->label, sizeof c->label, "Item %s", TerraPlaceWare(c->place) + strlen(", ware "));
}

/* A ware that is sold only while Ark has none of it. */
static void AddWare(const TerraShopOnce *w, const TerraRandoCheck *all, int n, int shop)
{
    if (s_count >= MAX_CHECKS)
        return;
    TerraCheck c = {NULL, shop, kPlaceName[shop].area, w->id, TERRA_CHECK_OPEN, "Sold only while you have none of it", -1,
                    w->sold, s_skip_ware[w->id], "", "", false, NULL};
    for (int i = 0; i < n; i++)
        if (all[i].kind == 's' && all[i].key == w->first) {
            c.state = all[i].state;
            c.spot = all[i].spot;
            if (all[i].room)
                c.area = TerraPlaceAreaOf(all[i].room);
            c.stage = all[i].stage;
        }
    Group(&c, shop);
    Price(c.label, sizeof c.label, TerraItemName(w->item), w->price, w->magirocks);
    s_check[s_count++] = c;
}

const char *TerraChecksHere(void)
{
    const int map = TerraMapsCurrent();
    if (map != 2 && map != 5)
        return TerraPlaceAreaOf(map);
    const int x = (g_ram[0x966] | g_ram[0x967] << 8) >> 4, y = (g_ram[0x968] | g_ram[0x969] << 8) >> 4;
    return TerraPlaceWilds(TerraWorldContinentAt(x & 255, y & 255), x & 255, y & 255);
}

/* "Shop, also in Freedom and Nirlake": the other towns of a shop that several have. A name
 * that the player gave stays. */
static void AlsoIn(TerraCheck *c, const TerraRandoCheck *of)
{
    const char *town[TERRA_SOLD_IN];
    int n = 0;
    if (TerraPlaceRenamed(c->place))
        return;
    for (int i = 0; i < TERRA_SOLD_IN && of->sold[i].door; i++) {
        const char *area = TerraPlaceAreaOf(of->sold[i].door);
        if (strcmp(area, c->area) != 0)
            town[n++] = area;
    }
    if (!n)
        return;
    int len = snprintf(c->group, sizeof c->group, "Shop, also in ");
    for (int i = 0; i < n && len < (int)sizeof c->group; i++)
        len += snprintf(c->group + len, sizeof c->group - (size_t)len, "%s%s", !i ? "" : i == n - 1 ? " and " : ", ", town[i]);
}

/* The lines from first on are a shop. Those of its wares that other towns sell, too, stand
 * there as well, town by town. */
static void OtherTowns(int first, const TerraRandoCheck *of)
{
    const int end = s_count;
    if (first == end || !of || !of->sold[0].door)
        return;
    for (int t = 0; t < TERRA_SOLD_IN && of->sold[t].door; t++) {
        const char *area = TerraPlaceAreaOf(of->sold[t].door);
        if (!strcmp(area, s_check[first].area))
            continue;
        for (int i = first; i < end && s_count < MAX_CHECKS; i++) {
            TerraCheck c = s_check[i];
            c.area = area;
            c.spot = of->sold[t].spot;
            c.state = of->sold[t].open ? TERRA_CHECK_OPEN : TERRA_CHECK_SHUT;
            if (s_check[i].state != TERRA_CHECK_SHUT && !of->sold[t].open)
                c.hint = "";
            c.copy = true;
            AlsoIn(&c, of);
            s_check[s_count++] = c;
        }
    }
    for (int i = first; i < end; i++)
        AlsoIn(&s_check[i], of);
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
    TerraRandoNow now = {Has, Flag, -1, -1, TerraSeedSkipTowers(), TerraSeedStars() > 0,
                         TerraSeedTowns(), Shuffled, false, Gate, TerraSeedAirfieldsWait(),
                         TerraSeedGreenlandJetty()};
    if (start && start->out_map == 2)
        now.start = (start->out_y / 16) << 8 | (start->out_x / 16);
    if (TerraSeedPortal(&x, &y))
        now.portal = y << 8 | x;
    const int n = TerraRandoChecks(&now, all, MAX_CHECKS, &labtower);
    s_goal = labtower && TerraSeedStars() && TerraStarMayBoard();

    static TerraShopOnce ware[MAX_WARES];
    const int wares = TerraShopOnceWares(ware, MAX_WARES);
    /* in the order of the names */
    int shop = 0;                           /* the first line of the shop, and what is known of it */
    const TerraRandoCheck *of = NULL;
    for (int k = 0; k < kPlaceNames; k++) {
        const TerraPlaceName *p = &kPlaceName[k];
        if (p->kind == 's' && TerraPlaceHead(k) == k) {
            shop = s_count;
            of = NULL;
        }
        if (TerraSeedExcluded(p->kind, p->key))
            continue;
        for (int i = 0; i < n; i++)
            if (all[i].kind == p->kind && all[i].key == p->key && InSeed(&all[i]) && s_count < MAX_CHECKS) {
                const TerraCheck c = {p, k, all[i].room ? TerraPlaceAreaOf(all[i].room) : p->area, 0, all[i].state, all[i].hint, all[i].spot,
                                      TerraRunDone(all[i].kind, all[i].key), s_skip[k], "", "", false, NULL};
                s_check[s_count] = c;
                s_check[s_count].stage = all[i].stage;
                Label(&s_check[s_count++]);
                of = &all[i];
                break;
            }
        if (p->kind != 's')
            continue;
        const int head = TerraPlaceHead(k);
        if (k + 1 == kPlaceNames || TerraPlaceHead(k + 1) != head) {    /* behind the last of the shop */
            for (int i = 0; i < wares; i++)
                if (ware[i].first == kPlaceName[head].key)
                    AddWare(&ware[i], all, n, head);
            OtherTowns(shop, of);
        }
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
