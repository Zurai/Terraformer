/* Hotkeys, see terra_keys.h. */

#include "terra_keys.h"

#include <string.h>

#include "desktop/sdl_compat.h"
#include <SDL3/SDL.h>

#include "desktop/config.h"

#define INJECTED  SDLK_F24      /* no keyboard the host knows has it */
#define OURS      0x54524150u   /* in "reserved" of the event, as terra_pad.c */
#define MODS      (SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT)
#define NO_CMD    (-1)

int __real_FindCmdForSdlKey(SDL_Keycode code, SDL_Keymod mod);

typedef struct Key {
    const char *name, *label, *standard;
    int cmd;                    /* of the host, NO_CMD: the overlay's */
} Key;

#define SLOT(n) \
    {"Load" #n, "Load save state " #n, "F" #n, kKeys_Load + n - 1}, \
    {"Save" #n, "Save state to slot " #n, "Shift+F" #n, kKeys_Save + n - 1}

/* The first three as the enum in terra_keys.h has them. */
static const Key kKeys[] = {
    {"Menu",          "This menu (^ works, too)",  "Insert",      NO_CMD},
    {"SaveStateMenu", "Save state menu",           "Home",        kKeys_SaveStateMenu},
    {"BugReport",     "Bug report",                "Delete",      NO_CMD},
    {"Rewind",        "Rewind",                    "F12",         kKeys_Rewind},
    {"Turbo",         "Fast forward (hold)",       "Tab",         kKeys_Turbo},
    {"Pause",         "Pause",                     "Shift+P",     kKeys_Pause},
    {"PauseDimmed",   "Pause, picture dimmed",     "P",           kKeys_PauseDimmed},
    {"Reset",         "Reset",                     "Ctrl+R",      kKeys_Reset},
    {"Fullscreen",    "Full screen",               "Alt+Return",  kKeys_Fullscreen},
    {"WindowBigger",  "Window bigger",             "Ctrl+Up",     kKeys_WindowBigger},
    {"WindowSmaller", "Window smaller",            "Ctrl+Down",   kKeys_WindowSmaller},
    {"VolumeUp",      "Volume up",                 "Keypad +",    kKeys_VolumeUp},
    {"VolumeDown",    "Volume down",               "Keypad -",    kKeys_VolumeDown},
    {"Screenshot",    "Screenshot",                "PrintScreen", kKeys_Screenshot},
    {"DisplayPerf",   "Frames per second",         "F",           kKeys_DisplayPerf},
    {"ToggleRenderer","Switch the renderer",       "R",           kKeys_ToggleRenderer},
    SLOT(1), SLOT(2), SLOT(3), SLOT(4), SLOT(5), SLOT(6), SLOT(7), SLOT(8), SLOT(9), SLOT(10),
};
#define KEYS ((int)(sizeof kKeys / sizeof kKeys[0]))

typedef struct Binding { SDL_Keycode key; SDL_Keymod mod; } Binding;
static Binding s_bind[KEYS];
static bool s_ready;

/* Either side of a modifier counts; a modifier key does not modify itself. */
static SDL_Keymod Mods(SDL_Keycode key, SDL_Keymod mod)
{
    int out = 0;
    if ((mod & SDL_KMOD_CTRL) && key != SDLK_LCTRL && key != SDLK_RCTRL)
        out |= SDL_KMOD_CTRL;
    if ((mod & SDL_KMOD_SHIFT) && key != SDLK_LSHIFT && key != SDLK_RSHIFT)
        out |= SDL_KMOD_SHIFT;
    if ((mod & SDL_KMOD_ALT) && key != SDLK_LALT && key != SDLK_RALT)
        out |= SDL_KMOD_ALT;
    return (SDL_Keymod)out;
}

static Binding Parse(const char *text)
{
    Binding b = {SDLK_UNKNOWN, SDL_KMOD_NONE};
    for (;;) {
        if (SDL_strncasecmp(text, "Ctrl+", 5) == 0)
            b.mod |= SDL_KMOD_CTRL, text += 5;
        else if (SDL_strncasecmp(text, "Shift+", 6) == 0)
            b.mod |= SDL_KMOD_SHIFT, text += 6;
        else if (SDL_strncasecmp(text, "Alt+", 4) == 0)
            b.mod |= SDL_KMOD_ALT, text += 4;
        else
            break;
    }
    b.key = SDL_GetKeyFromName(text);
    return b;
}

static void Ready(void)
{
    if (s_ready)
        return;
    s_ready = true;
    for (int i = 0; i < KEYS; i++)
        s_bind[i] = Parse(kKeys[i].standard);
}

int TerraKeyCount(void) { return KEYS; }
const char *TerraKeyLabel(int i) { return kKeys[i].label; }

/* As SDL_GetKeyName(), which asks the keyboard layout for the capital letter. With a dead key (^)
 * pending while SDL reads the layout it gets two characters and answers U+FFFD, a "?" in the menu. */
static const char *KeyName(SDL_Keycode key)
{
    static char name[8];
    if (key >= SDLK_A && key <= SDLK_Z) {
        name[0] = (char)(key - SDLK_A + 'A');
        name[1] = 0;
        return name;
    }
    const char *text = SDL_GetKeyName(key);
    if (strcmp(text, "\xEF\xBF\xBD") != 0)
        return text;
    *SDL_UCS4ToUTF8(key, name) = 0;
    return name;
}

const char *TerraKeyText(int i)
{
    static char text[64];
    Ready();
    if (s_bind[i].key == SDLK_UNKNOWN)
        return "";
    SDL_snprintf(text, sizeof text, "%s%s%s%s", s_bind[i].mod & SDL_KMOD_CTRL ? "Ctrl+" : "",
                 s_bind[i].mod & SDL_KMOD_SHIFT ? "Shift+" : "", s_bind[i].mod & SDL_KMOD_ALT ? "Alt+" : "",
                 KeyName(s_bind[i].key));
    return text;
}

static bool Same(int i, SDL_Keycode key, SDL_Keymod mod)
{
    return s_bind[i].key != SDLK_UNKNOWN && s_bind[i].key == key && s_bind[i].mod == Mods(key, mod);
}

bool TerraKeyIs(int i, const SDL_Event *e)
{
    Ready();
    return (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP) && Same(i, e->key.key, e->key.mod);
}

bool TerraKeySet(int i, const SDL_Event *e)
{
    const SDL_Keycode key = e->key.key;
    Ready();
    switch (key) {
    case SDLK_UNKNOWN: case SDLK_LCTRL: case SDLK_RCTRL: case SDLK_LSHIFT: case SDLK_RSHIFT:
    case SDLK_LALT: case SDLK_RALT: case SDLK_LGUI: case SDLK_RGUI: case SDLK_MODE:
        return false;
    default:
        break;
    }
    const Binding b = {key, Mods(key, e->key.mod)};
    for (int k = 0; k < KEYS; k++)
        if (k != i && s_bind[k].key == b.key && s_bind[k].mod == b.mod)
            s_bind[k] = s_bind[i];
    s_bind[i] = b;
    return true;
}

void TerraKeyClear(int i)
{
    Ready();
    s_bind[i].key = SDLK_UNKNOWN;
    s_bind[i].mod = SDL_KMOD_NONE;
}

void TerraKeyDefaults(void)
{
    s_ready = false;
    Ready();
}

bool TerraKeySettingSet(const char *line)
{
    char name[32], value[64];
    if (SDL_sscanf(line, " Key.%31[A-Za-z0-9] = %63[^\r\n]", name, value) != 2)
        return false;
    Ready();
    for (int i = 0; i < KEYS; i++)
        if (strcmp(name, kKeys[i].name) == 0) {
            if (value[0] == '-' && !value[1])
                TerraKeyClear(i);
            else if (Parse(value).key != SDLK_UNKNOWN)
                s_bind[i] = Parse(value);
        }
    return true;
}

/* Only what differs from the standard. */
void TerraKeySettingsWrite(FILE *f)
{
    Ready();
    fprintf(f, "\n[Hotkeys]\n# Only the changed ones, e.g. Key.SaveStateMenu = Home; - = none\n");
    for (int i = 0; i < KEYS; i++) {
        const Binding standard = Parse(kKeys[i].standard);
        if (s_bind[i].key != standard.key || s_bind[i].mod != standard.mod)
            fprintf(f, "Key.%s = %s\n", kKeys[i].name, s_bind[i].key ? TerraKeyText(i) : "-");
    }
}

/* ---- the host's lookup --------------------------------------------------- */

int __wrap_FindCmdForSdlKey(SDL_Keycode code, SDL_Keymod mod)
{
    Ready();
    if (code == INJECTED)
        return kKeys_SaveStateMenu;
    for (int i = 0; i < KEYS; i++)
        if (kKeys[i].cmd != NO_CMD && Same(i, code, mod))
            return kKeys[i].cmd;
    const int cmd = __real_FindCmdForSdlKey(code, mod);
    for (int i = 0; cmd && i < KEYS; i++)
        if (kKeys[i].cmd == cmd)
            return 0;           /* its old key of config.ini */
    return cmd;
}

void TerraKeyOpenStates(unsigned window_id)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.reserved = OURS;
    e.key.windowID = window_id;
    e.key.key = INJECTED;
    e.key.down = true;
    SDL_PushEvent(&e);
}

bool TerraKeyIsInjected(const SDL_Event *e)
{
    return e->type == SDL_EVENT_KEY_DOWN && e->key.key == INJECTED;
}
