#ifndef TERRA_SOUND_H
#define TERRA_SOUND_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The volume in the menu (Settings > Sound). It is the host's own value,
 * [Sound] Volume of config.ini, 0..100: the launcher's slider and the volume
 * keys mean the same one.
 *
 * The host has no way to set it from outside (its mixer level is private), so
 * the level is applied here instead, where the finished sound is handed over
 * (--wrap=RtlRenderAudio), and the host's mixer adds no level of its own
 * (--wrap=SDL_MixAudio). What the headless capture records stays as it was.
 */
int TerraSoundVolume(void);
/* 0 to 100; the host writes it to config.ini. */
void TerraSoundSetVolume(int percent);

/* While the menu pauses the game there is nothing to hear: plays the last second
 * of the game again, at the volume that is set. Called while the slider moves. */
void TerraSoundPreview(void);
/* Silence, when the slider is let go or the menu closes. */
void TerraSoundPreviewStop(void);

#ifdef __cplusplus
}
#endif

#endif
