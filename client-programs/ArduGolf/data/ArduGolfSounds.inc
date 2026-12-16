#ifndef ARDUGOLF_SOUNDS_INC
#define ARDUGOLF_SOUNDS_INC

/*
 * Compact, nonblocking Uzebox SFX patches.
 *
 * Patch commands are processed by the kernel at 60 Hz. ArduGolf renders at
 * 30 Hz, so the effects continue smoothly on frames where game logic is not
 * run. Only the basic commands 0..8 are used; tremolo, slides and patch loops
 * can therefore be compiled out of the sound engine.
 */

enum
{
    AG_PATCH_SHOT_BODY,
    AG_PATCH_SHOT_CLICK,
    AG_PATCH_IMPACT,
    AG_PATCH_OUT_OF_BOUNDS,
    AG_PATCH_HOLE,
    AG_PATCH_COUNT
};

/* Club/ball body: a brief low, falling triangle-like strike. */
static const char ag_patch_shot_body[] PROGMEM =
{
    0, PC_WAVE, 2,
    0, PC_ENV_VOL, (char)0xff,
    0, PC_ENV_SPEED, -36,
    0, PC_PITCH, 63,
    1, PC_NOTE_DOWN, 7,
    1, PC_NOTE_DOWN, 8,
    2, PC_NOTE_CUT, 0,
    0, PATCH_END
};

/* Club-face transient on the dedicated noise channel. */
static const char ag_patch_shot_click[] PROGMEM =
{
    0, PC_NOISE_PARAMS, 3,
    0, PC_ENV_VOL, (char)0xe0,
    0, PC_ENV_SPEED, -60,
    1, PC_NOISE_PARAMS, 1,
    2, PC_NOTE_CUT, 0,
    0, PATCH_END
};

/* Hard course-geometry collision. */
static const char ag_patch_impact[] PROGMEM =
{
    0, PC_NOISE_PARAMS, 6,
    0, PC_ENV_VOL, (char)0xb0,
    0, PC_ENV_SPEED, -72,
    1, PC_NOISE_PARAMS, 2,
    1, PC_NOTE_CUT, 0,
    0, PATCH_END
};

/* Three descending warning notes, approximately 300 ms total. */
static const char ag_patch_out_of_bounds[] PROGMEM =
{
    0, PC_WAVE, 4,
    0, PC_ENV_VOL, (char)0xe0,
    0, PC_ENV_SPEED, -10,
    0, PC_PITCH, 76,
    6, PC_PITCH, 64,
    6, PC_PITCH, 52,
    6, PC_NOTE_CUT, 0,
    0, PATCH_END
};

/* Rising cup confirmation, approximately 330 ms total. */
static const char ag_patch_hole[] PROGMEM =
{
    0, PC_WAVE, 2,
    0, PC_ENV_VOL, (char)0xf0,
    0, PC_ENV_SPEED, -7,
    0, PC_PITCH, 64,
    6, PC_PITCH, 76,
    6, PC_PITCH, 88,
    8, PC_NOTE_CUT, 0,
    0, PATCH_END
};

static const Patch ag_sound_patches[AG_PATCH_COUNT] PROGMEM =
{
    { 0, NULL, ag_patch_shot_body,     0, 0 },
    { 1, NULL, ag_patch_shot_click,    0, 0 },
    { 1, NULL, ag_patch_impact,        0, 0 },
    { 0, NULL, ag_patch_out_of_bounds, 0, 0 },
    { 0, NULL, ag_patch_hole,          0, 0 },
};

#endif
