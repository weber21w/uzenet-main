/* Created with Uzebox Patch Studio 0.0.1 */

/* Astrostack reserves the optional fifth mixer channel for one-shot SFX.
 * Point type-2 PCM patches at the existing 256-byte kernel wavetables instead
 * of embedding duplicate samples.  The command streams still provide pitch,
 * envelope, slide, and tremolo behavior. Every type-2 stream ends with
 * PC_NOTE_CUT before PATCH_END: the Uzebox engine's PATCH_END clears priority
 * and the command pointer, but deliberately leaves TRACK_FLAGS_PLAYING set.
 * The explicit cut therefore guarantees that channel 5 reaches zero volume and
 * does not retain a stale playing track after a one-shot finishes.
 */
#if SOUND_CHANNEL_5_ENABLE != 1
#error "Astrostack audio requires SOUND_CHANNEL_5_ENABLE=1"
#endif
extern u8 waves[];
#define AS_PCM_WAVE_BYTES 256u
#define AS_PCM_WAVE_PTR(index) ((const char *)(waves + ((u16)(index) * AS_PCM_WAVE_BYTES)))
const char patch00[] PROGMEM = {
  0, PC_WAVE, 5,
  0, PC_ENV_VOL, 57,
  0, PC_TREMOLO_RATE, 203,
  0, PC_TREMOLO_LEVEL, 158,
  3, PC_ENV_SPEED, -1,
  3, PC_ENV_SPEED, -2,
  3, PC_ENV_SPEED, -7,
  0, PATCH_END,
};
const char patch01[] PROGMEM = {
  0, PC_WAVE, 1,
  0, PC_ENV_VOL, 0,
  0, PC_ENV_SPEED, 11,
  0, PC_TREMOLO_RATE, 223,
  0, PC_TREMOLO_LEVEL, 170,
  5, PC_ENV_SPEED, -1,
  10, PC_ENV_SPEED, -4,
  0, PC_WAVE, 3,
  5, PC_ENV_SPEED, -8,
  0, PATCH_END,
};
const char patch02[] PROGMEM = {
  0, PC_WAVE, 3,
  0, PC_ENV_VOL, 87,
  0, PC_TREMOLO_RATE, 120,
  0, PC_TREMOLO_LEVEL, 99,
  1, PC_ENV_VOL, 87,
  4, PC_ENV_VOL, 89,
  0, PC_WAVE, 5,
  1, PC_TREMOLO_RATE, 140,
  2, PC_ENV_SPEED, -9,
  0, PC_ENV_SPEED, -10,
  1, PC_TREMOLO_RATE, 179,
  0, PATCH_END,
};
const char patch03[] PROGMEM = {
  0, PC_NOISE_PARAMS, 18,
  0, PC_ENV_VOL, 0,
  0, PC_ENV_SPEED, -4,
  1, PC_NOISE_PARAMS, 23,
  1, PC_NOISE_PARAMS, 18,
  1, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch04[] PROGMEM = {
  0, PC_NOISE_PARAMS, 2,
  0, PC_ENV_VOL, 0,
  0, PC_ENV_SPEED, -1,
  1, PC_NOISE_PARAMS, 1,
  1, PC_NOISE_PARAMS, 2,
  2, PC_NOISE_PARAMS, 1,
  5, PC_ENV_SPEED, -2,
  64, PATCH_END,
};
const char patch05[] PROGMEM = {
  0, PC_NOISE_PARAMS, 5,
  0, PC_ENV_VOL, 0,
  0, PC_ENV_SPEED, -8,
  2, PC_NOISE_PARAMS, 7,
  2, PC_NOISE_PARAMS, 3,
  1, PC_NOISE_PARAMS, 1,
  2, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch06[] PROGMEM = {
  0, PC_NOISE_PARAMS, 5,
  0, PC_ENV_VOL, 0,
  0, PC_ENV_SPEED, -8,
  2, PC_NOISE_PARAMS, 7,
  2, PC_NOISE_PARAMS, 3,
  1, PC_NOISE_PARAMS, 1,
  2, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch07[] PROGMEM = {
  0, PATCH_END,
};
const char patch08[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_NOTE_UP, 12,
  0, PC_ENV_VOL, 67,
  0, PC_TREMOLO_RATE, 203,
  0, PC_TREMOLO_LEVEL, 158,
  3, PC_ENV_SPEED, -1,
  3, PC_ENV_SPEED, -2,
  3, PC_ENV_SPEED, -7,
  3, PC_ENV_SPEED, -13,
  11, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch09[] PROGMEM = {
  0, PC_WAVE, 5,
  0, PC_ENV_VOL, 72,
  0, PC_ENV_SPEED, 8,
  1, PC_NOTE_HOLD, 0,
  0, PC_ENV_SPEED, -7,
  0, PATCH_END,
};
const char patch10[] PROGMEM = {
  0, PC_WAVE, 3,
  0, PC_ENV_VOL, 10,
  1, PC_ENV_SPEED, 7,
  0, PC_TREMOLO_RATE, 223,
  0, PC_TREMOLO_LEVEL, 170,
  7, PC_ENV_SPEED, -1,
  19, PC_ENV_SPEED, -4,
  0, PC_NOTE_HOLD, 0,
  3, PC_ENV_SPEED, -10,
  4, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch11[] PROGMEM = {
  0, PATCH_END,
};
const char patch12[] PROGMEM = {
  0, PC_NOISE_PARAMS, 18,
  0, PC_ENV_VOL, 46,
  0, PC_ENV_SPEED, -4,
  1, PC_NOISE_PARAMS, 23,
  1, PC_NOISE_PARAMS, 18,
  1, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch13[] PROGMEM = {
  0, PC_NOISE_PARAMS, 2,
  0, PC_ENV_VOL, 34,
  0, PC_ENV_SPEED, -1,
  1, PC_NOISE_PARAMS, 1,
  1, PC_NOISE_PARAMS, 2,
  2, PC_NOISE_PARAMS, 1,
  5, PC_ENV_SPEED, -2,
  64, PATCH_END,
};
const char patch14[] PROGMEM = {
  0, PC_NOISE_PARAMS, 5,
  0, PC_ENV_VOL, 32,
  0, PC_ENV_SPEED, -8,
  2, PC_NOISE_PARAMS, 7,
  2, PC_NOISE_PARAMS, 3,
  1, PC_NOISE_PARAMS, 1,
  2, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch15[] PROGMEM = {
  0, PC_NOISE_PARAMS, 1,
  0, PC_ENV_VOL, 144,
  0, PC_ENV_SPEED, -30,
  0, PATCH_END,
};
const char patch16[] PROGMEM = {
  0, PC_WAVE, 2,
  0, PC_ENV_VOL, 70,
  0, PC_TREMOLO_RATE, 180,
  0, PC_TREMOLO_LEVEL, 99,
  3, PC_ENV_SPEED, -1,
  3, PC_ENV_SPEED, -2,
  3, PC_ENV_SPEED, -7,
  3, PC_ENV_SPEED, -13,
  0, PATCH_END,
};
const char patch17[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_ENV_VOL, 62,
  0, PC_ENV_SPEED, 8,
  0, PC_ENV_SPEED, -7,
  0, PATCH_END,
};
const char patch18[] PROGMEM = {
  0, PC_WAVE, 3,
  0, PC_ENV_VOL, 27,
  3, PC_ENV_SPEED, -1,
  3, PC_ENV_SPEED, -2,
  3, PC_ENV_SPEED, -7,
  3, PC_ENV_SPEED, -13,
  11, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch19[] PROGMEM = {
  0, PATCH_END,
};
const char patch20[] PROGMEM = {
  0, PATCH_END,
};
const char patch21[] PROGMEM = {
  0, PATCH_END,
};
const char patch22[] PROGMEM = {
  0, PATCH_END,
};
const char patch23[] PROGMEM = {
  0, PATCH_END,
};
const char patch24[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_ENV_VOL, 67,
  0, PC_ENV_SPEED, -1,
  4, PC_ENV_SPEED, -2,
  7, PC_ENV_SPEED, -7,
  6, PC_ENV_SPEED, -13,
  11, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch25[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_TREMOLO_RATE, 223,
  0, PC_TREMOLO_LEVEL, 222,
  0, PC_ENV_VOL, 73,
  0, PC_ENV_SPEED, 3,
  2, PC_ENV_SPEED, -1,
  12, PC_ENV_SPEED, -2,
  0, PATCH_END,
};
const char patch26[] PROGMEM = {
  0, PC_WAVE, 4,
  0, PC_ENV_VOL, 50,
  0, PC_TREMOLO_RATE, 244,
  0, PC_TREMOLO_LEVEL, 170,
  0, PC_ENV_SPEED, -1,
  12, PC_ENV_SPEED, -2,
  8, PC_ENV_SPEED, -3,
  4, PC_ENV_SPEED, -4,
  0, PATCH_END,
};
const char patch27[] PROGMEM = {
  0, PC_NOISE_PARAMS, 18,
  0, PC_ENV_VOL, 46,
  0, PC_ENV_SPEED, -4,
  1, PC_NOISE_PARAMS, 23,
  1, PC_NOISE_PARAMS, 18,
  1, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch28[] PROGMEM = {
  0, PC_NOISE_PARAMS, 2,
  0, PC_ENV_VOL, 34,
  0, PC_ENV_SPEED, -1,
  1, PC_NOISE_PARAMS, 1,
  1, PC_NOISE_PARAMS, 2,
  2, PC_NOISE_PARAMS, 1,
  5, PC_ENV_SPEED, -2,
  64, PATCH_END,
};
const char patch29[] PROGMEM = {
  0, PC_NOISE_PARAMS, 1,
  0, PC_ENV_VOL, 34,
  0, PC_ENV_SPEED, -1,
  1, PC_NOISE_PARAMS, 1,
  1, PC_NOISE_PARAMS, 2,
  2, PC_NOISE_PARAMS, 1,
  5, PC_ENV_SPEED, -2,
  64, PATCH_END,
};
const char patch30[] PROGMEM = {
  0, PC_NOISE_PARAMS, 5,
  0, PC_ENV_VOL, 32,
  0, PC_ENV_SPEED, -8,
  2, PC_NOISE_PARAMS, 7,
  2, PC_NOISE_PARAMS, 3,
  1, PC_NOISE_PARAMS, 1,
  2, PC_ENV_SPEED, -12,
  0, PATCH_END,
};
const char patch31[] PROGMEM = {
  0, PATCH_END,
};
/* Contiguous scoring ladder.  Patch N maps directly to score/chain N-31
 * for patches 32-40. Patch 41 is the clamped 10+ cue. All ten use the same
 * bright channel-5 wavetable so only pitch contour and envelope change.
 */
const char patch32[] PROGMEM = { /* score 1 */
  0, PC_ENV_VOL, 48,
  0, PC_PITCH, 67,
  2, PC_PITCH, 72,
  2, PC_PITCH, 79,
  0, PC_ENV_SPEED, -8,
  3, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch33[] PROGMEM = { /* score 2 */
  0, PC_ENV_VOL, 50,
  0, PC_PITCH, 69,
  0, PC_TREMOLO_LEVEL, 120,
  0, PC_TREMOLO_RATE, 80,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_DOWN, 2,
  0, PC_ENV_SPEED, -6,
  3, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch34[] PROGMEM = { /* score 3 */
  0, PC_ENV_VOL, 54,
  0, PC_PITCH, 72,
  0, PC_TREMOLO_LEVEL, 136,
  0, PC_TREMOLO_RATE, 88,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_DOWN, 3,
  0, PC_ENV_SPEED, -5,
  5, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch35[] PROGMEM = { /* score 4 */
  0, PC_ENV_VOL, 57,
  0, PC_PITCH, 75,
  0, PC_TREMOLO_LEVEL, 144,
  0, PC_TREMOLO_RATE, 96,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_DOWN, 3,
  0, PC_ENV_SPEED, -5,
  5, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch36[] PROGMEM = { /* score 5 */
  0, PC_ENV_VOL, 60,
  0, PC_PITCH, 78,
  0, PC_TREMOLO_LEVEL, 152,
  0, PC_TREMOLO_RATE, 104,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_DOWN, 2,
  2, PC_NOTE_UP, 5,
  0, PC_ENV_SPEED, -5,
  5, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch37[] PROGMEM = { /* score 6 */
  0, PC_ENV_VOL, 62,
  0, PC_PITCH, 80,
  0, PC_TREMOLO_LEVEL, 160,
  0, PC_TREMOLO_RATE, 112,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_DOWN, 4,
  0, PC_ENV_SPEED, -4,
  6, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch38[] PROGMEM = { /* score 7 */
  0, PC_ENV_VOL, 64,
  0, PC_PITCH, 82,
  0, PC_TREMOLO_LEVEL, 168,
  0, PC_TREMOLO_RATE, 120,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 4,
  0, PC_ENV_SPEED, -4,
  7, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch39[] PROGMEM = { /* score 8 */
  0, PC_ENV_VOL, 66,
  0, PC_PITCH, 84,
  0, PC_TREMOLO_LEVEL, 176,
  0, PC_TREMOLO_RATE, 128,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 4,
  2, PC_NOTE_DOWN, 3,
  0, PC_ENV_SPEED, -4,
  7, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch40[] PROGMEM = { /* score 9 */
  0, PC_ENV_VOL, 68,
  0, PC_PITCH, 86,
  0, PC_TREMOLO_LEVEL, 184,
  0, PC_TREMOLO_RATE, 136,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 4,
  2, PC_NOTE_UP, 3,
  0, PC_ENV_SPEED, -4,
  8, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch41[] PROGMEM = { /* score 10+ */
  0, PC_ENV_VOL, 72,
  0, PC_PITCH, 88,
  0, PC_TREMOLO_LEVEL, 200,
  0, PC_TREMOLO_RATE, 144,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 7,
  2, PC_NOTE_UP, 5,
  2, PC_NOTE_UP, 4,
  2, PC_NOTE_UP, 3,
  2, PC_NOTE_DOWN, 2,
  2, PC_NOTE_UP, 5,
  0, PC_ENV_SPEED, -3,
  10, PC_NOTE_CUT, 0,
  0, PATCH_END,
};

/* Non-scoring semantic cues follow the contiguous score block. */
const char patch42[] PROGMEM = { /* movement/menu click: 3 frames */
  0, PC_ENV_VOL, 62,
  0, PC_PITCH, 66,
  1, PC_PITCH, 72,
  0, PC_ENV_SPEED, -20,
  2, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch43[] PROGMEM = { /* GO */
  0, PC_ENV_VOL, 36,
  0, PC_PITCH, 34,
  2, PC_PITCH, 39,
  1, PC_PITCH, 53,
  2, PC_PITCH, 59,
  3, PC_PITCH, 66,
  0, PC_ENV_SPEED, -3,
  4, PC_PITCH, 74,
  2, PC_PITCH, 79,
  0, PC_ENV_SPEED, -13,
  1, PC_PITCH, 80,
  0, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch44[] PROGMEM = { /* hard drop */
  0, PC_ENV_VOL, 74,
  0, PC_PITCH, 69,
  1, PC_PITCH, 62,
  2, PC_PITCH, 58,
  0, PC_ENV_SPEED, -9,
  1, PC_PITCH, 55,
  3, PC_PITCH, 47,
  0, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch45[] PROGMEM = { /* loss */
  0, PC_PITCH, 40,
  0, PC_ENV_VOL, 190,
  0, PC_SLIDE_SPEED, 224,
  0, PC_SLIDE, -30,
  15, PC_ENV_SPEED, -1,
  180, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch46[] PROGMEM = { /* bomb */
  0, PC_ENV_VOL, 0,
  0, PC_PITCH, 39,
  1, PC_ENV_VOL, 80,
  0, PC_SLIDE_SPEED, 224,
  0, PC_SLIDE, -30,
  0, PC_ENV_SPEED, -1,
  180, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch47[] PROGMEM = { /* reject */
  0, PC_ENV_VOL, 0,
  0, PC_ENV_SPEED, 11,
  0, PC_TREMOLO_RATE, 223,
  0, PC_TREMOLO_LEVEL, 170,
  5, PC_ENV_SPEED, -1,
  10, PC_ENV_SPEED, -4,
  5, PC_ENV_SPEED, -8,
  0, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch48[] PROGMEM = { /* rotate: 6 frames */
  0, PC_ENV_VOL, 65,
  0, PC_PITCH, 64,
  2, PC_PITCH, 71,
  2, PC_PITCH, 76,
  0, PC_ENV_SPEED, -12,
  2, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch49[] PROGMEM = { /* select/confirm: 6 frames */
  0, PC_ENV_VOL, 36,
  0, PC_PITCH, 53,
  2, PC_PITCH, 59,
  2, PC_PITCH, 66,
  0, PC_ENV_SPEED, -12,
  2, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch50[] PROGMEM = { /* ready: 8 frames */
  0, PC_ENV_VOL, 36,
  0, PC_PITCH, 39,
  2, PC_PITCH, 53,
  2, PC_PITCH, 59,
  0, PC_ENV_SPEED, -8,
  4, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch51[] PROGMEM = { /* countdown tick: 7 frames */
  0, PC_ENV_VOL, 36,
  0, PC_PITCH, 66,
  1, PC_PITCH, 59,
  1, PC_PITCH, 53,
  0, PC_ENV_SPEED, -10,
  5, PC_NOTE_CUT, 0,
  0, PATCH_END,
};
const char patch52[] PROGMEM = { /* piece lock: 4 frames */
  0, PC_ENV_VOL, 74,
  0, PC_PITCH, 69,
  1, PC_PITCH, 62,
  0, PC_ENV_SPEED, -20,
  3, PC_NOTE_CUT, 0,
  0, PATCH_END,
};

const struct PatchStruct patches[] PROGMEM = {
  {0, NULL, patch00, 0, 0},
  {0, NULL, patch01, 0, 0},
  {0, NULL, patch02, 0, 0},
  {1, NULL, patch03, 0, 0},
  {1, NULL, patch04, 0, 0},
  {1, NULL, patch05, 0, 0},
  {1, NULL, patch06, 0, 0},
  {1, NULL, patch07, 0, 0},
  {0, NULL, patch08, 0, 0},
  {0, NULL, patch09, 0, 0},
  {0, NULL, patch10, 0, 0},
  {0, NULL, patch11, 0, 0},
  {1, NULL, patch12, 0, 0},
  {1, NULL, patch13, 0, 0},
  {1, NULL, patch14, 0, 0},
  {1, NULL, patch15, 0, 0},
  {0, NULL, patch16, 0, 0},
  {0, NULL, patch17, 0, 0},
  {0, NULL, patch18, 0, 0},
  {0, NULL, patch19, 0, 0},
  {1, NULL, patch20, 0, 0},
  {1, NULL, patch21, 0, 0},
  {1, NULL, patch22, 0, 0},
  {1, NULL, patch23, 0, 0},
  {0, NULL, patch24, 0, 0},
  {0, NULL, patch25, 0, 0},
  {0, NULL, patch26, 0, 0},
  {0, NULL, patch27, 0, 0},
  {1, NULL, patch28, 0, 0},
  {1, NULL, patch29, 0, 0},
  {1, NULL, patch30, 0, 0},
  {1, NULL, patch31, 0, 0},
  {2, AS_PCM_WAVE_PTR(4), patch32, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch33, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch34, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch35, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch36, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch37, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch38, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch39, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch40, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch41, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch42, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(0), patch43, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(0), patch44, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(0), patch45, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(3), patch46, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(1), patch47, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(4), patch48, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(0), patch49, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(0), patch50, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(0), patch51, 0, AS_PCM_WAVE_BYTES},
  {2, AS_PCM_WAVE_PTR(0), patch52, 0, AS_PCM_WAVE_BYTES},
};
