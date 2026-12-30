#include "TennisInput.h"
#include "TennisData.h"
#include "TennisProfiles.h"

/* Movement model translated from Free Tennis:
 * - finite 800 cm sprint budget, reset each point
 * - fatigue divisor rises with distance travelled during the point
 * - attacking/under-net free-run speed is 420 cm/s
 * - sprint multiplier is ~1.20x lateral, ~2.36x longitudinal, ~2.02x diagonal
 *
 * We additionally apply short integer acceleration/deceleration.  The desktop
 * game changes velocity more directly, but smoothing keeps 60 Hz joypad
 * movement controllable without changing its top-speed/fatigue relationships.
 */
#define NET_RUNOFF_Q3 FT_CM(45)
#define SPRINT_MULT_X_Q8    307u /* 1.20 */
#define SPRINT_MULT_Z_Q8    604u /* 2.36 */
#define SPRINT_MULT_DIAG_Q8 517u /* ~2.02 */
#define DIAG_COMPONENT_Q8   181u /* 1/sqrt(2) */

static s16 abs16(s16 v){ return v<0?(s16)-v:v; }
static s16 clamp16(s16 v, s16 lo, s16 hi){
    if(v < lo) return lo;
    if(v > hi) return hi;
    return v;
}
static s16 approach(s16 cur,s16 target,s16 delta){
    if(cur<target){ cur=(s16)(cur+delta); if(cur>target) cur=target; }
    else if(cur>target){ cur=(s16)(cur-delta); if(cur<target) cur=target; }
    return cur;
}
static u8 attackingPos(const TennisPlayer *p){
    return (u8)(abs16(p->pos.z)<FT_CM(700));
}

s16 TennisInput_NormalStepQ3(const TennisPlayer *p){
    s16 base=TennisProfile_FreeRunStepQ3(p->profile,attackingPos(p));
    u16 div=TennisProfile_FatigueDivisorQ8(p->profile,p->point_distance_cm);
    return (s16)(((s32)base*256L)/div);
}

s16 TennisInput_MaxSprintStepQ3(const TennisPlayer *p){
    s16 base=TennisInput_NormalStepQ3(p);
    if(!p->sprint_left_cm) return base;
    return (s16)(((s32)base*SPRINT_MULT_Z_Q8)>>8);
}

void TennisInput_ResetMovement(TennisPlayer *p){
    p->vel_x=0;
    p->vel_z=0;
    p->point_distance_cm=0;
    p->sprint_left_cm=TENNIS_MAX_SPRINT_CM;
}

void TennisInput_StopPlayer(TennisPlayer *p){
    p->vel_x=0;
    p->vel_z=0;
}

void TennisInput_UpdatePlayer(TennisPlayer *p, u16 pad){
    s16 oldx=p->pos.x,oldz=p->pos.z;
    s16 normal=TennisInput_NormalStepQ3(p);
    s16 step=normal;
    s16 targetX=0,targetZ=0;
    s16 accel;
    u8 xdir=(u8)(((pad&BTN_RIGHT)!=0)-((pad&BTN_LEFT)!=0));
    u8 zdir=(u8)(((pad&BTN_DOWN)!=0)-((pad&BTN_UP)!=0));
    u8 sprint=(u8)((pad&BTN_X)!=0 && p->sprint_left_cm!=0 && (xdir||zdir));

    /* xdir/zdir are encoded modulo 256; reinterpret 255 as -1. */
    s8 sx=(s8)xdir, sz=(s8)zdir;
    if(sprint){
        u16 mult=(sx && sz)?SPRINT_MULT_DIAG_Q8:(sz?SPRINT_MULT_Z_Q8:SPRINT_MULT_X_Q8);
        step=(s16)(((s32)normal*mult)>>8);
    }
    if(sx && sz){
        s16 comp=(s16)(((s32)step*DIAG_COMPONENT_Q8)>>8);
        targetX=(s16)(sx*comp);
        targetZ=(s16)(sz*comp);
    }else{
        targetX=(s16)(sx*step);
        targetZ=(s16)(sz*step);
    }

    /* Fatigue affects both achievable speed and acceleration. */
    accel=(s16)(normal/3);
    if(accel<FT_CM(1)) accel=FT_CM(1);
    if(sprint) accel=(s16)(accel+normal/4);
    if(!sx) p->vel_x=approach(p->vel_x,0,(s16)(accel+normal/4));
    else p->vel_x=approach(p->vel_x,targetX,accel);
    if(!sz) p->vel_z=approach(p->vel_z,0,(s16)(accel+normal/4));
    else p->vel_z=approach(p->vel_z,targetZ,accel);

    p->pos.x=(s16)(p->pos.x+p->vel_x);
    p->pos.z=(s16)(p->pos.z+p->vel_z);
    p->pos.x=clamp16(p->pos.x,-PLAYER_X_LIMIT_Q3,PLAYER_X_LIMIT_Q3);
    if(p->player_no==0)
        p->pos.z=clamp16(p->pos.z,NET_RUNOFF_Q3,PLAYER_Z_LIMIT_Q3);
    else
        p->pos.z=clamp16(p->pos.z,-PLAYER_Z_LIMIT_Q3,-NET_RUNOFF_Q3);

    /* If a boundary clipped us, discard velocity into that wall. */
    if(p->pos.x==oldx && targetX) p->vel_x=0;
    if(p->pos.z==oldz && targetZ) p->vel_z=0;

    {
        u16 dx=(u16)abs16((s16)(p->pos.x-oldx));
        u16 dz=(u16)abs16((s16)(p->pos.z-oldz));
        u16 hi=dx>dz?dx:dz, lo=dx>dz?dz:dx;
        u16 distQ3=(u16)(hi+(lo>>1)); /* cheap ~Euclidean distance */
        u16 cm=(u16)((distQ3+4u)>>FT_SHIFT);
        if(cm){
            u16 nd=(u16)(p->point_distance_cm+cm);
            if(nd<p->point_distance_cm) nd=65535u;
            p->point_distance_cm=nd;
            if(sprint){
                if(cm>=p->sprint_left_cm) p->sprint_left_cm=0;
                else p->sprint_left_cm=(u16)(p->sprint_left_cm-cm);
            }
        }
    }
}
