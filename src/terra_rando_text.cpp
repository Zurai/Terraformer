/* Seed generator: the seed file and the spoiler log, see terra_rando_internal.h. */

#include "terra_rando_internal.h"
#include "terra_file.h"

#include <cstdio>
#include <cstdlib>

namespace rando {

/* ---- output -------------------------------------------------------------- */

/* The seed file. Every line has to be one that ReadSeedFile (terra_seed.c) understands; the
 * format is in terra_seed.h. */
std::string SeedText(const std::vector<Place> &places, const std::vector<Slot> &slots,
                     const Setup &su, const std::string &seed)
{
    std::string out = "# Terraformer seed\n# seed " + seed + "\n# settings: " +
                      SettingsText(su.settings) + Format("\n# version: %d\n", TERRA_RANDO_VERSION);
    char code[TERRA_CODE_SIZE];
    if (TerraRandoCode(&su.settings, seed.c_str(), code))
        out += std::string("# code ") + code + "\n";
    out += "\n";
    if (su.settings.skip_scenes)
        out += "skip crysta\nskip intro\n";
    if (su.settings.open_towers)
        out += "skip towers\n";
    out += "skip avalanche   # until the Sharp Claws are found\n";
    if (su.settings.airfields_need_plans)
        out += "skip airfields   # until the Airfield Plans are found\n";
    if (su.settings.scale_enemies)
        out += Format("scale %d   # %s\n", su.settings.scale_enemies, kScaleMode[su.settings.scale_enemies]);
    for (const Setup::Levels &l : su.levels)
        out += Format("level %X %X %X   # %s: %d-%d\n", l.area, l.from, l.to, kLevelArea[l.area].area, l.from, l.to);
    if (const Start *s = su.start)
        out += Format("start %X %X %X %X %X %X %X %X   # %s\n", s->map, s->x, s->y, s->dir, s->b490,
                      s->out_map, s->out_x, s->out_y, s->label.c_str());
    if (su.portal >= 0)
        out += Format("portal %X %X\n", su.portal & 255, su.portal >> 8);
    if (su.voyage || su.settings.shuffle_revivals)
        for (const Dock &d : g_world.docks)
            if (su.settings.greenland_jetty || !InGreenland(d))
                out += Format("dock %X %X %d\n", d.x, d.y, d.north);
    if (su.settings.shuffle_revivals)
        for (const auto &g : kGate)
            for (int n = 1; n <= 5; n++)
                if (g.second >> n & 1)
                    out += Format("gate %X %d   # %s: %s\n", g.first, n, MapName(g.first).c_str(), kRevived[n]);
    out += Format("world %d\n", kWorldNow);
    if (su.settings.towns_fully_grown || su.settings.loire_needs_vote)
        out += su.settings.towns_fully_grown ? "town full\n" : "town vote\n";
    if (su.settings.starstones)
        out += Format("stars %d\n", su.settings.starstones);
    if (su.settings.strong_weapons)
        out += "rocks all\n";
    if (su.settings.skip_dryvale)
        out += "skip dryvale\n";
    if (su.settings.time_bombs)
        out += Format("bombs %d   # %s\n", su.settings.time_bombs, kBombMode[su.settings.time_bombs]);
    for (int item : su.have)
        if (item != kShip || std::none_of(places.begin(), places.end(), [](const Place &p) { return p.item == kShip; }))
            out += Format("have %04X   # %s\n", item, ItemName(item).c_str());
    static const char *const kLine[] = {"tower %d", "chest %03X", "rock %02X", "gift %06X", "event %d",
                                        "shop %03X"};
    for (int kind = kTower; kind <= kShopWare; kind++) {
        std::vector<const Place *> rows;
        for (const Place &p : places)
            if (p.kind == kind)
                rows.push_back(&p);
        std::sort(rows.begin(), rows.end(), [](const Place *a, const Place *b) { return a->key < b->key; });
        if (!rows.empty())
            out += "\n";
        for (const Place *p : rows)
            out += Format(kLine[kind], p->key) +
                   Format(" %04X", p->item) + (p->kind == kShopWare ? Format(" %X %X", p->price, p->rocks) : "") +
                   Format("   # %s: %s -> %s\n", p->name.c_str(),
                          ItemName(p->vanilla).c_str(), ItemName(p->item).c_str());
    }
    out += "\n";
    for (int i = 0; i < kPlaceNames; i++)
        if (su.settings.excluded[i] && TerraPlaceHead(i) == i) {
            char title[128];
            TerraPlaceTitle(i, false, title, sizeof title);
            out += Format("exclude %c %X   # %s - %s\n", kPlaceName[i].kind, kPlaceName[i].key, kPlaceName[i].area, title);
        }
    for (const Slot &s : slots)     /* healing items that lie somewhere else now */
        if (!s.check && s.now.addr != s.was.addr)
            out += Format("ware %06X %02X %X %X   # %s\n", s.was.addr, s.now.item, s.now.price, s.now.limit,
                          ItemName(s.now.item).c_str());
    for (const Slot &s : slots)
        if (s.gone)
            out += Format("gone %X   # %s\n", s.n, ItemName(s.was.item).c_str());
    /* Grown shops that are none of the seed: their rings must not take what the
     * places cost. */
    if (su.settings.ring_magirocks && !su.settings.growth_checks)
        out += "rings free\n";
    return out;
}

/* The spoiler log, for people only. */
std::string SpoilerText(const std::vector<Place> &places, const Setup &su, const std::string &seed)
{
    std::string out = "Terraformer - spoiler log, seed " + seed + "\n\nSettings\n";
    for (int i = 0; i < SET_EXCLUDED; i++) {
        char value[32];
        TerraRandoSettingGet(&su.settings, i, value, sizeof value);
        out += Format("  %-18s %s\n", kSettingName[i], value);
    }
    std::string excluded;
    for (int i = 0; i < kPlaceNames; i++)
        if (su.settings.excluded[i] && TerraPlaceHead(i) == i) {
            char title[128];
            TerraPlaceTitle(i, false, title, sizeof title);
            excluded += std::string("  ") + kPlaceName[i].area + " - " + title + "\n";
        }
    if (!excluded.empty())
        out += "\nExcluded checks (only fillers)\n" + excluded;
    if (!su.dropped.empty()) {
        std::map<int, int> count;
        for (int item : su.dropped)
            count[item]++;
        out += "\nNot in this seed, to make room for these fillers\n";
        for (const auto &c : count)
            out += Format("  %d x ", c.second) + ItemName(c.first) + "\n";
    }
    if (su.settings.shuffle_world) {
        out += "\nStart: " + (su.start ? su.start->label : std::string("Crysta, Ark's bed")) + "\n";
        if (su.portal >= 0) {
            const int dx = (su.portal & 255) - su.start->out_x / 16;
            const int dy = (su.portal >> 8) - su.start->out_y / 16;
            std::string way;
            if (dy)
                way += Format("%d %s", std::abs(dy), dy > 0 ? "south" : "north");
            if (dx)
                way += Format("%s%d %s", dy ? ", " : "", std::abs(dx), dx > 0 ? "east" : "west");
            out += "Portal cave: " + way + " of the place outside (tiles)\n";
        }
        if (su.voyage)
            out += "Portal cave: where it always was, in the north of South America\n";
        out += "\nImportant items\n";
        std::vector<int> important = {kBox, kCrySpear, kPortal, kShip, kPlane, kOurs | 1, kOurs | 2, kOurs | 3,
                                      kOurs | 4, kOurs | 5, kMu, kPolynesia, kRevival | 1, kRevival | 2, kRevival | 3,
                                      kRevival | 4, kRevival | 5};
        if (su.settings.shuffle_key_items)
            for (const auto &k : kKeyItem)
                important.push_back(k.item);
        for (int item : TownItems(su.settings))
            important.push_back(item);
        for (int item : important) {
            if ((item == kShip && !su.voyage && !su.settings.shuffle_revivals) ||
                (item == kPlane && !su.settings.shuffle_revivals) ||
                ((item & ~7) == kRevival && !su.settings.shuffle_revivals))
                continue;
            std::string where = "from the start";
            for (const Place &p : places)
                if (p.item == item)
                    where = p.name;
            out += Format("  %-15s %s\n", ItemName(item).c_str(), where.c_str());
        }
        if (su.settings.starstones)
            out += Format("\nStarstones (%d open the airship)\n", su.settings.starstones);
        for (const Place &p : places)
            if (su.settings.starstones && p.item == kStarstone)
                out += "  " + p.name + "\n";
        if (su.settings.time_bombs)
            out += "\nTime Bombs (the airship needs all seven)\n";
        for (const Place &p : places)
            if (p.item == kTimeBomb || p.item == kTimeBombs)
                out += "  " + p.name + "\n";
    }
    if (!su.levels.empty())
        out += "\nLevels of the enemies, in the order the areas open\n";
    for (const Setup::Levels &l : su.levels)
        out += Format("  %-15s %d-%d\n", kLevelArea[l.area].area, l.from, l.to);
    for (int region = kRegionStart; region <= kRegionSurface; region++) {
        bool first = true;
        for (const Place &p : places) {
            if (p.region != region)
                continue;
            if (first)
                out += Format("\n%s\n", kRegionName[region]);
            first = false;
            out += Format("  %-55s %s", p.name.c_str(), ItemName(p.item).c_str()) +
                   (p.kind == kShopWare && p.price ? Format(", %X Gems", p.price) : "") +
                   (p.rocks ? Format(", %d Magirock%s\n", p.rocks, p.rocks > 1 ? "s" : "") : "\n");
        }
    }
    return out;
}

bool SaveText(const char *path, const std::string &text)
{
    FILE *f = TerraFileBegin(path, "wb");
    if (!f)
        return false;
    std::fwrite(text.data(), 1, text.size(), f);    /* TerraFileCommit sees if it failed */
    return TerraFileCommit(f, path);
}

} // namespace rando
