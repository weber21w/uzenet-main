#pragma once
#include <stdint.h>

enum {
    GW_SFX_NONE = 0,
    GW_SFX_CLICK,
    GW_SFX_JUMP,
    GW_SFX_FIRE_ROCKET,
    GW_SFX_FIRE_GUN,
    GW_SFX_BOUNCE,
    GW_SFX_EXPLODE_SM,
    GW_SFX_EXPLODE_BIG,
    GW_SFX_SPLASH,
    GW_SFX_HURT,
    GW_SFX_BEEP,
    GW_SFX_BELL,
    GW_SFX_JET,
    GW_SFX_DRILL,
    GW_SFX_CRATE,
    GW_SFX_WIN
};

void gw_audio_init(void);
void gw_audio_play(uint8_t sfx_id);
void gw_audio_mute_toggle(void);
uint8_t gw_audio_is_muted(void);
