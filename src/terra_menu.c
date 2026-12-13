/*
 * Terranigma — in-game randomizer menu (software overlay).
 *
 * Built on recomp-ui's runtime menu model (recomp-ui/src/recomp_runtime_ui.h,
 * docs/RUNTIME_UI.md): the model owns sections, navigation and drawing; this
 * file owns the items, what they do, the hotkey and when the game pauses.
 *
 * Presentation: the compact ARGB8888 renderer, composited into the frame in
 * the host's draw_frame / draw_hires_frame hooks. Both hooks return 0 (the
 * host's own composition) while the menu is closed, so the picture is
 * untouched in normal play. While the menu is open the game is paused through
 * poll_pause; the host keeps calling the draw hooks on the paused frame.
 *
 * Input (keyboard): the key left of 1 (^ on German, ` on US layouts) opens and
 * closes the menu; arrows navigate and change values, Return/Space accept,
 * Escape/Backspace go back. Every key is withheld from the game while the
 * menu is open. Controller buttons are consumed by the host before
 * handle_event, so the menu is keyboard-only for now.
 *
 * Labels are English on purpose: the overlay is seen on stream.
 */

#include "terra_menu.h"

#include <stdio.h>
#include <string.h>

#include "desktop/sdl_compat.h"
#include "hires_present.h"
#include "recomp_runtime_ui.h"
#include "snes_osd.h"
#include "terra_chest.h"
#include "terra_cop_trace.h"
#include "terra_gift.h"
#include "terra_seed.h"
#include "widescreen.h"

#define KEY_SEED_INFO    "rando.seed_info"
#define KEY_CHEST_INFO   "rando.chest_info"
#define KEY_GIFT_INFO    "rando.gift_info"
#define KEY_CHESTS       "rando.chests"
#define KEY_GIFTS        "rando.gifts"
#define KEY_RELOAD       "rando.reload"
#define KEY_ENH_NONE     "enh.none"
#define KEY_ITEM_LOG     "debug.item_log"
#define KEY_COP_TRACE    "debug.cop_trace"

static char s_seed_label[96];
static char s_chest_label[64];
static char s_gift_label[64];

static const RecompRuntimeUiItem kItems[] = {
    { .key = KEY_SEED_INFO, .section = "Randomizer", .label = s_seed_label,
      .type = RECOMP_RUNTIME_UI_ACTION },
    { .key = KEY_CHEST_INFO, .section = "Randomizer", .label = s_chest_label,
      .type = RECOMP_RUNTIME_UI_ACTION },
    { .key = KEY_GIFT_INFO, .section = "Randomizer", .label = s_gift_label,
      .type = RECOMP_RUNTIME_UI_ACTION },
    { .key = KEY_CHESTS, .section = "Randomizer", .label = "Shuffle chests",
      .description = "Chests give the item from the seed. Off: vanilla items.",
      .type = RECOMP_RUNTIME_UI_BOOL },
    { .key = KEY_GIFTS, .section = "Randomizer", .label = "Shuffle NPC gifts",
      .description = "Script gifts give the item from the seed. Off: vanilla.",
      .type = RECOMP_RUNTIME_UI_BOOL },
    { .key = KEY_RELOAD, .section = "Randomizer", .label = "Reload seed file",
      .description = "Read seed.txt again, e.g. after generating a new seed.",
      .type = RECOMP_RUNTIME_UI_ACTION },
    { .key = KEY_ENH_NONE, .section = "Enhancements", .label = "Coming soon",
      .type = RECOMP_RUNTIME_UI_ACTION },
    { .key = KEY_ITEM_LOG, .section = "Debug", .label = "Item log",
      .description = "Append every chest and gift to chest_log.txt.",
      .type = RECOMP_RUNTIME_UI_BOOL },
    { .key = KEY_COP_TRACE, .section = "Debug", .label = "COP script tracer",
      .description = "Log each new script command to cop_trace.log.",
      .type = RECOMP_RUNTIME_UI_BOOL },
};

static RecompRuntimeUi *s_ui;
static int s_we_paused;

static int Is(const RecompRuntimeUiItem *item, const char *key)
{
    return strcmp(item->key, key) == 0;
}

static void RefreshLabels(void)
{
    if (!TerraSeedFileExists())
        snprintf(s_seed_label, sizeof s_seed_label, "Seed: none (%s missing)", TerraSeedPath());
    else if (TerraSeedName()[0])
        snprintf(s_seed_label, sizeof s_seed_label, "Seed: %s", TerraSeedName());
    else
        snprintf(s_seed_label, sizeof s_seed_label, "Seed: %s", TerraSeedPath());
    snprintf(s_chest_label, sizeof s_chest_label, "Chests in seed: %d", TerraSeedChestCount());
    snprintf(s_gift_label, sizeof s_gift_label, "Gifts in seed: %d", TerraSeedGiftCount());
}

static int GetValue(void *ctx, const RecompRuntimeUiItem *item, int *out)
{
    (void)ctx;
    if (Is(item, KEY_CHESTS))         *out = TerraChestEnabled();
    else if (Is(item, KEY_GIFTS))     *out = TerraGiftEnabled();
    else if (Is(item, KEY_ITEM_LOG))  *out = TerraItemLog() != NULL;
    else if (Is(item, KEY_COP_TRACE)) *out = TerraCopTraceEnabled();
    else return 0;
    return 1;
}

static int SetValue(void *ctx, const RecompRuntimeUiItem *item, int value)
{
    (void)ctx;
    if (Is(item, KEY_CHESTS))         TerraChestSetEnabled(value != 0);
    else if (Is(item, KEY_GIFTS))     TerraGiftSetEnabled(value != 0);
    else if (Is(item, KEY_ITEM_LOG))  TerraItemLogSetEnabled(value != 0);
    else if (Is(item, KEY_COP_TRACE)) TerraCopTraceSetEnabled(value != 0);
    else return 0;
    return 1;
}

static int RunAction(void *ctx, const RecompRuntimeUiItem *item)
{
    (void)ctx;
    if (Is(item, KEY_RELOAD)) {
        TerraSeedReload();
        RefreshLabels();
        static char status[96];
        snprintf(status, sizeof status, "Seed loaded: %d chests, %d gifts",
                 TerraSeedChestCount(), TerraSeedGiftCount());
        recomp_runtime_ui_set_status(s_ui, status);
        return 0; /* keep our status instead of "Done" */
    }
    return 0;
}

/* Info rows are shown greyed out and skipped by the cursor. */
static int IsEnabled(void *ctx, const RecompRuntimeUiItem *item)
{
    (void)ctx;
    return !(Is(item, KEY_SEED_INFO) || Is(item, KEY_CHEST_INFO) ||
             Is(item, KEY_GIFT_INFO) || Is(item, KEY_ENH_NONE));
}

static RecompRuntimeUi *Menu(void)
{
    if (s_ui)
        return s_ui;
    TerraSeedLoad();
    RefreshLabels();
    RecompRuntimeUiConfig cfg = {
        .title = "Terranigma Randomizer",
        .subtitle = "^ closes the menu",
        .items = kItems,
        .item_count = sizeof kItems / sizeof kItems[0],
        .callbacks = {
            .get_value = GetValue,
            .set_value = SetValue,
            .run_action = RunAction,
            .is_enabled = IsEnabled,
        },
        .theme = "snes",
        .accept_label = "Enter",
        .back_label = "Esc",
        .navigation_flags = RECOMP_RUNTIME_UI_NAVIGATION_SKIP_DISABLED,
    };
    s_ui = recomp_runtime_ui_create(&cfg);
    return s_ui;
}

static int MenuVisible(void)
{
    return s_ui && (recomp_runtime_ui_is_open(s_ui) || recomp_runtime_ui_toast_visible(s_ui));
}

static int IsMenuHotkey(const SDL_Event *e)
{
#if SNESRECOMP_SDL3
    return e->key.scancode == SDL_SCANCODE_GRAVE;
#else
    return e->key.keysym.scancode == SDL_SCANCODE_GRAVE;
#endif
}

static int MapKey(SDL_Keycode key, RecompRuntimeUiInput *out)
{
    switch (key) {
    case SDLK_UP:        *out = RECOMP_RUNTIME_UI_INPUT_UP; return 1;
    case SDLK_DOWN:      *out = RECOMP_RUNTIME_UI_INPUT_DOWN; return 1;
    case SDLK_LEFT:      *out = RECOMP_RUNTIME_UI_INPUT_LEFT; return 1;
    case SDLK_RIGHT:     *out = RECOMP_RUNTIME_UI_INPUT_RIGHT; return 1;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:     *out = RECOMP_RUNTIME_UI_INPUT_ACCEPT; return 1;
    case SDLK_ESCAPE:
    case SDLK_BACKSPACE: *out = RECOMP_RUNTIME_UI_INPUT_BACK; return 1;
    default:             return 0;
    }
}

int TerraMenuHandleEvent(const SDL_Event *e)
{
    if (e->type != SDL_KEYDOWN && e->type != SDL_KEYUP)
        return 0;
    RecompRuntimeUi *ui = Menu();
    if (!ui)
        return 0;
    int down = e->type == SDL_KEYDOWN;
    int repeat = SNESRECOMP_SDL_EVENT_REPEAT(*e) != 0;

    if (IsMenuHotkey(e)) {
        if (down && !repeat) {
            if (recomp_runtime_ui_is_open(ui)) {
                recomp_runtime_ui_close(ui);
            } else {
                RefreshLabels();
                recomp_runtime_ui_open(ui);
            }
        }
        return 1;
    }
    if (!recomp_runtime_ui_is_open(ui))
        return 0;

    RecompRuntimeUiInput input;
    if (MapKey(SNESRECOMP_SDL_EVENT_KEY(*e), &input))
        recomp_runtime_ui_handle_input(ui, input, down, repeat);
    return 1; /* no key reaches the game or the host while the menu is open */
}

int TerraMenuPollPause(int paused)
{
    int open = s_ui && recomp_runtime_ui_is_open(s_ui);
    if (open && !paused) {
        s_we_paused = 1;
        return 1;
    }
    if (!open && paused && s_we_paused) {
        s_we_paused = 0;
        return 1;
    }
    if (!paused)
        s_we_paused = 0;
    return 0;
}

int TerraMenuDrawFrame(uint8_t *dst, size_t pitch, const uint8_t *field,
                       int frame_w, int frame_h, double alpha)
{
    (void)alpha;
    if (!MenuVisible())
        return 0; /* the host composes the frame as usual */
    RtlWidescreenPresent(dst, pitch, field, frame_w, frame_h);
    recomp_runtime_ui_render_argb8888(s_ui, dst, frame_w, frame_h, (int)pitch);
    return 1;
}

int TerraMenuDrawHiresFrame(uint8_t *dst, size_t pitch, const SnesHiresField *field,
                            int frame_w, int frame_h, double alpha)
{
    (void)alpha;
    if (!MenuVisible())
        return 0; /* the host's SnesHiresPresent */
    if (!SnesHiresPresent(dst, pitch, field, frame_w))
        return 0;
    recomp_runtime_ui_render_argb8888(s_ui, dst, frame_w * 2, frame_h, (int)pitch);
    return 1;
}

void TerraMenuMachineReady(void)
{
    Menu();
    char msg[96];
    if (TerraSeedFileExists())
        snprintf(msg, sizeof msg, "Randomizer: %d chests, %d gifts - ^ for menu",
                 TerraSeedChestCount(), TerraSeedGiftCount());
    else
        snprintf(msg, sizeof msg, "No seed loaded - ^ for menu");
    snes_osd_push(msg, 5000);
}
