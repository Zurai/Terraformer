#ifndef TERRA_MUSIC_H
#define TERRA_MUSIC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Other music (Enhancements menu): each track of the game is replaced by
 * another one of the game.
 *
 * The game has 59 songs ($99:F9EA, 4 bytes each: address, echo delay; number 0
 * is none). A map names its song in its header, and scripts start one for a
 * scene: COP 30 n plays song n, COP 31 n fades the old one out slowly before,
 * COP 32 n makes it the map's song, COP 32 FF goes back to that ($04B2, one less
 * than the number). All of them end in the loader at $86:AAA9, and only there
 * the data are exchanged. The game goes on counting in its own numbers, so a
 * boss, a scene and the way back need nothing of their own, and two maps with
 * the same song still play on without a break.
 *
 * What stays: silence, sounds that are songs for the game, and
 * the short tunes that end by themselves (kKept). What never comes instead of
 * another: songs that end, that are only a few seconds long, or that lie in the
 * sound chip's memory where the sound effects are (kPool has the rest).
 *
 * Cosmetic: neither seeds nor saves know about it.
 */
enum { TERRA_MUSIC_ORIGINAL, TERRA_MUSIC_SHUFFLED, TERRA_MUSIC_RANDOM, TERRA_MUSIC_MODES };

/* Shuffled: every track has one that stands for it, by the seed of the game
 * and number. Random: drawn anew whenever a song starts.
 * A song that plays goes on; the next door brings the change. */
void TerraMusicSet(int mode, uint32_t number);
/* Once per frame. */
void TerraMusicPoll(void);
/* Arms the hooks in the loader. Once, at the start. */
void TerraMusicInstall(void);

#ifdef __cplusplus
}
#endif

#endif
