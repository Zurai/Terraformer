/* The volume in the menu, see terra_sound.h. */

#include "terra_sound.h"

#include <string.h>

#include "desktop/sdl_compat.h"
#include <SDL3/SDL.h>

#include "common_rtl.h"
#include "desktop/config.h"

#define CLIP_MAX  96000                 /* frames: a second at the highest rate */
#define FADE      256                   /* frames, so that the clip does not click */

double RtlAudioOutputRate(void);          /* common_rtl.c, in no header */
void __real_RtlRenderAudio(int16 *audio, int samples, int channels);
bool SDLCALL __real_SDL_MixAudio(Uint8 *dst, const Uint8 *src, SDL_AudioFormat format, Uint32 len, float volume);

static SDL_SpinLock s_lock;             /* the ring: audio thread and menu */
static int16 s_ring[CLIP_MAX * 2];      /* the last sound, before the volume */
static int s_ring_at, s_ring_have;
static int s_level = -1;                /* where the last block ended, in percent */

static int16 s_clip[CLIP_MAX * 2];
static SDL_AudioStream *s_preview;

/* ---- the game's sound (audio thread) -------------------------------------- */

void __wrap_RtlRenderAudio(int16 *audio, int samples, int channels)
{
    __real_RtlRenderAudio(audio, samples, channels);
    if (channels != 2 || samples <= 0 || SDL_IsMainThread())    /* main: the headless capture */
        return;

    SDL_LockSpinlock(&s_lock);
    for (int i = 0; i < samples; i++) {
        s_ring[s_ring_at * 2] = audio[i * 2];
        s_ring[s_ring_at * 2 + 1] = audio[i * 2 + 1];
        s_ring_at = (s_ring_at + 1) % CLIP_MAX;
    }
    s_ring_have = SDL_min(s_ring_have + samples, CLIP_MAX);
    SDL_UnlockSpinlock(&s_lock);

    /* From the old level to the new one within the block: a jump would crackle. */
    const int to = TerraSoundVolume(), from = s_level < 0 ? to : s_level;
    s_level = to;
    if (from == 100 && to == 100)
        return;
    for (int i = 0; i < samples; i++) {
        const float gain = (from + (to - from) * (float)(i + 1) / samples) / 100.0f;
        audio[i * 2] = (int16)(audio[i * 2] * gain);
        audio[i * 2 + 1] = (int16)(audio[i * 2 + 1] * gain);
    }
}

/* Only the host's mixer calls this, with the level that is already in the sound. */
bool SDLCALL __wrap_SDL_MixAudio(Uint8 *dst, const Uint8 *src, SDL_AudioFormat format, Uint32 len, float volume)
{
    (void)volume;
    return __real_SDL_MixAudio(dst, src, format, len, 1.0f);
}

/* ---- the menu ------------------------------------------------------------- */

int TerraSoundVolume(void)
{
    return SDL_clamp(g_config.volume, 0, 100);
}

void TerraSoundSetVolume(int percent)
{
    g_config.volume = SDL_clamp(percent, 0, 100);
    g_config_dirty = true;              /* the host writes config.ini when it ends */
}

void TerraSoundPreview(void)
{
    const int rate = (int)(RtlAudioOutputRate() + 0.5);
    if (!g_config.enable_audio || rate <= 0)
        return;
    if (!s_preview) {
        const SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, rate};
        s_preview = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (!s_preview)
            return;
        SDL_ResumeAudioStreamDevice(s_preview);
    }
    SDL_SetAudioStreamGain(s_preview, TerraSoundVolume() / 100.0f);
    if (SDL_GetAudioStreamQueued(s_preview) > 0)
        return;                         /* still playing, now at the new volume */

    SDL_LockSpinlock(&s_lock);
    const int n = SDL_min(SDL_min(rate, CLIP_MAX), s_ring_have);
    for (int i = 0; i < n; i++)
        memcpy(&s_clip[i * 2], &s_ring[(s_ring_at - n + i + CLIP_MAX) % CLIP_MAX * 2], 2 * sizeof(int16));
    SDL_UnlockSpinlock(&s_lock);
    for (int i = 0; i < FADE && i < n / 2; i++)
        for (int c = 0; c < 2; c++) {
            s_clip[i * 2 + c] = (int16)(s_clip[i * 2 + c] * i / FADE);
            s_clip[(n - 1 - i) * 2 + c] = (int16)(s_clip[(n - 1 - i) * 2 + c] * i / FADE);
        }
    SDL_PutAudioStreamData(s_preview, s_clip, n * 2 * (int)sizeof(int16));
    SDL_FlushAudioStream(s_preview);
}

void TerraSoundPreviewStop(void)
{
    if (s_preview)
        SDL_ClearAudioStream(s_preview);
}
