/* Native kernel STREAM music stored directly in program flash. */
#ifndef MOLE_MUSIC_FLASH_INC
#define MOLE_MUSIC_FLASH_INC

#include "mole_music_arrays.inc"

typedef enum {
    MM_MUSIC_FRONTEND = 0,
    MM_MUSIC_OPENING_STORY = 1,
    MM_MUSIC_LEVEL1 = 2,
    MM_MUSIC_COUNT = 3
} MoleMusicIndex;

#define MM_MUSIC_FRONTEND_BYTES 1525
#define MM_MUSIC_OPENING_STORY_BYTES 2826
#define MM_MUSIC_LEVEL1_BYTES 3090
#define MM_MUSIC_TOTAL_BYTES 7441

#endif
