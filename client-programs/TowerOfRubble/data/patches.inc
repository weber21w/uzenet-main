/*
 * Patch allocation
 *
 *   0..5   level music (three wave, three noise)
 *   6..10  title music (one wave, four noise)
 *   11..12 menu sound effects
 *   13..   gameplay/legacy sound effects
 *
 * MIDI program changes select wave patches directly.  Channel 3 is the
 * percussion voice, where note numbers select noise patch IDs.
 */
#define TOR_PATCH_LEVEL_WAVE_0      0
#define TOR_PATCH_LEVEL_WAVE_1      1
#define TOR_PATCH_LEVEL_WAVE_2      2
#define TOR_PATCH_LEVEL_NOISE_0     3
#define TOR_PATCH_LEVEL_NOISE_1     4
#define TOR_PATCH_LEVEL_NOISE_2     5
#define TOR_PATCH_TITLE_WAVE        6
#define TOR_PATCH_TITLE_NOISE_0     7
#define TOR_PATCH_TITLE_NOISE_1     8
#define TOR_PATCH_TITLE_NOISE_2     9
#define TOR_PATCH_TITLE_NOISE_3    10
#define TOR_PATCH_MENU_MOVE        11
#define TOR_PATCH_MENU_ADJUST      12
#define TOR_PATCH_GAMEPLAY_FIRST   13

/* Level music: three sustained wave voices. */
const char patch00[] PROGMEM = {
  0, PC_WAVE, 5,//3
  0, PC_TREMOLO_RATE, 92,
  0, PC_TREMOLO_LEVEL, 140,
  0, PC_ENV_SPEED, -2,
  0, PC_ENV_VOL, 120,
  180, PATCH_END,
};

const char patch01[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_TREMOLO_RATE, 156,
  0, PC_TREMOLO_LEVEL, 160,
  0, PC_ENV_SPEED, -1,
  0, PC_ENV_VOL, 150,
  180, PATCH_END,
};

const char patch02[] PROGMEM = {
  0, PC_WAVE, 4,//2
  0, PC_TREMOLO_RATE, 171,
  0, PC_TREMOLO_LEVEL, 90,
  0, PC_ENV_SPEED, -8,
  0, PC_ENV_VOL, 210,
  2, PC_WAVE, 0,
  180, PATCH_END,
};

/* Level music: three percussion/noise voices. */
const char patch03[] PROGMEM = {
  0, PC_NOISE_PARAMS, 22,
  0, PC_ENV_VOL, 55,
  0, PC_ENV_SPEED, 15,
  1, PC_ENV_SPEED, -15,
  1, PC_ENV_SPEED, -8,
  3, PC_NOTE_CUT, 0,
  0, PATCH_END,
};

const char patch04[] PROGMEM = {
  0, PC_NOISE_PARAMS, 12,
  0, PC_ENV_VOL, 35,
  0, PC_ENV_SPEED, 10,
  1, PC_ENV_SPEED, -20,
  1, PC_ENV_SPEED, -8,
  1, PC_ENV_SPEED, -4,
  5, PC_NOTE_CUT, 0,
  0, PATCH_END,
};

const char patch05[] PROGMEM = {
  0, PC_NOISE_PARAMS, 1,
  0, PC_ENV_VOL, 0x90,
  0, PC_ENV_SPEED, -30,
  8, PC_NOTE_CUT, 0,
  0, PATCH_END,
};

/*
 * Title music.  Melody notes are 240 frames apart, so this patch owns the
 * complete interval instead of borrowing one of the level voices.
 */
const char patch06[] PROGMEM = {
  0, PC_WAVE, 3,
  0, PC_ENV_VOL, 160,
  0, PC_TREMOLO_RATE, 92,
  0, PC_TREMOLO_LEVEL, 140,
  30, PC_ENV_SPEED, -1,
  240, PATCH_END,
};

/* Dedicated title percussion IDs 7..10. */
const char patch07[] PROGMEM = {
  0, PC_NOISE_PARAMS, 11,
  0, PC_ENV_VOL, 35,
  0, PC_ENV_SPEED, 1,
  20,PC_ENV_SPEED, 0,
 // 0, PC_ENV_SPEED, 15,
 // 1, PC_ENV_SPEED, -15,
 // 1, PC_ENV_SPEED, -8,
 // 3, PC_NOTE_CUT, 0,
  0, PC_ENV_SPEED, -1,
100,PC_ENV_SPEED,-3,
  120, PATCH_END,
};

const char patch08[] PROGMEM = {
  0, PC_NOISE_PARAMS, 7,
  0, PC_ENV_VOL, 35,
  0, PC_ENV_SPEED, 1,
  20,PC_ENV_SPEED, 0,
 // 0, PC_ENV_SPEED, 15,
 // 1, PC_ENV_SPEED, -15,
 // 1, PC_ENV_SPEED, -8,
 // 3, PC_NOTE_CUT, 0,
  0, PC_ENV_SPEED, -1,
100,PC_ENV_SPEED,-3,
  120, PATCH_END,
};

const char patch09[] PROGMEM = {
  0, PC_NOISE_PARAMS, 5,
  0, PC_ENV_VOL, 35,
  0, PC_ENV_SPEED, 1,
  20,PC_ENV_SPEED, 0,
 // 0, PC_ENV_SPEED, 15,
 // 1, PC_ENV_SPEED, -15,
 // 1, PC_ENV_SPEED, -8,
 // 3, PC_NOTE_CUT, 0,
  0, PC_ENV_SPEED, -1,
100,PC_ENV_SPEED,-3,
  120, PATCH_END,
};

const char patch10[] PROGMEM = {
  0, PC_NOISE_PARAMS, 3,
  0, PC_ENV_VOL, 35,
  0, PC_ENV_SPEED, 1,
  20,PC_ENV_SPEED, 0,
 // 0, PC_ENV_SPEED, 15,
 // 1, PC_ENV_SPEED, -15,
 // 1, PC_ENV_SPEED, -8,
 // 3, PC_NOTE_CUT, 0,
  0, PC_ENV_SPEED, -1,
100,PC_ENV_SPEED,-3,
  120, PATCH_END,
};

/* Short menu blips, kept clear of every music patch. */
const char patch11[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_ENV_VOL, 128,
  0, PC_ENV_SPEED, -30,
  0, PC_PITCH, 81,
  6, PC_ENV_VOL, 128,
  0, PC_PITCH, 85,
  0, PATCH_END,
};

const char patch12[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_ENV_VOL, 80,
  0, PC_ENV_SPEED, -7,
  0, PC_TREMOLO_RATE, 121,
  0, PC_TREMOLO_LEVEL, 190, 
  0, PC_PITCH, 78,
  4, PC_PITCH, 90,
  4, PC_PITCH, 78,
  4, PC_PITCH, 90,
//  4, PC_PITCH, 78,
//  1, PC_ENV_SPEED, -30,
//  3, PC_PITCH, 90,
  10, PATCH_END,
};

/* Gameplay/legacy SFX, shifted intact beyond the music and menu ranges. */
const char patch13[] PROGMEM = {
  0, PC_WAVE, 2,
  0, PC_TREMOLO_LEVEL, 99,
  0, PC_TREMOLO_RATE, 128,
  1, PC_PITCH, 81,
  1, PC_PITCH, 82,
  1, PC_PITCH, 83,
  1, PC_PITCH, 84,
  1, PC_PITCH, 85,
  0, PC_ENV_SPEED, -44,
  1, PC_ENV_SPEED, 44,
  0, PC_ENV_SPEED, 0,
  1, PC_PITCH, 77,
  1, PC_PITCH, 78,
  2, PC_PITCH, 79,
  1, PC_PITCH, 80,
  2, PC_PITCH, 76,
  1, PC_PITCH, 77,
  2, PC_PITCH, 78,
  1, PC_PITCH, 79,
  2, PC_PITCH, 75,
  1, PC_PITCH, 76,
  2, PC_PITCH, 77,
  1, PC_PITCH, 78,
  2, PC_PITCH, 74,
  1, PC_PITCH, 75,
  2, PC_PITCH, 76,
  3, PC_PITCH, 73,
  1, PC_PITCH, 74,
  2, PC_PITCH, 75,
  3, PC_PITCH, 72,
  1, PC_PITCH, 73,
  2, PC_PITCH, 74,
  3, PC_PITCH, 71,
  2, PC_PITCH, 72,
  2, PC_PITCH, 73,
  2, PC_PITCH, 70,
  1, PC_PITCH, 71,
  3, PC_PITCH, 72,
  2, PC_PITCH, 69,
  2, PC_PITCH, 70,
  2, PC_PITCH, 71,
  2, PC_PITCH, 68,
  2, PC_PITCH, 69,
  2, PC_PITCH, 70,
  2, PC_PITCH, 67,
  0, PC_TREMOLO_LEVEL, 111,
  0, PC_TREMOLO_RATE, 99,
  2, PC_PITCH, 68,
  2, PC_PITCH, 69,
  2, PC_PITCH, 67,
  3, PC_PITCH, 68,
  3, PC_PITCH, 66,
  1, PC_PITCH, 67,
  2, PC_PITCH, 68,
  0, PC_ENV_SPEED, -22,
  0, PATCH_END,
};

const char patch14[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_PITCH, 78,
  4, PC_PITCH, 90,
  4, PC_PITCH, 78,
  4, PC_PITCH, 90,
  4, PC_PITCH, 78,
  1, PC_ENV_SPEED, -30,
  3, PC_PITCH, 90,
  0, PATCH_END,
};

const char patch15[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_ENV_SPEED, 2,
  0, PC_TREMOLO_RATE, 199,
  0, PC_TREMOLO_LEVEL, 160,
  0, PC_PITCH, 93,
  2, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  9, PC_NOTE_DOWN, 1,
  0, PC_ENV_SPEED, -4,
  6, PC_NOTE_DOWN, 1,
  7, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  6, PC_NOTE_DOWN, 1,
  9, PC_NOTE_DOWN, 1,
  2, PC_NOTE_DOWN, 1,
  0, PATCH_END,
};

const char patch16[] PROGMEM = {
  0, PC_WAVE, 3,
  0, PC_ENV_SPEED, 20,
  0, PC_TREMOLO_RATE, 222,
  0, PC_TREMOLO_LEVEL, 90,
  0, PC_PITCH, 45,
  1, PC_NOTE_DOWN, 2,
  1, PC_NOTE_DOWN, 2,
  1, PC_NOTE_DOWN, 2,
  0, PC_TREMOLO_RATE, 99,
  0, PC_TREMOLO_LEVEL, 160,
  0, PC_ENV_SPEED, 0,
  1, PC_NOTE_DOWN, 2,
  1, PC_NOTE_DOWN, 2,
  1, PC_ENV_SPEED, -30,
  0, PC_NOTE_DOWN, 2,
  0, PATCH_END,
};

/* Patch 17 is byte-identical to patch 11; retain its ID without duplication. */
#define patch17 patch11

const char patch18[] PROGMEM = {
  0, PC_ENV_SPEED, -24,
  0, PC_NOISE_PARAMS, 1,
  1, PC_NOISE_PARAMS, 3,
  1, PC_NOISE_PARAMS, 6,
  0, PC_ENV_SPEED, -33,
  1, PC_NOISE_PARAMS, 5,
  2, PATCH_END,
};

const char patch19[] PROGMEM = {
  0, PC_WAVE, 2,
  0, PC_ENV_SPEED, -8,
  0, PC_PITCH, 54,
  2, PC_PITCH, 56,
  2, PC_PITCH, 53,
  2, PC_PITCH, 55,
  2, PC_PITCH, 52,
  2, PC_PITCH, 56,
  1, PC_PITCH, 58,
  3, PC_PITCH, 54,
  0, PATCH_END,
};

const char patch20[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_ENV_SPEED, -8,
  0, PC_PITCH, 54,
  2, PC_PITCH, 56,
  2, PC_PITCH, 53,
  2, PC_PITCH, 55,
  2, PC_PITCH, 52,
  2, PC_PITCH, 56,
  1, PC_PITCH, 58,
  3, PC_PITCH, 54,
  1, PC_ENV_SPEED, -20,
  3, PATCH_END,
};

const struct PatchStruct patches[] PROGMEM = {
  {0, NULL, patch00, 0, 0},
  {0, NULL, patch01, 0, 0},
  {0, NULL, patch02, 0, 0},
  {1, NULL, patch03, 0, 0},
  {1, NULL, patch04, 0, 0},
  {1, NULL, patch05, 0, 0},
  {0, NULL, patch06, 0, 0},
  {1, NULL, patch07, 0, 0},
  {1, NULL, patch08, 0, 0},
  {1, NULL, patch09, 0, 0},
  {1, NULL, patch10, 0, 0},
  {0, NULL, patch11, 0, 0},
  {0, NULL, patch12, 0, 0},
  {0, NULL, patch13, 0, 0},
  {0, NULL, patch14, 0, 0},
  {0, NULL, patch15, 0, 0},
  {0, NULL, patch16, 0, 0},
  {0, NULL, patch17, 0, 0},
  {1, NULL, patch18, 0, 0},
  {0, NULL, patch19, 0, 0},
  {0, NULL, patch20, 0, 0},
};
