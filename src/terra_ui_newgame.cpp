/* The overlay: the settings of new seeds, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "terra_checklist.h"

extern "C" {
#include "terra_sign.h"
}

namespace ui {

static char s_made[TERRA_CODE_SIZE]; /* what "Generate seed" gave */
static char s_made_error[160];

/* ── Randomizer: settings ──────────────────────────────────────────────── */

/* Where new games begin. True if it was changed. */
static bool StartCombo(TerraRandoSettings *r)
{
    static const struct { const char *id, *label; } kRandom[] = {
        {"all", "Random: anywhere"},
        {"underworld", "Random: Underworld"},
        {"off", "Crysta, Ark's bed"},
    };
    std::string now = r->start;
    for (const auto &k : kRandom)
        if (now == k.id)
            now = k.label;
    for (int i = 0; i < TerraRandoStartCount(); i++)
        if (now == TerraRandoStartId(i))
            now = TerraRandoStartLabel(i);
    bool changed = false;
    static const char kTip[] =
        "Where a new game begins. On the overworld Ark has the continent he stands\n"
        "on, and needs the ship, South America and the portal to reach Crysta.";
    if (!Shown("Where it begins", kTip))
        return false;
    Above("Where it begins", kTip);
    if (ImGui::BeginCombo("##start", now.c_str(), ImGuiComboFlags_HeightLarge)) {
        auto entry = [&](const char *id, const char *label) {
            const bool on = std::strcmp(r->start, id) == 0;
            ImGui::PushID(id);
            if (ImGui::Selectable(label, on)) {
                std::snprintf(r->start, sizeof r->start, "%s", id);
                changed = true;
            }
            if (on)
                ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        };
        for (const auto &k : kRandom)
            entry(k.id, k.label);
        ImGui::Separator();
        for (int i = 0; i < TerraRandoStartCount(); i++)
            if (std::strcmp(TerraRandoStartId(i), "10") != 0) /* Crysta: that is the bed */
                entry(TerraRandoStartId(i), TerraRandoStartLabel(i));
        ImGui::EndCombo();
    }
    Tip(kTip);
    return changed;
}

/* Goes through the whole making of a seed and keeps only its code: no file and
 * no spoiler log, whoever makes the seed for a race wants to play it, too. */
static void GenerateCode()
{
    const std::string number = NewNumber(TerraUiSeedName());
    char error[128] = "";
    s_made[0] = s_made_error[0] = 0;
    if (!TerraRandoGenerate(&g_settings.rando, number.c_str(), nullptr, nullptr, error, sizeof error))
        std::snprintf(s_made_error, sizeof s_made_error, "No seed: %s", error);
    else if (!TerraRandoCode(&g_settings.rando, number.c_str(), s_made))
        std::snprintf(s_made_error, sizeof s_made_error, "This seed has no code");
}

/* The groups of the page, one after the other. True: a setting was changed. */

static bool SeedGroup(TerraRandoSettings *r)
{
    bool changed = false;
    static const char kSeedTip[] =
        "For the next new seed: a number or any word. Empty: a new one every time.";
    Group("Seed");
    if (Shown("Seed", kSeedTip)) {
        Above("Seed", kSeedTip);
        changed |= ImGui::InputTextWithHint("##seed", "random", g_seed_name, sizeof g_seed_name);
        Tip(kSeedTip);
        if (IsCode(g_seed_name))
            ImGui::TextColored(Rgb(0xFF, 0xC0, 0x50), "This is a seed code: start it with \"Enter Seed\"");
    }
    if (Action("Generate seed", "Makes a seed with these settings now and gives its code, e.g. for a race:\n"
                                "everybody takes \"New Game\", \"Enter Seed\". Nothing starts, and no spoiler\n"
                                "log is written."))
        GenerateCode();
    if (g_query.empty() && s_made[0])
        CodeLine(s_made);
    if (g_query.empty() && s_made_error[0])
        ImGui::TextColored(Rgb(0xFF, 0x60, 0x50), "%s", s_made_error);
    if (Action("Set all to the defaults", "The excluded checks stay as they are.")) {
        const TerraRandoSettings old = *r;
        TerraRandoDefaults(r);
        std::copy(std::begin(old.excluded), std::end(old.excluded), r->excluded);
        changed = true;
    }
    if (const int excluded = ChecklistExcluded(r))
        Note("%d %s excluded, see the page Exclude checks.", excluded, excluded == 1 ? "check is" : "checks are");
    return changed;
}

static bool ShuffleGroup(TerraRandoSettings *r)
{
    bool changed = false;
    Group("Shuffle");
    changed |= Check("Towers, continents, portal and box", &r->shuffle_world,
                     "The ends of the towers and the caves of Mu and Polynesia give anything;\n"
                     "the continents, both islands, the portal and the box are items to be\n"
                     "found. Off: the story stays as it is and the\n"
                     "game begins in Ark's bed.");
    ImGui::BeginDisabled(!r->shuffle_world);
    changed |= Check("Plants, birds, wind, animals and humans", &r->shuffle_revivals,
                     "What Ark revives on the surface is an item as well, and the five deeds that\n"
                     "revive it (Ra Tree, Grecliff, Windvale, Zue, Eklemata) give anything.\n"
                     "Jungles stay shut without plants, towns without humans. Ship and airplane\n"
                     "are items, too. The airplane starts and lands at an airfield with A,\n"
                     "L goes down, R up.");
    ImGui::BeginDisabled(!r->shuffle_revivals);
    changed |= Check("Jetty in Greenland", &r->greenland_jetty,
                     "The ship can land on the southwest coast of Greenland, it takes nothing else.\n"
                     "Off: no jetty, as in the vanilla game. The gull in South America flies there\n"
                     "once the birds and the wind are back.");
    changed |= Check("Key items", &r->shuffle_key_items,
                     "Giant Leaves, Ra Dewdrop, RocSpear, Sharp Claws, Snowgrass Leaf, Holy Seal,\n"
                     "Protect Bell, Dog Whistle, Tower Key, the four jewels of Sylvain Castle,\n"
                     "Engagement Ring, Air Herb, Magic Anchor, Sewer Key, Crystal Thread and\n"
                     "ElleCape can be anywhere, and so can Speed Shoes and Sleepless Seal.\n"
                     "Elle gives something for the thread, the top of tower 5 wants the cape on,\n"
                     "and Columbus has something for who lifts the curse with the jewels.\n"
                     "The others stay where they are.");
    ImGui::BeginDisabled(!r->shuffle_key_items);
    changed |= Check("Quest items", &r->shuffle_quest_items,
                     "Mushroom, Red Scarf and Portrait can be anywhere, and where they were is a\n"
                     "place of the seed. The seed may need the Portrait for the election in Loire,\n"
                     "never the other two. So can the logs for the bridge at Colorado, four and\n"
                     "five of them: the two creatures in Gumin Forest are places, and what lies\n"
                     "behind the bridge counts. And so can the Pretty Flower for the silent girl\n"
                     "at the nomads: the flower girl in Loire sells one thing of the seed, once,\n"
                     "and what lies in the apartment of the family in Yunkou counts.");
    ImGui::EndDisabled();
    changed |= Slide("Starstones", &r->starstones, 0, 5, r->starstones ? "%d of 5" : "Off",
        "The goal. The five Starstones can be anywhere, and whoever had one gives\n"
        "anything. Hold up this many of them in Dryvale (equip one, X in front of\n"
        "a skull), then the last switch in the Labtower opens the airship and the way\n"
        "to the end.\n"
        "Off: the airship stays shut, the seed has no end.");
    ImGui::BeginDisabled(!r->starstones);
    changed |= Check("Skip holding them up in Dryvale", &r->skip_dryvale,
                     "The switch in the Labtower works as soon as Ark has enough Starstones.\n"
                     "The way through Dryvale is not needed.");
    static const char *const kBombs[] = {"In the airship, as in the vanilla game", "Item: all seven in one place",
                                         "Items: each of the seven on its own"};
    changed |= Pick("Time Bombs", &r->time_bombs, kBombs, 3,
        "The seven bombs for the computers of the airship. As items they can be\n"
        "anywhere, the last switch in the Labtower then wants all seven, too, and\n"
        "small money chests give way to them.");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    changed |= Check("Magirock crystals", &r->shuffle_magirocks,
                     "The free-standing crystals give anything, Magirocks can be in any chest.");
    changed |= Check("NPC gifts", &r->shuffle_gifts, "Five pins that people hand out, and the grave of the rich man in Louran.");
    return changed;
}

static bool WeaponsGroup(TerraRandoSettings *r)
{
    bool changed = false;
    Group("Weapons and armor");
    changed |= Check("Progressive weapons", &r->progressive_weapons,
                     "Every weapon of the seed is the next better one than the best Ark has.\n"
                     "When his pack is full, the weakest one goes.\n"
                     "The RocSpear stays an item of its own.");
    changed |= Check("Progressive armor", &r->progressive_armor,
                     "The same for armor. The ElleCape stays an item of its own.");
    ImGui::BeginDisabled(r->progressive_weapons);
    bool strong = r->strong_weapons || r->progressive_weapons;
    if (Check("With the RocSpear every weapon breaks rocks", &strong,
              "Once Ark has the RocSpear, all his weapons break the rocks in Grecliff,\n"
              "weaker and stronger ones. Without it none does.\n"
              "Off: he has to wield the RocSpear itself.\n"
              "Always so with progressive weapons.")) {
        r->strong_weapons = strong;
        changed = true;
    }
    ImGui::EndDisabled();
    return changed;
}

static bool ShopsGroup(TerraRandoSettings *r)
{
    bool changed = false;
    Group("Shopsanity");
    changed |= Check("Shopsanity", &r->shopsanity,
                     "Every weapon and armor for sale is a place of the seed: 77 of them, each\n"
                     "sold once. All wares change places among the shops, every shop has at\n"
                     "least one item of the seed. Of every weapon and armor one is in the\n"
                     "seed, the others make room for money and Bulbs.");
    ImGui::BeginDisabled(!r->shopsanity);
    changed |= Check("Shuffle pins and rings into the pool", &r->shop_rings,
                     "The 134 rings and pins of the magic shops are places of the seed, too, and\n"
                     "every one of them can be anywhere.");
    ImGui::BeginDisabled(!r->shop_rings);
    changed |= Check("Ring checks cost Magirocks", &r->ring_magirocks,
                     "One each, besides the gems. Only 65 of the 134 stay for sale then, so\n"
                     "that the 73 Magirocks of the game are enough for all of them.");
    ImGui::BeginDisabled(!r->ring_magirocks);
    changed |= Check("Magic shops take no gems", &r->rings_without_gems,
                     "Ring checks cost their Magirock and nothing else, and the\n"
                     "shop shows no gems.");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    static const char *const kPrices[] = {"Random, 10 to 5000", "Fair, 100 to 1000", "Original, as the ware that was there"};
    changed |= Pick("Prices", &r->shop_prices, kPrices, 3, "What the items of the seed cost in the shops.");
    ImGui::EndDisabled();
    return changed;
}

static bool TownsGroup(TerraRandoSettings *r)
{
    bool changed = false;
    Group("Towns");
    changed |= Check("Town growth relevant", &r->growth_checks,
                     "What can only be had once a town has grown is a place of the seed and may\n"
                     "hold something important: the crystals and shops of the grown towns. The\n"
                     "location tracker tells what a town still needs to grow.\n"
                     "Off: towns grow all the same, but what they have then is neither in the\n"
                     "seed nor in the tracker.");
    ImGui::BeginDisabled(!r->growth_checks || !r->shuffle_world || !r->shuffle_revivals);
    ImGui::Indent();
    changed |= Check("Shuffle town quest items", &r->town_quest_items,
                     "Tin Sheet, Tinned Sardines, Wine, Fancy Clothes, Matis's Painting, Camera,\n"
                     "Airfield Plans, Tasty Meat, Royal Letter, the Nirlake Letters (all nine at\n"
                     "once) and the Crystal that the caravan sells (with Shopsanity) can be\n"
                     "anywhere. Who has them in the vanilla game gives something of the seed\n"
                     "instead, and so do Rich and Stoma, who pay for what they get. All of this\n"
                     "works in any order, also when the town has grown already.");
    ImGui::BeginDisabled(!r->town_quest_items);
    changed |= Check("Airfields need the plans", &r->airfields_need_plans,
                     "The airfields appear once the Airfield Plans are found: the airplane alone\n"
                     "goes nowhere.\n"
                     "Off: they are there as soon as Ark has the airplane.");
    ImGui::EndDisabled();
    changed |= Check("Towns are fully grown", &r->towns_fully_grown,
                     "Loire, Freedom, Litz, Nirlake and Suncoast are at their largest, with all\n"
                     "their shops, as soon as the humans are back.");
    ImGui::BeginDisabled(r->towns_fully_grown);
    changed |= Check("Loire only needs a vote", &r->loire_needs_vote,
                     "Loire is at its largest right after the election.\n"
                     "Off: it also takes Eddy's light in Freedom, Pierre's Camera, the Wine, the\n"
                     "Fancy Clothes and Matis's Painting.\n"
                     "The election comes once Ark was in Storkolm and the King has the Portrait.");
    ImGui::EndDisabled();
    ImGui::Unindent();
    ImGui::EndDisabled();
    return changed;
}

static bool StartGroup(TerraRandoSettings *r)
{
    bool changed = false;
    Group("Start");
    ImGui::BeginDisabled(!r->shuffle_world);
    changed |= StartCombo(r);
    changed |= Check("Start with the CrySpear", &r->start_with_spear,
                     "Off: it lies in one of the first four chests in Crysta.");
    changed |= Check("Start with the box", &r->start_with_box,
                     "The box is the game's menu on SELECT.\n"
                     "Off: it lies in one of the first four chests in Crysta.");
    changed |= Check("Start with the portal", &r->start_with_portal,
                     "The way between Underworld and overworld is open.");
    changed |= Check("Portal near the start", &r->portal_near_start,
                     "For a start on the overworld. Off: the portal's cave stays in the north of\n"
                     "South America, and the ship, South America and the portal have to be found\n"
                     "to get there. A random start then has at least three places to look at right\n"
                     "away. On: the cave stands next to the start and is open.");
    changed |= Slide("Continents", &r->start_continents, 0, 5, "%d",
        "This many continents are there from the start, besides the one Ark stands on.");
    ImGui::EndDisabled();
    if (Shown("Gems")) {
        Above("Gems", nullptr);
        if (ImGui::InputInt("##gems", &r->start_gems, 100, 1000)) {
            r->start_gems = std::clamp(r->start_gems, 0, 7999);
            changed = true;
        }
        Tip("In the purse from the start, up to 7999.");
    }
    return changed;
}

static bool EnemiesGroup(TerraRandoSettings *r)
{
    bool changed = false;
    Group("Enemies");
    static const char *const kScale[] = {"As in the vanilla game", "Never above Ark's level",
                                         "Always at Ark's level", "By the order of the seed"};
    changed |= Pick("Strength", &r->scale_enemies, kScale, 4,
        "Never above: enemies of a late area come down to what Ark can handle with\n"
        "his level and gear, so a game can begin anywhere.\n"
        "Always at: those of early areas come up as well.\n"
        "By the order: every area has levels of its own, low where the seed leads first\n"
        "and high where it leads last. They do not change with Ark, so an area he enters\n"
        "too early is hard. The spoiler log lists them.\n"
        "EXP changes with the levels, gems do not.");
    ImGui::Indent();
    if (Check("Levels when entering an area", &g_settings.area_levels,
              "Below its name on the screen: the levels of the enemies there.\n"
              "Only in games with enemies \"By the order of the seed\". Counts at once,\n"
              "also in a game that has begun.")) {
        TerraSignSetLevels(g_settings.area_levels);
        SaveSettings();
    }
    ImGui::Unindent();
    return changed;
}

static bool StoryGroup(TerraRandoSettings *r)
{
    bool changed = false;
    Group("Story");
    changed |= Check("All towers open", &r->open_towers,
                     "Off: a tower opens after the one before it, as in the vanilla game.");
    ImGui::BeginDisabled(r->shuffle_world);
    bool skip = r->skip_scenes || r->shuffle_world;
    if (Check("Skip scenes", &skip,
              "No chapter card, no talk with Elle and no scenes in Crysta at the start.\n"
              "Always so while the box is shuffled.")) {
        r->skip_scenes = skip;
        changed = true;
    }
    ImGui::EndDisabled();
    return changed;
}

/* The settings for new seeds. Each has to be looked for with Shown() first, so that the search
 * finds it, and the page saves once at its end. */
void NewGamePage()
{
    TerraRandoSettings *r = &g_settings.rando;
    bool changed = false;
    Note("For new seeds; a running game keeps its own settings, and a seed that is entered as a code "
         "brings its own along.");
    const bool columns = BeginColumns(2);
    changed |= SeedGroup(r);
    changed |= ShuffleGroup(r);
    changed |= WeaponsGroup(r);
    changed |= ShopsGroup(r);
    changed |= TownsGroup(r);
    NextColumn(columns);
    changed |= StartGroup(r);
    changed |= EnemiesGroup(r);
    changed |= StoryGroup(r);
    EndColumns(columns);
    if (changed) {
        s_made[0] = s_made_error[0] = 0;    /* it was made with other settings */
        SaveSettings();
    }
}

void ExcludePage()
{
    if (!g_query.empty()) {     /* the lists have a filter of their own */
        if (Action("Exclude checks", "Which checks of new games only hold a filler, and are not in the tracker."))
            OpenPage("Randomizer > Exclude checks");
        return;
    }
    if (ChecklistPage(&g_settings.rando)) {
        s_made[0] = s_made_error[0] = 0;
        SaveSettings();
    }
}

} // namespace ui
