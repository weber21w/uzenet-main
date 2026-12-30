#pragma once
#include "TennisTypes.h"

typedef enum {
    TENNIS_PLAYER_MATS = 0,
    TENNIS_PLAYER_IVAN = 1,
    TENNIS_PLAYER_PETE = 2,
    TENNIS_PLAYER_COUNT = 3
} TennisPlayerId;

#define TENNIS_PROFILE_PREFERS_VOLLEY 0x01
#define TENNIS_PROFILE_ANTICIPATES    0x02

/* Compact PROGMEM translation of the Free Tennis 0.4.8 player constants. */
s16 TennisProfile_MaxShotHeightQ3(u8 profile);
s16 TennisProfile_MinSmashHeightQ3(u8 profile);
s16 TennisProfile_MaxSmashHeightQ3(u8 profile);
s16 TennisProfile_TopSpin(u8 profile);
s16 TennisProfile_BackSpin(u8 profile);
/* Exact Free Tennis source shot-power values.  Incoming longitudinal ball
 * speed contributes 0.3x to available racket power. */
u16 TennisProfile_MaxShotPowerCMS(u8 profile);
u8 TennisProfile_ExploitPowerQ8(u8 profile);
u8 TennisProfile_Flags(u8 profile);
u8 TennisProfile_Next(u8 profile);

/* Movement/fatigue values translated from Free Tennis 0.4.8. */
s16 TennisProfile_FreeRunStepQ3(u8 p,u8 attacking);
u16 TennisProfile_FatigueDivisorQ8(u8 p,u16 point_distance_cm);
