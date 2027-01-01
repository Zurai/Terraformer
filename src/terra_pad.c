/* Controllers, see terra_pad.h. */

#include "terra_pad.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "desktop/sdl_compat.h"
#include <SDL3/SDL.h>

#include "desktop/config.h"
#include "snes_osd.h"

#define CONFIG       "config.ini"
#define OURS         0x54524150u    /* in "reserved" of the events pushed here */
#define REST_MS      700            /* the other pad must rest so long */
#define STICK        18000
#define TRIGGER      12000

/* recomp-ui/src/common/launcher_ini.h */
void launcher_ini_kv_write(const char *path, const char *section, const char *key, const char *value);

SDL_JoystickID *SDLCALL __real_SDL_GetGamepads(int *count);
void __real_WriteConfigFile(const char *filename);

const char *const kTerraPadButton[TERRA_PAD_BUTTONS] = {
    "Up", "Down", "Left", "Right", "Select", "Start", "A", "B", "X", "Y", "L", "R"};
static const char *const kDefault[TERRA_PAD_BUTTONS] = {
    "DpadUp", "DpadDown", "DpadLeft", "DpadRight", "Back", "Start", "B", "A", "Y", "X", "Lb", "Rb"};

static const struct { const char *token, *label; int button; } kToken[] = {
    {"A", "A", SDL_GAMEPAD_BUTTON_SOUTH}, {"B", "B", SDL_GAMEPAD_BUTTON_EAST},
    {"X", "X", SDL_GAMEPAD_BUTTON_WEST}, {"Y", "Y", SDL_GAMEPAD_BUTTON_NORTH},
    {"Back", "Back", SDL_GAMEPAD_BUTTON_BACK}, {"Guide", "Guide", SDL_GAMEPAD_BUTTON_GUIDE},
    {"Start", "Start", SDL_GAMEPAD_BUTTON_START},
    {"L3", "Left stick", SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {"R3", "Right stick", SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {"Lb", "L1", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {"Rb", "R1", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {"DpadUp", "D-pad up", SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"DpadDown", "D-pad down", SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {"DpadLeft", "D-pad left", SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"DpadRight", "D-pad right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {"L2", "L2", -1 - SDL_GAMEPAD_AXIS_LEFT_TRIGGER}, {"R2", "R2", -1 - SDL_GAMEPAD_AXIS_RIGHT_TRIGGER},
    {"L1", "L1", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {"R1", "R1", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
};
#define TOKENS (int)(sizeof kToken / sizeof kToken[0])

static bool s_live, s_scan;
static SDL_JoystickID s_active, s_want, s_seat;     /* s_seat: what the host has */
static bool s_seat_raw;
static unsigned s_changes;
static Uint64 s_used;                   /* when the active one was used last */
static char s_bind[TERRA_PAD_BUTTONS][24];
static char s_key[TERRA_PADKEYS][24] = {"R3", "L3", ""};
static bool s_key_pressed[TERRA_PADKEYS];
static int s_capture;                   /* 1: until all is let go, 2: waits, 3: done */
static const char *s_captured;
static int s_launcher_source;
static char s_launcher_guid[33];

/* ---- devices ------------------------------------------------------------- */

static int Axis(SDL_Gamepad *pad, int axis)
{
    return SDL_GetGamepadAxis(pad, (SDL_GamepadAxis)axis);
}

static bool Down(SDL_Gamepad *pad, int button)
{
    return button >= 0 ? SDL_GetGamepadButton(pad, (SDL_GamepadButton)button)
                       : Axis(pad, -1 - button) >= TRIGGER;
}

/* Two tokens of config.ini mean the same button: "L1" and "Lb" do. */
static bool Same(const char *a, const char *b)
{
    int button[2] = {0, 0};
    bool known[2] = {false, false};
    for (int i = 0; i < TOKENS; i++)
        for (int k = 0; k < 2; k++)
            if (!known[k] && SDL_strcasecmp(k ? b : a, kToken[i].token) == 0) {
                known[k] = true;
                button[k] = kToken[i].button;
            }
    return known[0] && known[1] ? button[0] == button[1] : SDL_strcasecmp(a, b) == 0;
}

/* Anything pressed or pushed? */
static bool Busy(SDL_JoystickID id)
{
    SDL_Gamepad *pad = SDL_GetGamepadFromID(id);
    if (pad) {
        for (int i = 0; i < TOKENS; i++)
            if (Down(pad, kToken[i].button))
                return true;
        return abs(Axis(pad, SDL_GAMEPAD_AXIS_LEFTX)) > STICK || abs(Axis(pad, SDL_GAMEPAD_AXIS_LEFTY)) > STICK;
    }
    SDL_Joystick *stick = SDL_GetJoystickFromID(id);
    for (int b = 0; stick && b < SDL_GetNumJoystickButtons(stick); b++)
        if (SDL_GetJoystickButton(stick, b))
            return true;
    return false;
}

/* The host and the overlay see the active one only: the host would keep the
 * seat free for the one the launcher had chosen, and the overlay would hear
 * every press twice with a virtual twin of the pad around. */
SDL_JoystickID *SDLCALL __wrap_SDL_GetGamepads(int *count)
{
    if (!s_live)
        return __real_SDL_GetGamepads(count);
    SDL_JoystickID *ids = SDL_calloc(2, sizeof *ids);
    const int n = ids && s_active && SDL_IsGamepad(s_active);
    if (n)
        ids[0] = s_active;
    if (count)
        *count = n;
    return ids;
}

static void Push(Uint32 type, SDL_JoystickID id, int button)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = type;
    e.common.reserved = OURS;
    if (type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        e.gbutton.which = id;
        e.gbutton.button = (Uint8)button;
        e.gbutton.down = true;
    } else if (type == SDL_EVENT_JOYSTICK_ADDED || type == SDL_EVENT_JOYSTICK_REMOVED)
        e.jdevice.which = id;
    else
        e.gdevice.which = id;
    SDL_PushEvent(&e);
}

/* The host's seat goes to this one, with what is held down on it. */
static void Seat(SDL_JoystickID id)
{
    if (s_seat)
        Push(s_seat_raw ? SDL_EVENT_JOYSTICK_REMOVED : SDL_EVENT_GAMEPAD_REMOVED, s_seat, 0);
    s_seat = s_active = id;
    s_seat_raw = id && !SDL_IsGamepad(id);
    s_used = SDL_GetTicks();
    s_changes++;
    if (!id)
        return;
    Push(s_seat_raw ? SDL_EVENT_JOYSTICK_ADDED : SDL_EVENT_GAMEPAD_ADDED, id, 0);
    SDL_Gamepad *pad = SDL_GetGamepadFromID(id);
    for (int b = 0; pad && b <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT; b++)
        if (Down(pad, b))
            Push(SDL_EVENT_GAMEPAD_BUTTON_DOWN, id, b);
    char msg[96];
    snprintf(msg, sizeof msg, "Controller: %s", TerraPadName());
    snes_osd_push(msg, 2500);
}

static void Guid(SDL_JoystickID id, char *out, int size)
{
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), out, size);
}

/* Opens what is new; without one in use, the first that fits. */
static void Scan(void)
{
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count), first = 0, known = 0;
    bool there = false;
    for (int i = 0; ids && i < count; i++) {
        char guid[33];
        if (SDL_IsGamepad(ids[i])) {
            if (!SDL_GetGamepadFromID(ids[i]))
                SDL_OpenGamepad(ids[i]);
            if (!first)
                first = ids[i];
            Guid(ids[i], guid, sizeof guid);
            if (!known && strcmp(guid, s_launcher_guid) == 0)
                known = ids[i];
        } else if (!SDL_GetJoystickFromID(ids[i]))
            SDL_OpenJoystick(ids[i]);
        there |= ids[i] == s_active;
    }
    SDL_free(ids);
    if (!there && s_active)
        Seat(0);
    if (!s_active && (known || first))
        Seat(known ? known : first);
}

/* ---- events -------------------------------------------------------------- */

static const char *TokenOf(const SDL_Event *e)
{
    int code;
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        code = e->gbutton.button;
    else if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e->gaxis.value >= TRIGGER &&
             (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER))
        code = -1 - e->gaxis.axis;
    else
        return NULL;
    for (int i = 0; i < TOKENS; i++)
        if (kToken[i].button == code)
            return kToken[i].token;
    return NULL;
}

/* false: nobody gets the event. */
static bool SDLCALL Filter(void *user, SDL_Event *e)
{
    (void)user;
    SDL_JoystickID id;
    bool pushed = false, axis = false;
    switch (e->type) {
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_JOYSTICK_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
    case SDL_EVENT_JOYSTICK_REMOVED:
        if (e->common.reserved == OURS)
            return true;
        s_scan = true;
        /* The host lets go of its own; a raw one only by its joystick event. */
        if (e->type == SDL_EVENT_GAMEPAD_REMOVED && e->gdevice.which == s_seat)
            s_seat = s_active = 0;
        else if (e->type == SDL_EVENT_JOYSTICK_REMOVED && e->jdevice.which == s_seat && s_seat_raw)
            s_seat = s_active = 0;
        else
            return false;
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (e->common.reserved == OURS)
            return true;
        pushed = true;
        id = e->gbutton.which;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        id = e->gbutton.which;
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        axis = true;
        id = e->gaxis.which;
        pushed = e->gaxis.value > STICK || e->gaxis.value < -STICK;
        break;
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
    case SDL_EVENT_JOYSTICK_BUTTON_UP:
        id = e->jbutton.which;
        if (SDL_IsGamepad(id))
            return true;        /* SDL makes the gamepad event of it */
        pushed = e->type == SDL_EVENT_JOYSTICK_BUTTON_DOWN;
        break;
    case SDL_EVENT_JOYSTICK_AXIS_MOTION:
        id = e->jaxis.which;
        return id == s_active || SDL_IsGamepad(id);
    default:
        return true;
    }
    const char *token = TokenOf(e);
    if (s_capture) {
        if (s_capture == 2 && token) {
            s_captured = token;
            s_capture = 3;
        }
        if (pushed)
            return false;       /* what is let go still counts */
    }
    if (id != s_active) {
        if (pushed && !s_want && (!s_active || (SDL_GetTicks() - s_used > REST_MS && !Busy(s_active))))
            s_want = id;
        return false;
    }
    if (pushed || !axis)
        s_used = SDL_GetTicks();
    for (int k = 0; token && pushed && k < TERRA_PADKEYS; k++) {
        if (!s_key[k][0] || !Same(token, s_key[k]))
            continue;
        SDL_Gamepad *pad = SDL_GetGamepadFromID(id);
        if (pad && !Down(pad, SDL_GAMEPAD_BUTTON_BACK)) {   /* Select + R3 rewinds */
            s_key_pressed[k] = true;
            return false;
        }
    }
    return true;
}

/* ---- configuration ------------------------------------------------------- */

/* One value of config.ini. */
static bool Read(const char *section, const char *key, char *out, size_t size)
{
    FILE *f = fopen(CONFIG, "r");
    char line[1024];
    bool in = false, found = false;
    while (f && !found && fgets(line, sizeof line, f)) {
        char *p = line + strspn(line, " \t");
        p[strcspn(p, "\r\n")] = 0;
        if (*p == '[') {
            const size_t n = strlen(section);
            in = SDL_strncasecmp(p + 1, section, n) == 0 && p[1 + n] == ']';
        } else if (in) {
            char *eq = strchr(p, '=');
            if (!eq || *p == '#')
                continue;
            size_t n = (size_t)(eq - p);
            while (n && (p[n - 1] == ' ' || p[n - 1] == '\t'))
                n--;
            if (n == strlen(key) && SDL_strncasecmp(p, key, n) == 0) {
                snprintf(out, size, "%s", eq + 1 + strspn(eq + 1, " \t"));
                found = true;
            }
        }
    }
    if (f)
        fclose(f);
    return found;
}

static void ReadBindings(void)
{
    char text[512];
    for (int i = 0; i < TERRA_PAD_BUTTONS; i++)
        snprintf(s_bind[i], sizeof s_bind[i], "%s", kDefault[i]);
    if (!Read("GamepadMap", "Controls", text, sizeof text))
        return;
    char *p = text;
    for (int i = 0; i < TERRA_PAD_BUTTONS && p; i++) {
        char *comma = strchr(p, ',');
        if (comma)
            *comma = 0;
        p += strspn(p, " \t");
        size_t n = strlen(p);
        while (n && (p[n - 1] == ' ' || p[n - 1] == '\t'))
            p[--n] = 0;
        snprintf(s_bind[i], sizeof s_bind[i], "%s", p);
        p = comma ? comma + 1 : NULL;
    }
}

static void WriteBindings(void)
{
    char text[512] = "", section[64], guid[33], old[512];
    for (int i = 0; i < TERRA_PAD_BUTTONS; i++) {
        strncat(text, i ? ", " : "", sizeof text - strlen(text) - 1);
        strncat(text, s_bind[i], sizeof text - strlen(text) - 1);
    }
    launcher_ini_kv_write(CONFIG, "GamepadMap", "Controls", text);
    /* The launcher keeps a copy for every pad it knows and puts that back. */
    if (s_active) {
        Guid(s_active, guid, sizeof guid);
        snprintf(section, sizeof section, "Controller.%s", guid);
        if (Read(section, "Controls", old, sizeof old))
            launcher_ini_kv_write(CONFIG, section, "Controls", text);
    }
    ConfigReloadGamepadMap(CONFIG);
}

/* Both players' devices stay as the launcher wrote them. */
void __wrap_WriteConfigFile(const char *filename)
{
    if (!s_live) {
        __real_WriteConfigFile(filename);
        return;
    }
    char guid[33];
    const int source = g_config.player_src[0];
    snprintf(guid, sizeof guid, "%s", g_config.player_guid[0]);
    g_config.player_src[0] = s_launcher_source;
    g_config.enable_gamepad[0] = s_launcher_source == 2;
    ConfigSetPlayerGuid(0, s_launcher_guid);
    __real_WriteConfigFile(filename);
    g_config.player_src[0] = source;
    g_config.enable_gamepad[0] = true;
    ConfigSetPlayerGuid(0, guid);
}

/* ---- for the others ------------------------------------------------------ */

void TerraPadStart(void)
{
    if (!SDL_WasInit(SDL_INIT_GAMEPAD))
        return;
    s_launcher_source = g_config.player_src[0];
    snprintf(s_launcher_guid, sizeof s_launcher_guid, "%s", g_config.player_guid[0]);
    g_config.player_src[0] = 1;         /* the keyboard */
    g_config.enable_gamepad[0] = true;
    ConfigSetPlayerGuid(0, "");
    ReadBindings();
    SDL_SetEventFilter(Filter, NULL);
    s_live = true;
    /* Whatever the host has taken so far gives the seat back. */
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    for (int i = 0; ids && i < count; i++)
        Push(SDL_IsGamepad(ids[i]) ? SDL_EVENT_GAMEPAD_REMOVED : SDL_EVENT_JOYSTICK_REMOVED, ids[i], 0);
    SDL_free(ids);
    s_active = s_seat = s_want = 0;
    s_scan = true;
}

void TerraPadPoll(void)
{
    if (!s_live)
        return;
    if (s_scan) {
        s_scan = false;
        Scan();
    }
    if (s_want) {
        const SDL_JoystickID id = s_want;
        s_want = 0;
        if (SDL_GetJoystickFromID(id))
            Seat(id);
    }
    if (s_capture == 1) {
        int count = 0;
        bool busy = false;
        SDL_JoystickID *ids = SDL_GetJoysticks(&count);
        for (int i = 0; ids && i < count; i++)
            busy |= SDL_IsGamepad(ids[i]) && Busy(ids[i]);
        SDL_free(ids);
        if (!busy)
            s_capture = 2;
    }
}

const char *TerraPadName(void)
{
    const char *name = s_active ? SDL_GetJoystickNameForID(s_active) : NULL;
    return name ? name : s_active ? "unknown" : "";
}

unsigned TerraPadChanges(void)
{
    return s_changes;
}

const char *TerraPadBinding(int button)
{
    return s_bind[button];
}

const char *TerraPadLabel(const char *token)
{
    for (int i = 0; i < TOKENS; i++) {
        if (SDL_strcasecmp(token, kToken[i].token) != 0)
            continue;
        SDL_Gamepad *pad = SDL_GetGamepadFromID(s_active);
        const SDL_GamepadType type = pad ? SDL_GetGamepadType(pad) : SDL_GAMEPAD_TYPE_UNKNOWN;
        if (pad && kToken[i].button >= 0 && kToken[i].button <= SDL_GAMEPAD_BUTTON_NORTH)
            switch (SDL_GetGamepadButtonLabel(pad, (SDL_GamepadButton)kToken[i].button)) {
            case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
            case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
            case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
            case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
            case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
            case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
            case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
            case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
            default: break;
            }
        if (type == SDL_GAMEPAD_TYPE_PS5 && kToken[i].button == SDL_GAMEPAD_BUTTON_BACK)
            return "Create";
        if (type == SDL_GAMEPAD_TYPE_PS5 && kToken[i].button == SDL_GAMEPAD_BUTTON_START)
            return "Options";
        return kToken[i].label;
    }
    return token;
}

void TerraPadBind(int button, const char *token)
{
    /* The other button that had it takes what this one had. */
    for (int i = 0; token[0] && i < TERRA_PAD_BUTTONS; i++)
        if (i != button && Same(s_bind[i], token))
            snprintf(s_bind[i], sizeof s_bind[i], "%s", s_bind[button]);
    snprintf(s_bind[button], sizeof s_bind[button], "%s", token);
    WriteBindings();
}

void TerraPadDefaults(void)
{
    for (int i = 0; i < TERRA_PAD_BUTTONS; i++)
        snprintf(s_bind[i], sizeof s_bind[i], "%s", kDefault[i]);
    WriteBindings();
}

bool TerraPadIsDown(const char *token)
{
    SDL_Gamepad *pad = SDL_GetGamepadFromID(s_active);
    for (int i = 0; pad && i < TOKENS; i++)
        if (SDL_strcasecmp(token, kToken[i].token) == 0)
            return Down(pad, kToken[i].button);
    return false;
}

const char *TerraPadKey(int which)
{
    return s_key[which];
}

void TerraPadSetKey(int which, const char *token)
{
    char old[24];
    snprintf(old, sizeof old, "%s", s_key[which]);
    for (int k = 0; token[0] && k < TERRA_PADKEYS; k++)
        if (k != which && Same(s_key[k], token))
            snprintf(s_key[k], sizeof s_key[k], "%s", old);
    snprintf(s_key[which], sizeof s_key[which], "%s", token);
}

bool TerraPadKeyPressed(int which)
{
    const bool pressed = s_key_pressed[which];
    s_key_pressed[which] = false;
    return pressed;
}

void TerraPadCapture(bool on)
{
    s_capture = on;
    s_captured = NULL;
}

const char *TerraPadCaptured(void)
{
    return s_captured;
}

int TerraPadDeadzone(void)
{
    const int own = g_config.gamepad_deadzone_player[0];
    return ((own >= 0 ? own : g_config.gamepad_deadzone) * 100 + 16383) / 32767;
}

void TerraPadSetDeadzone(int percent)
{
    g_config.gamepad_deadzone_player[0] = (percent * 32767 + 50) / 100;
    g_config_dirty = true;
}
