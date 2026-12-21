/* Generated native music storage metadata. */
#ifndef MOLE_MUSIC_INC
#define MOLE_MUSIC_INC

typedef enum {
    MM_MUSIC_FRONTEND = 0,
    MM_MUSIC_OPENING_STORY = 1,
    MM_MUSIC_LEVEL1 = 2,
    MM_MUSIC_COUNT = 3
} MoleMusicIndex;

#define MOLE_MUSIC_SD_SECTORS 64
#define MOLE_MUSIC_STREAM_HIGH_WATER 48
#define MOLE_MUSIC_STREAM_BYTES_PER_FRAME 16

static const char mole_music_sd_filename[] PROGMEM = "MOLEMUSCDAT";

#endif
