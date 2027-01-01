/*
 * Terranigma — seed generator, see terra_rando.h. What follows is the logic in words; the parts of the
 * generator are listed in terra_rando_internal.h.
 *
 * Shuffles the chests, the free-standing Magirock crystals, a few safe NPC
 * gifts and the five tower ends, together with the randomizer-only items: the
 * five continents, Mu, Polynesia, the portal to the surface and the box (the game's menu).
 * Two chests that the vanilla game does not have replace the scene with the
 * sealed box (terra_story.h). Key items (chest type $08: keys, quest items)
 * stay in their vanilla chests. The shops' wares change places among the
 * shops, and one ware of most of them is a place like any other. What the seed
 * needs goes to a shop less often than elsewhere (kShopWeight).
 *
 * Logic: what has to be found only goes where Ark gets without it.
 *   Start       the two chests in the elder's room (opened by "skip crysta")
 *               and the two in the sealed chest room. The box and the
 *               CrySpear are here unless Ark has them from the start or
 *               starts on the overworld with the revivals (FreeGear): the
 *               spear is the first weapon, and without the box there is no
 *               menu to equip it.
 *   Underworld  needs the box and the CrySpear. Tower chests, crystals and
 *               tower ends. With the key items two places there want more: the
 *               top of tower 5 the ElleCape, and Elle the Crystal Thread; two
 *               rooms that raise Mu and Polynesia open after tower 5. It is
 *               one piece on foot, so every start there reaches Crysta, the
 *               towers and the portal.
 *   Surface     Ark comes from his start or through the portal and gets as far
 *               as his continents, the ship, the airplane and the passes let
 *               him (Travel). What a place wants besides is in kKnown.
 * With "shuffle_revivals" the five deeds that bring life back (terra_revive.h)
 * are places, and the plants, birds, wind, animals and humans are items. They
 * shut the entrances of kGate until they are found, and some places need them
 * or one of the key items in kKeyItem. Ship and airplane are then always items.
 * All of these, the continents and the portal are shuffled together (FillWorld).
 * There a start on the overworld shuffles the box and the CrySpear as well, and
 * counts on peaceful places only until Ark has both. A start by chance has at least three
 * places that are open right away; one that was chosen may get the ship and
 * more continents as a present if nothing else helps.
 * With "starstones" the same goes for the five Starstones, and the places
 * where the game has them are places, too (kStar). So many of them open the
 * airship, which leads to the end of the game. With "time_bombs" the seven bombs
 * for the airship are items as well, in one place or in seven, and money chests
 * give way to them. So they do to four pieces of gear that the vanilla game
 * hands out where no seed leads (kExtra).
 * With "shuffle_quest_items" some things join that only somebody's quest needs.
 * With "progressive_weapons" every weapon is the same item, "the next better
 * one" (terra_gear.h), but for the RocSpear, which stays an item of its own: only
 * that one opens the rocks of Grecliff. The armor likewise.
 * Without "shuffle_revivals" nobody knows what a place on the surface needs.
 * Then the portal and all continents are in Start or the Underworld, and for a
 * start on the overworld also in the few places that are proven (FillVoyage:
 * kShoreChest, kShoreRock); what finds no such place Ark has from the beginning.
 * With "portal_near_start", and where there is no coast, it is simpler: he has
 * the portal, and it comes out near the start.
 * "excluded_checks" get a small filler before anything else is placed (FillExcluded).
 *
 * The readers of the ROM's tables are explained where they were worked out:
 * tools/re/{chests,exits,script,worldmap}.py, tools/rando/{shops,starts,
 * world}.py.
 */

#include "terra_rando_internal.h"
#include "terra_scale.h"

#include <cstdio>

using namespace rando;

/* ---- interface ----------------------------------------------------------- */

extern "C" bool TerraRandoInit(const uint8_t *rom, size_t size, const char *(*map_name)(int map))
{
    if (size < 0x400000)
        return false;
    g_rom.assign(rom, rom + 0x400000);
    g_map_name = map_name;
    for (const auto &g : kSafeGifts) {
        if (B(g.site) != 0x02 || (B(g.site + 1) != 0x54 && B(g.site + 1) != 0x60) ||
            B(g.site + 2) != g.item) {
            g_rom.clear();
            return false;
        }
    }
    for (const auto &k : kKeyItem) {
        if (k.site && (B(k.site) != 0x02 || (B(k.site + 1) != 0x60 && B(k.site + 1) != 0x54) || B(k.site + 2) != k.item)) {
            g_rom.clear();
            return false;
        }
    }
    for (const auto &t : kTownGift) {
        if (t.kind == 'g' && (B(t.key) != 0x02 || (B(t.key + 1) != 0x60 && B(t.key + 1) != 0x54) || B(t.key + 2) != t.item)) {
            g_rom.clear();
            return false;
        }
    }
    for (const auto &s : kStar) {
        if (!s.ours && (B(s.site) != 0x02 || B(s.site + 1) != 0x60 || B(s.site + 2) != kStarstone)) {
            g_rom.clear();
            return false;
        }
    }
    LoadWorld();
    FindStarts();
    return true;
}

extern "C" uint32_t TerraRandoSeedId(const TerraRandoSettings *settings, const char *seed)
{
    TerraRandoSettings s = *settings;
    TerraRandoNormalize(&s);
    const uint64_t h = Hash(SeedKey(s, seed));
    const uint32_t id = (uint32_t)(h ^ (h >> 32));
    return id ? id : 1;
}

/* Settings and name -> key -> start (MakeSetup) -> places filled (Fill), again with another
 * order if it did not work out -> prices, levels -> the two files. Every step draws from a random
 * row of its own, named after what it is for, so a change in one does not move the others. */
extern "C" bool TerraRandoGenerate(const TerraRandoSettings *settings, const char *seed,
                                   const char *seed_path, const char *spoiler_path, char *error,
                                   size_t error_size)
{
    if (g_rom.empty()) {
        std::snprintf(error, error_size, "not the ROM this randomizer knows");
        return false;
    }
    /* A new seed has today's world; whatever was in play gets its own back. */
    struct Keep {
        int was = g_world_version;
        Keep() { TerraRandoWorld(kWorldNow); }
        ~Keep() { TerraRandoWorld(was); }
    } keep;
    TerraRandoSettings s = *settings;
    TerraRandoNormalize(&s);
    const std::string key = SeedKey(s, seed);
    const std::vector<Slot> slots = Stock(s, key);
    const std::vector<Place> empty = Places(s, slots, key);
    /* A start by chance: enough to do right there, or the portal next to it. On
     * Freedom's side of the bridge that is Gumin Forest alone, but the humans open
     * the towns there, and with the logs it goes on over the bridge. */
    const int kLeast = 3, kLeastEast = 2;
    const Setup setup = MakeSetup(s, key, [&](const Start &start) {
        if (!s.shuffle_revivals)
            return s.portal_near_start || HasCoast(start, s.greenland_jetty, false);
        if (!HasCoast(start, s.greenland_jetty, true, s.shuffle_quest_items))     /* no way to everything else */
            return false;
        Setup su = {s, &start, {}, {}, -1, false};
        if (start.region)
            su.up.push_back(kOurs | start.region);
        if (&start == &g_mu)
            ToMu(&su);
        if (s.start_with_spear)
            su.have.push_back(kCrySpear);
        if (s.start_with_box)
            su.have.push_back(kBox);
        const bool east = s.shuffle_quest_items && start.out_map == kOverworld && start.region == 4 &&
                          Reach(Outside(start), 1u << 4, false)[kBankEast];
        return s.portal_near_start || FreePlaces(empty, su) >= (east ? kLeastEast : kLeast);
    });
    Setup su = setup;
    std::vector<Place> places = empty;
    Map map(setup);
    /* An unlucky order can run out of places; then once more from scratch. A
     * start that was chosen may be too poor for that: then the ship is there
     * from the beginning, after that one continent after the other. */
    const int kTries = 40, kHelp = 6;
    bool filled = false;
    if (!su.Above() || su.voyage || su.portal >= 0)
        for (int n = 0; n < kTries * kHelp && !filled; n++) {
            su = setup;
            places = empty;
            if (su.voyage && s.shuffle_revivals) {
                if (n >= kTries && !su.Has(kShip))
                    su.have.push_back(kShip);
                int more = n / kTries - 1;
                for (int c : {2, 4, 1, 3, 5})
                    if (!su.Has(kOurs | c) && more-- > 0)
                        su.up.push_back(kOurs | c);
            }
            filled = Fill(&places, &su, &map, n ? key + Format("|%d", n) : key) &&
                     ((!s.ring_magirocks && !s.shuffle_revivals) || Winnable(places, su, &map));
        }
    if (!filled) {
        std::snprintf(error, error_size, su.Above() && s.shuffle_revivals && !HasCoast(*su.start, s.greenland_jetty, true, s.shuffle_quest_items)
                                             ? "this start is cut off from the sea, choose another or turn Revivals off"
                      : std::any_of(places.begin(), places.end(), [](const Place &p) { return p.excluded; })
                          ? "too many checks are excluded for these settings"
                          : "these settings leave no room for an item");
        return false;
    }
    Cheapen(&places, s);
    if (s.scale_enemies == TERRA_SCALE_SEED)
        SetLevels(&su, key, s.shuffle_revivals && Winnable(places, su, &map));
    const char *failed = nullptr;
    if (seed_path && !SaveText(seed_path, SeedText(places, slots, su, seed)))
        failed = seed_path;
    else if (spoiler_path && !SaveText(spoiler_path, SpoilerText(places, su, seed)))
        failed = spoiler_path;
    if (failed) {
        std::snprintf(error, error_size, "cannot write %s", failed);
        return false;
    }
    return true;
}
