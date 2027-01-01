/* Plants, birds, wind, animals and humans as items, see terra_revive.h. */

#include "terra_revive.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_gear.h"
#include "terra_gift.h"
#include "terra_maps.h"
#include "terra_msg.h"
#include "terra_rock.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_story.h"
#include "terra_shop.h"
#include "terra_star.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "terra_town.h"
#include "terra_world.h"

enum { PLANTS = 1, BIRDS, WIND, ANIMALS, HUMANS };

#define MAP_OVERWORLD     2
#define MAP_FLIGHT        5
#define MAP_LUMINA        70
#define MAP_WIND_ROOM     81
#define MAP_LOURAN        97    /* by day, its rooms up to 112 */
#define MAP_LOURAN_NIGHT  420
#define MAP_STORKOLM      500   /* by night; its house up to MAP_STORKOLM_LAST */
#define MAP_STORKOLM_LAST 505
#define MAP_FEAST         189   /* Loire Castle as the eating contest */
#define MAP_LAKES         539
#define MAP_TOWER         540   /* Mermaid Tower */
#define MAP_ASTARICA      293
#define MAP_LABTOWER      600

/* Ours, unused by the game. */
#define FLAG_DONE         0x3D0   /* + n: deed n is done, its item given */
#define FLAG_WIND_RAISED  0x3D6   /* set by the wind room's script */
#define FLAG_TO_WINDVALE  0x3D7   /* the gull still offers the flight there */
#define FLAG_LUMINA_72    0x3D8   /* which Lumina the overworld leads to */
#define FLAG_LUMINA_71    0x3D9
#define FLAG_NEVER        0x3DA
#define FLAG_SPRING       0x3DB   /* the spring in the Ra Tree gave its item */
#define FLAG_NEST         0x3DC   /* Periton's nest in Grecliff did */
#define FLAG_SNOWGRASS    0x3DD   /* the Snowgrass in Eklemata did */
#define FLAG_ALWAYS       0x3DE
#define FLAG_LOURAN_NIGHT 0x3DF   /* the overworld leads to Louran by night */
#define FLAG_FEAST        0x3E0   /* and to the eating contest in Loire Castle */
#define FLAG_STORKOLM     0x3E1   /* Ark was in Storkolm */
#define ITEM_PORTRAIT     0x3B
#define ITEM_DOG_WHISTLE  0x43
#define FLAG_OURS         0x3D0   /* from here on */
#define FLAG_NANA         0x3E2   /* Nana in the Mermaid Tower gave her item */
#define FLAG_NO_SWITCH    0x3E4   /* the last switch in the Labtower is not to be used */
#define FLAG_GULLS        0x3FC   /* humans and wind: the gulls only say "......" and fly */
/* 0x3E3, 0x3E5, 0x3E6: terra_star.c; 0x3E7: terra_quest.c; from 0x3E8 on: terra_run.c */

#define FLAG_LABTOWER     0x40A   /* the overworld shows it (condition $0A of $DA:0000) */
#define FLAG_KING_SPOKE   0x041   /* King of Birds asked for the wind */

/* ---- the deeds ---------------------------------------------------------- */

typedef struct Deed {
    const char *name, *message, *missing;
    int boss_map, out_map;      /* the patched jump leads from one to the other */
    int flags[3];               /* what the game sets at the end */
} Deed;

static const Deed kDeed[TERRA_REVIVALS + 1] = {
    {0},
    {"Plants", "The plants are back!",
     "Shut until the plants are back", 320, MAP_LUMINA, {0x15E}},
    {"Birds", "The birds are back!",
     "Shut until the birds are back", 333, 327, {0x15F}},
    {"Wind", "The wind is back!",
     "Shut until the wind is back", 0, 0, {0x040}},
    {"Animals", "The animals are back!",
     "Shut until the animals are back", 368, 350, {0x160, 0x401}},
    {"Humans", "The humans are back!",
     "Shut until the humans are back", 395, 370, {0x161, 0x400}},
};

const char *TerraReviveName(int n)
{
    return n >= 1 && n <= TERRA_REVIVALS ? kDeed[n].name : "?";
}

const char *TerraReviveMessage(int n)
{
    return n >= 1 && n <= TERRA_REVIVALS ? kDeed[n].message : "?";
}

bool TerraReviveDone(int n)
{
    return n > TERRA_REVIVALS ? TerraTownPaid(n) : TerraFlag(FLAG_DONE + n);
}

/* ---- script patches ----------------------------------------------------- */

#define NOP 0xEA
#define FLAG_WORD(f, on) (uint8)(f), (uint8)((f) >> 8 | ((on) ? 0x80 : 0))

typedef struct ScriptPatch {
    uint32 addr;
    int len;
    uint8 vanilla[24], ours[24];
} ScriptPatch;

static const ScriptPatch kPatch[] = {
    /* After "Defeated ...!": no dialog and no scene, COP 14 <map> <dir, b490>
     * <x> <y> to where the area is entered, COP BC, RTL. */
    {0x97C814, 13, {0x02, 0x1B, 0x57, 0xC8, 0x02, 0x1F, 0x02, 0x19, 0x47, 0x00, 0x00, 0x70, 0x01},
     {0x02, 0x14, 0x46, 0x00, 0x00, 0x55, 0xF8, 0x00, 0xB0, 0x00, 0x02, 0xBC, 0x6B}},
    {0x90AB3D, 13, {0x02, 0x1B, 0x82, 0xAB, 0x02, 0x1F, 0x02, 0x19, 0x4D, 0x00, 0x00, 0x70, 0x02},
     {0x02, 0x14, 0x47, 0x01, 0x00, 0x08, 0x20, 0x00, 0xA0, 0x01, 0x02, 0xBC, 0x6B}},
    {0x90AC83, 13, {0x02, 0x1B, 0xD2, 0xAC, 0x02, 0x1F, 0x02, 0x07, 0xC4, 0x82, 0xA9, 0x07, 0x00},
     {0x02, 0x14, 0x5E, 0x01, 0x00, 0x06, 0x78, 0x01, 0xD0, 0x03, 0x02, 0xBC, 0x6B}},
    {0x90F174, 17, {0x02, 0x1B, 0xB6, 0xF1, 0x02, 0x1F, 0x02, 0x07, 0xFF, 0x00, 0x02, 0x07, 0x61,
                    0x81, 0x02, 0x07, 0xC3},
     {0x02, 0x07, 0xFF, 0x00, 0x02, 0x14, 0x72, 0x01, 0x00, 0x06, 0x68, 0x03, 0xD0, 0x01, 0x02,
      0xBC, 0x6B}},
    /* Birds: the boss and the script after it are gone once this is done. */
    {0x8F8EC2, 4, {0x02, 0x48, 0x5F, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_DONE + BIRDS, 1)}},
    {0x90AB13, 4, {0x02, 0x48, 0x5F, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_DONE + BIRDS, 1)}},
    /* The other two bosses fight every time; this script is the way out. */
    {0x90AC54, 4, {0x02, 0x48, 0x60, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_NEVER, 1)}},
    {0x90F147, 4, {0x02, 0x48, 0x61, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_NEVER, 1)}},
    /* Eklemata: the goats are there until the deed is done, humans after it. */
    {0x90EEC5, 4, {0x02, 0x48, 0x61, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_DONE + HUMANS, 1)}},
    {0x90F135, 4, {0x02, 0x48, 0x61, 0x01}, {0x02, 0x48, FLAG_WORD(FLAG_DONE + HUMANS, 0)}},
    /* Windvale: the room and its bird look at the deed, not at the wind. */
    {0x989DDF, 4, {0x02, 0x48, 0x40, 0x80}, {0x02, 0x48, FLAG_WORD(FLAG_WIND_RAISED, 1)}},
    {0x989DE8, 4, {0x02, 0x48, 0x40, 0x80}, {0x02, 0x48, FLAG_WORD(FLAG_WIND_RAISED, 1)}},
    {0x989E0E, 4, {0x02, 0x48, 0x40, 0x80}, {0x02, 0x48, FLAG_WORD(FLAG_WIND_RAISED, 1)}},
    {0x989E6C, 4, {0x02, 0x07, 0x40, 0x80}, {0x02, 0x07, FLAG_WORD(FLAG_WIND_RAISED, 1)}},
    {0x989BB8, 4, {0x02, 0x08, 0x40, 0x80}, {0x02, 0x08, FLAG_WORD(FLAG_WIND_RAISED, 1)}},
    /* Loire Castle: the guard in the exit, who lets nobody out without the
     * Princess's story, and the one before the King's rooms (two scripts). */
    {0x948005, 6, {0x02, 0x47, 0x5F, 0x10, 0x72, 0x00}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 1), 0xEA, 0xEA}},
    {0x94843E, 6, {0x02, 0x47, 0x65, 0x10, 0x48, 0x01}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 1), 0xEA, 0xEA}},
    {0x94845C, 6, {0x02, 0x47, 0x65, 0x10, 0x48, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 1), 0xEA, 0xEA}},
    /* Storkolm, upper house: the Portrait is for the King alone, and CastlePoll says
     * when Storkolm counts. So nothing happens here, and no words of Meilin, who is
     * not there. */
    {0x9185D9, 24, {0x02, 0x48, 0x48, 0x81, 0x02, 0xBC, 0x02, 0x57, 0x3B, 0xE5, 0x85, 0x6B,
                    0x02, 0x07, 0x48, 0x81, 0x02, 0x1B, 0xF2, 0x85, 0x02, 0x1F, 0x02, 0xA7},
     {0x02, 0x48, FLAG_WORD(FLAG_STORKOLM, 1), 0x02, 0xBC, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA,
      0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0x02, 0xA7}},
    /* Mermaid Tower: the ship is Ark's own and waits, so nothing holds him
     * back, and the way is always to the sea and not into the captain's story. The
     * captain in Liotto's harbour has no ship to give; he looks at the monster. */
    {0x9398A5, 4, {0x02, 0x48, 0x6A, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 1)}},
    {0x81F2D2, 4, {0x69, 0x01, 0xAB, 0x03}, {FLAG_WORD(FLAG_NEVER, 0), 0xAB, 0x03}},
    {0x96E974, 6, {0x02, 0x09, 0x69, 0x11, 0xA6, 0x00}, {0x02, 0x09, 0xA6, 0x10, 0xA6, 0x00}},
    {0x96EA6C, 4, {0x02, 0x08, 0xA6, 0x80}, {0x02, 0x08, FLAG_WORD(0x169, 1)}},
    /* Neotokio: the way down to the sewers, shut by a sign before the story
     * there and by a lock during it, opens as if the police had done it. */
    {0x8C8FCF, 4, {0x02, 0x48, 0xB9, 0x80}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 1)}},
    {0x93A5E4, 4, {0x02, 0x48, 0xB9, 0x00}, {0x80, 0x0F, 0xEA, 0xEA}},
    /* The elevator in the lab never goes down to Beruga, who throws Ark out to
     * Neotokio, and the last of the four switches in the Labtower is there
     * only for who may go on to the airship and the end of the story. */
    {0x91C5D7, 4, {0x02, 0x08, 0x82, 0x01}, {0x02, 0x08, FLAG_WORD(FLAG_NEVER, 0)}},
    {0x93BC10, 4, {0x02, 0x48, 0xA8, 0x82}, {0x02, 0x48, FLAG_WORD(FLAG_NO_SWITCH, 1)}},
    /* Behind the crane in the Labtower there is no way back: the door to its room
     * leads to the other end of it. */
    {0x81EA43, 6, {0x00, 0x08, 0x20, 0x01, 0xA0, 0x02}, {0x00, 0x05, 0x78, 0x02, 0x20, 0x02}},
    /* The spirit of the Ra Tree gives the GrassPin until he gave it, not only
     * until the birds are back. Kumari in Lhasa first of all has the Bone Pin
     * for Ark, whatever happened elsewhere by then. */
    {0x96835E, 4, {0x02, 0x08, 0x5F, 0x81}, {0x02, 0x08, FLAG_WORD(0x03A, 1)}},
    {0x898575, 6, {0x02, 0x08, 0xB8, 0x80, 0x52, 0x86}, {0x02, 0x08, FLAG_WORD(0x049, 0), 0x9F, 0x85}},
    /* Dragoon Castle: the guard lets Ark pass, unless Perel comes along to lure
     * him away. */
    {0x94B177, 4, {0x02, 0x3D, 0x00, 0x01}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 1)}},
    /* The gulls: first of all the flight to Windvale while it is due, whatever
     * has been revived by then. Then as before: humans, king thanked, wind. */
    {0x988F54, 24, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4, 0x02, 0x08, 0x43, 0x80, 0xA7, 0x8F,
                    0x02, 0x08, 0x40, 0x80, 0xA0, 0x8F, 0x02, 0x08, 0x41, 0x80, 0x73, 0x8F},
     {0x02, 0x08, FLAG_WORD(FLAG_TO_WINDVALE, 1), 0x73, 0x8F, 0x02, 0x08, FLAG_WORD(FLAG_GULLS, 1), 0x3C, 0xA4,
      0x02, 0x08, 0x43, 0x80, 0xA7, 0x8F, 0x02, 0x08, 0x40, 0x80, 0xA0, 0x8F}},
    /* The wind room: the scene in short, and then the item in Ark's hands (WIND_CODE). */
    {0x989E62, 10, {0x02, 0xC1, 0x78, 0x00, 0x02, 0x1B, 0xC6, 0x9E, 0x02, 0x1F},
     {0x02, 0xC1, 0x10, 0x00, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x989E70, 4, {0x02, 0xC1, 0x3C, 0x00},
     {0x02, 0xC1, 0x08, 0x00}},
    {0x989E77, 4, {0x02, 0x02, 0x3C, 0x00},
     {0x02, 0x02, 0x0A, 0x00}},
    {0x989E88, 4, {0x02, 0xC1, 0x3C, 0x00},
     {0x02, 0xC1, 0x08, 0x00}},
    /* COP DE waits, but keeps only the address, not the bank: it has to stay here. */
    {0x989E8C, 7, {0x02, 0x30, 0x1F, 0x02, 0x33, 0x02, 0xC1},
     {0x02, 0xDE, 0x80, 0x5C, 0xD0, 0xF7, 0x97}},
    /* Zue, the first altar: the souls rise and it rains outside ($14A), without the words and
     * the picture of it. Without the Giant Leaves Ark then stands on the world map: the water
     * that is there now would lock him in. With them (COP 57) he stays where he is, by the code
     * where his words were. What he says of it later counts as said ($150). */
    {0x90B387, 24, {0x02, 0x1B, 0xE9, 0xB3, 0x02, 0x1F, 0x02, 0x30, 0x2F, 0x02, 0xC1, 0xF0, 0x00, 0x02, 0x07, 0x4A, 0x81, 0x02, 0x02, 0x1E, 0x00, 0x02, 0xA2, 0xC2},
     {0x02, 0x07, 0x50, 0x81, 0x02, 0x07, 0x4A, 0x81, 0x02, 0xC1, 0x10, 0x00, 0x02, 0x02, 0x08, 0x00, 0x02, 0xA2, 0xC2, 0xB3, 0x90, 0x00, 0x11, 0x02}},
    {0x90B39F, 24, {0xB3, 0x90, 0x00, 0x11, 0x02, 0xC1, 0x08, 0x00, 0x02, 0x03, 0x02, 0x31, 0x01, 0x02, 0xC1, 0x68, 0x01, 0xA9, 0x71, 0x01, 0x8D, 0x7C, 0x04, 0x02},
     {0x03, 0x02, 0xC1, 0x28, 0x00, 0x02, 0x57, 0x7C, 0xE9, 0xB3, 0x02, 0x14, 0x02, 0x00, 0x00, 0x55, 0x90, 0x02, 0x30, 0x08, NOP, NOP, NOP, 0x02}},
    {0x90B3E9, 13, {0xC4, 0x01, 0xDA, 0xD2, 0x07, 0xCF, 0x37, 0x48, 0x41, 0x7C, 0x57, 0x48, 0x41},
     {0x02, 0x29, 0x50, 0xFF, 0x02, 0xCB, 0x01, 0xC1, 0x87, 0x84, 0x02, 0xBC, 0x6B}},     /* he gets up */
    /* Freedom's harbour: the sailor with the letter ($09D, it opens the bridge at Colorado)
     * waits for Ark on the gangway only, who must come from the ship: COP 0C <facing> <tiles
     * x y x y>, then COP 2F, is Up held? Whoever comes along the pier gets no word out of him.
     * Now any facing (7F) and a box all around him will do, whatever is held. */
    {0x8B801A, 9, {0x02, 0x0C, 0x01, 0x11, 0x07, 0x13, 0x0B, 0x37, 0x80},
     {0x02, 0x0C, 0x7F, 0x0F, 0x06, 0x14, 0x0B, 0x37, 0x80}},
    {0x8B803C, 6, {0x02, 0x2F, 0x00, 0x08, 0x16, 0x80}, {NOP, NOP, NOP, NOP, NOP, NOP}},
    /* The gulls fly without a word (once the humans are back) only with the wind. */
    {0x9898FF, 6, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4}, {0x02, 0x08, FLAG_WORD(FLAG_GULLS, 1), 0x3C, 0xA4}},
    {0x989BAC, 6, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4}, {0x02, 0x08, FLAG_WORD(FLAG_GULLS, 1), 0x3C, 0xA4}},
    /* ... and between their two places neither: "the wind hasn't beckoned to us yet" ($98:8F6C). */
    {0x98A014, 6, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4}, {0x5C, 0xC0, 0xE3, 0x98, NOP, NOP}},
    {0x98A133, 6, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4}, {0x5C, 0xD1, 0xE3, 0x98, NOP, NOP}},
    {0x98A1FD, 6, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4}, {0x5C, 0xE2, 0xE3, 0x98, NOP, NOP}},
    {0x98A2BB, 6, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4}, {0x5C, 0xF3, 0xE3, 0x98, NOP, NOP}},
    {0x98A385, 6, {0x02, 0x08, 0x61, 0x81, 0x3C, 0xA4}, {0x5C, 0x04, 0xE4, 0x98, NOP, NOP}},
};
#define PATCHES (int)(sizeof kPatch / sizeof kPatch[0])

/* Plants and animals: COP 75 names the flag from which on they only say "......" to Ark,
 * for all of them that the humans are back. Without a flag they go on speaking, and who
 * has something for him (the Ra Tree's spirit, the Snowgrass, the King of Birds) gives it. */
static const uint32 kSpeaker[] = {
    0x90A7C3, 0x90B1AF, 0x90B291, 0x90BA10, 0x90BB0C, 0x90DEE5, 0x90DF3D, 0x90DF90,
    0x968190, 0x968310, 0x9686F0, 0x96890F, 0x968A97, 0x968BD1, 0x968C88, 0x968D52,
    0x988007, 0x98818C, 0x988352, 0x98854F, 0x988630, 0x988720, 0x9887F7, 0x98892D,
    0x988AB5, 0x988C34, 0x988DA2, 0x988E3C, 0x988EAB, 0x989448, 0x98A77D, 0x98A8A3,
    0x98A938, 0x98A987, 0x98AAA7, 0x98ACD9, 0x98AF64, 0x98B19D, 0x98B220, 0x98B50F,
};
static const uint8 kSilent[] = {0x02, 0x75, 0x61, 0x01, 0x00, 0x00}, kSpeaks[] = {0x02, 0x75, 0x00, 0x00, 0x00, 0x00};

/* In front of the talk of a gull that flies between two places: humans and wind, the talk
 * in dots; no wind, no flight; else on with the talk. Unused bytes. */
#define GULL_CODE    0x98E3C0u
#define GULL_SIZE    17
static void GullCode(void)
{
    static const uint16 kTalk[] = {0xA014, 0xA133, 0xA1FD, 0xA2BB, 0xA385};
    for (int i = 0; i < 5; i++) {
        const uint8 code[GULL_SIZE] = {0x02, 0x08, FLAG_WORD(FLAG_GULLS, 1), 0x3C, 0xA4,
                                       0x02, 0x08, 0x40, 0x00, 0x6C, 0x8F,
                                       0x4C, (uint8)(kTalk[i] + 6), (uint8)((kTalk[i] + 6) >> 8), NOP, NOP};
        memcpy(RomPtr(GULL_CODE + (uint32)(i * GULL_SIZE)), code, sizeof code);
    }
}

static bool s_on;           /* the seed has "event" lines, the patches are in */

static bool PatchAll(bool on)
{
    if (on)
        for (int i = 0; i < PATCHES; i++)
            if (memcmp(RomPtr(kPatch[i].addr), kPatch[i].vanilla, kPatch[i].len) != 0) {
                fprintf(stderr, "[terra] revivals: unexpected bytes at $%06X, left alone\n",
                        (unsigned)kPatch[i].addr);
                fflush(stderr);
                return false;
            }
    for (unsigned i = 0; on && i < sizeof kSpeaker / sizeof kSpeaker[0]; i++)
        if (memcmp(RomPtr(kSpeaker[i]), kSilent, sizeof kSilent) != 0) {
            fprintf(stderr, "[terra] revivals: unexpected bytes at $%06X, left alone\n", (unsigned)kSpeaker[i]);
            fflush(stderr);
            return false;
        }
    for (unsigned i = 0; i < sizeof kSpeaker / sizeof kSpeaker[0]; i++)
        memcpy(RomPtr(kSpeaker[i]), on ? kSpeaks : kSilent, sizeof kSpeaks);
    if (on) {
        GullCode();
        TerraBoxWindCode();
    }
    for (int i = 0; i < PATCHES; i++)
        memcpy(RomPtr(kPatch[i].addr), on ? kPatch[i].ours : kPatch[i].vanilla, kPatch[i].len);
    return true;
}

/* ---- key items that are handed over -------------------------------------
 *
 * Their scripts ask "has Ark got it?" (COP 57 <item> <address>) before they
 * give it. With another item in its place that would be wrong both ways, so
 * it goes by a flag of ours: the COP becomes NOPs, or a BRA to its address.
 * The Snowgrass also asks for room (COP 56) for what it gives, and Nana and
 * who has a Starstone ask for nothing else: ask 0, code is then the COP 56. */
typedef struct Once {
    uint32 site, ask;       /* the COP 60 as the seed names it, the COP 57 */
    uint8 code[5];
    int flag;
    uint32 room;            /* the COP 56, or 0 */
} Once;

static const Once kOnce[] = {
    {0xD7C2DDu, 0x97C2FEu, {0x02, 0x57, 0x3F, 0x09, 0xC3}, FLAG_SPRING, 0},
    {0xD0A844u, 0x90A801u, {0x02, 0x57, 0x7D, 0x1B, 0xA8}, FLAG_NEST, 0},
    {0xD0DFC1u, 0x90DFEFu, {0x02, 0x57, 0x33, 0x00, 0xE0}, FLAG_SNOWGRASS, 0x90DFA4u},
    {0xD39F8Fu, 0, {0x02, 0x56, 0x4A, 0xB3, 0x9F}, FLAG_NANA, 0x939F84u},
    /* Starstones, by the game's own flags: the girl with the lion in Neotokio,
     * the skeleton in the desert, the man on Airsrock, the penguin. */
    {0xD3AB78u, 0, {0x02, 0x56, 0x4C, 0xB9, 0xAB}, 0x172, 0x93AB73u},
    {0xD78045u, 0, {0x02, 0x56, 0x4C, 0x6A, 0x80}, 0x180, 0x97803Au},
    {0xD78B7Bu, 0, {0x02, 0x56, 0x4C, 0x9F, 0x8B}, 0x178, 0x978B70u},
    {0xC9EDFDu, 0, {0x02, 0x56, 0x4C, 0x09, 0xEE}, 0x0E0, 0x89EDE1u},
};
#define ONCES (int)(sizeof kOnce / sizeof kOnce[0])

static bool s_once[ONCES];

static void OnceInit(void)
{
    for (int i = 0; i < ONCES; i++) {
        const Once *o = &kOnce[i];
        uint8 *p = RomPtr(o->ask ? o->ask : o->room);
        uint16 item;
        if (s_once[i]) {
            memcpy(p, o->code, sizeof o->code);
            if (o->room)
                RomPtr(o->room)[2] = o->code[2];
        }
        s_once[i] = s_on && TerraSeedGift(o->site, &item) && memcmp(p, o->code, sizeof o->code) == 0;
        if (s_once[i] && o->room)
            RomPtr(o->room)[2] = TerraGiftRoom(TerraGearNext(item));
    }
}

void TerraReviveGifts(void)
{
    OnceInit();
}

static void OncePoll(void)
{
    /* For one build the bridge at Colorado took away the flag of the 20th gift of a seed
     * ($3FB): whoever remembers by a flag of ours that he gave has given. */
    for (int i = 0; i < ONCES; i++)
        if (s_once[i] && kOnce[i].flag >= FLAG_OURS && TerraFlag(kOnce[i].flag) && !TerraRunDone('g', (int)kOnce[i].site))
            TerraRunGift(kOnce[i].site);
    for (int i = 0; i < ONCES; i++) {
        const Once *o = &kOnce[i];
        if (!s_once[i] || !o->ask)
            continue;
        uint8 *p = RomPtr(o->ask);
        memset(p, 0xEA, sizeof o->code);
        if (TerraFlag(o->flag)) {
            p[0] = 0x80;
            p[1] = (uint8)((o->code[3] | o->code[4] << 8) - (int)(o->ask & 0xFFFF) - 2);
        }
    }
}

void TerraReviveGift(uint32 site)
{
    for (int i = 0; i < ONCES; i++)
        if (s_once[i] && kOnce[i].site == site)
            TerraSetFlag(kOnce[i].flag, true);
}

/* ---- entrances ----------------------------------------------------------
 *
 * $81:8000 + 2 * map -> entries of 12 bytes: x, y, w, h, destination, ...; a
 * destination from $8000 on points to alternatives of 10 bytes: flag,
 * destination, ... ($FFFF ends). An entrance of width 0 leads nowhere: so are
 * those that wait for a deed, and those on sunken land, which the ship sails
 * over. */
#define EXIT_TABLE   0x818000u
#define MAX_GATES    160
#define OW_TILE_X    0x0962u
#define OW_TILE_Y    0x0964u

static struct { uint8 *entry; uint8 w; unsigned deeds; int missing; bool seen; } s_gate[MAX_GATES];
static int s_gates;

/* Alternatives that go by a flag of ours: each leads away from places that
 * still have items. */
static const struct { int dest, flag, ours; } kTurn[] = {
    {72, 0x160, FLAG_LUMINA_72}, {71, 0x15E, FLAG_LUMINA_71},
    {MAP_LOURAN_NIGHT, 0x133, FLAG_LOURAN_NIGHT}, {MAP_LOURAN_NIGHT, 0x132, FLAG_LOURAN_NIGHT},
    {MAP_LOURAN, 0x047, FLAG_ALWAYS},   /* else the Gobi's sand */
    {MAP_FEAST, 0x083, FLAG_FEAST},
    {MAP_LABTOWER, 0x185, FLAG_ALWAYS},
};
#define TURNS (int)(sizeof kTurn / sizeof kTurn[0])
static uint8 *s_turn[TURNS];    /* their flag words */

static int Word(const uint8 *p)
{
    return p[0] | p[1] << 8;
}

static void PutWord(uint8 *p, int v)
{
    p[0] = (uint8)v;
    p[1] = (uint8)(v >> 8);
}

static void GatesFind(void)
{
    for (int i = 0; i < s_gates; i++)
        s_gate[i].entry[2] = s_gate[i].w;
    s_gates = 0;
    for (int i = 0; i < TURNS; i++) {
        if (s_turn[i])
            PutWord(s_turn[i], kTurn[i].flag);
        s_turn[i] = NULL;
    }
    if (!s_on && !TerraSeedTowerCount())
        return;
    uint8 *e = RomPtr(0x810000u | (unsigned)Word(RomPtr(EXIT_TABLE + 2 * MAP_OVERWORLD)));
    for (; *e != 0xFF; e += 12) {
        unsigned deeds = 0;
        const int dest = Word(e + 4);
        if (dest < 0x8000) {
            deeds = TerraSeedGate(dest);
        } else {
            for (uint8 *a = RomPtr(0x810000u | (unsigned)dest); Word(a) != 0xFFFF; a += 10) {
                if (!deeds)
                    deeds = TerraSeedGate(Word(a + 2));
                for (int i = 0; s_on && i < TURNS; i++)
                    if (Word(a + 2) == kTurn[i].dest && Word(a) == kTurn[i].flag)
                        s_turn[i] = a;
                if (!Word(a))
                    break;
            }
        }
        if (s_gates < MAX_GATES) {
            s_gate[s_gates].entry = e;
            s_gate[s_gates].w = e[2];
            s_gate[s_gates].deeds = deeds;
            s_gate[s_gates].seen = !(deeds >> HUMANS & 1) || dest == MAP_LAKES || dest == MAP_TOWER || dest == MAP_ASTARICA;
            s_gate[s_gates++].missing = 0;
        }
    }
    for (int i = 0; i < TURNS; i++)
        if (s_turn[i])
            PutWord(s_turn[i], kTurn[i].ours);
}

/* Map 119, the house of the chickens: the only one in its list of objects. A game
 * can begin there before the humans are back; then the list ends before him ($FF, and
 * the name of the place: none, $D4). */
#define FARMER       0x83E83Eu

static void FarmerHide(bool hide)
{
    static const uint8 kFarmer[7] = {0x01, 0x07, 0x28, 0x00, 0x62, 0xF2, 0x8A};
    uint8 *p = RomPtr(FARMER);
    if (memcmp(p + 2, kFarmer + 2, sizeof kFarmer - 2) == 0) {
        p[0] = hide ? 0xFF : kFarmer[0];
        p[1] = hide ? 0xD4 : kFarmer[1];
    }
}

/* Towns appear together with their gate. A new seed has other gates. */
static void TownsHide(void)
{
    unsigned deeds = 0;
    for (int n = 1; s_on && n <= TERRA_REVIVALS; n++)
        if (!TerraFlag(kDeed[n].flags[0]))
            deeds |= 1u << n;
    TerraWorldSetHidden(deeds);
    FarmerHide(deeds >> HUMANS & 1);
}

/* Says why a place is shut, unless the overworld shows none there: the game
 * draws the other towns only with the humans (not seen). */
static void GatesPoll(int map)
{
    static int told = -1;       /* tile of the last message */
    const int x = g_ram[OW_TILE_X], y = g_ram[OW_TILE_Y];
    bool on_gate = false;
    for (int i = 0; i < s_gates; i++) {
        int missing = 0;
        for (int n = TERRA_REVIVALS; n >= 1; n--)
            if ((s_gate[i].deeds >> n & 1) && !TerraFlag(kDeed[n].flags[0]))
                missing = n;
        s_gate[i].missing = missing;
        const uint8 *e = s_gate[i].entry;
        s_gate[i].entry[2] = missing || TerraWorldSunkAt(e[0], e[1]) ? 0 : s_gate[i].w;
        if (map == MAP_OVERWORLD && missing && x >= e[0] && x < e[0] + s_gate[i].w &&
            y >= e[1] && y < e[1] + e[3]) {
            on_gate = true;
            if (told != (y << 8 | x) && s_gate[i].seen && !TerraWorldHiddenAt(x, y))
                TerraMsgHint(kDeed[missing].missing, 4000);
            told = y << 8 | x;
        }
    }
    if (!on_gate)
        told = -1;
}

/* ---- gulls and sunken land ----------------------------------------------
 *
 * Each gull has one place it flies to and never asks whether that is there: Ark would be put
 * down in the sea and could not leave. While the land is missing the question ("Want to go?":
 * COP 1B <text>, COP 1F, then the choice) becomes a refusal. With the humans back all of them
 * ask by the same code in dots, and in Sanctuar three gulls do: 1 and 2 (COP 22) fly over the
 * sea, the third to Windvale. */
#define GULL_DOTS    0x98A43Cu
#define GULL_SHUT    0x98E460u      /* unused bytes behind terra_pack.c's */
#define GULL_TEXT    (GULL_SHUT + 32)
enum { ASK_SIZE = 7, GULLS = 8 };
static const struct { uint32 ask[2]; int map; uint8 x, y; } kGull[GULLS] = {
    {{0x989002}, 0, 40, 122},                   /* Sanctuar: Safarium */
    {{0x988FC1}, 0, 118, 98},                   /*           Kamiyo */
    {{0x989911, 0x98993E}, 83, 180, 101},       /* Safarium: Sanctuar */
    {{0x98A01A}, 1045, 180, 101},
    {{0x98A139}, 1046, 225, 43},                /* South America: Greenland */
    {{0x98A203}, 1047, 151, 64},
    {{0x98A2C1}, 1048, 209, 166},
    {{0x98A38B}, 1049, 122, 153},
};

/* The first bytes of the question as the game has them, or ours in their place. */
static void GullAsk(uint32 at, uint8 was[ASK_SIZE], bool *in, const uint8 *ours)
{
    uint8 *p = RomPtr(at);
    if (!*in) {
        if (!ours || p[0] != 0x02 || p[1] != 0x1B || p[4] != 0x02 || p[5] != 0x1F || p[6] != 0x02)
            return;
        memcpy(was, p, ASK_SIZE);
    }
    memcpy(p, ours ? ours : was, ASK_SIZE);
    *in = ours != NULL;
}

static void GullsPoll(int map)
{
    static uint8 s_was[GULLS + 1][2][ASK_SIZE];
    static bool s_in[GULLS + 1][2];
    static const uint8 kRefuse[ASK_SIZE] = {0x02, 0x1B, (uint8)GULL_TEXT, (uint8)(GULL_TEXT >> 8), 0x02, 0x1F, 0x6B};
    static const uint8 kWhich[ASK_SIZE] = {0x5C, (uint8)GULL_SHUT, (uint8)(GULL_SHUT >> 8), (uint8)(GULL_SHUT >> 16),
                                           NOP, NOP, 0x02};
    enum { ASKS = 8, SAYS = 17, BASE = GULL_SHUT & 0xFFFF };
    bool shut[GULLS], here = false;
    for (int i = 0; i < GULLS; i++) {
        shut[i] = TerraSeedActive() && TerraWorldSunkAt(kGull[i].x, kGull[i].y);
        here |= shut[i] && kGull[i].map == map;
    }
    const bool sanctuar = (map == 77 || map == 78) && (shut[0] || shut[1]);
    if (sanctuar) {
        const uint16 to1 = BASE + (shut[0] ? SAYS : ASKS), to2 = BASE + (shut[1] ? SAYS : ASKS);
        const uint8 code[] = {
            0x02, 0x22, 0x01, 0x02, (uint8)to1, (uint8)(to1 >> 8), (uint8)to2, (uint8)(to2 >> 8),
            0x02, 0x1B, 0x9E, 0xA4, 0x02, 0x1F, 0x4C, 0x42, 0xA4,                               /* ASKS */
            0x02, 0x1B, (uint8)GULL_TEXT, (uint8)(GULL_TEXT >> 8), 0x02, 0x1F, 0x6B,            /* SAYS */
        };
        memcpy(RomPtr(GULL_SHUT), code, sizeof code);
    }
    uint8 text[80];
    const int len = TerraStoryEncode("{C4 01 DA}There's no land/there yet. I'd/have to drop you/in the sea!", text,
                                     (int)sizeof text);
    if (len > 0 && len <= (int)sizeof text)
        memcpy(RomPtr(GULL_TEXT), text, (size_t)len);
    for (int i = 0; i < GULLS; i++)
        for (int k = 0; k < 2; k++)
            if (kGull[i].ask[k])
                GullAsk(kGull[i].ask[k], s_was[i][k], &s_in[i][k], shut[i] ? kRefuse : NULL);
    GullAsk(GULL_DOTS, s_was[GULLS][0], &s_in[GULLS][0], here ? kRefuse : sanctuar ? kWhich : NULL);
}

/* ---- places the story replaces ------------------------------------------ */

#define FLAG_CHEST(n)     (0x500 + (n))

/* Nothing waits for what the player excluded. */
static bool ChestDone(int chest)
{
    return TerraFlag(FLAG_CHEST(chest)) || TerraSeedExcluded('c', chest);
}

static bool RockDone(int n)
{
    return TerraRockTaken(n) || TerraSeedExcluded('r', n);
}

static bool TreeEmpty(void)
{
    static const uint8 kChest[] = {0x8A, 0x8B, 0x8C, 0x8D, 0x9A, 0x9B, 0x9C, 0xA4,
                                   0xAC, 0xB2, 0xD3, 0xD4, 0xD6, 0xEC, 0xED};
    for (unsigned i = 0; i < sizeof kChest; i++)
        if (!ChestDone(kChest[i]))
            return false;
    return RockDone(0x0D) && RockDone(0x0E) &&
           (!s_once[0] || TerraFlag(FLAG_SPRING) || TerraSeedExcluded('g', (int)kOnce[0].site));
}

static void SetIf(int flag, bool on)
{
    if (TerraFlag(flag) != on)
        TerraSetFlag(flag, on);
}

static void LuminaPoll(int map, int prev)
{
    const bool done = TerraReviveDone(PLANTS), empty = done && TreeEmpty();
    SetIf(FLAG_LUMINA_72, empty && TerraFlag(0x160));
    SetIf(FLAG_LUMINA_71, empty && TerraFlag(0x15E));
    /* The vine in Guiana, the way between South and North America: with the plants, not only
     * once the Ra Tree's spirit has been spoken to. */
    if (TerraFlag(0x15E))
        SetIf(0x293, true);
    if (map == MAP_LUMINA && prev == MAP_OVERWORLD && done && !empty)
        TerraMsgHint("The Ra Tree still has items", 4000);
}

/* The night in the inn turns Louran into the town of the dead for good. Here
 * it is day until its crystal is taken and its shop has nothing of the seed; then night. Chest $006 does not count:
 * it is in the lists of maps 102 and 103, but there is none. */
static void LouranPoll(int map, int prev)
{
    const bool empty = RockDone(0x49) && TerraShopEmpty(0xD0E1);
    if (map >= 96 && map <= 112 && empty && !TerraFlag(FLAG_LOURAN_NIGHT))
        TerraMsgHint("Night falls over Louran: leave and come back", 6000);
    SetIf(FLAG_LOURAN_NIGHT, empty);
    if (map == MAP_LOURAN && prev == MAP_OVERWORLD && !empty)
        TerraMsgHint(RockDone(0x49) ? "Louran by day: the shop still sells items"
                                    : "Louran by day: a crystal waits here", 4000);
    if (map == MAP_LOURAN_NIGHT && prev == MAP_OVERWORLD)
        SetIf(0x132, true);     /* as after the inn; no scene in its room */
}

/* The King hears Ark out ($148) once he was in Storkolm with the Dog Whistle and has the
 * Portrait, in whichever order: only with the whistle can Storkolm be searched. Later the
 * castle is one hall with an eating contest; that waits until nothing is left to find there. */
static void CastlePoll(void)
{
    const bool empty = ChestDone(0x0B) && RockDone(0x59) && RockDone(0x5A);
    const int map = TerraMapsCurrent();
    const bool was_there = TerraFlag(FLAG_STORKOLM);
    const bool there = was_there || (map >= MAP_STORKOLM && map <= MAP_STORKOLM_LAST && TerraInvCount(ITEM_DOG_WHISTLE) > 0);
    const bool portrait = TerraInvCount(ITEM_PORTRAIT) > 0;
    SetIf(FLAG_STORKOLM, there);
    if (there && !was_there && !portrait)
        TerraMsgHint("The King in Loire Castle still wants the Portrait", 6000);
    if (there && portrait && !TerraFlag(0x148)) {
        TerraSetFlag(0x148, true);
        TerraMsgHint("The King in Loire Castle expects Ark", 6000);
    }
    if (TerraFlag(0x148)) {
        /* Awake: the castle sleeps while only one of $065 and $148 is set. With
         * $065 the cook throws out who comes near the pot, but for $25A. */
        SetIf(0x065, true);
        SetIf(0x25A, true);
        /* The one in the hall who takes the Portrait before the King sees it. */
        SetIf(0x06B, true);
    }
    SetIf(FLAG_FEAST, TerraFlag(0x083) && empty);
}

/* ---- poll --------------------------------------------------------------- */

static int s_last_map = -1;

void TerraReviveInit(void)
{
    const bool want = TerraSeedEventCount() > 0;
    if (want != s_on && PatchAll(want)) {
        s_on = want;
        fprintf(stderr, "[terra] revivals %s\n", want ? "are items" : "vanilla");
        fflush(stderr);
    }
    GatesFind();
    OnceInit();
    TerraWorldSetHidden(0);
    TownsHide();
}

static void GiveDeedItem(int n)
{
    static const char *const kPlace[TERRA_REVIVALS + 1] = {
        "", "Ra Tree", "Grecliff", "Windvale", "Zue", "Eklemata"};
    uint16 item;
    TerraSetFlag(FLAG_DONE + n, true);
    if (TerraSeedEvent(n, &item))
        TerraGiveItem(kPlace[n], item);
}

/* Out of Storkolm with both its chests open: straight to the world map, where Norfest
 * lets Ark out, and not through the forest again. The exit has asked for the next map
 * and the picture still fades; what is written here is what the exit of map 418 leaves
 * there: 656/1168 and $55, which $CD:88DF turns into a step up and 5. Not in the finale
 * ($186), which plays there too. */
#define MAP_NORFEST_NORTH 415
static void StorkolmPoll(int map)
{
    if (map != MAP_STORKOLM || (g_ram[0x47C] | g_ram[0x47D] << 8) != MAP_NORFEST_NORTH ||
        !ChestDone(0x96) || !ChestDone(0x97) || TerraFlag(0x186))
        return;
    static const uint16 kTo[][2] = {{0x492, 656}, {0x494, 1152}, {0x47C, MAP_OVERWORLD}};
    for (unsigned i = 0; i < sizeof kTo / sizeof kTo[0]; i++) {
        g_ram[kTo[i][0]] = (uint8)kTo[i][1];
        g_ram[kTo[i][0] + 1] = (uint8)(kTo[i][1] >> 8);
    }
    g_ram[0x484] = 0;
    g_ram[0x490] = 5;
    SetIf(0xF2, false);         /* on foot */
}

static bool s_loaded;

void TerraReviveStateLoaded(void)
{
    s_loaded = true;
}

void TerraRevivePoll(void)
{
    const int map = TerraMapsCurrent(), prev = s_last_map;
    uint16 wind;
    s_last_map = map;
    /* As the continents: while the overworld is not on screen. */
    if (s_loaded || (map != MAP_OVERWORLD && map != MAP_FLIGHT))
        TownsHide();
    s_loaded = false;
    if (map > 1) {
        GatesPoll(map);
        GullsPoll(map);
    }
    if (!s_on || map <= 1)
        return;
    /* These two also take away the way to the boss: the vine in Eklemata (377), the passage
     * in Zue (363). So they wait until he is beaten, whoever is back by then. */
    static const struct { int deed, flag; } kWay[] = {{ANIMALS, 0x2C4}, {HUMANS, 0x2C3}};
    for (int i = 0; i < 2; i++)
        if (TerraFlag(kWay[i].flag) != TerraReviveDone(kWay[i].deed))
            TerraSetFlag(kWay[i].flag, TerraReviveDone(kWay[i].deed));
    for (int n = 1; n <= TERRA_REVIVALS; n++) {
        const Deed *d = &kDeed[n];
        if (d->boss_map && prev == d->boss_map && map == d->out_map && !TerraReviveDone(n))
            GiveDeedItem(n);
        if (TerraItemCollected((uint16)(TERRA_ITEM_REVIVAL | (unsigned)n)) == 1)
            for (int i = 0; i < 3; i++)
                if (d->flags[i])
                    SetIf(d->flags[i], true);
    }
    if (map == MAP_WIND_ROOM && !TerraFlag(FLAG_WIND_RAISED) && TerraSeedEvent(WIND, &wind))
        TerraTowerShow("Windvale", wind);       /* the end of its scene shows that */
    if (TerraFlag(FLAG_WIND_RAISED) && !TerraReviveDone(WIND)) {
        TerraSetFlag(FLAG_DONE + WIND, true);
        if (TerraSeedEvent(WIND, &wind)) {
            if (map == MAP_WIND_ROOM)
                TerraGiveItemSilent("Windvale", wind);
            else
                TerraGiveItem("Windvale", wind);
        }
    }
    SetIf(FLAG_GULLS, TerraFlag(0x161) && TerraFlag(0x040));
    /* Without the wind always, whether or not the King has asked for it and the room is done. */
    SetIf(FLAG_TO_WINDVALE, !TerraFlag(0x040) || (!TerraFlag(FLAG_WIND_RAISED) &&
                                                  (TerraFlag(FLAG_KING_SPOKE) || !TerraFlag(0x161))));
    OncePoll();
    SetIf(FLAG_ALWAYS, true);
    SetIf(FLAG_LABTOWER, true);
    SetIf(FLAG_NO_SWITCH, !TerraStarMayBoard() || TerraFlag(0x2A8));
    LuminaPoll(map, prev);
    LouranPoll(map, prev);
    CastlePoll();
    StorkolmPoll(map);
}
