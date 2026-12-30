#include <avr/pgmspace.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <uzebox.h>
#include "UzeDukeSounds.h"

#if DOOM_ENABLE_SFX
/* Tiny procedural command streams. Wave 3 is the stock noise waveform used for
 * impact/noise effects; the other stock waves give weapon/pickup events a
 * different tonal identity without PCM data or a fifth mixer channel. */
static const char sfx_ssg[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-10, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x50, 1,PC_PITCH,0x3d, 2,PC_PITCH,0x31,
    2,PC_PITCH,0x2d, 2,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_chaingun[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-12, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x48, 1,PC_PITCH,0x35, 1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_rocket[] PROGMEM={
    0,PC_WAVE,2, 0,PC_ENV_SPEED,-10, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x43, 1,PC_PITCH,0x3e, 2,PC_PITCH,0x38,
    2,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_explode[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-8, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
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
    0,PC_WAVE,0, 0,PC_ENV_SPEED,-10, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x40, 1,PC_PITCH,0x48, 1,PC_PITCH,0x50,
    2,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_mover[] PROGMEM={
    0,PC_WAVE,2, 0,PC_ENV_SPEED,-12, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x34, 2,PC_PITCH,0x31, 2,PC_PITCH,0x2e,
    1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_hurt[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-10, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x4e, 1,PC_PITCH,0x3b, 2,PC_PITCH,0x32,
    1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_death[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-8, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0xa0,
    0,PC_PITCH,0x50, 1,PC_PITCH,0x48, 1,PC_PITCH,0x40,
    2,PC_PITCH,0x37, 2,PC_PITCH,0x30, 3,PC_NOTE_CUT,0, 0,PATCH_END
};

static const char sfx_ui[] PROGMEM={
    0,PC_WAVE,0, 0,PC_ENV_SPEED,-14, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x90,
    0,PC_PITCH,0x52, 1,PC_PITCH,0x5c, 1,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_jet[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-7, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x78,
    0,PC_PITCH,0x30, 2,PC_PITCH,0x2c, 2,PC_PITCH,0x31,
    2,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char sfx_dry[] PROGMEM={
    0,PC_WAVE,3, 0,PC_ENV_SPEED,-16, 0,PC_ENV_VOL,0, 1,PC_ENV_VOL,0x78,
    0,PC_PITCH,0x65, 1,PC_NOTE_CUT,0, 0,PATCH_END
};

static const struct PatchStruct DoomSfxPatches[DOOM_SFX_COUNT] PROGMEM={
    {0,NULL,sfx_ssg,0,0},
    {0,NULL,sfx_chaingun,0,0},
    {0,NULL,sfx_rocket,0,0},
    {0,NULL,sfx_explode,0,0},
    {0,NULL,sfx_plasma,0,0},
    {0,NULL,sfx_plasma_hit,0,0},
    {0,NULL,sfx_pickup,0,0},
    {0,NULL,sfx_mover,0,0},
    {0,NULL,sfx_hurt,0,0},
    {0,NULL,sfx_death,0,0},
    {0,NULL,sfx_ui,0,0},
    {0,NULL,sfx_jet,0,0},
    {0,NULL,sfx_dry,0,0}
};

void DoomSound_Init(void)
{
    InitMusicPlayer(DoomSfxPatches);
    SetMasterVolume(0xff);
}

void DoomSound_Play(uint8_t id,uint8_t volume)
{
    if(id<DOOM_SFX_COUNT && volume) TriggerFx(id,volume,true);
}
#endif
