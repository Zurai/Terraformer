#ifndef TERRA_BRIDGE_H
#define TERRA_BRIDGE_H

/*
 * The bridge at Colorado and the logs for it.
 *
 * Vanilla: the entrances of map 120 open with $09D (the sailor in Freedom's
 * harbour), the man there stands in it once $09C is set (Eddy's children), and he
 * takes nine logs, one per talk. The two creatures in Gumin Forest (map 722) leave
 * one whenever Ark beats them. $0E9 says the man has them all; on the world map
 * that becomes $2B1, the bridge stands, and behind it lies crystal $55.
 *
 * In every seed: the humans ($161) open the way, the man is always there, and he
 * takes all nine at once, without a question, and the bridge stands right after it.
 *
 * In a seed with "chest 0F2" and "chest 0F3": what the two creatures leave are two
 * places, each once, and the logs are two items, $4015 (four) and $4016 (five).
 */

#define TERRA_LOG_CHEST 0x0F2   /* the first of the two; no chest of the game has these flags */

#ifdef __cplusplus
extern "C" {
#endif

/* Patches the ROM image. After the seed is (re)loaded. */
void TerraBridgeInit(void);
/* Once per frame. */
void TerraBridgePoll(void);

#ifdef __cplusplus
}
#endif

#endif
