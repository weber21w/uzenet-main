#include <avr/pgmspace.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <uzebox.h>
#include "DoomSounds.h"

#if DOOM_ENABLE_SFX
/* Tiny procedural command streams. Wave 3 is the stock noise-like waveform used
 * for impact/noise effects; the other stock waves give events different tonal
 * identities without PCM data or a fifth mixer channel. Keeping these tiny
 * PatchStructs in flash avoids adding an SPI fetch path to the per-frame sound
 * engine. These also supply offline ADPCM fallback samples. */
static const char sfx_ssg[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-10, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x60,
    0,PC_PITCH,0x50, 1,PC_PITCH,0x3d, 2,PC_PITCH,0x31,
    2,PC_PITCH,0x2d, 2,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_ssg_open[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-14, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x38,
    0,PC_PITCH,0x35, 1,PC_PITCH,0x2f, 1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_ssg_load[] PROGMEM={
    0,PC_WAVE,0, 0,PC_ENV_SPEED,-14, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x68,
    0,PC_PITCH,0x48, 1,PC_PITCH,0x4e, 1,PC_PITCH,0x48, 1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_ssg_close[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-14, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x3c,
    0,PC_PITCH,0x31, 1,PC_PITCH,0x3c, 1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_chaingun[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-12, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x50,
    0,PC_PITCH,0x48, 1,PC_PITCH,0x35, 1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_rocket[] PROGMEM={
    0,PC_WAVE,2, 0,PC_ENV_SPEED,-10, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x43, 1,PC_PITCH,0x3e, 2,PC_PITCH,0x38,
    2,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_explode[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-8, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x50,
    0,PC_PITCH,0x42, 1,PC_PITCH,0x37, 2,PC_PITCH,0x31,
    2,PC_PITCH,0x2c, 3,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_plasma[] PROGMEM={
    0,PC_WAVE,1, 0,PC_ENV_SPEED,-12, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x5a, 1,PC_PITCH,0x54, 1,PC_PITCH,0x50,
    1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_plasma_hit[] PROGMEM={
    0,PC_WAVE,1, 0,PC_ENV_SPEED,-12, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x4a, 1,PC_PITCH,0x58, 1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_pickup[] PROGMEM={
    /* Brief descending item chirp, below the weapon's noisy latch click. */
    0,PC_WAVE,2, 0,PC_ENV_SPEED,-16, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x64,
    0,PC_PITCH,0x3c, 1,PC_PITCH,0x34, 1,PC_PITCH,0x30,
    2,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_mover[] PROGMEM={
    0,PC_WAVE,2, 0,PC_ENV_SPEED,-12, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x34, 2,PC_PITCH,0x31, 2,PC_PITCH,0x2e,
    1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_hurt[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-10, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x50,
    0,PC_PITCH,0x4e, 1,PC_PITCH,0x3b, 2,PC_PITCH,0x32,
    1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_death[] PROGMEM={
    /* Short voiced "aagh/ugh": rough harmonic attack, then a lower,
     * softer distorted-sine tail.
     * Same 32-byte patch footprint; no PCM or additional mixer voice. */
    0,PC_WAVE,7, 0,PC_ENV_SPEED,-5, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x78,
    0,PC_PITCH,0x36, 3,PC_PITCH,0x32, 4,PC_WAVE,6,
    0,PC_PITCH,0x2f, 6,PC_PITCH,0x2b, 8,PC_NOTE_CUT,0, 0,PATCH_END
};

/* Four generic music timbres follow the 13 gameplay SFX IDs. The MUS->STREAM
 * converter emits Program Changes to 13..15 for the three melodic channels and
 * note/patch 16 for channel 3 (Uzebox noise). Short command streams keep patch
 * overhead tiny while the actual score bytes remain external. */
#define DOOM_PATCH_COUNT DOOM_SFX_COUNT

static const struct PatchStruct DoomPatches[DOOM_PATCH_COUNT] PROGMEM={
    {0,NULL,sfx_ssg,0,0},
    {0,NULL,sfx_ssg_open,0,0},
    {0,NULL,sfx_ssg_load,0,0},
    {0,NULL,sfx_ssg_close,0,0},
    {0,NULL,sfx_chaingun,0,0},
    {0,NULL,sfx_rocket,0,0},
    {0,NULL,sfx_explode,0,0},
    {0,NULL,sfx_plasma,0,0},
    {0,NULL,sfx_plasma_hit,0,0},
    {0,NULL,sfx_pickup,0,0},
    {0,NULL,sfx_mover,0,0},
    {0,NULL,sfx_hurt,0,0},
    {0,NULL,sfx_death,0,0}
};

void DoomSound_Init(void)
{
    InitMusicPlayer(DoomPatches);
}

#if DOOM_ENABLE_SFX
void DoomSound_Play(uint8_t id,uint8_t volume)
{
    TriggerFx(id,volume,true);
}
#endif
#endif
