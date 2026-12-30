#include <avr/pgmspace.h>
#include "TennisProfiles.h"

/* Source values represented here:
 *               Mats   Ivan   Pete
 * free run      592    587    582 cm/s
 * max shot ht   180    200    200 cm
 * smash min     250    290    290 cm
 * smash max     300    350    350 cm
 * topspin       720    700    500
 * backspin     -405   -405   -250
 * max power    2040   2650   2550 cm/s
 * Pete prefers volleys and anticipates ground strokes.
 * incoming-power exploitation 0.30 for all three players.
 */
typedef struct {
    u8 run_q3;
    u16 max_shot_q3;
    u16 min_smash_q3;
    u16 max_smash_q3;
    s16 topspin;
    s16 backspin;
    u16 max_power_cms;
    u8 exploit_q8;
    u8 flags;
} PlayerProfileData;

static const PlayerProfileData profiles[TENNIS_PLAYER_COUNT] PROGMEM = {
    {79, 1440, 2000, 2400, 720, -405, 2040, 77, 0},
    {78, 1600, 2320, 2800, 700, -405, 2650, 77, 0},
    {78, 1600, 2320, 2800, 500, -250, 2550, 77,
        TENNIS_PROFILE_PREFERS_VOLLEY|TENNIS_PROFILE_ANTICIPATES}
};

static u8 clampProfile(u8 p){ return p<TENNIS_PLAYER_COUNT?p:0; }
static const PlayerProfileData *pp(u8 p){ return &profiles[clampProfile(p)]; }

s16 TennisProfile_FreeRunStepQ3(u8 p,u8 attacking){
    /* The desktop source gives all three players 420 cm/s while attacking
     * under the net; baseline free-run speed is profile-specific. */
    if(attacking) return FT_VEL_FROM_CMS(420);
    return pgm_read_byte(&pp(p)->run_q3);
}

u16 TennisProfile_FatigueDivisorQ8(u8 p,u16 distance_cm){
    /* Source fatigueStep values: Mats .00010, Ivan .00015, Pete .00020.
     * divisor = 1 + step*distance.  Q8 avoids float and is clamped at 2.0x
     * so pathological rallies cannot reduce movement to nearly zero. */
    u16 extra;
    p=clampProfile(p);
    if(p==TENNIS_PLAYER_MATS) extra=(u16)(distance_cm/39u);
    else if(p==TENNIS_PLAYER_IVAN) extra=(u16)(distance_cm/26u);
    else extra=(u16)(distance_cm/20u);
    if(extra>256u) extra=256u;
    return (u16)(256u+extra);
}

s16 TennisProfile_MaxShotHeightQ3(u8 p){ return (s16)pgm_read_word(&pp(p)->max_shot_q3); }
s16 TennisProfile_MinSmashHeightQ3(u8 p){ return (s16)pgm_read_word(&pp(p)->min_smash_q3); }
s16 TennisProfile_MaxSmashHeightQ3(u8 p){ return (s16)pgm_read_word(&pp(p)->max_smash_q3); }
s16 TennisProfile_TopSpin(u8 p){ return (s16)pgm_read_word(&pp(p)->topspin); }
s16 TennisProfile_BackSpin(u8 p){ return (s16)pgm_read_word(&pp(p)->backspin); }
u16 TennisProfile_MaxShotPowerCMS(u8 p){ return pgm_read_word(&pp(p)->max_power_cms); }
u8 TennisProfile_ExploitPowerQ8(u8 p){ return pgm_read_byte(&pp(p)->exploit_q8); }
u8 TennisProfile_Flags(u8 p){ return pgm_read_byte(&pp(p)->flags); }
u8 TennisProfile_Next(u8 p){ p++; return p<TENNIS_PLAYER_COUNT?p:0; }
