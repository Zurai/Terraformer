/* Seed generator: the settings by name, see terra_rando_internal.h. */

#include "terra_rando_internal.h"
#include "terra_scale.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace rando {

/* ---- settings ------------------------------------------------------------ */

const char *const kSettingName[SET_COUNT] = {
    "random_start", "start_with_spear", "start_with_box", "start_with_portal", "portal_near_start",
    "start_continents", "start_gems", "shuffle_world", "greenland_jetty", "shuffle_revivals", "shuffle_key_items",
    "shuffle_quest_items",
    "progressive_weapons", "progressive_armor", "strong_weapons", "starstones",
    "skip_dryvale", "time_bombs", "shuffle_gifts",
    "shuffle_magirocks", "growth_checks", "town_quest_items", "airfields_need_plans", "towns_fully_grown", "loire_needs_vote",
    "shopsanity", "shop_rings", "ring_magirocks", "rings_without_gems", "shop_prices", "open_towers", "skip_scenes",
    "scale_enemies", "excluded_checks",
};
const char *const kPriceMode[] = {"random", "fair", "original"};
const char *const kBombMode[] = {"off", "together", "single"};
const char *const kScaleMode[] = {"off", "down", "match", "seed"};

bool *SettingSwitch(TerraRandoSettings *s, int i)
{
    switch (i) {
    case SET_SPEAR: return &s->start_with_spear;
    case SET_BOX: return &s->start_with_box;
    case SET_PORTAL: return &s->start_with_portal;
    case SET_NEAR: return &s->portal_near_start;
    case SET_WORLD: return &s->shuffle_world;
    case SET_JETTY: return &s->greenland_jetty;
    case SET_REVIVALS: return &s->shuffle_revivals;
    case SET_KEYS: return &s->shuffle_key_items;
    case SET_QUESTS: return &s->shuffle_quest_items;
    case SET_WEAPONS: return &s->progressive_weapons;
    case SET_ARMOR: return &s->progressive_armor;
    case SET_STRONG: return &s->strong_weapons;
    case SET_DRYVALE: return &s->skip_dryvale;
    case SET_GIFTS: return &s->shuffle_gifts;
    case SET_MAGIROCKS: return &s->shuffle_magirocks;
    case SET_GROWTH: return &s->growth_checks;
    case SET_TOWN_QUESTS: return &s->town_quest_items;
    case SET_AIRFIELDS: return &s->airfields_need_plans;
    case SET_TOWNS_FULL: return &s->towns_fully_grown;
    case SET_LOIRE: return &s->loire_needs_vote;
    case SET_SHOPS: return &s->shopsanity;
    case SET_RINGS: return &s->shop_rings;
    case SET_RING_COST: return &s->ring_magirocks;
    case SET_RING_GEMS: return &s->rings_without_gems;
    case SET_TOWERS: return &s->open_towers;
    case SET_SCENES: return &s->skip_scenes;
    default: return nullptr;
    }
}

/* An id as FindStarts makes them: a map, with "o" before it the place outside. For settings
 * that are read before the ROM is: there is nothing to look it up in yet. */
static bool LooksLikeStart(const std::string &id)
{
    const size_t digits = id.rfind('o', 0) == 0 ? 1 : 0;
    return id.size() > digits && id.size() <= digits + 4 &&
           std::all_of(id.begin() + (std::ptrdiff_t)digits, id.end(), [](unsigned char c) { return std::isdigit(c); });
}

std::string SettingsText(const TerraRandoSettings &s)
{
    std::string out;
    for (int i = 0; i < SET_COUNT; i++) {
        char value[TERRA_RANDO_VALUE];
        TerraRandoSettingGet(&s, i, value, sizeof value);
        if (i == SET_EXCLUDED && !std::strcmp(value, "none"))
            continue;           /* so these seeds are the same as before there was such a thing */
        out += std::string(i ? ", " : "") + kSettingName[i] + "=" + value;
    }
    return out;
}

/* Everything random hangs on this. */
std::string SeedKey(const TerraRandoSettings &s, const std::string &seed)
{
    return Format("v%d|", TERRA_RANDO_VERSION) + SettingsText(s) + "|" + seed;
}

/* The wares of a shop go together. */
void Exclude(TerraRandoSettings *s, int place)
{
    const int head = TerraPlaceHead(place);
    for (int i = head; i < kPlaceNames && TerraPlaceHead(i) == head; i++)
        s->excluded[i] = true;
}

} // namespace rando

using namespace rando;

extern "C" void TerraRandoDefaults(TerraRandoSettings *s)
{
    *s = TerraRandoSettings();
    std::snprintf(s->start, sizeof s->start, "all");
    s->start_with_spear = s->start_with_box = true;
    s->shuffle_world = s->shuffle_gifts = s->shuffle_magirocks = true;
    s->shuffle_revivals = s->shuffle_key_items = s->shuffle_quest_items = true;
    s->starstones = 5;
    s->growth_checks = s->town_quest_items = true;
    s->shopsanity = true;
    s->shop_rings = s->ring_magirocks = false;
    s->shop_prices = TERRA_PRICES_FAIR;
    s->open_towers = s->skip_scenes = true;
    s->scale_enemies = TERRA_SCALE_DOWN;
}

extern "C" void TerraRandoCheckStart(TerraRandoSettings *s)
{
    const std::string v = s->start;
    if (v == "off" || v == "underworld" || v == "all" || StartById(v))
        return;
    TerraRandoSettings standard;
    TerraRandoDefaults(&standard);
    std::snprintf(s->start, sizeof s->start, "%s", standard.start);
}

extern "C" int TerraRandoSettingCount(void) { return SET_COUNT; }
extern "C" const char *TerraRandoSettingName(int i) { return kSettingName[i]; }

extern "C" void TerraRandoSettingGet(const TerraRandoSettings *s, int i, char *out, size_t size)
{
    switch (i) {
    case SET_START:
        std::snprintf(out, size, "%s", s->start);
        break;
    case SET_CONTINENTS:
        std::snprintf(out, size, "%d", s->start_continents);
        break;
    case SET_STARS:
        std::snprintf(out, size, "%d", s->starstones);
        break;
    case SET_GEMS:
        std::snprintf(out, size, "%d", s->start_gems);
        break;
    case SET_PRICES:
        std::snprintf(out, size, "%s", kPriceMode[s->shop_prices]);
        break;
    case SET_BOMBS:
        std::snprintf(out, size, "%s", kBombMode[s->time_bombs]);
        break;
    case SET_SCALE:
        std::snprintf(out, size, "%s", kScaleMode[s->scale_enemies]);
        break;
    case SET_EXCLUDED: {
        std::string list;
        for (int k = 0; k < kPlaceNames; k++)
            if (s->excluded[k] && TerraPlaceHead(k) == k)
                list += Format("%s%c%X", list.empty() ? "" : ",", kPlaceName[k].kind, kPlaceName[k].key);
        std::snprintf(out, size, "%s", list.empty() ? "none" : list.c_str());
        break;
    }
    default:
        std::snprintf(out, size, "%s",
                      *SettingSwitch(const_cast<TerraRandoSettings *>(s), i) ? "yes" : "no");
    }
}

extern "C" bool TerraRandoSettingSet(TerraRandoSettings *s, const char *name, const char *value)
{
    int i = 0;
    while (i < SET_COUNT && std::strcmp(kSettingName[i], name) != 0)
        i++;
    if (i == SET_COUNT)
        return false;
    const std::string v = value;
    if (bool *on = SettingSwitch(s, i)) {
        if (v != "yes" && v != "no")
            return false;
        *on = v == "yes";
        return true;
    }
    if (i == SET_START) {
        if (v != "off" && v != "underworld" && v != "all" && (g_starts.empty() ? !LooksLikeStart(v) : !StartById(v)))
            return false;
        std::snprintf(s->start, sizeof s->start, "%s", value);
        return true;
    }
    if (i == SET_PRICES || i == SET_SCALE || i == SET_BOMBS) {
        for (int mode = 0; mode < (i == SET_SCALE ? 4 : 3); mode++) {
            if (v == (i == SET_PRICES ? kPriceMode : i == SET_SCALE ? kScaleMode : kBombMode)[mode]) {
                (i == SET_PRICES ? s->shop_prices : i == SET_SCALE ? s->scale_enemies : s->time_bombs) = mode;
                return true;
            }
        }
        return false;
    }
    if (i == SET_EXCLUDED) {        /* what it knows of the list counts */
        bool all = true;
        std::fill(std::begin(s->excluded), std::end(s->excluded), false);
        for (size_t at = 0; v != "none" && at < v.size();) {
            const size_t comma = std::min(v.find(',', at), v.size());
            const TerraPlaceName *p =
                TerraPlaceNameOf(v[at], (int)std::strtol(v.substr(at + 1, comma - at - 1).c_str(), nullptr, 16));
            if (p)
                Exclude(s, (int)(p - kPlaceName));
            all &= p != nullptr;
            at = comma + 1;
        }
        return all;
    }
    char *end;
    const long n = std::strtol(value, &end, 10);
    if (end == value || *end || n < 0 || n > (i == SET_GEMS ? 7999 : 5))
        return false;
    (i == SET_CONTINENTS ? s->start_continents : i == SET_STARS ? s->starstones : s->start_gems) = (int)n;
    return true;
}

extern "C" void TerraRandoNormalize(TerraRandoSettings *s)
{
    if (!s->shopsanity) {
        s->shop_rings = false;
        s->shop_prices = TERRA_PRICES_FAIR;
    }
    if (!s->shop_rings)
        s->ring_magirocks = false;
    if (!s->ring_magirocks)
        s->rings_without_gems = false;
    if (!s->growth_checks || !s->shuffle_world || !s->shuffle_revivals)
        s->town_quest_items = s->towns_fully_grown = s->loire_needs_vote = false;
    if (!s->town_quest_items)           /* else they are where Will is, and he has flown by then */
        s->airfields_need_plans = false;
    if (s->towns_fully_grown)
        s->loire_needs_vote = false;
    if (!s->shuffle_world || !s->shuffle_revivals)      /* the ship is no item then */
        s->greenland_jetty = false;
    if (s->progressive_weapons)         /* the RocSpear is soon too weak to be wielded */
        s->strong_weapons = true;
    if (s->shuffle_world) {
        s->skip_scenes = true;      /* the box may be in the elder's room */
        if (!s->shuffle_revivals) {         /* the logic for them hangs on it */
            s->shuffle_key_items = false;
            s->starstones = 0;
        }
        if (!s->starstones) {               /* no airship */
            s->skip_dryvale = false;
            s->time_bombs = TERRA_BOMBS_OFF;
        }
        s->shuffle_quest_items &= s->shuffle_key_items;
        return;
    }
    /* Nothing of this exists without the world items. */
    std::snprintf(s->start, sizeof s->start, "off");
    s->start_with_spear = s->start_with_box = s->start_with_portal = false;
    s->portal_near_start = s->shuffle_revivals = s->shuffle_key_items = s->shuffle_quest_items = false;
    s->skip_dryvale = false;
    s->start_continents = s->starstones = s->time_bombs = 0;
}
