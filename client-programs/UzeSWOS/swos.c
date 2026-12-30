#include "swos.h"
#include "tactics_assets.h"
#include "teamdb.h"
#ifndef UZESWOS_HOST
#include <avr/pgmspace.h>
#define RD8(p) pgm_read_byte(p)
#define RD16(p) pgm_read_word(p)
#else
#define PROGMEM
#define RD8(p) (*(const u8 *)(p))
#define RD16(p) (*(const u16 *)(p))
#endif
#if !defined(UZESWOS_HOST) && UZESWOS_ASSET_STAGE == 1
/* Pass 24H: expose the persistent EEPROM marker from main.c so SWOS_Init()
 * and its kickoff path can be bisected without relying on corrupted video. */
extern void dbgInitCheckpoint(u8 where);
extern void dbgTrapIfTeamDbChanged(u8 where);
#define INIT_MARK(v) dbgInitCheckpoint((u8)(v))
#define TICK_PROBE(v) dbgTrapIfTeamDbChanged((u8)(v))
#else
#define INIT_MARK(v) ((void)0)
#define TICK_PROBE(v) ((void)0)
#endif

#define FIELD_L 40
#define FIELD_R 295
#define FIELD_T 64
#define FIELD_B 384
#define GOAL_L 151
#define GOAL_R 184
#define CENTER_X 168
#define CENTER_Y 224
#define PITCH_MIRROR_Y 448
/* Restart spots are the original SWOS coordinates reduced to half scale. */
#define CORNER_L 43
#define CORNER_R 293
#define CORNER_T 67
#define CORNER_B 382
#define GOALKICK_L 138
#define GOALKICK_R 198
#define GOALKICK_T 77
#define GOALKICK_B 372
#define TACKLE_WEAK_TICKS 3u
#define TACKLE_STRONG_TICKS 5u
#define RECOVER_TICKS 3u
#define TACKLE_STRONG_TIMER_MIN 4u
#define RESTART_READY_TICKS 11u
#define RESTART_CPU_TICKS 24u
#define RESTART_AUTO_TICKS 75u
#define KICKOFF_READY_TICKS 15u
#define KICKOFF_CPU_TICKS 30u
#define KEEPER_HOLD_TICKS 36u
#define BALL_GROUND_Z 0
#define PENALTY_X_L 96
#define PENALTY_X_R 239
#define PENALTY_TOP_B 108
#define PENALTY_BOTTOM_T 341
#define PENALTY_SPOT_TOP 88
#define PENALTY_SPOT_BOTTOM 360
#define AFTERTOUCH_TICKS 12u
#define KEEPER_DIVE_TICKS 7u
#define KEEPER_SAVE_X 5
#define KEEPER_SAVE_Y 6
#define KEEPER_ACT_NORMAL 0u
#define KEEPER_ACT_DIVE_LOW 1u
#define KEEPER_ACT_DIVE_HIGH 2u
#define KEEPER_ACT_RECOVER 3u
#define KEEPER_ACT_RUSH 4u
#define KEEPER_ACT_SMOTHER 5u
#define KEEPER_RUSH_DEPTH 76
#define KEEPER_LOOSE_RUSH_DEPTH 96
#define CARD_HOLD_TICKS 42u
#define FREEKICK_WALL_DISTANCE 24
#define FREEKICK_WALL_SPACING 7
#define REF_CARD_DISTANCE 5
#define REF_CARD_HOLD_TICKS 28u
#define REF_LEAVE_TICKS 16u
#define INJURY_ASSESS_TICKS 45u
#define SUB_INCOMING_FLAG 0x80u
#define SUB_WALK_SPEED 5
#define SUB_TOUCHLINE_X (FIELD_L-1)

/* Pass 22 packs the dead-ball management UI into showStats so no menu-state
 * bytes are added to SwosMatch. 0..3 remain the ordinary stats pages. */
#define MANAGE_ACTIVE_FLAG 0x80u
#define MANAGE_SUB_FLAG    0x10u
#define MANAGE_MANUAL_SUB  0x40u
#define MANAGE_VALUE_MASK  0x0fu
#define MATCH_BREAK_TICKS 90u
#define PENALTY_READY_TICKS 18u
#define KICK_COMMIT_TICKS 4u
#define KICK_CPU_LOB_FLAG 0x80u
#define POST_MARGIN 2
#define CROSSBAR_Z 8
#define BALL_GROUND_FRICTION_TICKS 10u
#define BALL_AIR_FRICTION_TICKS 16u
/* goalNetEnd bits 2..4 are otherwise unused outside a goal sequence. Keep the
 * pitch type there so all seven original SWOS pitch physics cost zero SRAM. */
#define SWOS_PITCH_STATE_SHIFT 2u
#define SWOS_PITCH_STATE_MASK  0x1cu

/* Original Amiga-mode SWOS pitch factors. Ground influence changes the scalar
 * friction constant (base 16); bounce tables are LOSS factors out of 256. */
static const u8 pitchGroundFrictionTicks[7] PROGMEM={11,9,8,10,10,11,11};
static const u8 pitchBounceSpeedLoss[7] PROGMEM={24,80,80,72,64,40,32};
static const u8 pitchBounceVerticalLoss[7] PROGMEM={88,112,104,104,96,88,80};

/* Original SWOS tackle-injury tables for the shortest match length. The game
 * uses a byte random value against 48/256 for a fresh injury and 96/256 for a
 * player already carrying one. Severity weights sum to 64. The original down
 * sequence is 50 ticks tackled plus 60..130 injury ticks at 50 Hz; values below
 * are the same real-time durations converted to this port's 30 Hz simulation. */
static const u8 injuryWeightsFresh[7] PROGMEM={42,7,5,4,3,2,1};
static const u8 injuryWeightsRepeat[7] PROGMEM={14,15,12,9,7,5,2};
static const u8 injuryDownTicks30[7] PROGMEM={66,72,78,84,90,96,108};
#define SWOS_TEAM_UNAVAILABLE_LIMIT 4u
#define SWOS_CARD_BASE_CHANCE 6u
/* Camera catch-up is deliberately asymmetric with ordinary tracking: normal
 * motion remains one render pixel/tick, while a ball that has escaped well
 * ahead of the camera gets a temporary 2/3-pixel catch-up step. */
#define CAMERA_CATCHUP_X2 10
#define CAMERA_CATCHUP_X3 24
#define CAMERA_CATCHUP_Y2 8
#define CAMERA_CATCHUP_Y3 18

SwosMatch swosMatch;

u8 SWOS_GetPitchType(void){
    u8 t=(u8)((swosMatch.goalNetEnd&SWOS_PITCH_STATE_MASK)>>SWOS_PITCH_STATE_SHIFT);
    return t<7u?t:SWOS_PITCH_NORMAL;
}
void SWOS_SetPitchType(u8 type){
    if(type>SWOS_PITCH_HARD)type=SWOS_PITCH_NORMAL;
    swosMatch.goalNetEnd=(u8)((swosMatch.goalNetEnd&~SWOS_PITCH_STATE_MASK)|(type<<SWOS_PITCH_STATE_SHIFT));
}

static void updateCamera(void);
static void focusCamera(s16 x,s16 y,u8 speed);
static void snapCamera(s16 x,s16 y);
static void beginRestart(u8 type,u8 team,s16 x,s16 y);
static void stopPlayersForRestart(void);
static void setupFreeKickWall(u8 attackingTeam,s16 x,s16 y);
static u8 handleSubstitution(void);
static u8 handleManagement(u16 pressed);
static u8 handleGoalSequence(void);
static u8 handleMatchBreak(u16 pressed);
static void startPenaltyShootout(void);
static void startNextShootoutPenalty(void);
static void resolveShootoutPenalty(u8 goal);
static u8 handleKickWindup(u16 held);
#ifdef SWOS_COPROC_BUILD
static u8 g_p2_enabled = 0u;
static u8 g_p2_controlled = (u8)(SWOS_TEAM_SIZE + 9u);
static u8 g_p2_control_lock = 0u;
static u16 g_p2_held = 0u;
static u16 g_p2_pressed = 0u;
void SWOS_Set2PMode(u8 enabled) { g_p2_enabled = enabled ? 1u : 0u; }
u8 SWOS_GetP2Controlled(void) { return g_p2_enabled ? g_p2_controlled : SWOS_NO_OWNER; }
#endif
static void tacticTarget(u8 team,u8 role,u8 q,u8 tacticId,s16 *tx,s16 *ty);

/* Half-resolution 4-4-2 shape. Team 1 is vertically mirrored. */
static const u16 formation0[SWOS_TEAM_SIZE][2] PROGMEM={
    {168,375},
    { 72,330},{130,346},{206,346},{264,330},
    { 68,260},{132,278},{204,278},{268,260},
    {132,190},{204,190}
};
static const s8 dirDx[8] PROGMEM={ 0, 1, 1, 1, 0,-1,-1,-1};
static const s8 dirDy[8] PROGMEM={-1,-1, 0, 1, 1, 1, 0,-1};

/* Compact 16-player rosters per team. Values are 0..7 and live in flash.
 * Pass 10 keeps the two demonstration teams but separates *identity* from the
 * eleven tactical slots, so an injury substitution now brings a genuinely
 * different player/attribute profile onto the pitch. */
/* Pass 11 stores the demonstration roster skills in the same four packed
 * bytes used by the real SWOS TeamFile player records (offsets 28..31).
 * Keep decoding inline/O(1): no runtime team-file parsing and no attribute
 * scans in the 30 Hz player hot path. */
/* Original SWOS CPU mis-pass thresholds by passing skill: 6/16, 4/16,
 * 3/16, 2/16, 1/16, then zero for skills 5..7. */
static const u8 aiBadPassThreshold[8] PROGMEM={6,4,3,2,1,0,0,0};
static const u8 markRole[11] PROGMEM={0,10,9,8,7,6,5,4,3,2,1};

static inline u8 rosterLocalForSlot(u8 slot){
    u8 packed=swosMatch.rosterIdentityPacked[slot>>1];
    return (slot&1u)?(u8)(packed>>4):(u8)(packed&0x0fu);
}
static inline void setRosterLocalForSlot(u8 slot,u8 local){
    u8 *packed=&swosMatch.rosterIdentityPacked[slot>>1];
    if(slot&1u)*packed=(u8)((*packed&0x0fu)|((local&0x0fu)<<4));
    else *packed=(u8)((*packed&0xf0u)|(local&0x0fu));
}
static inline u8 rosterIndexForSlot(u8 slot){
    u8 team=(u8)(slot>=SWOS_TEAM_SIZE);
    return (u8)(team*16u+rosterLocalForSlot(slot));
}
static inline u8 rosterSkillByte(u8 team,u8 local,u8 byteNo){
    return TeamDb_PlayerSkillByte(team,local,byteNo);
}
static inline u8 playerSkillByte(u8 slot,u8 byteNo){
    u8 team=(u8)(slot>=SWOS_TEAM_SIZE);return TeamDb_PlayerSkillByte(team,rosterLocalForSlot(slot),byteNo);
}
/* Native match logic uses SWOS's 0..7 runtime ability scale. TEAM files store
 * nibbles, so clamp defensively when importing older/custom databases. */
static inline u8 skill7(u8 v){return (u8)(v>7u?7u:v);}
static inline u8 rosterPassing(u8 team,u8 local){return skill7((u8)(rosterSkillByte(team,local,0u)&15u));}
static inline u8 rosterShooting(u8 team,u8 local){return skill7((u8)(rosterSkillByte(team,local,1u)>>4));}
static inline u8 rosterHeading(u8 team,u8 local){return skill7((u8)(rosterSkillByte(team,local,1u)&15u));}
static inline u8 rosterTackling(u8 team,u8 local){return skill7((u8)(rosterSkillByte(team,local,2u)>>4));}
static inline u8 rosterControl(u8 team,u8 local){return skill7((u8)(rosterSkillByte(team,local,2u)&15u));}
static inline u8 rosterSpeed(u8 team,u8 local){return skill7((u8)(rosterSkillByte(team,local,3u)>>4));}
static inline u8 rosterFinishing(u8 team,u8 local){return skill7((u8)(rosterSkillByte(team,local,3u)&15u));}
static inline u8 playerPassing(u8 slot){return skill7((u8)(playerSkillByte(slot,0u)&15u));}
static inline u8 playerShooting(u8 slot){return skill7((u8)(playerSkillByte(slot,1u)>>4));}
static inline u8 playerHeading(u8 slot){return skill7((u8)(playerSkillByte(slot,1u)&15u));}
static inline u8 playerTackling(u8 slot){return skill7((u8)(playerSkillByte(slot,2u)>>4));}
static inline u8 playerControl(u8 slot){return skill7((u8)(playerSkillByte(slot,2u)&15u));}
static inline u8 playerSpeed(u8 slot){return skill7((u8)(playerSkillByte(slot,3u)>>4));}
static inline u8 playerFinishing(u8 slot){return skill7((u8)(playerSkillByte(slot,3u)&15u));}
static u8 teamAttacksDown(u8 team){return (u8)((team^(swosMatch.half?1u:0u))!=0u);}
static u8 attackingDir(u8 team){return teamAttacksDown(team)?SWOS_DIR_DOWN:SWOS_DIR_UP;}
static u8 topDefendingTeam(void){return teamAttacksDown(0u)?0u:1u;}

static u8 teamOf(const SwosPlayer *p){ return (p->flags&SWOS_TEAM_BIT)?1u:0u; }
static u8 roleOf(const SwosPlayer *p){ return (u8)(p->flags&SWOS_ROLE_MASK); }
static u8 playerActive(const SwosPlayer *p){ return (u8)((p->flags&SWOS_PLAYER_SENTOFF)==0u); }
static s16 abs16(s16 v){ return v<0?-v:v; }
static s8 sign16(s16 v){ return v<0?-1:(v>0?1:0); }
static s16 clamp16(s16 v,s16 lo,s16 hi){ return v<lo?lo:(v>hi?hi:v); }
static s8 dxFor(u8 d){ return (s8)RD8(&dirDx[d&7u]); }
static s8 dyFor(u8 d){ return (s8)RD8(&dirDy[d&7u]); }

/* Fixed fallback formation used whenever the external tactic cache is not
 * available yet.  Keep this separate from tacticTarget(): the old fallback
 * called baseFormation() from tacticTarget(), while baseFormation() called
 * tacticTarget() for field players.  With matchReady==0 that formed an
 * unbounded recursion and drove the AVR stack through SRAM during the very
 * first pre-TeamDb SWOS_Init(). */
static void fallbackFormation(u8 team,u8 role,s16 *x,s16 *y){
    u8 r=(role<SWOS_TEAM_SIZE)?role:0u;
    *x=(s16)RD16(&formation0[r][0]);
    *y=(s16)RD16(&formation0[r][1]);
    if(teamAttacksDown(team))*y=(s16)(PITCH_MIRROR_Y-*y);
}

static void baseFormation(u8 team,u8 role,s16 *x,s16 *y){
    if(role==0u){
        fallbackFormation(team,role,x,y);
    }else{
#ifndef UZESWOS_HOST
        /* Before TeamDb_LoadSelected() there is deliberately no tactic cache.
         * The boot/loading frame must therefore use the ROM 4-4-2 fallback
         * directly rather than recursing through tacticTarget(). */
        if(!TeamDb_MatchReady()){fallbackFormation(team,role,x,y);return;}
#endif
        /* Once the match cache exists, restart/kickoff positions follow the
         * team's selected SWOS tactic instead of snapping to 4-4-2. */
        u8 id=swosMatch.teamTactic[team];if(id>=SWOS_TACTIC_COUNT)id=SWOS_TACTIC_442;
        tacticTarget(team,role,17u,id,x,y);
    }
}

static void placePlayer(u8 i){
    SwosPlayer *p=&swosMatch.players[i];
    u8 team=(i>=SWOS_TEAM_SIZE), role=(u8)(i%SWOS_TEAM_SIZE);
    u8 status=(u8)(p->flags&SWOS_PLAYER_STATUS_MASK);
    s16 x,y; baseFormation(team,role,&x,&y);
    p->flags=(u8)((team?SWOS_TEAM_BIT:0u)|role|status);
    if(status&SWOS_PLAYER_SENTOFF){x=-20;y=CENTER_Y;}
    p->x=x; p->y=y; p->vx=0; p->vy=0;
    p->phase=(u8)(i*3u); p->dir=attackingDir(team);
    p->state=SWOS_PSTATE_NORMAL; p->timer=0;
}

static u16 distanceManhattan(const SwosPlayer *p,s16 x,s16 y){
    return (u16)(abs16((s16)(p->x-x))+abs16((s16)(p->y-y)));
}

static u8 nearestFieldToPoint(u8 team,s16 x,s16 y,u8 skip){
    u8 first=(u8)(team*SWOS_TEAM_SIZE), best=SWOS_NO_OWNER;
    u16 bd=0xffffu;
    for(u8 r=1;r<SWOS_TEAM_SIZE;r++){
        u8 i=(u8)(first+r); u16 d;
        if(i==skip || !playerActive(&swosMatch.players[i])) continue;
        d=distanceManhattan(&swosMatch.players[i],x,y);
        if(d<bd){bd=d;best=i;}
    }
    return best;
}
static u8 nearestFieldToBall(u8 team){ return nearestFieldToPoint(team,swosMatch.ball.x,swosMatch.ball.y,SWOS_NO_OWNER); }

static u8 directionFromVector(s8 vx,s8 vy,u8 fallback){
    if(vy<0){ if(vx>0)return SWOS_DIR_UP_RIGHT; if(vx<0)return SWOS_DIR_UP_LEFT; return SWOS_DIR_UP; }
    if(vy>0){ if(vx>0)return SWOS_DIR_DOWN_RIGHT; if(vx<0)return SWOS_DIR_DOWN_LEFT; return SWOS_DIR_DOWN; }
    if(vx>0)return SWOS_DIR_RIGHT;
    if(vx<0)return SWOS_DIR_LEFT;
    return fallback;
}

static u8 directionFromHeld(u16 held,u8 fallback){
    s8 x=0,y=0;
    if(held&SWIN_LEFT)x=-1; else if(held&SWIN_RIGHT)x=1;
    if(held&SWIN_UP)y=-1; else if(held&SWIN_DOWN)y=1;
    return directionFromVector(x,y,fallback);
}

static void setMoveToward(SwosPlayer *p,s16 tx,s16 ty,u8 speed){
    s8 vx=sign16((s16)(tx-p->x)), vy=sign16((s16)(ty-p->y));
    p->dir=directionFromVector(vx,vy,p->dir);
    p->vx=(s8)(vx*(s8)speed); p->vy=(s8)(vy*(s8)speed);
}

static void keepInField(SwosPlayer *p){
    /* The goal area is legal for every player, but nobody may run behind the
     * actual goal/touch lines. Pass 2 accidentally used much larger bounds. */
    p->x=clamp16(p->x,FIELD_L+2,FIELD_R-2);
    p->y=clamp16(p->y,FIELD_T+2,FIELD_B-2);
}

static s16 renderCoord(s16 v){
    /* Match state is half-source resolution; display is 3/4 of that = 3/8 SWOS. */
    return (s16)(((s16)(v*3)+2)>>2);
}

static u8 ownerTeam(void){
    if(swosMatch.ball.owner==SWOS_NO_OWNER) return SWOS_NO_OWNER;
    return teamOf(&swosMatch.players[swosMatch.ball.owner]);
}

static void updateControlledTeam(u8 team,u8 *ctrl,u8 *lock){
    u8 first=(u8)(team*SWOS_TEAM_SIZE),end=(u8)(first+SWOS_TEAM_SIZE);
    if(swosMatch.ball.owner>=first && swosMatch.ball.owner<end){
        *ctrl=swosMatch.ball.owner; *lock=0u; return;
    }
    if(swosMatch.ball.owner==SWOS_NO_OWNER && swosMatch.ball.target>=first && swosMatch.ball.target<end){
        *ctrl=swosMatch.ball.target; if(*lock<8u)*lock=8u; return;
    }
    if(*lock){ (*lock)--; return; }
    {
        u8 best=nearestFieldToBall(team);
        SwosPlayer *cur=&swosMatch.players[*ctrl];
        u16 cd=distanceManhattan(cur,swosMatch.ball.x,swosMatch.ball.y);
        u16 bd=distanceManhattan(&swosMatch.players[best],swosMatch.ball.x,swosMatch.ball.y);
        if(!playerActive(cur) || roleOf(cur)==0u || cur->state==SWOS_PSTATE_RECOVER || cd>42u || (u16)(bd+8u)<cd)
            *ctrl=best;
    }
}
static void updateControlled(void){
    updateControlledTeam(0u,&swosMatch.controlled,&swosMatch.controlLock);
}
static void manualSwitchTeam(u8 team,u8 *ctrl,u8 *lock){
    u8 n=nearestFieldToPoint(team,swosMatch.ball.x,swosMatch.ball.y,*ctrl);
    if(n!=SWOS_NO_OWNER){ *ctrl=n; *lock=10u; }
}
static void manualSwitch(void){ manualSwitchTeam(0u,&swosMatch.controlled,&swosMatch.controlLock); }
#ifdef SWOS_COPROC_BUILD
static void updateControlledP2(void){
    if(g_p2_enabled) updateControlledTeam(1u,&g_p2_controlled,&g_p2_control_lock);
}
static void manualSwitchP2(void){ manualSwitchTeam(1u,&g_p2_controlled,&g_p2_control_lock); }
#endif

static void beginTackle(SwosPlayer *p,u8 dir,u8 strong){
    if(p->state!=SWOS_PSTATE_NORMAL) return;
    p->dir=(u8)(dir&7u); p->state=SWOS_PSTATE_TACKLE;
    /* Timer doubles as the strength tag, avoiding another byte in SwosPlayer.
     * Strong tackles travel farther and remain committed longer; weak tackles
     * are the short poke/challenge used for safer close pressure. */
    p->timer=strong?TACKLE_STRONG_TICKS:TACKLE_WEAK_TICKS;
    p->vx=(s8)(dxFor(p->dir)*(strong?2:1)); p->vy=(s8)(dyFor(p->dir)*(strong?2:1));
}

static void updateActionTimers(void){
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        SwosPlayer *p=&swosMatch.players[i];
        if(p->state==SWOS_PSTATE_TACKLE){
            if(p->timer) p->timer--;
            if(!p->timer){ p->state=SWOS_PSTATE_RECOVER; p->timer=RECOVER_TICKS; p->vx=p->vy=0; }
        }else if(p->state==SWOS_PSTATE_RECOVER){
            /* Long injury countdowns are maintained separately so they continue
             * through referee/restart states. Do not let the 3-bit generic timer
             * collapse them back to NORMAL after only a few ticks. */
            if((p->flags&SWOS_PLAYER_INJURED)&&(p->phase&SWOS_PHASE_DOWN))continue;
            /* Pass 17 reuses RECOVER for committed airborne actions. Static
             * headers/volleys stay planted; jump/flying headers keep their
             * approach velocity until the action finishes. */
            u8 air=(u8)(p->phase&SWOS_PHASE_HEADER),type=(u8)(p->phase&SWOS_AIR_TYPE_MASK);
            if(!air || (type!=SWOS_AIR_JUMP&&type!=SWOS_AIR_FLYING))p->vx=p->vy=0;
            if(p->timer) p->timer--;
            if(!p->timer){
                p->state=SWOS_PSTATE_NORMAL;p->vx=p->vy=0;
                /* Clear the action/subtype bits but retain a little ordinary
                 * animation phase continuity. */
                p->phase&=0x0fu;
            }
        }else if(p->state==SWOS_PSTATE_THROW){
            p->vx=p->vy=0;
            if(p->timer)p->timer--;
            if(!p->timer)p->state=SWOS_PSTATE_NORMAL;
        }
    }
}

static void updateInjuryTimers(void){
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        SwosPlayer *p=&swosMatch.players[i];u16 rem;
        if(!playerActive(p)||!(p->flags&SWOS_PLAYER_INJURED)||!(p->phase&SWOS_PHASE_DOWN)||p->state!=SWOS_PSTATE_RECOVER)continue;
        rem=(u16)(((u16)p->timer<<6)|(u16)(p->phase&SWOS_INJURY_COUNT_MASK));
        if(rem)rem--;
        p->timer=(u8)(rem>>6);p->phase=(u8)(SWOS_PHASE_DOWN|(u8)(rem&SWOS_INJURY_COUNT_MASK));p->vx=p->vy=0;
        if(!rem){
            /* The persistent INJURED flag deliberately remains set: original
             * SWOS remembers that this player has already been hurt and doubles
             * the probability of a subsequent tackle injury. */
            p->state=SWOS_PSTATE_NORMAL;p->timer=0;p->phase=0;
        }
    }
}

static u8 ballMovingTowardKeeper(u8 team){
    if(swosMatch.ball.owner!=SWOS_NO_OWNER)return 0u;
    return teamAttacksDown(team)?(swosMatch.ball.vy<0):(swosMatch.ball.vy>0);
}

static u8 projectBallAtY(s16 y,s16 *x,s8 *z){
    SwosBall *b=&swosMatch.ball;s16 dy=(s16)(y-b->y),steps,zz;u8 v;
    *x=b->x;*z=b->z;
    if(!b->vy || ((dy<0)!=(b->vy<0)))return 31u;
    v=(u8)abs16(b->vy);
    /* One shared division supplies crossing X, crossing height and arrival time.
     * Pass 19 projected X and Z independently, so this is cheaper on AVR even
     * though the keeper decision is now substantially more faithful. */
    steps=(s16)((abs16(dy)+(s16)v-1)/(s16)v);if(steps>16)steps=16;
    *x=(s16)(b->x+(s16)b->vx*steps);
    zz=(s16)b->z+(s16)b->vz*steps-(s16)((steps*(steps-1))/2);
    *z=(s8)clamp16(zz,0,15);return (u8)steps;
}

static u8 ballInKeeperArea(u8 team,s16 x,s16 y){
    if(x<PENALTY_X_L||x>PENALTY_X_R)return 0u;
    return teamAttacksDown(team)?(u8)(y<=PENALTY_TOP_B):(u8)(y>=PENALTY_BOTTOM_T);
}

static u16 nearestOpponentToKeeperBall(u8 team){
    u8 first=(u8)((team^1u)*SWOS_TEAM_SIZE);u16 best=0xffffu;
    for(u8 r=1u;r<SWOS_TEAM_SIZE;r++){
        SwosPlayer *q=&swosMatch.players[(u8)(first+r)];u16 d;
        if(!playerActive(q))continue;
        d=distanceManhattan(q,swosMatch.ball.x,swosMatch.ball.y);if(d<best)best=d;
    }
    return best;
}

static u8 keeperShouldRush(u8 team,const SwosPlayer *p,u8 gk){
    SwosBall *b=&swosMatch.ball;u8 top=teamAttacksDown(team);s16 depth=top?(s16)(b->y-FIELD_T):(s16)(FIELD_B-b->y);
    if(b->x<PENALTY_X_L-10||b->x>PENALTY_X_R+10||depth<0)return 0u;
    if(!ballInKeeperArea(team,b->x,b->y))return 0u;
    if(b->owner==SWOS_NO_OWNER){
        u16 kd,od;u8 pace=(u8)(abs16(b->vx)+abs16(b->vy));
        if(depth>KEEPER_LOOSE_RUSH_DEPTH||b->z>4||pace>4u)return 0u;
        kd=distanceManhattan(p,b->x,b->y);od=nearestOpponentToKeeperBall(team);
        if(kd>44u)return 0u;
        return (u8)(kd<=(u16)(od+2u+(gk>>1)));
    }
    if(teamOf(&swosMatch.players[b->owner])==team || roleOf(&swosMatch.players[b->owner])==0u)return 0u;
    if(depth>KEEPER_RUSH_DEPTH)return 0u;
    /* Come off the line only for a genuine central one-on-one. If a defender is
     * already close enough to challenge, keep narrowing the angle from goal. */
    {u8 d=nearestFieldToPoint(team,b->x,b->y,SWOS_NO_OWNER);
     if(d!=SWOS_NO_OWNER && distanceManhattan(&swosMatch.players[d],b->x,b->y)<(u16)(12u+(gk<3u?2u:0u)))return 0u;}
    return (u8)(distanceManhattan(p,b->x,b->y)<(u16)(48u+(gk>=6u?8u:0u)));
}

static void startKeeperDive(u8 team,SwosPlayer *p,s16 tx,s16 ty,s8 pz,u8 gk){
    s8 sx=sign16((s16)(tx-p->x)),sy=sign16((s16)(ty-p->y));u8 sp=(u8)(2u+(gk>=6u));
    swosMatch.keeperAction[team]=(pz>4)?KEEPER_ACT_DIVE_HIGH:KEEPER_ACT_DIVE_LOW;
    swosMatch.keeperTimer[team]=KEEPER_DIVE_TICKS;
    p->vx=(s8)(sx*(s8)sp);p->vy=sy;p->dir=directionFromVector(p->vx,p->vy,p->dir);
}

static void updateKeeper(u8 team){
    u8 idx=team?SWOS_TEAM_SIZE:0u,gk=TeamDb_GoalieSkill(team),top=teamAttacksDown(team);
    SwosPlayer *p=&swosMatch.players[idx];SwosBall *b=&swosMatch.ball;
    s16 depth=top?(s16)(b->y-FIELD_T):(s16)(FIELD_B-b->y);
    s16 homeY=top?(FIELD_T+9):(FIELD_B-9),lineY=top?(FIELD_T+15):(FIELD_B-15);
    s16 lateral=(s16)(b->x-CENTER_X),tx,ty=homeY;
    /* Angle positioning: stay much closer to the centre of goal while play is
     * distant, then shade toward the ball and take a few steps off the line as
     * the attack enters the final third. */
    if(depth<0)depth=0;
    if(depth>180)depth=180;
    {s16 shade;
     /* Power-of-two fractions keep this per-frame positioning path division-free
      * on AVR: ~5/16 close to goal and ~3/16 while play is farther away. */
     if(depth<72)shade=(s16)(lateral/4+lateral/16);
     else shade=(s16)(lateral/4-lateral/16);
     tx=(s16)(CENTER_X+shade);}
    tx=clamp16(tx,GOAL_L-9,GOAL_R+9);
    if(depth<105){s16 step=(s16)((105-depth)/4);if(step>27)step=27;ty=top?(s16)(homeY+step):(s16)(homeY-step);}

    if(swosMatch.keeperTimer[team]){
        swosMatch.keeperTimer[team]--;
        if(!swosMatch.keeperTimer[team])swosMatch.keeperAction[team]=KEEPER_ACT_NORMAL;
    }
    if(b->owner==idx){
        /* Catch recovery is stationary; afterwards the human may walk with the
         * ball and the CPU takes a few measured steps to open a distribution
         * lane before releasing it. */
        if(swosMatch.keeperAction[team]==KEEPER_ACT_RECOVER||swosMatch.keeperAction[team]==KEEPER_ACT_SMOTHER){p->vx=p->vy=0;return;}
        p->dir=attackingDir(team);
        if(team && b->ownerTicks>SWOS_KEEPER_MIN_HOLD_TICKS && b->ownerTicks<28u){
            s16 safeX=(swosMatch.tick&16u)?(CENTER_X-12):(CENTER_X+12);
            setMoveToward(p,safeX,top?(FIELD_T+25):(FIELD_B-25),1u);
        }else p->vx=p->vy=0;
        return;
    }
    /* A committed dive is ballistic. Do not let fresh ball projections reverse
     * it every tick; only the last recovery ticks are allowed to settle. */
    if((swosMatch.keeperAction[team]==KEEPER_ACT_DIVE_LOW||swosMatch.keeperAction[team]==KEEPER_ACT_DIVE_HIGH) &&
       swosMatch.keeperTimer[team]>2u && (p->vx||p->vy))return;

    if(keeperShouldRush(team,p,gk)){
        s16 ry=top?clamp16(b->y,FIELD_T+7,FIELD_T+48):clamp16(b->y,FIELD_B-48,FIELD_B-7);
        s16 rx=clamp16(b->x,PENALTY_X_L+2,PENALTY_X_R-2);u8 sp=(u8)(2u+(gk>=6u && distanceManhattan(p,b->x,b->y)>18u));
        swosMatch.keeperAction[team]=KEEPER_ACT_RUSH;swosMatch.keeperTimer[team]=2u;
        setMoveToward(p,rx,ry,sp);return;
    }

    /* Match the original decision structure: predict the crossing point, walk
     * if ordinary movement can get there before the ball, and dive only if the
     * lateral gap exceeds walking reach but is still within skill-scaled dive
     * reach. This removes the old early/twitchy dives. */
    if(ballMovingTowardKeeper(team) && depth<115){
        s16 px;s8 pz;u8 bt=projectBallAtY(lineY,&px,&pz);
        if(px>=GOAL_L-16&&px<=GOAL_R+16&&pz<12&&bt<=12u){
            s16 aimX=clamp16(px,GOAL_L-12,GOAL_R+12),gap=abs16((s16)(aimX-p->x));
            u8 walkReach=(u8)(bt+(gk>=6u?(bt>>2):0u)+2u);u8 diveReach=(u8)(7u+gk);
            if(gap<=(s16)walkReach){setMoveToward(p,aimX,lineY,(u8)(1u+(gk>=7u&&gap>5)));return;}
            if(gap<=(s16)diveReach && bt<=(u8)(5u+(gk>=5u)) && swosMatch.keeperAction[team]==KEEPER_ACT_NORMAL){
                startKeeperDive(team,p,aimX,lineY,pz,gk);return;
            }
        }
    }
    if(swosMatch.keeperAction[team]==KEEPER_ACT_RUSH)swosMatch.keeperAction[team]=KEEPER_ACT_NORMAL;
    setMoveToward(p,tx,ty,1u);
}

/* These are the exact integer results of the former /14 and /15 conversions.
 * Keeping them in flash removes two 16-bit AVR divisions from every field
 * player's formation update. */
static const u16 tacticXCoord[15] PROGMEM={295,277,259,241,223,204,186,168,150,132,113,95,77,59,40};
static const u16 tacticYCoord[16] PROGMEM={384,363,342,320,299,278,256,235,214,192,171,150,128,107,86,64};

static u8 tacticBallQuadrant(u8 team){
    s16 x=clamp16(swosMatch.ball.x,FIELD_L,FIELD_R);
    s16 y=clamp16(swosMatch.ball.y,FIELD_T,FIELD_B);
    u8 qx,qy;
    /* Exact threshold form of ((FIELD_R-x)*7)/256 and
     * ((FIELD_B-y)*5)/321. No software division is needed on AVR. */
    if(!teamAttacksDown(team)){x=(s16)(FIELD_L+FIELD_R-x);y=(s16)(FIELD_T+FIELD_B-y);}
    if(x<=75)qx=6u;else if(x<=112)qx=5u;else if(x<=148)qx=4u;
    else if(x<=185)qx=3u;else if(x<=221)qx=2u;else if(x<=258)qx=1u;else qx=0u;
    if(y<=127)qy=4u;else if(y<=191)qy=3u;else if(y<=255)qy=2u;
    else if(y<=319)qy=1u;else qy=0u;
    return (u8)(qy*7u+qx);
}

static void tacticPackedTarget(u8 team,u8 packed,s16 *tx,s16 *ty){
    u8 xq=(u8)(packed>>4),yq=(u8)(packed&15u);s16 x,y;if(xq>14u)xq=14u;
    x=(s16)RD16(&tacticXCoord[xq]);y=(s16)RD16(&tacticYCoord[yq]);
    if(!teamAttacksDown(team)){x=(s16)(FIELD_L+FIELD_R-x);y=(s16)(FIELD_T+FIELD_B-y);}
    *tx=clamp16(x,FIELD_L+4,FIELD_R-4);*ty=clamp16(y,FIELD_T+6,FIELD_B-6);
}
static void tacticTarget(u8 team,u8 role,u8 q,u8 tacticId,s16 *tx,s16 *ty){
    if(role==0u){fallbackFormation(team,role,tx,ty);return;}
#ifndef UZESWOS_HOST
    if(!TeamDb_MatchReady()){fallbackFormation(team,role,tx,ty);return;}
#endif
    tacticPackedTarget(team,TeamDb_TacticByte(tacticId,role,q),tx,ty);
}
static void formationTarget(u8 team,u8 role,u8 tacticQ,u8 tacticId,s16 *tx,s16 *ty){
    u8 packed;if(role==0u){baseFormation(team,role,tx,ty);return;}
#ifndef UZESWOS_HOST
    if(!TeamDb_MatchReady()){baseFormation(team,role,tx,ty);return;}
#endif
    /* Normal packaged play fetches one contiguous ten-byte tactic row per team
     * before the player loop; this accessor is therefore SRAM-speed here. */
    packed=TeamDb_MatchReady()?TeamDb_TacticCached(team,role):TeamDb_TacticByte(tacticId,role,tacticQ);
    tacticPackedTarget(team,packed,tx,ty);
}

static void cpuCarryTarget(u8 i,s16 *tx,s16 *ty){
    SwosPlayer *p=&swosMatch.players[i];u8 team=teamOf(p),opp=nearestFieldToPoint((u8)(team^1u),p->x,p->y,SWOS_NO_OWNER);
    s16 attackStep=teamAttacksDown(team)?30:-30;
    *tx=(s16)((p->x*3+CENTER_X)>>2);*ty=(s16)(p->y+attackStep);
    if(opp!=SWOS_NO_OWNER){
        SwosPlayer *q=&swosMatch.players[opp];u16 d=distanceManhattan(q,p->x,p->y);
        if(d<24u){
            s16 evade=(p->x>=q->x)?24:-24;
            if((p->x<FIELD_L+34&&evade<0)||(p->x>FIELD_R-34&&evade>0))evade=-evade;
            *tx=(s16)(p->x+evade);
        }
    }
    /* Forwards carry more directly at goal; midfielders retain a little width
     * so the CPU does not funnel every possession down the centre. */
    if(roleOf(p)>=9u && abs16((s16)(p->x-CENTER_X))<64)*tx=(s16)((p->x+CENTER_X)>>1);
    *tx=clamp16(*tx,FIELD_L+5,FIELD_R-5);*ty=clamp16(*ty,FIELD_T+6,FIELD_B-6);
}

static void updateAiPlayer(u8 i,u8 chaser1,u8 chaser2,u8 tacticQ,u8 tacticId){
    SwosPlayer *p=&swosMatch.players[i];
    u8 team=teamOf(p), role=roleOf(p), possession=ownerTeam();
    if(!playerActive(p) || role==0u || p->state!=SWOS_PSTATE_NORMAL) return;
    if(swosMatch.kickPlayer==i){p->vx=p->vy=0;return;}

    if(swosMatch.ball.owner==i){
        if(team){s16 tx,ty;cpuCarryTarget(i,&tx,&ty);setMoveToward(p,tx,ty,1u);}
        return;
    }

    /* A named pass receiver reacts to the projected lane immediately. */
    if(swosMatch.ball.owner==SWOS_NO_OWNER && swosMatch.ball.target==i){
        u8 pace=(u8)(abs16(swosMatch.ball.vx)>abs16(swosMatch.ball.vy)?abs16(swosMatch.ball.vx):abs16(swosMatch.ball.vy));
        u16 d=distanceManhattan(p,swosMatch.ball.x,swosMatch.ball.y);u8 lead=(u8)(pace?d/(u16)(pace*2u):1u);
        s16 tx,ty;if(lead<1u)lead=1u;if(lead>5u)lead=5u;
        tx=(s16)(swosMatch.ball.x+(s16)swosMatch.ball.vx*lead);ty=(s16)(swosMatch.ball.y+(s16)swosMatch.ball.vy*lead);
        setMoveToward(p,clamp16(tx,FIELD_L+3,FIELD_R-3),clamp16(ty,FIELD_T+3,FIELD_B-3),1u);
        return;
    }

    if(possession!=team && (i==chaser1 || i==chaser2)){
        s16 tx=swosMatch.ball.x,ty=swosMatch.ball.y;
        if(swosMatch.ball.owner!=SWOS_NO_OWNER){
            SwosPlayer *op=&swosMatch.players[swosMatch.ball.owner];tx=op->x;ty=op->y;
            if(i==chaser2){
                /* The second defender screens the inside/goal-side lane instead
                 * of blindly occupying the same pixel as the primary challenger. */
                s16 ownGoalY=teamAttacksDown(team)?FIELD_T:FIELD_B;
                tx=(s16)((op->x+CENTER_X)>>1);ty=(s16)((op->y+ownGoalY)>>1);
            }
        }else if(swosMatch.ball.z>1){
            u8 lead=(u8)(swosMatch.ball.z>=6?2u:1u);
            tx=(s16)(tx+(s16)swosMatch.ball.vx*lead);ty=(s16)(ty+(s16)swosMatch.ball.vy*lead);
            tx=clamp16(tx,FIELD_L+3,FIELD_R-3);ty=clamp16(ty,FIELD_T+3,FIELD_B-3);
        }
        setMoveToward(p,tx,ty,1u);
        if(swosMatch.ball.owner!=SWOS_NO_OWNER && distanceManhattan(p,swosMatch.players[swosMatch.ball.owner].x,swosMatch.players[swosMatch.ball.owner].y)<=5u){
            SwosPlayer *op=&swosMatch.players[swosMatch.ball.owner];u8 tackle=playerTackling(i);
            u8 goalSide=teamAttacksDown(team)?(u8)(p->y<=op->y):(u8)(p->y>=op->y);
            u8 strong=(u8)(i==chaser1 && tackle>=6u && goalSide);
            u8 mask=(tackle>=6u)?3u:7u;
            if((((u8)(swosMatch.tick+i))&mask)==0u)beginTackle(p,p->dir,strong);
        }
    }else{
        s16 tx,ty; formationTarget(team,role,tacticQ,tacticId,&tx,&ty);
        if(possession!=team){
            s16 ownGoalY=teamAttacksDown(team)?FIELD_T:FIELD_B;
            if(role>=1u && role<=4u){
                u8 opp=(u8)((team^1u)*SWOS_TEAM_SIZE+RD8(&markRole[role]));
                if(playerActive(&swosMatch.players[opp])){
                    SwosPlayer *q=&swosMatch.players[opp];
                    /* 1/4 tactic + 1/2 runner + 1/4 central anchor. All power-of-two
                     * arithmetic: deeper marking with no AVR software /3. */
                    tx=(s16)((tx+(q->x<<1)+CENTER_X)>>2);
                    ty=(s16)((ty+(q->y<<1)+ownGoalY)>>2);
                }
                /* In the defensive third the back line narrows and stays goal-side. */
                if(teamAttacksDown(team)?(swosMatch.ball.y<FIELD_T+105):(swosMatch.ball.y>FIELD_B-105)){
                    tx=(s16)((tx+CENTER_X)>>1);ty=(s16)((ty+ownGoalY)>>1);
                }
            }else if(role<=8u){
                /* Midfield screen: keep the tactical shape but shade one quarter
                 * toward the ball and one quarter toward the team's own goal. */
                tx=(s16)(((tx<<1)+swosMatch.ball.x+CENTER_X)>>2);
                ty=(s16)(((ty<<1)+swosMatch.ball.y+ownGoalY)>>2);
            }
            tx=clamp16(tx,FIELD_L+5,FIELD_R-5);ty=clamp16(ty,FIELD_T+7,FIELD_B-7);
        }else if(role>=5u){
            SwosPlayer *carrier=(swosMatch.ball.owner<SWOS_PLAYER_COUNT)?&swosMatch.players[swosMatch.ball.owner]:0;
            s16 step=teamAttacksDown(team)?12:-12;
            if(role>=9u && carrier && teamOf(carrier)==team){
                /* Forwards run beyond the carrier into two separate channels. */
                ty=(s16)(carrier->y+step*2);
                tx=(s16)(tx+((role&1u)?-12:12));
            }else{
                ty=(s16)(ty+step);tx=(s16)(tx+((role&1u)?-8:8));
            }
            if(carrier && teamOf(carrier)==team && distanceManhattan(p,carrier->x,carrier->y)<16u)
                tx=(s16)(tx+(p->x<carrier->x?-12:12));
            tx=clamp16(tx,FIELD_L+5,FIELD_R-5);ty=clamp16(ty,FIELD_T+7,FIELD_B-7);
        }
        setMoveToward(p,tx,ty,1u);
    }
}

static void applyMovement(void){
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        SwosPlayer *p=&swosMatch.players[i];u8 speed;
        if(!playerActive(p) || (p->state==SWOS_PSTATE_RECOVER&&!(p->phase&SWOS_PHASE_HEADER))) continue;
        if((p->flags&SWOS_PLAYER_INJURED) && ((swosMatch.tick&1u)==0u))continue;
        /* Original SWOS reduces the speed of the player controlling the ball by
         * 12.5%. One skipped tick in eight gives the same ratio without fixed point. */
        if(swosMatch.ball.owner==i && ((swosMatch.tick&7u)==0u)) continue;
        p->x=(s16)(p->x+p->vx); p->y=(s16)(p->y+p->vy); keepInField(p);
        speed=playerSpeed(i);
        if(roleOf(p)!=0u && swosMatch.ball.owner!=i && speed>=7u && (p->vx||p->vy) && ((swosMatch.tick&3u)==(i&3u))){
            p->x=(s16)(p->x+p->vx);p->y=(s16)(p->y+p->vy);keepInField(p);
        }
        if(p->vx||p->vy) p->phase=(u8)((p->phase&~SWOS_PHASE_COUNT)|((p->phase+1u)&SWOS_PHASE_COUNT));
    }
}

static void setBallAtOwner(void){
    SwosBall *b=&swosMatch.ball; SwosPlayer *p;
    if(b->owner==SWOS_NO_OWNER) return;
    p=&swosMatch.players[b->owner];
    b->x=(s16)(p->x+dxFor(p->dir)); b->y=(s16)(p->y+dyFor(p->dir));
    b->vx=b->vy=0;b->z=BALL_GROUND_Z;b->vz=0;
}

static void releaseBallFromEx(u8 owner,s8 vx,s8 vy,s8 z,s8 vz,u8 target){
    SwosPlayer *p=&swosMatch.players[owner];
    if(swosMatch.kickPlayer==owner){swosMatch.kickPlayer=SWOS_NO_OWNER;swosMatch.kickTimer=0;}
    swosMatch.ball.owner=SWOS_NO_OWNER; swosMatch.ball.ownerTicks=0;
    swosMatch.ball.x=(s16)(p->x+dxFor(p->dir)); swosMatch.ball.y=(s16)(p->y+dyFor(p->dir));
    swosMatch.ball.vx=vx; swosMatch.ball.vy=vy;
    swosMatch.ball.z=z;swosMatch.ball.vz=vz;swosMatch.ball.target=target;
    swosMatch.ball.phase=0;swosMatch.ball.lastTouch=owner;swosMatch.ball.spin=0;swosMatch.ball.spinTicks=AFTERTOUCH_TICKS;
}

static void kickVector(u8 dir,u8 speed,s8 *vx,s8 *vy){
    s8 dx=dxFor(dir),dy=dyFor(dir);
    if(dx&&dy){ *vx=(s8)(dx*(s8)(speed-2u)); *vy=(s8)(dy*(s8)(speed-2u)); }
    else{ *vx=(s8)(dx*(s8)speed); *vy=(s8)(dy*(s8)speed); }
}

static u8 dirDifference(u8 a,u8 b){u8 d=(u8)((a-b)&7u);return d>4u?(u8)(8u-d):d;}

static u8 nearestOpponentDistance(u8 team,s16 x,s16 y);
static void applyShotAccuracy(u8 owner,s8 *vx,s8 *vy){
    u8 finish=playerFinishing(owner),team=teamOf(&swosMatch.players[owner]);
    u8 pressure=nearestOpponentDistance(team,swosMatch.players[owner].x,swosMatch.players[owner].y);
    u8 miss=(u8)(7u-finish+(pressure<8u?2u:0u));
    if(miss>7u)miss=7u;
    if((((u8)(swosMatch.tick+owner*5u))&7u)>=miss)return;
    /* One perpendicular velocity unit is enough to make weak finishers visibly
     * less clinical without making the discrete 8-way controls feel random. */
    if(((swosMatch.tick+owner)&1u)==0u){
        s8 t=*vx;*vx=(s8)clamp16((s16)*vx-sign16(*vy),-10,10);*vy=(s8)clamp16((s16)*vy+sign16(t),-10,10);
    }else{
        s8 t=*vx;*vx=(s8)clamp16((s16)*vx+sign16(*vy),-10,10);*vy=(s8)clamp16((s16)*vy-sign16(t),-10,10);
    }
}

static u8 shotSkillForZone(u8 owner,u8 dir){
    SwosPlayer *p=&swosMatch.players[owner];u8 team=teamOf(p),attack=attackingDir(team);
    u8 toward=(u8)(dirDifference(dir,attack)<=1u),finishZone=0u;
    if(toward && p->x>=120 && p->x<=216){
        finishZone=teamAttacksDown(team)?(u8)(p->y>=347):(u8)(p->y<=102);
    }
    return finishZone?playerFinishing(owner):playerShooting(owner);
}

static void vectorToward(s16 dx,s16 dy,u8 speed,s8 *vx,s8 *vy);

static u8 shotSpeedForSkill(u8 skill){
    /* Keep a broader power range than the early port. The original uses a
     * scalar speed plus an attribute adjustment; 6..9 gives visibly distinct
     * weak/average/elite strikes while remaining safe in signed 8-bit velocity. */
    return (u8)(6u+(skill>=2u)+(skill>=5u)+(skill>=7u));
}

static void shotVector(u8 owner,u8 dir,u8 speed,s8 *vx,s8 *vy){
    SwosPlayer *p=&swosMatch.players[owner];u8 attack=attackingDir(teamOf(p));
    if(dirDifference(dir,attack)<=1u){
        s16 gx=CENTER_X,gy=teamAttacksDown(teamOf(p))?FIELD_B:FIELD_T;
        if(dxFor(dir)<0)gx=(s16)(GOAL_L+4);else if(dxFor(dir)>0)gx=(s16)(GOAL_R-4);
        vectorToward((s16)(gx-p->x),(s16)(gy-p->y),speed,vx,vy);
    }else kickVector(dir,speed,vx,vy);
}

static void recordShotAttempt(u8 owner,s8 vx,s8 vy){
    u8 team=teamOf(&swosMatch.players[owner]);s16 goalY,dy,steps,px;
    if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES)return;
    goalY=teamAttacksDown(team)?FIELD_B:FIELD_T;dy=(s16)(goalY-swosMatch.ball.y);
    if(vy==0 || (dy>0&&vy<=0) || (dy<0&&vy>=0))return;
    steps=(s16)(abs16(dy)/abs16(vy));if(steps>80)steps=80;
    px=(s16)(swosMatch.ball.x+(s16)vx*steps);
    if(swosMatch.goalAttempts[team]<99u)swosMatch.goalAttempts[team]++;
    if(px>=GOAL_L&&px<=GOAL_R&&swosMatch.onTarget[team]<99u)swosMatch.onTarget[team]++;
}

static void startShotWindup(u8 owner,u8 facing){
    if(swosMatch.kickPlayer!=SWOS_NO_OWNER)return;
    swosMatch.kickPlayer=owner;swosMatch.kickTimer=KICK_COMMIT_TICKS;swosMatch.kickFacing=(u8)(facing&7u);
    swosMatch.players[owner].vx=swosMatch.players[owner].vy=0;
}

static void commitShot(u8 owner,u16 held){
    SwosPlayer *p=&swosMatch.players[owner];u8 facing=(u8)(swosMatch.kickFacing&7u);
    u8 inputDir=directionFromHeld(held,facing),dir=inputDir,lob=(u8)((swosMatch.kickFacing&KICK_CPU_LOB_FLAG)!=0u),skill;s8 vx,vy;
    /* Original SWOS checks the backward/back-diagonal gesture four ticks after
     * the kick starts. Perpendicular/no direction remains a normal kick. */
    if((held&(SWIN_LEFT|SWIN_RIGHT|SWIN_UP|SWIN_DOWN)) && dirDifference(inputDir,facing)>=3u){dir=facing;lob=1u;}
    else if(!(held&(SWIN_LEFT|SWIN_RIGHT|SWIN_UP|SWIN_DOWN)))dir=facing;
    skill=shotSkillForZone(owner,dir);p->dir=dir;
    {u8 speed=shotSpeedForSkill(skill);if(lob&&speed>4u)speed=(u8)(speed-2u);shotVector(owner,dir,speed,&vx,&vy);}
    applyShotAccuracy(owner,&vx,&vy);
    releaseBallFromEx(owner,vx,vy,lob?2:0,lob?(s8)(4+(skill>=5u)):((skill>=6u)?2:1),SWOS_NO_OWNER);
    recordShotAttempt(owner,vx,vy);
    /* CPU SWOS applies its own aftertouch. Curve modestly toward goal centre. */
    if(teamOf(p) && skill>=4u && p->x!=CENTER_X){
        u8 down=teamAttacksDown(1u);u8 wantRight=(u8)(p->x<CENTER_X);
        swosMatch.ball.spin=(s8)((wantRight^(down?1u:0u))?1:-1);
        swosMatch.ball.spinTicks=(u8)(6u+(skill>=6u?3u:0u));
    }
    p->state=SWOS_PSTATE_RECOVER;p->timer=2u;p->vx=p->vy=0;
}

static u8 handleKickWindup(u16 held){
    u8 owner=swosMatch.kickPlayer;
    if(owner==SWOS_NO_OWNER)return 0u;
    if(owner>=SWOS_PLAYER_COUNT || swosMatch.ball.owner!=owner || !playerActive(&swosMatch.players[owner])){
        swosMatch.kickPlayer=SWOS_NO_OWNER;swosMatch.kickTimer=0;return 0u;
    }
    swosMatch.players[owner].vx=swosMatch.players[owner].vy=0;
    if(swosMatch.kickTimer)swosMatch.kickTimer--;
    if(swosMatch.kickTimer)return 1u;
#ifdef SWOS_COPROC_BUILD
    commitShot(owner,(teamOf(&swosMatch.players[owner])==0u)?held:(g_p2_enabled?g_p2_held:0u));
#else
    commitShot(owner,(teamOf(&swosMatch.players[owner])==0u)?held:0u);
#endif
    swosMatch.kickPlayer=SWOS_NO_OWNER;return 0u;
}

/* Compact form of SWOS's spin-factor table. Each pair is left/right aftertouch
 * for one of the eight ball directions; values are applied one velocity unit
 * at a time, preserving the characteristic sideways bend without fixed point. */
static const s8 spinDx[8][2] PROGMEM={{-1,1},{0,1},{0,0},{1,0},{1,-1},{0,-1},{0,0},{-1,0}};
static const s8 spinDy[8][2] PROGMEM={{0,0},{-1,0},{-1,1},{0,1},{0,0},{1,0},{1,-1},{0,-1}};

static void applyBallAfterTouch(u16 held){
    SwosBall *b=&swosMatch.ball;u8 side,dir,isHuman;
    if(b->owner!=SWOS_NO_OWNER||!b->spinTicks)return;
    b->spinTicks--;isHuman=(u8)(b->lastTouch<SWOS_TEAM_SIZE);
#ifdef SWOS_COPROC_BUILD
    if(!isHuman && g_p2_enabled && b->lastTouch<SWOS_PLAYER_COUNT){ isHuman=1u; held=g_p2_held; }
#endif
    if(isHuman){
        if(held&SWIN_LEFT)side=0u;else if(held&SWIN_RIGHT)side=1u;else return;
        b->spin=(s8)(side?1:-1);
    }else{
        if(!b->spin)return;
        side=(u8)(b->spin>0);
    }
    if((b->spinTicks%3u)!=0u)return;
    dir=directionFromVector(sign16(b->vx),sign16(b->vy),SWOS_DIR_UP);
    b->vx=(s8)clamp16((s16)b->vx+(s8)RD8((const u8 *)&spinDx[dir][side]),-10,10);
    b->vy=(s8)clamp16((s16)b->vy+(s8)RD8((const u8 *)&spinDy[dir][side]),-10,10);
}

static void vectorToward(s16 dx,s16 dy,u8 speed,s8 *vx,s8 *vy){
    s16 ax=abs16(dx),ay=abs16(dy);s8 sx=sign16(dx),sy=sign16(dy);u8 minor;
    /* Pass 18: preserve the requested angle instead of snapping every kick to
     * only three coarse ratios. This division happens only when a kick is
     * created, never in the per-frame ball mover. The dominant component keeps
     * the requested speed and the other is rounded proportionally. */
    if(!ax&&!ay){*vx=*vy=0;return;}
    if(ax>=ay){
        minor=(u8)(((u16)ay*speed+(u16)(ax>>1))/(u16)ax);
        if(ay&&minor==0u)minor=1u;
        if(minor>speed)minor=speed;
        *vx=(s8)(sx*(s8)speed);*vy=(s8)(sy*(s8)minor);
    }else{
        minor=(u8)(((u16)ax*speed+(u16)(ay>>1))/(u16)ay);
        if(ax&&minor==0u)minor=1u;
        if(minor>speed)minor=speed;
        *vy=(s8)(sy*(s8)speed);*vx=(s8)(sx*(s8)minor);
    }
}

static u16 pointDistance(s16 ax,s16 ay,s16 bx,s16 by);
static u8 nearestOpponentDistance(u8 team,s16 x,s16 y);
static u16 keeperLanePenalty(u8 team,const SwosPlayer *p,const SwosPlayer *q);

static u8 choosePassTarget(u8 owner,u8 dir){
    SwosPlayer *p=&swosMatch.players[owner]; u8 team=teamOf(p),first=(u8)(team*SWOS_TEAM_SIZE);
    u8 best=SWOS_NO_OWNER,skill=playerPassing(owner); u16 bestScore=0xffffu; s8 ddx=dxFor(dir),ddy=dyFor(dir);
    for(u8 r=1;r<SWOS_TEAM_SIZE;r++){
        u8 i=(u8)(first+r); SwosPlayer *q=&swosMatch.players[i]; s16 dx,dy,dot;u16 dist,score,lane;u8 pressure,forward;
        if(i==owner || !playerActive(q)) continue;
        dx=(s16)(q->x-p->x);dy=(s16)(q->y-p->y);dist=(u16)(abs16(dx)+abs16(dy));
        dot=(s16)(dx*ddx+dy*ddy);if(dot<-8)continue;
        lane=keeperLanePenalty(team,p,q);if(skill>=6u)lane>>=1;
        pressure=nearestOpponentDistance(team,q->x,q->y);
        forward=(u8)(teamAttacksDown(team)?(q->y>p->y):(q->y<p->y));
        score=(u16)(dist*2u+lane+(pressure<12u?(u16)(12u-pressure)*5u:0u));
        if(dot>0){u16 bonus=(u16)(dot>100?100:dot);score=(score>bonus)?(u16)(score-bonus):0u;}
        if(forward&&score>10u)score=(u16)(score-10u);
        if(score<bestScore){bestScore=score;best=i;}
    }
    if(best==SWOS_NO_OWNER) best=nearestFieldToPoint(team,p->x,p->y,owner);
    return best;
}

static u8 passSpeedFor(u8 skill,u16 dist){
    u8 speed=(u8)(4u+(skill>=5u));
    if(dist>=58u)speed++;
    if(dist>=112u&&skill>=3u)speed++;
    if(speed>7u)speed=7u;
    return speed;
}

static void leadPassPoint(u8 owner,u8 target,u8 speed,s16 *tx,s16 *ty){
    SwosPlayer *p=&swosMatch.players[owner],*q=&swosMatch.players[target];
    u16 dist=pointDistance(p->x,p->y,q->x,q->y);u8 lead;
    *tx=q->x;*ty=q->y;
    /* Lead roughly half the estimated flight time. Player velocity is only
     * -1/0/+1 in the hot state, so this is cheap and bounded. */
    lead=(u8)(dist/(u16)(speed*2u));if(lead>8u)lead=8u;
    *tx=(s16)(*tx+(s16)q->vx*lead);*ty=(s16)(*ty+(s16)q->vy*lead);
    *tx=clamp16(*tx,FIELD_L+3,FIELD_R-3);*ty=clamp16(*ty,FIELD_T+3,FIELD_B-3);
}

static void applyPassAccuracy(u8 owner,s16 fromX,s16 fromY,s16 *tx,s16 *ty){
    u8 skill=playerPassing(owner),team=teamOf(&swosMatch.players[owner]);
    u8 pressure=nearestOpponentDistance(team,fromX,fromY),chance=(u8)(7u-skill);
    u8 roll=(u8)((swosMatch.tick+owner*7u)&15u),mag;
    if(team!=0u)chance=(u8)(RD8(&aiBadPassThreshold[skill])*2u);
    else{chance=(u8)((chance+1u)>>1);if(pressure<9u)chance=(u8)(chance+2u);}
    if(chance>15u)chance=15u;
    if(roll>=chance)return;
    mag=(u8)(2u+((7u-skill)>>1)+(pressure<9u));
    /* Miss perpendicular to the intended lane, not by halving a whole axis. */
    if(abs16((s16)(*ty-fromY))>=abs16((s16)(*tx-fromX)))
        *tx=(s16)(*tx+((((swosMatch.tick+owner)&1u)?1:-1)*(s8)mag));
    else
        *ty=(s16)(*ty+((((swosMatch.tick+owner)&1u)?1:-1)*(s8)mag));
    *tx=clamp16(*tx,FIELD_L+2,FIELD_R-2);*ty=clamp16(*ty,FIELD_T+2,FIELD_B-2);
}

static void passBallTo(u8 owner,u8 best,u8 loft){
    SwosPlayer *p=&swosMatch.players[owner];
    if(best!=SWOS_NO_OWNER){
        s8 vx,vy;s16 tx,ty,dx,dy;u8 passSkill=playerPassing(owner);u16 dist;u8 speed;
        SwosPlayer *q=&swosMatch.players[best];
        dist=pointDistance(p->x,p->y,q->x,q->y);speed=passSpeedFor(passSkill,dist);
        if(loft&&speed>4u)speed--;
        leadPassPoint(owner,best,speed,&tx,&ty);applyPassAccuracy(owner,p->x,p->y,&tx,&ty);
        dx=(s16)(tx-p->x);dy=(s16)(ty-p->y);p->dir=directionFromVector(sign16(dx),sign16(dy),p->dir);
        vectorToward(dx,dy,speed,&vx,&vy);releaseBallFromEx(owner,vx,vy,loft?2:0,loft?3:0,best);
        if(teamOf(p)==0u){swosMatch.controlled=best;swosMatch.controlLock=12u;}
    }
}

static void passBall(u8 owner,u16 held){
    SwosPlayer *p=&swosMatch.players[owner];u8 dir=directionFromHeld(held,p->dir);
    passBallTo(owner,choosePassTarget(owner,dir),0u);
}

static u16 pointDistance(s16 ax,s16 ay,s16 bx,s16 by){
    return (u16)(abs16((s16)(ax-bx))+abs16((s16)(ay-by)));
}

static u8 nearestOpponentDistance(u8 team,s16 x,s16 y){
    u8 first=(u8)((team^1u)*SWOS_TEAM_SIZE),best=255u;
    for(u8 r=0;r<SWOS_TEAM_SIZE;r++){
        SwosPlayer *q=&swosMatch.players[(u8)(first+r)];
        u16 d;
        if(!playerActive(q))continue;
        d=pointDistance(q->x,q->y,x,y);
        if(d<best)best=(u8)(d>255u?255u:d);
    }
    return best;
}

static u16 keeperLanePenalty(u8 team,const SwosPlayer *p,const SwosPlayer *q){
    u8 first=(u8)((team^1u)*SWOS_TEAM_SIZE);u16 direct=pointDistance(p->x,p->y,q->x,q->y),penalty=0;
    for(u8 r=0;r<SWOS_TEAM_SIZE;r++){
        SwosPlayer *op=&swosMatch.players[(u8)(first+r)];
        u16 via;
        if(!playerActive(op))continue;
        via=(u16)(pointDistance(p->x,p->y,op->x,op->y)+pointDistance(op->x,op->y,q->x,q->y));
        if(via<=(u16)(direct+10u))penalty=(u16)(penalty+24u);
    }
    return penalty;
}

static s16 attackAdvance(u8 team,s16 fromY,s16 toY){
    return teamAttacksDown(team)?(s16)(toY-fromY):(s16)(fromY-toY);
}

static u8 cpuBestPassTarget(u8 owner,u8 *loft){
    SwosPlayer *p=&swosMatch.players[owner];u8 team=teamOf(p),first=(u8)(team*SWOS_TEAM_SIZE),best=SWOS_NO_OWNER,bestLoft=0u;
    u16 bestScore=0xffffu;s16 carrierGoal=teamAttacksDown(team)?(s16)(FIELD_B-p->y):(s16)(p->y-FIELD_T);
    u8 wide=(u8)(p->x<112||p->x>223);
    for(u8 r=1u;r<SWOS_TEAM_SIZE;r++){
        u8 i=(u8)(first+r);SwosPlayer *q=&swosMatch.players[i];u16 dist,score,lane;u8 pressure,cross=0u;s16 adv;
        if(i==owner||!playerActive(q))continue;
        dist=pointDistance(p->x,p->y,q->x,q->y);if(dist<12u||dist>155u)continue;
        adv=attackAdvance(team,p->y,q->y);pressure=nearestOpponentDistance(team,q->x,q->y);lane=keeperLanePenalty(team,p,q);
        score=(u16)(70u+dist+lane);
        if(adv>0){u16 bonus=(u16)(adv>64?64:adv);score=(score>bonus)?(u16)(score-bonus):0u;}
        else score=(u16)(score+(u16)(-adv)*2u);
        if(pressure<18u)score=(u16)(score+(u16)(18u-pressure)*6u);
        if(roleOf(q)>=9u&&score>10u)score=(u16)(score-10u);
        /* Wide final-third possession prefers a lofted ball toward a central
         * forward rather than recycling indefinitely along the touchline. */
        if(wide&&carrierGoal<105&&q->x>118&&q->x<218&&adv>10){
            cross=1u;if(score>24u)score=(u16)(score-24u);
        }
        if(score<bestScore){bestScore=score;best=i;bestLoft=cross;}
    }
    *loft=bestLoft;return best;
}

static u8 chooseKeeperTarget(u8 owner){
    SwosPlayer *p=&swosMatch.players[owner];u8 team=teamOf(p),first=(u8)(team*SWOS_TEAM_SIZE),best=SWOS_NO_OWNER;
    u16 bestScore=0xffffu;
    for(u8 r=1;r<SWOS_TEAM_SIZE;r++){
        u8 i=(u8)(first+r);SwosPlayer *q=&swosMatch.players[i];u16 dist,score;
        if(!playerActive(q))continue;
        dist=pointDistance(p->x,p->y,q->x,q->y);
        u8 pressure=nearestOpponentDistance(team,q->x,q->y);u8 forward=(u8)(teamAttacksDown(team)?(q->y>p->y+10):(q->y<p->y-10));
        if(dist<18u||dist>145u)continue;
        score=dist;
        if(!forward)score=(u16)(score+70u);
        if(r<=4u)score=(u16)(score>14u?score-14u:0u);
        if(pressure<18u)score=(u16)(score+(u16)(18u-pressure)*7u);
        score=(u16)(score+keeperLanePenalty(team,p,q));
        if(score<bestScore){bestScore=score;best=i;}
    }
    if(best==SWOS_NO_OWNER)best=nearestFieldToPoint(team,p->x,p->y,owner);
    return best;
}

static void keeperDistribute(u8 owner,u8 longKick){
    SwosPlayer *p=&swosMatch.players[owner];u8 best=chooseKeeperTarget(owner);s8 vx,vy;
    if(best==SWOS_NO_OWNER)return;
    {
        SwosPlayer *q=&swosMatch.players[best];s16 tx,ty,dx,dy;u8 speed=longKick?7u:5u;
        (void)q;leadPassPoint(owner,best,speed,&tx,&ty);dx=(s16)(tx-p->x);dy=(s16)(ty-p->y);
        p->dir=directionFromVector(sign16(dx),sign16(dy),p->dir);vectorToward(dx,dy,speed,&vx,&vy);
        releaseBallFromEx(owner,vx,vy,longKick?2:0,longKick?3:0,best);
    }
    if(teamOf(p)==0u){swosMatch.controlled=best;swosMatch.controlLock=14u;}
}

static u8 airActionType(u8 player){
    SwosPlayer *p=&swosMatch.players[player];SwosBall *b=&swosMatch.ball;
    u16 d=distanceManhattan(p,b->x,b->y);
    /* Low airborne balls invite a volley. Medium balls directly on the player
     * use SWOS's in-place static header; a ball several pixels ahead becomes a
     * committed flying header; genuinely high close balls use a jump header. */
    if(b->z<=3)return SWOS_AIR_VOLLEY;
    if(b->z<=6&&d<=3u)return SWOS_AIR_STATIC;
    if(d>=4u)return SWOS_AIR_FLYING;
    return SWOS_AIR_JUMP;
}

static u8 airActionStartTimer(u8 type){
    return (type==SWOS_AIR_STATIC)?5u:((type==SWOS_AIR_VOLLEY)?5u:7u);
}

static u8 airActionContactTimer(u8 type){
    return (type==SWOS_AIR_VOLLEY)?4u:((type==SWOS_AIR_STATIC)?3u:4u);
}

static u8 beginAirAction(u8 player,u16 held,u8 ai){
    SwosPlayer *p=&swosMatch.players[player];SwosBall *b=&swosMatch.ball;u8 type,dir;u16 d;
    if(b->owner!=SWOS_NO_OWNER||b->z<2||b->z>11||p->state!=SWOS_PSTATE_NORMAL)return 0u;
    d=distanceManhattan(p,b->x,b->y);if(d>9u)return 0u;
    type=airActionType(player);dir=ai?attackingDir(teamOf(p)):directionFromHeld(held,p->dir);
    p->dir=dir;p->state=SWOS_PSTATE_RECOVER;p->timer=airActionStartTimer(type);
    p->phase=(u8)((p->phase&0x0fu)|SWOS_PHASE_HEADER|type);
    p->vx=p->vy=0;
    if(type==SWOS_AIR_JUMP||type==SWOS_AIR_FLYING){
        /* Aim at a short projection of the ball. Flying headers commit harder
         * than jump headers; the normal movement clamp still keeps them legal. */
        s16 tx=(s16)(b->x+(s16)b->vx),ty=(s16)(b->y+(s16)b->vy);
        s8 mul=(type==SWOS_AIR_FLYING)?2:1;
        p->vx=(s8)(sign16((s16)(tx-p->x))*mul);p->vy=(s8)(sign16((s16)(ty-p->y))*mul);
    }
    return 1u;
}

static void applyHeaderAccuracy(u8 player,u8 *dir){
    u8 h=playerHeading(player),miss=(u8)(7u-h);
    if((((u8)(swosMatch.tick+player*3u))&7u)>=miss)return;
    *dir=(u8)((*dir+((((swosMatch.tick+player)&1u)!=0u)?1u:7u))&7u);
}

static void resolveAirActionContact(u8 player){
    SwosPlayer *p=&swosMatch.players[player];SwosBall *b=&swosMatch.ball;u8 type,dir,skill,speed;s8 vx,vy;u16 d;
    if(!(p->phase&SWOS_PHASE_HEADER)||p->state!=SWOS_PSTATE_RECOVER)return;
    type=(u8)(p->phase&SWOS_AIR_TYPE_MASK);if(p->timer!=airActionContactTimer(type))return;
    if(b->owner!=SWOS_NO_OWNER||b->z<1||b->z>11)return;
    d=distanceManhattan(p,b->x,b->y);
    if(d>(u16)((type==SWOS_AIR_FLYING)?6u:4u))return;
    dir=p->dir;
    if(type==SWOS_AIR_VOLLEY){
        skill=(u8)((playerShooting(player)+playerFinishing(player)+1u)>>1);
        speed=(u8)(6u+(skill>=4u)+(skill>=7u));kickVector(dir,speed,&vx,&vy);applyShotAccuracy(player,&vx,&vy);
        b->vz=(b->z>=4)?1:2;b->spinTicks=AFTERTOUCH_TICKS;
    }else{
        skill=playerHeading(player);applyHeaderAccuracy(player,&dir);
        speed=(u8)(5u+(skill>=4u)+(skill>=7u));kickVector(dir,speed,&vx,&vy);
        b->vz=(type==SWOS_AIR_FLYING)?0:1;b->spinTicks=0u;
    }
    b->x=(s16)(p->x+dxFor(dir));b->y=(s16)(p->y+dyFor(dir));b->vx=vx;b->vy=vy;
    b->target=SWOS_NO_OWNER;b->phase=0;b->lastTouch=player;b->spin=0;recordShotAttempt(player,vx,vy);
}

static void resolveAirActions(void){
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++)resolveAirActionContact(i);
}

static u8 strikeAirBall(u8 player,u16 held){return beginAirAction(player,held,0u);}

static void aiAirContact(void){
    SwosBall *b=&swosMatch.ball;u8 best=SWOS_NO_OWNER;u16 bestScore=0xffffu;
    if(b->owner!=SWOS_NO_OWNER||b->z<2||b->z>10)return;
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        SwosPlayer *p=&swosMatch.players[i];u16 d,score;
        if(i==swosMatch.controlled||!playerActive(p)||roleOf(p)==0u||p->state!=SWOS_PSTATE_NORMAL)continue;
        d=distanceManhattan(p,b->x,b->y);if(d>8u)continue;
        score=(u16)(d*8u+(7u-playerHeading(i)));
        if(i==b->target&&score>=5u)score=(u16)(score-5u);
        if(score<bestScore){bestScore=score;best=i;}
    }
    if(best!=SWOS_NO_OWNER)(void)beginAirAction(best,0u,1u);
}

static void controlHumanSlot(u8 slot,u16 held,u16 pressed,u8 isP2){
    SwosPlayer *p=&swosMatch.players[slot];u8 facing=p->dir;
    if(swosMatch.kickPlayer==slot){p->vx=p->vy=0;return;}
    if(p->state==SWOS_PSTATE_RECOVER){
        /* Original static headers can still be aimed during the wind-up. Keep
         * that useful one-button SWOS behavior for every staged air contact. */
        if(p->phase&SWOS_PHASE_HEADER)p->dir=directionFromHeld(held,p->dir);
        return;
    }
    if(p->state==SWOS_PSTATE_TACKLE)return;
    p->vx=0;p->vy=0;
    if(held&SWIN_LEFT)p->vx=-1;else if(held&SWIN_RIGHT)p->vx=1;
    if(held&SWIN_UP)p->vy=-1;else if(held&SWIN_DOWN)p->vy=1;
    p->dir=directionFromVector(p->vx,p->vy,p->dir);
    if(swosMatch.ball.owner==slot){
        if(roleOf(p)==0u){
            /* A clean catch/smother has a real recovery phase. Do not let input
             * slide the keeper around or release the ball through that animation. */
            u8 kt=teamOf(p),ka=swosMatch.keeperAction[kt];
            if(ka==KEEPER_ACT_RECOVER||ka==KEEPER_ACT_SMOTHER){p->vx=p->vy=0;return;}
            if(swosMatch.ball.ownerTicks>=SWOS_KEEPER_MIN_HOLD_TICKS){
                if(pressed&SWIN_A)keeperDistribute(slot,1u);else if(pressed&SWIN_B)keeperDistribute(slot,0u);
            }
        }else if(pressed&SWIN_A)startShotWindup(slot,facing);
        else if(pressed&SWIN_B)passBall(slot,held);
    }else{
        if((pressed&SWIN_A)&&strikeAirBall(slot,held))return;
        if(pressed&SWIN_A){
            /* Fire/A is the committed SWOS-style strong challenge. */
            beginTackle(p,directionFromHeld(held,p->dir),1u);
        }else if(pressed&SWIN_B){
            /* Keep B as player-switch in open play, but when the controlled
             * defender is already within poking distance of the carrier it is
             * a short/weak tackle. This exposes both original tackle strengths
             * without adding another control button. */
            u8 o=swosMatch.ball.owner;
            if(o!=SWOS_NO_OWNER && teamOf(&swosMatch.players[o])!=teamOf(p) &&
               distanceManhattan(p,swosMatch.players[o].x,swosMatch.players[o].y)<=8u)
                beginTackle(p,directionFromHeld(held,p->dir),0u);
            else {
#ifdef SWOS_COPROC_BUILD
                if(isP2) manualSwitchP2(); else manualSwitch();
#else
                (void)isP2; manualSwitch();
#endif
            }
        }
    }
}
static void controlHuman(u16 held,u16 pressed){
    controlHumanSlot(swosMatch.controlled,held,pressed,0u);
#ifdef SWOS_COPROC_BUILD
    if(g_p2_enabled) controlHumanSlot(g_p2_controlled,g_p2_held,g_p2_pressed,1u);
#endif
}

static void cpuBallAction(void){
    u8 owner=swosMatch.ball.owner; SwosPlayer *p; u8 team;
    if(owner==SWOS_NO_OWNER || swosMatch.kickPlayer!=SWOS_NO_OWNER) return;
    p=&swosMatch.players[owner]; team=teamOf(p);
    if(roleOf(p)==0u){
        if(swosMatch.ball.ownerTicks>=KEEPER_HOLD_TICKS){
            u8 opp=nearestFieldToPoint((u8)(team^1u),p->x,p->y,SWOS_NO_OWNER);u8 longKick=0u;
            if(opp!=SWOS_NO_OWNER && distanceManhattan(&swosMatch.players[opp],p->x,p->y)<22u)longKick=1u;
            else if(chooseKeeperTarget(owner)==SWOS_NO_OWNER)longKick=1u;
            keeperDistribute(owner,longKick);
        }
        return;
    }
    if(!team) return;
#ifdef SWOS_COPROC_BUILD
    if(g_p2_enabled) return;
#endif
    {
        u8 down=teamAttacksDown(team),shoot=playerShooting(owner),finish=playerFinishing(owner),pass=playerPassing(owner);
        u8 pressure=nearestOpponentDistance(team,p->x,p->y),loft=0u,best=SWOS_NO_OWNER;
        s16 goalDist=down?(s16)(FIELD_B-p->y):(s16)(p->y-FIELD_T);
        u8 central=(u8)(abs16((s16)(p->x-CENTER_X))<82);
        u8 shotRange=(u8)(42u+shoot*5u+finish*2u);

        /* Shoot because the position is good, not merely because a periodic bit
         * happened to fire. Pressure shortens the decision cadence; elite finishers
         * are also willing to shoot from a little farther out. */
        if(goalDist<=(s16)shotRange && central && swosMatch.ball.ownerTicks>=3u){
            u8 cadenceMask=(u8)(pressure<10u?0u:(finish>=6u?3u:7u));
            if((((u8)(swosMatch.tick+owner))&cadenceMask)==0u){
                u8 dir=down?SWOS_DIR_DOWN:SWOS_DIR_UP;
                if(p->x<GOAL_L)dir=down?SWOS_DIR_DOWN_RIGHT:SWOS_DIR_UP_RIGHT;
                else if(p->x>GOAL_R)dir=down?SWOS_DIR_DOWN_LEFT:SWOS_DIR_UP_LEFT;
                p->dir=dir;startShotWindup(owner,dir);
                /* A good finisher facing a rushing keeper occasionally chips. */
                if(finish>=5u && goalDist<38 && swosMatch.keeperAction[0]==KEEPER_ACT_RUSH && ((swosMatch.tick+owner)&1u))
                    swosMatch.kickFacing|=KICK_CPU_LOB_FLAG;
                return;
            }
        }

        {
            u8 urgent=(u8)(pressure<(u8)(9u+(pass>>1)));
            u8 stale=(u8)(swosMatch.ball.ownerTicks>=24u);
            u8 decisionTick=(u8)(((swosMatch.tick+owner)&3u)==0u);
            /* Full receiver/lane scoring is deliberately event-rate, not 30 Hz.
             * Pressure gets an immediate decision; otherwise scan at 7.5 Hz. */
            if(swosMatch.ball.ownerTicks>=4u && (urgent||stale||decisionTick))best=cpuBestPassTarget(owner,&loft);
            if(best!=SWOS_NO_OWNER){
                s16 adv=attackAdvance(team,p->y,swosMatch.players[best].y);
                u8 progressive=(u8)(adv>18 && swosMatch.ball.ownerTicks>=8u);
                if(urgent||stale||(progressive&&decisionTick)){passBallTo(owner,best,loft);return;}
            }
        }
    }
}

static u8 keeperTrySave(void){
    SwosBall *b=&swosMatch.ball;
    if(b->owner!=SWOS_NO_OWNER)return 0u;
    for(u8 team=0;team<2u;team++){
        u8 idx=team?SWOS_TEAM_SIZE:0u,gk=TeamDb_GoalieSkill(team),action=swosMatch.keeperAction[team];
        SwosPlayer *k=&swosMatch.players[idx];u16 speed=(u16)(abs16(b->vx)+abs16(b->vy));
        s16 rx=(s16)(KEEPER_SAVE_X+(gk>=6u)+(action==KEEPER_ACT_DIVE_LOW||action==KEEPER_ACT_DIVE_HIGH?3:0));
        s16 ry=(s16)(KEEPER_SAVE_Y+(action==KEEPER_ACT_RUSH?2:0));s8 maxZ=(s8)(action==KEEPER_ACT_DIVE_HIGH?11:9);
        if(b->lastTouch==idx&&b->phase<3u)continue;
        /* A keeper may only claim/handle inside his own penalty area. The old
         * compact save test could accidentally award a catch just outside it. */
        if(!ballInKeeperArea(team,b->x,b->y))continue;
        if(abs16((s16)(k->x-b->x))>rx||abs16((s16)(k->y-b->y))>ry||b->z>maxZ)continue;
        {
            u8 low=(u8)(b->z<=(s8)(3+(gk>=5u)));
            u8 catchLimit=(u8)(5u+(gk>>1)+(action==KEEPER_ACT_RUSH?2u:0u));
            u8 clean=(u8)(low && speed<=catchLimit);
            /* Better keepers sometimes hold a moderately harder shot when it is
             * square to the body; a full-stretch high dive is more likely to be
             * pushed away than caught. */
            if(!clean && low && gk>=6u && action!=KEEPER_ACT_DIVE_HIGH && speed<=10u && abs16((s16)(k->x-b->x))<=2)
                clean=(u8)(((swosMatch.tick+idx+b->phase)&3u)!=0u);
            if(clean){
                b->owner=idx;b->ownerTicks=0;b->vx=b->vy=0;b->z=b->vz=0;b->target=SWOS_NO_OWNER;b->lastTouch=idx;b->spinTicks=0;
                swosMatch.keeperAction[team]=(action==KEEPER_ACT_RUSH)?KEEPER_ACT_SMOTHER:KEEPER_ACT_RECOVER;
                swosMatch.keeperTimer[team]=(action==KEEPER_ACT_RUSH)?8u:6u;k->vx=k->vy=0;
                return 1u;
            }
        }
        /* Deflections go away from the defended goal and, when possible, away
         * from the centre rather than dropping straight back to the striker. */
        {u8 hard=(u8)(speed>9u),veryHard=(u8)(speed>13u);s8 out=(s8)(3u+hard+veryHard+(gk>=6u&&speed>8u));
         b->vy=teamAttacksDown(team)?out:(s8)-out;
         b->vx=(s8)clamp16((s16)(b->vx/3)+sign16((s16)(b->x-CENTER_X))*(s16)(2u+(gk>=5u)),-7,7);
         b->z=(b->z<2)?2:b->z;b->vz=(s8)(2u+(action==KEEPER_ACT_DIVE_HIGH));b->target=SWOS_NO_OWNER;b->lastTouch=idx;b->phase=0;b->spinTicks=0;
         swosMatch.keeperAction[team]=KEEPER_ACT_RECOVER;swosMatch.keeperTimer[team]=8u;}
        return 1u;
    }
    return 0u;
}

static u8 foulIsPenalty(u8 foulingTeam,s16 x,s16 y){
    if(x<PENALTY_X_L||x>PENALTY_X_R)return 0u;
    if(teamAttacksDown(foulingTeam))return y<=PENALTY_TOP_B;
    return y>=PENALTY_BOTTOM_T;
}

static void startReferee(s16 x,s16 y){
    if(swosMatch.cardType==SWOS_CARD_NONE)return;
    swosMatch.refereeState=SWOS_REF_INCOMING;swosMatch.cardTimer=0;
    /* Original SWOS sends the referee to the foul spot and makes the booked
     * player come to him. Start the referee well outside that meeting point so
     * the stoppage reads as an actual sequence rather than an instant card. */
    swosMatch.refereeX=clamp16((s16)(x+(x<CENTER_X?44:-44)),FIELD_L+4,FIELD_R-4);
    swosMatch.refereeY=clamp16((s16)(y+(y<CENTER_Y?48:-48)),FIELD_T+4,FIELD_B-4);
}

static u8 teamUnavailable(u8 team){
    u8 n=(u8)(swosMatch.injuries[team]+swosMatch.sendingsOff[team]);
    return n>SWOS_TEAM_UNAVAILABLE_LIMIT?SWOS_TEAM_UNAVAILABLE_LIMIT:n;
}

static u8 eventRand8(u8 a,u8 b,u8 salt){
    /* Deterministic AVR-cheap byte mixer. The original uses its 256-byte random
     * table; this keeps replays stable while preserving the same probability
     * domains (0..255 and 0..63). */
    u8 hi=(u8)((swosMatch.tick+a*7u+b*3u+salt*5u)&15u);
    u8 lo=(u8)((swosMatch.tick*3u+a+b*5u+salt*11u)&15u);
    return (u8)((hi<<4)|lo);
}

static void queueCard(u8 fouler,u8 victim,u8 strong,u8 behind){
    SwosPlayer *p=&swosMatch.players[fouler];u8 team=teamOf(p),chance,redRoll;
    if(roleOf(p)==0u||!playerActive(p))return;

    /* Original SWOS first gates cards with bits 1..4 of currentGameTick against
     * a per-match chance (4..10 in a 3-minute game), then uses a byte random
     * value <32 for a direct red. Use the middle original chance (6), with the
     * tackle context supplying the variation our compact collision model lacks. */
    chance=SWOS_CARD_BASE_CHANCE;
    if(strong)chance=(u8)(chance+2u);
    else if(chance>2u)chance=(u8)(chance-2u);
    if(behind&&chance<10u)chance=(u8)(chance+2u);
    if(foulIsPenalty(team,swosMatch.players[victim].x,swosMatch.players[victim].y)&&chance<10u)chance++;
    if((u8)((swosMatch.tick&30u)>>1)>=chance)return;

    /* Same 1/8 direct-red split as the original (<32 of a byte), expressed in
     * a 5-bit mixer so the old deterministic regression remains reproducible. */
    redRoll=(u8)((swosMatch.tick*13u+fouler*17u+victim*5u)&31u);
    if(redRoll<4u && teamUnavailable(team)<SWOS_TEAM_UNAVAILABLE_LIMIT){
        swosMatch.cardType=SWOS_CARD_RED;swosMatch.cardPlayer=fouler;swosMatch.cardTimer=0;
        if(p->flags&SWOS_PLAYER_YELLOW){p->flags&=(u8)~SWOS_PLAYER_YELLOW;if(swosMatch.bookings[team])swosMatch.bookings[team]--;}
        if(swosMatch.sendingsOff[team]<99u)swosMatch.sendingsOff[team]++;
    }else{
        if(p->flags&SWOS_PLAYER_YELLOW){
            if(teamUnavailable(team)>=SWOS_TEAM_UNAVAILABLE_LIMIT)return;
            swosMatch.cardType=SWOS_CARD_SECOND_YELLOW;
            if(swosMatch.bookings[team])swosMatch.bookings[team]--;
            if(swosMatch.sendingsOff[team]<99u)swosMatch.sendingsOff[team]++;
        }else{
            p->flags|=SWOS_PLAYER_YELLOW;swosMatch.cardType=SWOS_CARD_YELLOW;
            if(swosMatch.bookings[team]<99u)swosMatch.bookings[team]++;
        }
        swosMatch.cardPlayer=fouler;swosMatch.cardTimer=0;
    }
}

static u8 injurySeverity(u8 already,u8 roll){
    const u8 *weights=already?injuryWeightsRepeat:injuryWeightsFresh;u8 acc=0u;
    roll&=63u;
    for(u8 i=0;i<7u;i++){acc=(u8)(acc+RD8(&weights[i]));if(roll<acc)return (u8)(i+1u);}
    return 7u;
}

static u8 maybeInjure(u8 victim,u8 fouler){
    SwosPlayer *p=&swosMatch.players[victim];u8 team=teamOf(p),already,severity,prob,roll;u16 down;
    if(!playerActive(p)||teamUnavailable(team)>=SWOS_TEAM_UNAVAILABLE_LIMIT)return 0u;
    already=(u8)((p->flags&SWOS_PLAYER_INJURED)!=0u);
    prob=already?96u:48u; /* original 3-minute kTackleInjuryProbability tables */
    roll=eventRand8(victim,fouler,0u);
    if(roll>=prob)return 0u;
    severity=injurySeverity(already,eventRand8(victim,fouler,1u));
    down=RD8(&injuryDownTicks30[severity-1u]);
    p->flags|=SWOS_PLAYER_INJURED;p->state=SWOS_PSTATE_RECOVER;p->vx=p->vy=0;
    p->timer=(u8)(down>>6);p->phase=(u8)(SWOS_PHASE_DOWN|(down&SWOS_INJURY_COUNT_MASK));
    if(swosMatch.injuries[team]<99u)swosMatch.injuries[team]++;
    /* Injury no longer means an automatic substitution. The original lets the
     * player remain down/roll injured, then return; Pass 22 will expose the bench
     * so replacing him becomes a deliberate manager action. */
    return severity;
}

static u8 handleCardCeremony(void){
    SwosPlayer *p; s16 foulX,foulY,refTargetX,refTargetY,playerTargetX,playerTargetY;
    if(swosMatch.cardType==SWOS_CARD_NONE){swosMatch.refereeState=SWOS_REF_OFF;return 0u;}
    stopPlayersForRestart();
    if(swosMatch.cardPlayer>=SWOS_PLAYER_COUNT){swosMatch.cardType=SWOS_CARD_NONE;swosMatch.refereeState=SWOS_REF_OFF;return 0u;}
    p=&swosMatch.players[swosMatch.cardPlayer];
    foulX=swosMatch.restartX; foulY=swosMatch.restartY;
    refTargetX=clamp16((s16)(foulX+14),FIELD_L+4,FIELD_R-4);
    refTargetY=clamp16((s16)(foulY+3),FIELD_T+4,FIELD_B-4);
    playerTargetX=clamp16((s16)(foulX+10),FIELD_L+4,FIELD_R-4);
    playerTargetY=foulY;
    if(swosMatch.refereeState==SWOS_REF_OFF)startReferee(foulX,foulY);
    focusCamera((s16)((playerTargetX+swosMatch.refereeX)/2),(s16)((playerTargetY+swosMatch.refereeY)/2),2u);

    if(swosMatch.refereeState==SWOS_REF_INCOMING){
        s16 dx=(s16)(refTargetX-swosMatch.refereeX),dy=(s16)(refTargetY-swosMatch.refereeY);
        swosMatch.refereeX=(s16)(swosMatch.refereeX+sign16(dx)*(abs16(dx)>12?2:1));
        swosMatch.refereeY=(s16)(swosMatch.refereeY+sign16(dy)*(abs16(dy)>12?2:1));
        /* The booked player also starts walking toward the foul spot. */
        { s16 pdx=(s16)(playerTargetX-p->x),pdy=(s16)(playerTargetY-p->y);
          p->vx=sign16(pdx);p->vy=sign16(pdy);
          if(abs16(pdx)>1)p->x=(s16)(p->x+p->vx);
          if(abs16(pdy)>1)p->y=(s16)(p->y+p->vy); }
        if(abs16(dx)<=1&&abs16(dy)<=1){swosMatch.refereeState=SWOS_REF_WAITING_PLAYER;swosMatch.cardTimer=0;}
        return 1u;
    }
    if(swosMatch.refereeState==SWOS_REF_WAITING_PLAYER){
        s16 dx=(s16)(playerTargetX-p->x),dy=(s16)(playerTargetY-p->y);
        p->vx=sign16(dx);p->vy=sign16(dy);
        if(abs16(dx)>1)p->x=(s16)(p->x+p->vx*(abs16(dx)>16?2:1));
        if(abs16(dy)>1)p->y=(s16)(p->y+p->vy*(abs16(dy)>16?2:1));
        if(abs16(dx)<=REF_CARD_DISTANCE&&abs16(dy)<=REF_CARD_DISTANCE){
            swosMatch.refereeState=SWOS_REF_ABOUT_TO_BOOK;swosMatch.cardTimer=0;
        }
        return 1u;
    }
    if(swosMatch.refereeState==SWOS_REF_ABOUT_TO_BOOK){
        /* One explicit transition tick separates arrival from the visible card. */
        p->vx=p->vy=0;swosMatch.refereeState=SWOS_REF_BOOKING;swosMatch.cardTimer=0;return 1u;
    }
    if(swosMatch.refereeState==SWOS_REF_BOOKING){
        if(swosMatch.cardTimer<REF_CARD_HOLD_TICKS){swosMatch.cardTimer++;return 1u;}
        swosMatch.refereeState=SWOS_REF_LEAVING;swosMatch.cardTimer=0;return 1u;
    }
    if(swosMatch.refereeState==SWOS_REF_LEAVING){
        s16 tx=(swosMatch.refereeX<CENTER_X)?(FIELD_L-12):(FIELD_R+12);
        swosMatch.refereeX=(s16)(swosMatch.refereeX+sign16((s16)(tx-swosMatch.refereeX))*2);
        /* A sent-off player leaves with the referee instead of disappearing at
         * the instant the card is raised. Gameplay is stopped throughout. */
        if(swosMatch.cardType==SWOS_CARD_RED||swosMatch.cardType==SWOS_CARD_SECOND_YELLOW){
            s16 pdx=(s16)((FIELD_L-12)-p->x),pdy=(s16)(CENTER_Y-p->y);
            p->vx=sign16(pdx);p->vy=sign16(pdy);
            if(abs16(pdx)>1)p->x=(s16)(p->x+p->vx*2);
            if(abs16(pdy)>1)p->y=(s16)(p->y+p->vy);
        }
        if(swosMatch.cardTimer++<REF_LEAVE_TICKS)return 1u;
        if(swosMatch.cardType==SWOS_CARD_RED||swosMatch.cardType==SWOS_CARD_SECOND_YELLOW){
            p->flags|=SWOS_PLAYER_SENTOFF;p->vx=p->vy=0;p->x=-20;p->y=CENTER_Y;
            if(swosMatch.pendingSubPlayer==swosMatch.cardPlayer)swosMatch.pendingSubPlayer=SWOS_NO_OWNER;
            if(swosMatch.restartType==SWOS_RESTART_FREEKICK)setupFreeKickWall(swosMatch.restartTeam,swosMatch.restartX,swosMatch.restartY);
            if(swosMatch.controlled==swosMatch.cardPlayer){swosMatch.controlled=nearestFieldToBall(0);swosMatch.controlLock=0;}
        }
        swosMatch.cardType=SWOS_CARD_NONE;swosMatch.cardPlayer=SWOS_NO_OWNER;swosMatch.cardTimer=0;swosMatch.refereeState=SWOS_REF_OFF;
        return 1u;
    }
    return 1u;
}

static void commitFoul(u8 fouler,u8 victim,u8 strong,u8 behind){
    u8 ft=teamOf(&swosMatch.players[fouler]),awarded=(u8)(ft^1u),injured;s16 x=swosMatch.players[victim].x,y=swosMatch.players[victim].y;
    if(swosMatch.fouls[ft]<99u)swosMatch.fouls[ft]++;
    queueCard(fouler,victim,strong,behind);injured=maybeInjure(victim,fouler);
    if(!injured){swosMatch.players[victim].state=SWOS_PSTATE_RECOVER;swosMatch.players[victim].timer=3u;swosMatch.players[victim].phase=(u8)((swosMatch.players[victim].phase&SWOS_PHASE_COUNT)|SWOS_PHASE_DOWN);}
    if(foulIsPenalty(ft,x,y))beginRestart(SWOS_RESTART_PENALTY,awarded,CENTER_X,teamAttacksDown(awarded)?PENALTY_SPOT_BOTTOM:PENALTY_SPOT_TOP);
    else beginRestart(SWOS_RESTART_FREEKICK,awarded,clamp16(x,FIELD_L+4,FIELD_R-4),clamp16(y,FIELD_T+4,FIELD_B-4));
    if(swosMatch.cardType!=SWOS_CARD_NONE)startReferee(x,y);
}

static u8 rosterLocalOnField(u8 team,u8 local){
    u8 first=(u8)(team*SWOS_TEAM_SIZE);
    for(u8 role=0;role<SWOS_TEAM_SIZE;role++)
        if(rosterLocalForSlot((u8)(first+role))==local)return 1u;
    return 0u;
}

static u8 chooseBenchReplacement(u8 team,u8 role){
    u8 best=SWOS_NO_OWNER,bestScore=0u;
    for(u8 benchPos=11u;benchPos<16u;benchPos++){
        u8 local=TeamDb_RosterOrder(team,benchPos),score;
        if(rosterLocalOnField(team,local))continue;
        if(role<=4u){
            score=(u8)(rosterTackling(team,local)*3u+rosterSpeed(team,local)+rosterHeading(team,local));
        }else if(role<=8u){
            score=(u8)(rosterPassing(team,local)*2u+rosterControl(team,local)*2u+rosterSpeed(team,local));
        }else{
            score=(u8)(rosterFinishing(team,local)*3u+rosterShooting(team,local)*2u+rosterHeading(team,local));
        }
        if(best==SWOS_NO_OWNER||score>bestScore){best=local;bestScore=score;}
    }
    return best;
}

static u8 handleSubstitution(void){
    u8 idx=swosMatch.pendingSubPlayer,team,replacement,role; SwosPlayer *p; s16 tx,ty;
    if(idx==SWOS_NO_OWNER)return 0u;
    if(idx>=SWOS_PLAYER_COUNT){swosMatch.pendingSubPlayer=SWOS_NO_OWNER;return 0u;}
    if(swosMatch.cardType!=SWOS_CARD_NONE)return 0u;
    p=&swosMatch.players[idx];team=teamOf(p);
    if(swosMatch.substitutions[team]>=SWOS_MAX_SUBSTITUTIONS){swosMatch.pendingSubPlayer=SWOS_NO_OWNER;return 0u;}
    stopPlayersForRestart();

    /* Phase 1: let the injured player remain down long enough for the incident
     * to register visually. No identity changes happen during assessment. */
    if(swosMatch.substitutionTimer<INJURY_ASSESS_TICKS){
        p->state=SWOS_PSTATE_RECOVER;p->timer=3u;p->phase=(u8)((p->phase&SWOS_PHASE_COUNT)|SWOS_PHASE_DOWN);p->vx=p->vy=0;
        focusCamera(p->x,p->y,2u);swosMatch.substitutionTimer++;return 1u;
    }

    /* Phase 2: the outgoing player walks to the halfway-line touchline, mirroring
     * the original SWOS substitution staging instead of teleporting away. */
    if((swosMatch.substitutionTimer&SUB_INCOMING_FLAG)==0u){
        s16 dx=(s16)(SUB_TOUCHLINE_X-p->x),dy=(s16)(CENTER_Y-p->y);
        p->state=SWOS_PSTATE_NORMAL;p->phase&=SWOS_PHASE_COUNT;p->vx=sign16(dx);p->vy=sign16(dy);
        if(abs16(dx)>2)p->x=(s16)(p->x+sign16(dx)*(abs16(dx)>20?SUB_WALK_SPEED:2));else p->x=SUB_TOUCHLINE_X;
        if(abs16(dy)>2)p->y=(s16)(p->y+sign16(dy)*(abs16(dy)>20?SUB_WALK_SPEED:2));else p->y=CENTER_Y;
        focusCamera(p->x,p->y,2u);
        if(p->x!=SUB_TOUCHLINE_X||p->y!=CENTER_Y){p->phase=(u8)((p->phase+1u)&SWOS_PHASE_COUNT);if(swosMatch.substitutionTimer<127u)swosMatch.substitutionTimer++;return 1u;}
        role=roleOf(p);
        if((swosMatch.showStats&0xf0u)==MANAGE_MANUAL_SUB){
            replacement=(u8)(swosMatch.showStats&MANAGE_VALUE_MASK);
            if(replacement>=16u||rosterLocalOnField(team,replacement))replacement=SWOS_NO_OWNER;
        }else replacement=chooseBenchReplacement(team,role);
        if(replacement==SWOS_NO_OWNER){swosMatch.pendingSubPlayer=SWOS_NO_OWNER;swosMatch.substitutionTimer=0;swosMatch.showStats=0u;return 0u;}
        setRosterLocalForSlot(idx,replacement);
        swosMatch.showStats=0u; /* release the packed manual-replacement latch */
        p->flags=(u8)((team?SWOS_TEAM_BIT:0u)|role);p->vx=p->vy=0;
        /* Incoming player starts where the outgoing player left the field. */
        p->x=SUB_TOUCHLINE_X;p->y=CENTER_Y;p->dir=attackingDir(team);p->state=SWOS_PSTATE_NORMAL;p->phase=0;
        swosMatch.substitutions[team]++;swosMatch.substitutionTimer=SUB_INCOMING_FLAG;
        return 1u;
    }

    /* Phase 3: incoming substitute visibly enters and runs to the team's current
     * tactical location. Once there, reconstruct the pending restart/taker. */
    role=roleOf(p);tacticTarget(team,role,tacticBallQuadrant(team),swosMatch.teamTactic[team],&tx,&ty);
    {
        s16 dx=(s16)(tx-p->x),dy=(s16)(ty-p->y);
        p->vx=sign16(dx);p->vy=sign16(dy);
        if(abs16(dx)>2)p->x=(s16)(p->x+p->vx*(abs16(dx)>18?4:2));else p->x=tx;
        if(abs16(dy)>2)p->y=(s16)(p->y+p->vy*(abs16(dy)>18?4:2));else p->y=ty;
        if(p->x!=tx||p->y!=ty)p->phase=(u8)((p->phase+1u)&SWOS_PHASE_COUNT);
        p->dir=directionFromVector(sign16(dx),sign16(dy),p->dir);focusCamera(p->x,p->y,2u);
    }
    if(p->x!=tx||p->y!=ty)return 1u;
    p->vx=p->vy=0;
    swosMatch.pendingSubPlayer=SWOS_NO_OWNER;swosMatch.substitutionTimer=0;
    swosMatch.penaltyGoals[0]=swosMatch.penaltyGoals[1]=0;swosMatch.penaltyAttempts[0]=swosMatch.penaltyAttempts[1]=0;swosMatch.penaltyTeam=0;swosMatch.penaltyLive=0;
    if(swosMatch.restartType!=SWOS_RESTART_NONE)beginRestart(swosMatch.restartType,swosMatch.restartTeam,swosMatch.restartX,swosMatch.restartY);
    return 1u;
}

static u8 managementPlayerActive(u8 slot){
    if(slot>=SWOS_TEAM_SIZE)return 0u;
    return playerActive(&swosMatch.players[slot]);
}

static u8 managementNextSlot(u8 slot,s8 step){
    for(u8 n=0;n<SWOS_TEAM_SIZE;n++){
        if(step>0)slot=(u8)((slot+1u)%SWOS_TEAM_SIZE);
        else slot=(slot==0u)?(SWOS_TEAM_SIZE-1u):(u8)(slot-1u);
        if(managementPlayerActive(slot))return slot;
    }
    return 0u;
}

static u8 managementBenchAvailable(u8 orderPos){
    u8 local;
    if(orderPos<11u||orderPos>=16u)return 0u;
    local=TeamDb_RosterOrder(0u,orderPos);
    return (u8)(local<16u&&!rosterLocalOnField(0u,local));
}

static u8 managementNextBench(u8 orderPos,s8 step){
    for(u8 n=0;n<5u;n++){
        if(step>0)orderPos=(orderPos>=15u)?11u:(u8)(orderPos+1u);
        else orderPos=(orderPos<=11u)?15u:(u8)(orderPos-1u);
        if(managementBenchAvailable(orderPos))return orderPos;
    }
    return 11u;
}

static u8 managementFirstBench(void){
    for(u8 pos=11u;pos<16u;pos++)if(managementBenchAvailable(pos))return pos;
    return 11u;
}

static u8 managementCanOpen(void){
    if(swosMatch.matchPhase!=SWOS_MATCH_PLAY)return 0u;
    if(swosMatch.restartType==SWOS_RESTART_NONE)return 0u;
    if(swosMatch.cardType!=SWOS_CARD_NONE||swosMatch.refereeState!=SWOS_REF_OFF)return 0u;
    if(swosMatch.pendingSubPlayer!=SWOS_NO_OWNER)return 0u;
    if(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG)return 0u;
    return 1u;
}

static u8 handleManagement(u16 pressed){
    u8 page=(u8)(swosMatch.showStats&0xf0u),value=(u8)(swosMatch.showStats&MANAGE_VALUE_MASK);
    if((swosMatch.showStats&MANAGE_ACTIVE_FLAG)==0u){
        if((pressed&SWIN_X)&&managementCanOpen()){
            swosMatch.showStats=(u8)(MANAGE_ACTIVE_FLAG|(swosMatch.teamTactic[0]&MANAGE_VALUE_MASK));
            swosMatch.substitutionTimer=managementFirstBench();
            stopPlayersForRestart();
            return 1u;
        }
        return 0u;
    }

    stopPlayersForRestart();
    if(swosMatch.restartType!=SWOS_RESTART_NONE)focusCamera(swosMatch.restartX,swosMatch.restartY,3u);
    if((pressed&SWIN_B)||(pressed&SWIN_X)){
        swosMatch.showStats=0u;swosMatch.substitutionTimer=0u;return 1u;
    }

    if(pressed&SWIN_Y){
        if(page&MANAGE_SUB_FLAG){
            swosMatch.showStats=(u8)(MANAGE_ACTIVE_FLAG|(swosMatch.teamTactic[0]&MANAGE_VALUE_MASK));
        }else{
            u8 slot=(swosMatch.controlled<SWOS_TEAM_SIZE&&managementPlayerActive(swosMatch.controlled))?swosMatch.controlled:1u;
            if(!managementPlayerActive(slot))slot=managementNextSlot(slot,1);
            swosMatch.substitutionTimer=managementFirstBench();
            swosMatch.showStats=(u8)(MANAGE_ACTIVE_FLAG|MANAGE_SUB_FLAG|(slot&MANAGE_VALUE_MASK));
        }
        return 1u;
    }

    if(page&MANAGE_SUB_FLAG){
        u8 slot=value,bench=swosMatch.substitutionTimer;
        if(pressed&SWIN_UP)slot=managementNextSlot(slot,-1);
        if(pressed&SWIN_DOWN)slot=managementNextSlot(slot,1);
        if(pressed&SWIN_LEFT)bench=managementNextBench(bench,-1);
        if(pressed&SWIN_RIGHT)bench=managementNextBench(bench,1);
        swosMatch.substitutionTimer=bench;
        swosMatch.showStats=(u8)(MANAGE_ACTIVE_FLAG|MANAGE_SUB_FLAG|(slot&MANAGE_VALUE_MASK));
        if(pressed&SWIN_A){
            if(swosMatch.substitutions[0]>=SWOS_MAX_SUBSTITUTIONS||!managementBenchAvailable(bench))return 1u;
            {u8 replacement=TeamDb_RosterOrder(0u,bench);
             swosMatch.pendingSubPlayer=slot;
             /* A voluntary change starts at the walk-off phase; there was no injury
              * to assess. The chosen 0..15 roster identity is latched in showStats. */
             swosMatch.showStats=(u8)(MANAGE_MANUAL_SUB|(replacement&MANAGE_VALUE_MASK));
             swosMatch.substitutionTimer=INJURY_ASSESS_TICKS;}
            return 0u; /* handleSubstitution() may begin the visible exit this tick */
        }
        return 1u;
    }

    if(pressed&SWIN_LEFT)value=(value==0u)?(SWOS_TACTIC_COUNT-1u):(u8)(value-1u);
    if(pressed&SWIN_RIGHT)value=(u8)((value+1u)%SWOS_TACTIC_COUNT);
    swosMatch.showStats=(u8)(MANAGE_ACTIVE_FLAG|(value&MANAGE_VALUE_MASK));
    if(pressed&SWIN_A){
        swosMatch.teamTactic[0]=value;
        swosMatch.showStats=0u;swosMatch.substitutionTimer=0u;
        /* Rebuild the current dead-ball shape immediately so the newly selected
         * original SWOS tactic is visible before play restarts. */
        if(swosMatch.restartType!=SWOS_RESTART_NONE)
            beginRestart(swosMatch.restartType,swosMatch.restartTeam,swosMatch.restartX,swosMatch.restartY);
        return 1u;
    }
    return 1u;
}

static u16 periodEndSeconds(void){
    u16 normal=(u16)((u16)SWOS_HALF_SECONDS*2u);
    if(swosMatch.period==0u)return SWOS_HALF_SECONDS;
    if(swosMatch.period==1u)return normal;
    if(swosMatch.period==2u)return (u16)(normal+SWOS_EXTRA_HALF_SECONDS);
    return (u16)(normal+(u16)SWOS_EXTRA_HALF_SECONDS*2u);
}

/* SWOS gameTime.cpp prolongs 45/90/105/120 while play is stopped, while the
 * ball is in either penalty area, or while the team attacking the current half
 * was the last side to play the ball. The clock itself stays on the boundary. */
static u8 periodShouldContinue(void){
    u8 lastTeam,topDef,attacking;
    if(swosMatch.restartType!=SWOS_RESTART_NONE || swosMatch.cardType!=SWOS_CARD_NONE ||
       swosMatch.refereeState!=SWOS_REF_OFF || swosMatch.pendingSubPlayer!=SWOS_NO_OWNER)return 1u;
    if(swosMatch.ball.y<=PENALTY_TOP_B || swosMatch.ball.y>=PENALTY_BOTTOM_T)return 1u;
    if(swosMatch.ball.owner!=SWOS_NO_OWNER)lastTeam=teamOf(&swosMatch.players[swosMatch.ball.owner]);
    else if(swosMatch.ball.lastTouch!=SWOS_NO_OWNER)lastTeam=teamOf(&swosMatch.players[swosMatch.ball.lastTouch]);
    else return 0u;
    topDef=topDefendingTeam();
    attacking=(swosMatch.ball.y<CENTER_Y)?(u8)(topDef^1u):topDef;
    return (u8)(lastTeam==attacking);
}

static void beginMatchBreak(u8 phase){
    swosMatch.matchPhase=phase;swosMatch.breakTimer=0;swosMatch.periodOverTicks=0;
    if(phase==SWOS_MATCH_HALFTIME||phase==SWOS_MATCH_FULLTIME)swosMatch.showStats=1u;
    swosMatch.kickPlayer=SWOS_NO_OWNER;swosMatch.kickTimer=0;
    swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.restartPlayer=SWOS_NO_OWNER;
    swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.vx=swosMatch.ball.vy=swosMatch.ball.vz=0;
    stopPlayersForRestart();snapCamera(CENTER_X,CENTER_Y);
}

static void endCurrentPeriod(void){
    if(swosMatch.period==0u){beginMatchBreak(SWOS_MATCH_HALFTIME);return;}
    if(swosMatch.period==1u){
#if SWOS_KNOCKOUT_MATCH
        if(swosMatch.score[0]==swosMatch.score[1]){beginMatchBreak(SWOS_MATCH_EXTRA_TIME);return;}
#endif
        beginMatchBreak(SWOS_MATCH_FULLTIME);return;
    }
    if(swosMatch.period==2u){beginMatchBreak(SWOS_MATCH_EXTRA_HALFTIME);return;}
#if SWOS_ENABLE_PENALTIES
    if(swosMatch.score[0]==swosMatch.score[1]){startPenaltyShootout();return;}
#endif
    beginMatchBreak(SWOS_MATCH_FULLTIME);
}

static u8 handleMatchBreak(u16 pressed){
    u8 phase=swosMatch.matchPhase;
    if(phase==SWOS_MATCH_PLAY || phase==SWOS_MATCH_PENALTIES)return 0u;
    stopPlayersForRestart();snapCamera(CENTER_X,CENTER_Y);
    if(phase==SWOS_MATCH_FULLTIME)return 1u;
    if(swosMatch.breakTimer<255u)swosMatch.breakTimer++;
    if(!((pressed&(SWIN_A|SWIN_B|SWIN_START))||swosMatch.breakTimer>=MATCH_BREAK_TICKS))return 1u;
    swosMatch.breakTimer=0;swosMatch.periodOverTicks=0;swosMatch.showStats=0u;
    if(phase==SWOS_MATCH_HALFTIME){
        swosMatch.period=1u;swosMatch.half^=1u;swosMatch.matchPhase=SWOS_MATCH_PLAY;SWOS_ResetKickoff(1u);
    }else if(phase==SWOS_MATCH_EXTRA_TIME){
        /* Original SWOS randomizes the extra-time end and starting team. Keep
         * deterministic AVR replays while retaining the same structural reset. */
        swosMatch.period=2u;swosMatch.half=0u;swosMatch.matchPhase=SWOS_MATCH_PLAY;SWOS_ResetKickoff(0u);
    }else if(phase==SWOS_MATCH_EXTRA_HALFTIME){
        swosMatch.period=3u;swosMatch.half^=1u;swosMatch.matchPhase=SWOS_MATCH_PLAY;SWOS_ResetKickoff(1u);
    }
    return 1u;
}

static void tacklePossession(void){
    u8 owner=swosMatch.ball.owner;
    if(owner==SWOS_NO_OWNER) return;
    {
        SwosPlayer *op=&swosMatch.players[owner]; u8 ot=teamOf(op);
        for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
            SwosPlayer *p=&swosMatch.players[i];
            if(!playerActive(p) || teamOf(p)==ot || p->state!=SWOS_PSTATE_TACKLE) continue;
            if(abs16((s16)(p->x-op->x))<=3 && abs16((s16)(p->y-op->y))<=3){
                u8 strong=(u8)(p->timer>=TACKLE_STRONG_TIMER_MIN);
                u8 atk=playerTackling(i),ctl=playerControl(owner);
                u8 roll=(u8)((swosMatch.tick+i*3u+owner)&3u);
                u8 attackScore=(u8)(atk+roll+(strong?2u:0u));
                if(attackScore>=(u8)(ctl+1u)){
                    s8 vx,vy;u8 speed=(u8)(strong?(4u+(atk>=6u)):(2u+(atk>=6u)));
                    swosMatch.kickPlayer=SWOS_NO_OWNER;swosMatch.kickTimer=0;
                    /* Original SWOS has separate weak/strong tackle-ball paths:
                     * weak contact sends the ball at roughly 75% of player pace,
                     * strong contact at roughly 125%, and the player's steering
                     * direction can deflect the ball. Our 8-way velocity model
                     * keeps exactly those visible relationships. */
                    kickVector(p->dir,speed,&vx,&vy);
                    swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.ownerTicks=0;swosMatch.ball.lastTouch=i;
                    swosMatch.ball.x=(s16)(op->x+dxFor(p->dir));swosMatch.ball.y=(s16)(op->y+dyFor(p->dir));
                    swosMatch.ball.vx=vx;swosMatch.ball.vy=vy;
                    swosMatch.ball.target=i;swosMatch.ball.phase=0;swosMatch.ball.z=strong?1:0;swosMatch.ball.vz=0;swosMatch.ball.spinTicks=0;
                    op->state=SWOS_PSTATE_RECOVER;op->timer=(u8)(strong?4u:2u);op->phase=(u8)((op->phase&SWOS_PHASE_COUNT)|SWOS_PHASE_DOWN);op->vx=op->vy=0;
                    /* Original SWOS calls its injury test whenever a player is
                     * tackled, not only after a foul. Legal challenges can hurt. */
                    maybeInjure(owner,i);
                    /* Better tacklers recover from their own challenge faster,
                     * mirroring the original tackle-downtime table. */
                    p->state=SWOS_PSTATE_RECOVER;p->timer=(u8)(strong?(atk>=6u?1u:2u):1u);p->vx=p->vy=0;
                    if(teamOf(p)==0u){swosMatch.controlled=i;swosMatch.controlLock=8u;}
                }else{
                    /* A failed committed slide is a foul. A weak standing poke
                     * can simply lose the contest unless it comes from behind
                     * or hits the deterministic foul quarter. */
                    u8 behind=(u8)(dirDifference(p->dir,op->dir)<=1u);
                    if(strong || behind || (((u8)(swosMatch.tick+i+owner))&3u)==0u)commitFoul(i,owner,strong,behind);
                    else{p->state=SWOS_PSTATE_RECOVER;p->timer=1u;p->vx=p->vy=0;}
                }
                return;
            }
        }
    }
}

static void shoulderContact(void){
    u8 owner=swosMatch.ball.owner;
    if(owner==SWOS_NO_OWNER || roleOf(&swosMatch.players[owner])==0u || swosMatch.ball.ownerTicks<4u)return;
    {
        SwosPlayer *op=&swosMatch.players[owner];u8 ot=teamOf(op),first=(u8)((ot^1u)*SWOS_TEAM_SIZE);
        if(op->state!=SWOS_PSTATE_NORMAL)return;
        for(u8 r=1u;r<SWOS_TEAM_SIZE;r++){
            u8 i=(u8)(first+r);SwosPlayer *p=&swosMatch.players[i];
            if(!playerActive(p)||p->state!=SWOS_PSTATE_NORMAL)continue;
            if(abs16((s16)(p->x-op->x))>2||abs16((s16)(p->y-op->y))>2)continue;
            /* Ordinary shoulder contact should matter without becoming another
             * hidden tackle button. Resolve only occasionally while bodies are
             * actually moving into one another. */
            if(!(p->vx||p->vy) || (((u8)(swosMatch.tick+owner+i))&7u)!=0u)return;
            if((u8)(playerTackling(i)+((swosMatch.tick+i)&3u))>(u8)(playerControl(owner)+2u)){
                s8 vx,vy;kickVector(p->dir,2u,&vx,&vy);
                swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.ownerTicks=0;swosMatch.ball.x=op->x;swosMatch.ball.y=op->y;
                swosMatch.ball.vx=vx;swosMatch.ball.vy=vy;swosMatch.ball.z=0;swosMatch.ball.vz=0;swosMatch.ball.target=SWOS_NO_OWNER;
                swosMatch.ball.lastTouch=i;swosMatch.ball.phase=0;swosMatch.ball.spinTicks=0;
                op->state=SWOS_PSTATE_RECOVER;op->timer=1u;op->vx=op->vy=0;
            }else{
                /* Successful shielding produces a visible one-pixel separation
                 * instead of letting the sprites occupy exactly the same spot. */
                p->x=(s16)(p->x-dxFor(p->dir));p->y=(s16)(p->y-dyFor(p->dir));keepInField(p);
            }
            return;
        }
    }
}

static void acquireLooseBall(void){
    SwosBall *b=&swosMatch.ball;
    if(b->owner!=SWOS_NO_OWNER) return;
    if(b->z>3) return;
    /* A tackle/pass target gets a two-tick contact window before anybody may
     * claim the ball. This makes the ball visibly separate from the tackled
     * carrier and also prevents an immediate one-tick ownership flip. */
    if(b->target!=SWOS_NO_OWNER && b->phase<2u)return;
    if(b->phase<2u && (b->vx||b->vy)) return;
    {
        u8 best=SWOS_NO_OWNER;u16 bestScore=0xffffu;
        for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
            SwosPlayer *p=&swosMatch.players[i]; u8 role=roleOf(p); u16 d,score;
            if(!playerActive(p))continue;
            if(i==b->lastTouch&&b->phase<3u)continue;
            if(role==0u && !ballInKeeperArea(teamOf(p),b->x,b->y))continue;
            s16 rx=(role==0u)?3:((i==b->target)?4:2);
            s16 ry=(role==0u)?3:((i==b->target)?4:2);
            if(p->state==SWOS_PSTATE_RECOVER) continue;
            if(abs16((s16)(p->x-b->x))>rx || abs16((s16)(p->y-b->y))>ry) continue;
            d=distanceManhattan(p,b->x,b->y);
            /* Do not make loose-ball ownership purely magnetic/nearest-player.
             * Ball control and an anticipated pass target break close contests;
             * keepers retain a strong claim priority in their catch radius. */
            score=(u16)(d*8u+(role==0u?0u:(7u-playerControl(i))));
            if(i==b->target && score>=3u)score=(u16)(score-3u);
            if(score<bestScore){bestScore=score;best=i;}
        }
        if(best!=SWOS_NO_OWNER){
            SwosPlayer *p=&swosMatch.players[best];u8 role=roleOf(p);
            u8 ax=(u8)abs16(b->vx),ay=(u8)abs16(b->vy),pace=(ax>ay?ax:ay);
            if(b->z)pace=(u8)(pace+2u);
            if(role!=0u){
                u8 ctl=playerControl(best),limit=(u8)(3u+ctl+(best==b->target));
                if(pace>limit){
                    u8 excess=(u8)(pace-limit);u8 chance=(u8)(excess>=4u?7u:(u8)(excess*2u));
                    if((((u8)(swosMatch.tick+best*5u+b->phase))&7u)<chance){
                        /* Heavy first touch: player gets a touch but not instant
                         * possession. Cushion/deflect it in the facing direction,
                         * then let the same player or an opponent contest it. */
                        s8 vx,vy;u8 sp=(u8)(1u+(excess>=2u)+(excess>=4u));
                        kickVector(p->dir,sp,&vx,&vy);b->vx=vx;b->vy=vy;b->z=0;b->vz=0;
                        b->lastTouch=best;b->target=best;b->phase=0;b->spinTicks=0;
                        return;
                    }
                }
            }
            b->owner=best;b->ownerTicks=0;b->vx=b->vy=0;
            b->z=0;b->vz=0;b->target=SWOS_NO_OWNER;b->lastTouch=best;
            if(role==0u){u8 t=teamOf(p);swosMatch.keeperAction[t]=KEEPER_ACT_SMOTHER;swosMatch.keeperTimer[t]=7u;p->vx=p->vy=0;}
        }
    }
}

static void stopPlayersForRestart(void){
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        SwosPlayer *p=&swosMatch.players[i];p->vx=p->vy=0;
        if((p->flags&SWOS_PLAYER_INJURED)&&(p->phase&SWOS_PHASE_DOWN))continue;
        p->state=SWOS_PSTATE_NORMAL;p->timer=0;p->phase&=SWOS_PHASE_COUNT;
    }
}

static void setupFreeKickWall(u8 attackingTeam,s16 x,s16 y){
    u8 defending=(u8)(attackingTeam^1u),first=(u8)(defending*SWOS_TEAM_SIZE),chosen[3]={SWOS_NO_OWNER,SWOS_NO_OWNER,SWOS_NO_OWNER};
    u8 down=teamAttacksDown(attackingTeam);
    s16 goalDist=down?(s16)(FIELD_B-y):(s16)(y-FIELD_T);
    u8 count=(goalDist<125)?3u:((goalDist<190)?2u:0u);
    s16 wy=(s16)(y+(down?FREEKICK_WALL_DISTANCE:-FREEKICK_WALL_DISTANCE));
    wy=clamp16(wy,FIELD_T+8,FIELD_B-8);
    for(u8 slot=0;slot<count;slot++){
        u8 best=SWOS_NO_OWNER;u16 bd=0xffffu;
        for(u8 r=1;r<SWOS_TEAM_SIZE;r++){
            u8 i=(u8)(first+r);SwosPlayer *p=&swosMatch.players[i];u8 used=0;u16 d;
            if(!playerActive(p)||p->state!=SWOS_PSTATE_NORMAL)continue;
            for(u8 k=0;k<slot;k++)if(chosen[k]==i)used=1;
            if(used)continue;
            d=distanceManhattan(p,x,wy);
            if(d<bd){bd=d;best=i;}
        }
        if(best!=SWOS_NO_OWNER){
            SwosPlayer *p=&swosMatch.players[best];s16 off=(s16)((s16)slot*FREEKICK_WALL_SPACING-((s16)(count-1u)*FREEKICK_WALL_SPACING)/2);
            chosen[slot]=best;p->x=clamp16((s16)(x+off),FIELD_L+4,FIELD_R-4);p->y=wy;p->vx=p->vy=0;
            p->dir=directionFromVector(sign16((s16)(x-p->x)),sign16((s16)(y-p->y)),p->dir);
        }
    }
}

/* Pass 19: set pieces use different specialists and shapes rather than merely
 * freezing the ordinary formation around a generic nearest-player taker. */
static u8 bestRestartTaker(u8 type,u8 team,s16 x,s16 y){
    u8 first=(u8)(team*SWOS_TEAM_SIZE),best=SWOS_NO_OWNER;u16 bestScore=0xffffu;
    if(type==SWOS_RESTART_GOALKICK)return first;
    for(u8 r=1;r<SWOS_TEAM_SIZE;r++){
        u8 i=(u8)(first+r);SwosPlayer *p=&swosMatch.players[i];u16 d,score;u8 skill;
        if(!playerActive(p)||p->state!=SWOS_PSTATE_NORMAL)continue;
        d=pointDistance(p->x,p->y,x,y);
        if(type==SWOS_RESTART_PENALTY){
            skill=(u8)(playerFinishing(i)*3u+playerShooting(i)*2u);
            score=(u16)(280u-(u16)skill*7u+(d>>3));
        }else if(type==SWOS_RESTART_CORNER){
            skill=(u8)(playerPassing(i)*3u+playerShooting(i));
            score=(u16)(220u-(u16)skill*4u+(d>>1));
        }else if(type==SWOS_RESTART_FREEKICK){
            skill=(u8)(playerShooting(i)*2u+playerPassing(i)*2u);
            score=(u16)(240u-(u16)skill*4u+(d>>1));
        }else if(type==SWOS_RESTART_THROW){
            skill=(u8)(playerPassing(i)*2u+playerControl(i));
            score=(u16)(180u-(u16)skill*3u+d);
        }else{
            score=d;
        }
        if(score<bestScore){bestScore=score;best=i;}
    }
    return best;
}

static u8 bestHeaderTarget(u8 team,u8 skip,u8 skip2){
    u8 first=(u8)(team*SWOS_TEAM_SIZE),best=SWOS_NO_OWNER,bestSkill=0;
    for(u8 r=1;r<SWOS_TEAM_SIZE;r++){
        u8 i=(u8)(first+r),h;
        if(i==skip||i==skip2||!playerActive(&swosMatch.players[i])||swosMatch.players[i].state!=SWOS_PSTATE_NORMAL)continue;
        h=(u8)(playerHeading(i)*2u+playerFinishing(i));
        if(best==SWOS_NO_OWNER||h>bestSkill){bestSkill=h;best=i;}
    }
    return best;
}

static void setPlayerRestartSpot(u8 i,s16 x,s16 y,u8 face){
    SwosPlayer *p=&swosMatch.players[i];
    if(!playerActive(p)||((p->flags&SWOS_PLAYER_INJURED)&&(p->phase&SWOS_PHASE_DOWN)))return;
    p->x=clamp16(x,FIELD_L+2,FIELD_R-2);p->y=clamp16(y,FIELD_T+2,FIELD_B-2);
    p->vx=p->vy=0;p->dir=face;p->state=SWOS_PSTATE_NORMAL;p->timer=0;
}

static void setupCornerShape(u8 team,u8 taker,s16 x,s16 y){
    (void)y;
    u8 def=(u8)(team^1u),gk=(u8)(def*SWOS_TEAM_SIZE),down=teamAttacksDown(team);
    s16 gy=down?FIELD_B:FIELD_T,inY=(s16)(gy+(down?-19:19));
    s16 farX=(x<CENTER_X)?(GOAL_R+8):(GOAL_L-8),nearX=(x<CENTER_X)?(GOAL_L-4):(GOAL_R+4);
    u8 a=bestHeaderTarget(team,taker,SWOS_NO_OWNER),b=bestHeaderTarget(team,taker,a),c=bestHeaderTarget(team,taker,b);
    if(a!=SWOS_NO_OWNER)setPlayerRestartSpot(a,CENTER_X,inY,down?SWOS_DIR_DOWN:SWOS_DIR_UP);
    if(b!=SWOS_NO_OWNER)setPlayerRestartSpot(b,nearX,(s16)(inY+(down?-7:7)),down?SWOS_DIR_DOWN:SWOS_DIR_UP);
    if(c!=SWOS_NO_OWNER)setPlayerRestartSpot(c,farX,(s16)(inY+(down?6:-6)),down?SWOS_DIR_DOWN:SWOS_DIR_UP);
    setPlayerRestartSpot(gk,CENTER_X,(s16)(gy+(down?-8:8)),attackingDir(def));
    /* Three defenders goal-side of the principal aerial targets. */
    for(u8 r=1;r<=3u;r++){
        u8 di=(u8)(def*SWOS_TEAM_SIZE+r);s16 dx=(r==1u)?CENTER_X:((r==2u)?nearX:farX);
        setPlayerRestartSpot(di,dx,(s16)(inY+(down?5:-5)),attackingDir(def));
    }
}

static void setupThrowShape(u8 team,u8 taker,s16 x,s16 y){
    u8 first=(u8)(team*SWOS_TEAM_SIZE),def=(u8)(team^1u),inside=(x<CENTER_X)?1u:0u,placed=0;
    s16 ix=(s16)(x+(inside?18:-18)),step=teamAttacksDown(team)?16:-16;
    for(u8 r=1;r<SWOS_TEAM_SIZE&&placed<3u;r++){
        u8 i=(u8)(first+r);if(i==taker||!playerActive(&swosMatch.players[i]))continue;
        setPlayerRestartSpot(i,ix,(s16)(y+(placed==0?step:(placed==1?-step:0))),attackingDir(team));placed++;
    }
    /* Nearby defenders mark the three obvious options rather than standing in
     * their ordinary tactic cells during a dead throw. */
    for(u8 r=1;r<=3u;r++){
        u8 i=(u8)(def*SWOS_TEAM_SIZE+r);s16 my=(s16)(y+(r==1u?step:(r==2u?-step:0)));
        setPlayerRestartSpot(i,(s16)(ix+(inside?9:-9)),my,attackingDir(def));
    }
}

static void setupGoalKickShape(u8 team,s16 y){
    u8 first=(u8)(team*SWOS_TEAM_SIZE),down=teamAttacksDown(team);
    s16 ownY=down?FIELD_T:FIELD_B,sy=down?1:-1;
    (void)y;
    /* Back four spread to make both a short outlet and a long kick plausible. */
    setPlayerRestartSpot((u8)(first+1u),FIELD_L+36,(s16)(ownY+sy*38),attackingDir(team));
    setPlayerRestartSpot((u8)(first+2u),CENTER_X-25,(s16)(ownY+sy*48),attackingDir(team));
    setPlayerRestartSpot((u8)(first+3u),CENTER_X+25,(s16)(ownY+sy*48),attackingDir(team));
    setPlayerRestartSpot((u8)(first+4u),FIELD_R-36,(s16)(ownY+sy*38),attackingDir(team));
    setPlayerRestartSpot((u8)(first+5u),CENTER_X-40,(s16)(ownY+sy*86),attackingDir(team));
    setPlayerRestartSpot((u8)(first+6u),CENTER_X+40,(s16)(ownY+sy*86),attackingDir(team));
}

static void setupFreeKickShape(u8 team,u8 taker,s16 x,s16 y){
    (void)x;
    u8 down=teamAttacksDown(team);s16 goalDist=down?(s16)(FIELD_B-y):(s16)(y-FIELD_T);
    if(goalDist<150){
        u8 a=bestHeaderTarget(team,taker,SWOS_NO_OWNER),b=bestHeaderTarget(team,taker,a);
        s16 gy=down?FIELD_B:FIELD_T,ry=(s16)(gy+(down?-24:24));
        if(a!=SWOS_NO_OWNER)setPlayerRestartSpot(a,GOAL_L-6,ry,attackingDir(team));
        if(b!=SWOS_NO_OWNER)setPlayerRestartSpot(b,GOAL_R+6,(s16)(ry+(down?8:-8)),attackingDir(team));
    }
}

static void setupPenaltyShape(u8 team,u8 taker,s16 y){
    u8 def=(u8)(team^1u),gk=(u8)(def*SWOS_TEAM_SIZE),down=teamAttacksDown(team),n=0;
    s16 outsideY=down?(PENALTY_BOTTOM_T-12):(PENALTY_TOP_B+12);
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        if(i==taker||i==gk||!playerActive(&swosMatch.players[i]))continue;
        setPlayerRestartSpot(i,(s16)(CENTER_X-70+(n%7u)*23),
            (s16)(outsideY+(teamAttacksDown(team)?-(s16)((n/7u)*8u):(s16)((n/7u)*8u))),
            attackingDir(teamOf(&swosMatch.players[i])));n++;
    }
    setPlayerRestartSpot(gk,CENTER_X,down?(FIELD_B-8):(FIELD_T+8),attackingDir(def));
    (void)y;
}

static void setupRestartShape(u8 type,u8 team,u8 taker,s16 x,s16 y){
    if(type==SWOS_RESTART_CORNER)setupCornerShape(team,taker,x,y);
    else if(type==SWOS_RESTART_THROW)setupThrowShape(team,taker,x,y);
    else if(type==SWOS_RESTART_GOALKICK)setupGoalKickShape(team,y);
    else if(type==SWOS_RESTART_FREEKICK)setupFreeKickShape(team,taker,x,y);
    else if(type==SWOS_RESTART_PENALTY)setupPenaltyShape(team,taker,y);
}

static void beginRestart(u8 type,u8 team,s16 x,s16 y){
    u8 idx;
    stopPlayersForRestart();swosMatch.kickPlayer=SWOS_NO_OWNER;swosMatch.kickTimer=0;
    if(type==SWOS_RESTART_KICKOFF)idx=nearestFieldToPoint(team,x,y,SWOS_NO_OWNER);
    else idx=bestRestartTaker(type,team,x,y);
    if(idx==SWOS_NO_OWNER)idx=nearestFieldToPoint(team,x,y,SWOS_NO_OWNER);
    swosMatch.restartType=type;swosMatch.restartTeam=team;swosMatch.restartPlayer=idx;swosMatch.restartTimer=0;swosMatch.restartX=x;swosMatch.restartY=y;
    swosMatch.keeperAction[0]=swosMatch.keeperAction[1]=0;swosMatch.keeperTimer[0]=swosMatch.keeperTimer[1]=0;
    swosMatch.ball.x=x;swosMatch.ball.y=y;swosMatch.ball.vx=swosMatch.ball.vy=0;swosMatch.ball.phase=0;
    swosMatch.ball.z=0;swosMatch.ball.vz=0;swosMatch.ball.target=SWOS_NO_OWNER;
    swosMatch.ball.owner=idx;swosMatch.ball.ownerTicks=0;swosMatch.ball.lastTouch=idx;
    if(idx!=SWOS_NO_OWNER){
        SwosPlayer *p=&swosMatch.players[idx];
        if(type==SWOS_RESTART_THROW){
            p->x=(x<=FIELD_L)?(FIELD_L+2):(FIELD_R-2);p->y=y;
            p->dir=(x<=FIELD_L)?SWOS_DIR_RIGHT:SWOS_DIR_LEFT;
        }else if(type==SWOS_RESTART_CORNER){
            p->x=(x<CENTER_X)?(FIELD_L+3):(FIELD_R-3);p->y=(y<CENTER_Y)?(FIELD_T+3):(FIELD_B-3);
            if(y<CENTER_Y)p->dir=(x<CENTER_X)?SWOS_DIR_DOWN_RIGHT:SWOS_DIR_DOWN_LEFT;
            else p->dir=(x<CENTER_X)?SWOS_DIR_UP_RIGHT:SWOS_DIR_UP_LEFT;
        }else if(type==SWOS_RESTART_PENALTY){
            u8 gk=(u8)((team^1u)*SWOS_TEAM_SIZE);SwosPlayer *k=&swosMatch.players[gk];
            u8 down=teamAttacksDown(team);
            p->x=x;p->y=(s16)(y+(down?-5:5));p->dir=attackingDir(team);
            k->x=CENTER_X;k->y=down?(FIELD_B-8):(FIELD_T+8);k->dir=attackingDir((u8)(team^1u));
        }else if(type==SWOS_RESTART_FREEKICK){
            p->dir=attackingDir(team);p->x=(s16)(x-dxFor(p->dir)*3);p->y=(s16)(y-dyFor(p->dir)*3);
        }else{
            p->x=x;p->y=y;p->dir=attackingDir(team);
        }
    }
    setupRestartShape(type,team,idx,x,y);
    /* Shape helpers may reposition the taker, so put the actual dead-ball
     * specialist back on the exact restart spot afterwards. */
    if(idx!=SWOS_NO_OWNER){
        SwosPlayer *p=&swosMatch.players[idx];
        if(type==SWOS_RESTART_THROW){p->x=(x<=FIELD_L)?(FIELD_L+2):(FIELD_R-2);p->y=y;p->dir=(x<=FIELD_L)?SWOS_DIR_RIGHT:SWOS_DIR_LEFT;}
        else if(type==SWOS_RESTART_CORNER){p->x=(x<CENTER_X)?(FIELD_L+3):(FIELD_R-3);p->y=(y<CENTER_Y)?(FIELD_T+3):(FIELD_B-3);}
        else if(type==SWOS_RESTART_PENALTY){u8 down=teamAttacksDown(team);p->x=x;p->y=(s16)(y+(down?-5:5));p->dir=attackingDir(team);}
        else if(type==SWOS_RESTART_FREEKICK){p->dir=attackingDir(team);p->x=(s16)(x-dxFor(p->dir)*3);p->y=(s16)(y-dyFor(p->dir)*3);}
        else if(type==SWOS_RESTART_GOALKICK){p->x=x;p->y=y;p->dir=attackingDir(team);}
    }
    if(type==SWOS_RESTART_FREEKICK)setupFreeKickWall(team,x,y);
    swosMatch.controlled=(team==0u)?idx:nearestFieldToBall(0);
    swosMatch.controlLock=12u;
    swosMatch.cameraLeadX=swosMatch.cameraLeadY=0;
    focusCamera(x,y,3u);
}

static void restartRelease(u16 held,u16 pressed){
    u8 idx=swosMatch.restartPlayer; SwosPlayer *p=&swosMatch.players[idx]; s8 vx=0,vy=0;u8 target=SWOS_NO_OWNER;
    if(swosMatch.restartType==SWOS_RESTART_THROW){
        u8 d=directionFromHeld(held,p->dir);u8 ps=playerPassing(idx);p->dir=d;target=choosePassTarget(idx,d);
        if(pressed&SWIN_B){
            /* Quick/pass throw: find feet with a flatter, shorter arc. */
            if(target!=SWOS_NO_OWNER){SwosPlayer *q=&swosMatch.players[target];vectorToward((s16)(q->x-p->x),(s16)(q->y-p->y),(u8)(3u+(ps>=5u)),&vx,&vy);}
            else kickVector(d,3u,&vx,&vy);
            releaseBallFromEx(idx,vx,vy,5,2,target);
        }else{
            /* Normal fire in original SWOS uses the longer throw animation.
             * Give it extra range/height so A and B are tactically distinct. */
            if(target!=SWOS_NO_OWNER){SwosPlayer *q=&swosMatch.players[target];vectorToward((s16)(q->x-p->x),(s16)(q->y-p->y),(u8)(4u+(ps>=4u)+(ps>=7u)),&vx,&vy);}
            else kickVector(d,(u8)(4u+(ps>=5u)),&vx,&vy);
            releaseBallFromEx(idx,vx,vy,6,3,target);
        }
        p->state=SWOS_PSTATE_THROW;p->timer=(pressed&SWIN_B)?3u:5u;p->vx=p->vy=0;
    }else if(swosMatch.restartType==SWOS_RESTART_CORNER){
        u8 shortCorner=(u8)((pressed&SWIN_B)!=0u);
        if(shortCorner){
            target=nearestFieldToPoint(swosMatch.restartTeam,p->x,p->y,idx);
            if(target!=SWOS_NO_OWNER){SwosPlayer *q=&swosMatch.players[target];vectorToward((s16)(q->x-p->x),(s16)(q->y-p->y),4u,&vx,&vy);}
            else vectorToward((s16)(CENTER_X-p->x),(s16)(CENTER_Y-p->y),4u,&vx,&vy);
            releaseBallFromEx(idx,vx,vy,0,0,target);
        }else{
            s16 gy=(p->y<CENTER_Y)?FIELD_T:FIELD_B;
            s16 tx=CENTER_X,ty=(s16)(gy+(p->y<CENTER_Y?21:-21));
            if(held&SWIN_LEFT)tx=GOAL_L-7;else if(held&SWIN_RIGHT)tx=GOAL_R+7;
            target=nearestFieldToPoint(swosMatch.restartTeam,tx,ty,idx);
            vectorToward((s16)(tx-p->x),(s16)(ty-p->y),(u8)(6u+(playerPassing(idx)>=6u)),&vx,&vy);
            releaseBallFromEx(idx,vx,vy,3,3,target);
        }
    }else if(swosMatch.restartType==SWOS_RESTART_GOALKICK){
        keeperDistribute(idx,(u8)((pressed&SWIN_B)==0u));
    }else if(swosMatch.restartType==SWOS_RESTART_KICKOFF){
        u8 down=teamAttacksDown(swosMatch.restartTeam);
        target=nearestFieldToPoint(swosMatch.restartTeam,(s16)(CENTER_X+12),(s16)(CENTER_Y+(down?8:-8)),idx);
        if(target!=SWOS_NO_OWNER){SwosPlayer *q=&swosMatch.players[target];vectorToward((s16)(q->x-p->x),(s16)(q->y-p->y),4u,&vx,&vy);releaseBallFromEx(idx,vx,vy,0,0,target);}
        else{kickVector(attackingDir(swosMatch.restartTeam),4u,&vx,&vy);releaseBallFromEx(idx,vx,vy,0,0,SWOS_NO_OWNER);}
    }else if(swosMatch.restartType==SWOS_RESTART_FREEKICK){
        if(pressed&SWIN_A){
            u8 d=directionFromHeld(held,p->dir),sh=playerShooting(idx),sp=(u8)(6u+(sh>=5u)+(sh>=7u));p->dir=d;shotVector(idx,d,sp,&vx,&vy);applyShotAccuracy(idx,&vx,&vy);releaseBallFromEx(idx,vx,vy,0,(sh>=6u)?2:1,SWOS_NO_OWNER);recordShotAttempt(idx,vx,vy);
        }else{
            u8 d=directionFromHeld(held,p->dir),ps=playerPassing(idx),sp=(u8)(4u+(ps>=5u)+(ps>=7u));target=choosePassTarget(idx,d);
            if(target!=SWOS_NO_OWNER){SwosPlayer *q=&swosMatch.players[target];vectorToward((s16)(q->x-p->x),(s16)(q->y-p->y),sp,&vx,&vy);releaseBallFromEx(idx,vx,vy,0,0,target);}
            else{kickVector(d,sp,&vx,&vy);releaseBallFromEx(idx,vx,vy,0,0,SWOS_NO_OWNER);}
        }
    }else if(swosMatch.restartType==SWOS_RESTART_PENALTY){
        u8 down=teamAttacksDown(swosMatch.restartTeam),d=down?SWOS_DIR_DOWN:SWOS_DIR_UP,def=(u8)(swosMatch.restartTeam^1u);
        if(swosMatch.restartTeam==0u){
            if(held&SWIN_LEFT)d=down?SWOS_DIR_DOWN_LEFT:SWOS_DIR_UP_LEFT;
            else if(held&SWIN_RIGHT)d=down?SWOS_DIR_DOWN_RIGHT:SWOS_DIR_UP_RIGHT;
        }else{
            /* CPU penalties must not all go through the middle. Better finishers
             * choose a side more often; deterministic tick entropy keeps tests
             * repeatable. */
            u8 r=(u8)((swosMatch.tick+idx*5u+playerFinishing(idx)*3u)&7u);
            if(r<3u)d=down?SWOS_DIR_DOWN_LEFT:SWOS_DIR_UP_LEFT;
            else if(r<6u)d=down?SWOS_DIR_DOWN_RIGHT:SWOS_DIR_UP_RIGHT;
        }
        {u8 sh=playerShooting(idx),sp=(u8)(7u+(sh>=6u)),gk=(u8)(def*SWOS_TEAM_SIZE),ks=TeamDb_GoalieSkill(def);
         {s16 gx=CENTER_X,gy=down?FIELD_B:FIELD_T;if(dxFor(d)<0)gx=GOAL_L+4;else if(dxFor(d)>0)gx=GOAL_R-4;
          p->dir=d;vectorToward((s16)(gx-p->x),(s16)(gy-p->y),sp,&vx,&vy);applyShotAccuracy(idx,&vx,&vy);}
         /* CPU keeper reads the taker's body/ball direction with a skill-based
          * chance. A correct read starts the dive immediately rather than waiting
          * for the generic open-play projection one tick later. */
         if(def==1u&&d!=(down?SWOS_DIR_DOWN:SWOS_DIR_UP)){
             u8 correct=(u8)(((swosMatch.tick+gk+idx)&7u)<ks),right=(u8)(d==SWOS_DIR_DOWN_RIGHT||d==SWOS_DIR_UP_RIGHT);
             if(!correct)right^=1u;
             swosMatch.keeperAction[def]=1u;swosMatch.keeperTimer[def]=KEEPER_DIVE_TICKS;
             swosMatch.players[gk].vx=right?2:-2;swosMatch.players[gk].dir=right?SWOS_DIR_RIGHT:SWOS_DIR_LEFT;
         }
         releaseBallFromEx(idx,vx,vy,0,2,SWOS_NO_OWNER);recordShotAttempt(idx,vx,vy);}
        if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES)swosMatch.penaltyLive=1u;
    }else{return;}
    if(swosMatch.restartType!=SWOS_RESTART_GOALKICK && target<SWOS_TEAM_SIZE){
        swosMatch.controlled=target;swosMatch.controlLock=12u;
    }
    swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.restartTimer=0;swosMatch.controlLock=4u;
}

static u8 handleRestart(u16 held,u16 pressed){
    if(swosMatch.restartType==SWOS_RESTART_NONE)return 0u;
    if(swosMatch.restartTimer<255u)swosMatch.restartTimer++;
    stopPlayersForRestart();
    if(swosMatch.restartPlayer!=SWOS_NO_OWNER){
        SwosPlayer *p=&swosMatch.players[swosMatch.restartPlayer];
        swosMatch.ball.owner=swosMatch.restartPlayer;swosMatch.ball.ownerTicks=0;
        swosMatch.ball.vx=swosMatch.ball.vy=0;swosMatch.ball.vz=0;swosMatch.ball.target=SWOS_NO_OWNER;swosMatch.ball.spinTicks=0;
        if(swosMatch.restartType==SWOS_RESTART_THROW){
            swosMatch.ball.x=(s16)(p->x+dxFor(p->dir));swosMatch.ball.y=(s16)(p->y+dyFor(p->dir));swosMatch.ball.z=5;
        }else{
            swosMatch.ball.x=swosMatch.restartX;swosMatch.ball.y=swosMatch.restartY;swosMatch.ball.z=0;
        }
        if(swosMatch.restartType==SWOS_RESTART_KICKOFF)snapCamera(CENTER_X,CENTER_Y);
        else focusCamera(swosMatch.ball.x,swosMatch.ball.y,3u);
        /* When the CPU takes a penalty, player 1 controls the goalkeeper's
         * pre-kick position. This was previously a completely passive sequence. */
        if(swosMatch.restartType==SWOS_RESTART_PENALTY&&swosMatch.restartTeam==1u){
            SwosPlayer *hk=&swosMatch.players[0];s16 gx=hk->x;
            if(held&SWIN_LEFT)gx-=2;else if(held&SWIN_RIGHT)gx+=2;
            hk->x=clamp16(gx,GOAL_L-8,GOAL_R+8);
            hk->dir=(held&SWIN_LEFT)?SWOS_DIR_LEFT:((held&SWIN_RIGHT)?SWOS_DIR_RIGHT:hk->dir);
        }
        if(swosMatch.restartTeam==0u
#ifdef SWOS_COPROC_BUILD
           || g_p2_enabled
#endif
        ){
            u16 rh = held, rp = pressed;
#ifdef SWOS_COPROC_BUILD
            if(swosMatch.restartTeam!=0u){ rh=g_p2_held; rp=g_p2_pressed; g_p2_controlled=swosMatch.restartPlayer; }
            else
#endif
            swosMatch.controlled=swosMatch.restartPlayer;
            p->dir=directionFromHeld(rh,p->dir);
            if(swosMatch.restartType==SWOS_RESTART_THROW){
                p->dir=(p->x<CENTER_X)?SWOS_DIR_RIGHT:SWOS_DIR_LEFT;
            }
            {u8 ready=(swosMatch.restartType==SWOS_RESTART_KICKOFF)?KICKOFF_READY_TICKS:
                       ((swosMatch.matchPhase==SWOS_MATCH_PENALTIES&&swosMatch.restartType==SWOS_RESTART_PENALTY)?PENALTY_READY_TICKS:RESTART_READY_TICKS);
            if(swosMatch.restartTimer>=ready && ((rp&(SWIN_A|SWIN_B)) || swosMatch.restartTimer>=RESTART_AUTO_TICKS))restartRelease(rh,rp);}
        }else if(swosMatch.restartTimer>=(swosMatch.restartType==SWOS_RESTART_KICKOFF?KICKOFF_CPU_TICKS:RESTART_CPU_TICKS)){
            u16 cpuPress=SWIN_A;
            if(swosMatch.restartType==SWOS_RESTART_FREEKICK){
                s16 gd=teamAttacksDown(swosMatch.restartTeam)?(s16)(FIELD_B-swosMatch.restartY):(s16)(swosMatch.restartY-FIELD_T);
                if(gd>125||playerShooting(swosMatch.restartPlayer)<4u)cpuPress=SWIN_B;
            }else if(swosMatch.restartType==SWOS_RESTART_THROW){
                cpuPress=((swosMatch.tick+swosMatch.restartPlayer)&1u)?SWIN_A:SWIN_B;
            }else if(swosMatch.restartType==SWOS_RESTART_GOALKICK){
                cpuPress=((swosMatch.tick+swosMatch.restartPlayer)&1u)?SWIN_A:SWIN_B;
            }
            restartRelease(0,cpuPress);
        }
    }
    return 1u;
}

static u8 shootoutFinished(void){
    u8 a0=swosMatch.penaltyAttempts[0],a1=swosMatch.penaltyAttempts[1];
    u8 g0=swosMatch.penaltyGoals[0],g1=swosMatch.penaltyGoals[1];
    if(a0<5u || a1<5u){
        u8 r0=(a0<5u)?(u8)(5u-a0):0u,r1=(a1<5u)?(u8)(5u-a1):0u;
        if(g0>(u8)(g1+r1) || g1>(u8)(g0+r0))return 1u;
        return 0u;
    }
    return (u8)(a0==a1 && g0!=g1);
}

static u8 shootoutShooter(u8 team){
    u8 first=(u8)(team*SWOS_TEAM_SIZE),role=(u8)(10u-(swosMatch.penaltyAttempts[team]%10u));
    u8 idx=(u8)(first+role);
    if(!playerActive(&swosMatch.players[idx]))idx=nearestFieldToPoint(team,CENTER_X,CENTER_Y,SWOS_NO_OWNER);
    return idx;
}

static void startNextShootoutPenalty(void){
    u8 team=swosMatch.penaltyTeam,idx;u8 down; s16 y;
    if(shootoutFinished()){beginMatchBreak(SWOS_MATCH_FULLTIME);return;}
    idx=shootoutShooter(team);down=teamAttacksDown(team);y=down?PENALTY_SPOT_BOTTOM:PENALTY_SPOT_TOP;
    beginRestart(SWOS_RESTART_PENALTY,team,CENTER_X,y);
    if(idx!=SWOS_NO_OWNER && idx!=swosMatch.restartPlayer){
        SwosPlayer *p=&swosMatch.players[idx];u8 gk=(u8)((team^1u)*SWOS_TEAM_SIZE);SwosPlayer *k=&swosMatch.players[gk];
        swosMatch.restartPlayer=idx;swosMatch.ball.owner=idx;swosMatch.ball.lastTouch=idx;
        p->x=CENTER_X;p->y=(s16)(y+(down?-5:5));p->dir=attackingDir(team);
        k->x=CENTER_X;k->y=down?(FIELD_B-8):(FIELD_T+8);k->dir=attackingDir((u8)(team^1u));
    }
    swosMatch.controlled=(team==0u)?swosMatch.restartPlayer:nearestFieldToBall(0u);
    swosMatch.restartTimer=0;swosMatch.penaltyLive=0;
}

static void resolveShootoutPenalty(u8 goal){
    u8 team=swosMatch.penaltyTeam;
    if(goal && swosMatch.penaltyGoals[team]<99u)swosMatch.penaltyGoals[team]++;
    if(swosMatch.penaltyAttempts[team]<99u)swosMatch.penaltyAttempts[team]++;
    swosMatch.penaltyLive=0;swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.ball.owner=SWOS_NO_OWNER;
    swosMatch.ball.vx=swosMatch.ball.vy=swosMatch.ball.vz=0;swosMatch.ball.z=0;
    /* SWOS toggles teamPlayingUp together with the shooting team after every
     * attempt, so both sides take the shootout at the same physical goal. */
    swosMatch.penaltyTeam^=1u;swosMatch.half^=1u;
    startNextShootoutPenalty();
}

static void startPenaltyShootout(void){
    swosMatch.matchPhase=SWOS_MATCH_PENALTIES;swosMatch.breakTimer=0;swosMatch.periodOverTicks=0;
    swosMatch.penaltyGoals[0]=swosMatch.penaltyGoals[1]=0;swosMatch.penaltyAttempts[0]=swosMatch.penaltyAttempts[1]=0;
    swosMatch.penaltyTeam=0u;swosMatch.penaltyLive=0u;swosMatch.half=0u;
    /* SWOS explicitly clears cards/sent-away state before its penalty contest. */
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        swosMatch.players[i].flags&=(u8)~(SWOS_PLAYER_YELLOW|SWOS_PLAYER_SENTOFF);
        placePlayer(i);
    }
    swosMatch.cardType=SWOS_CARD_NONE;swosMatch.cardPlayer=SWOS_NO_OWNER;swosMatch.refereeState=SWOS_REF_OFF;
    swosMatch.pendingSubPlayer=SWOS_NO_OWNER;
    startNextShootoutPenalty();
}

static void scoreGoal(u8 scoringTeam){
    if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES && swosMatch.penaltyLive){
        resolveShootoutPenalty((u8)(scoringTeam==swosMatch.penaltyTeam));return;
    }
    if(swosMatch.score[scoringTeam]<99u) swosMatch.score[scoringTeam]++;
    /* Pass 13 reset all 22 players to kickoff in the exact tick the ball
     * crossed the line. Preserve the goal scene first: freeze the ball in the
     * net, let the scorer/nearest teammate peel away, then set up kickoff. The
     * scoring side is packed into goalNetEnd so this costs no match-state SRAM. */
    swosMatch.goalNetEnd=(u8)((swosMatch.goalNetEnd&SWOS_PITCH_STATE_MASK)|SWOS_GOAL_SEQUENCE_FLAG|(scoringTeam?SWOS_GOAL_TEAM_FLAG:0u)|(teamAttacksDown(scoringTeam)?1u:0u));
    swosMatch.goalNetTimer=SWOS_GOAL_SEQUENCE_TICKS;
    swosMatch.ball.owner=SWOS_NO_OWNER;swosMatch.ball.vx=swosMatch.ball.vy=0;swosMatch.ball.vz=0;swosMatch.ball.target=SWOS_NO_OWNER;swosMatch.ball.spinTicks=0;
    stopPlayersForRestart();
}

static u8 handleGoalSequence(void){
    u8 scoringTeam,scorer,mate;
    if(!(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG))return 0u;
    scoringTeam=(swosMatch.goalNetEnd&SWOS_GOAL_TEAM_FLAG)?1u:0u;
    stopPlayersForRestart();

    /* Hold the camera on the goal for the initial net reaction, then follow
     * the scorer as he runs back out. lastTouch is normally the scorer and is
     * already preserved by the shot/header path. */
    scorer=swosMatch.ball.lastTouch;
    if(scorer>=SWOS_PLAYER_COUNT||teamOf(&swosMatch.players[scorer])!=scoringTeam||!playerActive(&swosMatch.players[scorer]))
        scorer=nearestFieldToPoint(scoringTeam,swosMatch.ball.x,swosMatch.ball.y,SWOS_NO_OWNER);
    if(swosMatch.goalNetTimer>(u8)(SWOS_GOAL_SEQUENCE_TICKS-SWOS_GOAL_NET_WOBBLE_TICKS)){
        focusCamera(swosMatch.ball.x,swosMatch.ball.y,2u);
    }else if(scorer!=SWOS_NO_OWNER){
        SwosPlayer *p=&swosMatch.players[scorer];s16 tx=CENTER_X,ty=(s16)(CENTER_Y+(teamAttacksDown(scoringTeam)?-54:54));
        s16 dx=(s16)(tx-p->x),dy=(s16)(ty-p->y);
        p->vx=sign16(dx);p->vy=sign16(dy);p->dir=directionFromVector(p->vx,p->vy,p->dir);
        if(abs16(dx)>2)p->x=(s16)(p->x+p->vx);
        if(abs16(dy)>2)p->y=(s16)(p->y+p->vy);
        p->phase=(u8)((p->phase+1u)&SWOS_PHASE_COUNT);
        mate=nearestFieldToPoint(scoringTeam,p->x,p->y,scorer);
        if(mate!=SWOS_NO_OWNER){
            SwosPlayer *q=&swosMatch.players[mate];s16 qx=(s16)(p->x+(p->x<CENTER_X?8:-8)),qy=(s16)(p->y+(teamAttacksDown(scoringTeam)?8:-8));
            q->vx=sign16((s16)(qx-q->x));q->vy=sign16((s16)(qy-q->y));q->dir=directionFromVector(q->vx,q->vy,q->dir);
            if(distanceManhattan(q,qx,qy)>5u){q->x=(s16)(q->x+q->vx);q->y=(s16)(q->y+q->vy);q->phase=(u8)((q->phase+1u)&SWOS_PHASE_COUNT);}
        }
        focusCamera(p->x,p->y,2u);
    }
    if(swosMatch.goalNetTimer)swosMatch.goalNetTimer--;
    if(swosMatch.goalNetTimer)return 1u;
    swosMatch.goalNetEnd&=SWOS_PITCH_STATE_MASK;
    SWOS_ResetKickoff((u8)(scoringTeam^1u));
    return 1u;
}

static void goalLineOut(u8 top){
    if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES && swosMatch.penaltyLive){resolveShootoutPenalty(0u);return;}
    u8 td=topDefendingTeam();u8 defending=top?td:(u8)(td^1u);
    u8 touched=defending;
    if(swosMatch.ball.lastTouch!=SWOS_NO_OWNER)touched=teamOf(&swosMatch.players[swosMatch.ball.lastTouch]);
    if(touched==defending){
        u8 attacking=(u8)(defending^1u);
        s16 x=(swosMatch.ball.x<CENTER_X)?CORNER_L:CORNER_R;
        s16 y=top?CORNER_T:CORNER_B;
        if(swosMatch.cornersWon[attacking]<99u)swosMatch.cornersWon[attacking]++;
        beginRestart(SWOS_RESTART_CORNER,attacking,x,y);
    }else{
        s16 x=(swosMatch.ball.x<CENTER_X)?GOALKICK_L:GOALKICK_R;
        s16 y=top?GOALKICK_T:GOALKICK_B;
        beginRestart(SWOS_RESTART_GOALKICK,defending,x,y);
    }
}

static void touchLineOut(u8 left){
    u8 touched=0u,team;
    if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES && swosMatch.penaltyLive){resolveShootoutPenalty(0u);return;}
    if(swosMatch.ball.lastTouch!=SWOS_NO_OWNER)touched=teamOf(&swosMatch.players[swosMatch.ball.lastTouch]);
    team=(u8)(touched^1u);
    beginRestart(SWOS_RESTART_THROW,team,left?FIELD_L:FIELD_R,clamp16(swosMatch.ball.y,FIELD_T+5,FIELD_B-5));
}

static u8 goalFrameBounce(u8 top){
    SwosBall *b=&swosMatch.ball;u8 nearPost=(u8)(b->x<=GOAL_L+POST_MARGIN || b->x>=GOAL_R-POST_MARGIN);
    u8 crossbar=(u8)(b->z>=CROSSBAR_Z && b->z<=CROSSBAR_Z+2);
    if(!nearPost&&!crossbar)return 0u;
    b->y=top?(FIELD_T+1):(FIELD_B-1);
    b->vy=top?(s8)(2+(abs16(b->vy)>5)):(s8)(-2-(abs16(b->vy)>5));
    if(nearPost)b->vx=(s8)(-b->vx/2);
    if(crossbar){b->z=CROSSBAR_Z;b->vz=-2;}
    b->phase=0;b->target=SWOS_NO_OWNER;b->spinTicks=0;return 1u;
}

static void updateBall(void){
    SwosBall *b=&swosMatch.ball;
    if(b->owner!=SWOS_NO_OWNER){
        if(b->ownerTicks<255u)b->ownerTicks++;
        setBallAtOwner(); return;
    }
    b->x=(s16)(b->x+b->vx);b->y=(s16)(b->y+b->vy);b->phase++;
    if(b->z>0||b->vz){
        s8 incoming=b->vz;
        b->z=(s8)(b->z+b->vz);b->vz--;
        if(b->z<=0){
            b->z=0;
            /* SWOS stores bounce factors as LOSS/256. Preserve that exact
             * interpretation for all seven pitches: normal loses 64/256 of
             * horizontal speed and 96/256 of vertical rebound; frozen/hard are
             * livelier while muddy/wet die much sooner. */
            if(incoming<=-3){
                u8 pt=SWOS_GetPitchType();
                u8 hkeep=(u8)(256u-RD8(&pitchBounceSpeedLoss[pt]));
                u8 vkeep=(u8)(256u-RD8(&pitchBounceVerticalLoss[pt]));
                u8 ax=(u8)abs16(b->vx),ay=(u8)abs16(b->vy),iv=(u8)(-incoming);
                u8 nx=(u8)(((u16)ax*hkeep+128u)>>8),ny=(u8)(((u16)ay*hkeep+128u)>>8);
                u8 rebound=(u8)(((u16)iv*vkeep+128u)>>8);
                b->vx=(s8)(sign16(b->vx)*(s8)nx);b->vy=(s8)(sign16(b->vy)*(s8)ny);
                b->vz=(rebound>=2u)?(s8)rebound:0;
            }else b->vz=0;
        }
    }
    /* SWOS decelerates a scalar ball speed every simulation frame. Our compact
     * representation stores X/Y velocity directly, so decay both components at
     * a scaled cadence: a full shot now rolls for roughly 2.5-2.8 seconds rather
     * than the much shorter Pass-9 six-tick decay. Air friction is weaker. */
    {u8 frictionTicks=(b->z||b->vz)?BALL_AIR_FRICTION_TICKS:RD8(&pitchGroundFrictionTicks[SWOS_GetPitchType()]);
     if((b->phase%frictionTicks)==0u){
        u8 ax=(u8)abs16(b->vx),ay=(u8)abs16(b->vy);
        /* Decelerate a scalar-like major component and rescale the minor one.
         * The old code subtracted one from X and Y independently, causing a
         * 2:7 pass to become 1:6 and visibly turn as it slowed. */
        if(ax>=ay&&ax){u8 n=(u8)(ax-1u),m=(u8)(((u16)ay*n+(ax>>1))/ax);b->vx=(s8)(sign16(b->vx)*(s8)n);b->vy=(s8)(sign16(b->vy)*(s8)m);}
        else if(ay){u8 n=(u8)(ay-1u),m=(u8)(((u16)ax*n+(ay>>1))/ay);b->vy=(s8)(sign16(b->vy)*(s8)n);b->vx=(s8)(sign16(b->vx)*(s8)m);}
     }}
    if(keeperTrySave()){
        if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES && swosMatch.penaltyLive){resolveShootoutPenalty(0u);return;}
        if(b->owner!=SWOS_NO_OWNER)return;
    }
    /* Unlike the Pass-2 prototype, pitch boundaries are not walls. */
    if(b->y<FIELD_T){
        if(b->x>=GOAL_L&&b->x<=GOAL_R){if(goalFrameBounce(1u))return;if(b->z<CROSSBAR_Z){scoreGoal((u8)(topDefendingTeam()^1u));return;}}
        goalLineOut(1u);return;
    }
    if(b->y>FIELD_B){
        if(b->x>=GOAL_L&&b->x<=GOAL_R){if(goalFrameBounce(0u))return;if(b->z<CROSSBAR_Z){scoreGoal(topDefendingTeam());return;}}
        goalLineOut(0u);return;
    }
    if(b->x<FIELD_L){touchLineOut(1u);return;}
    if(b->x>FIELD_R){touchLineOut(0u);return;}
    if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES && swosMatch.penaltyLive && b->phase>8u && !b->vx && !b->vy && !b->z){resolveShootoutPenalty(0u);return;}
}

#ifdef SWOS_COPROC_BUILD
/* In Coprocessor Edition v2, smooth continuous zoomed camera runs inside swos_vm.c! */
static void updateCamera(void) {}
static void focusCamera(s16 x,s16 y,u8 speed) { (void)x; (void)y; (void)speed; }
static void snapCamera(s16 x,s16 y) { (void)x; (void)y; }
#else
static s16 cameraCatchupAxis(s16 pos,s16 target,u8 step2At,u8 step3At){
    s16 d=(s16)(target-pos),ad=abs16(d);u8 step=1u;
    if(!d)return pos;
    if(ad>=step3At)step=3u;else if(ad>=step2At)step=2u;
    if(ad<(s16)step)step=(u8)ad;
    return (s16)(pos+sign16(d)*(s16)step);
}

static void updateCamera(void){
    s8 dx,dy,targetLeadX,targetLeadY;
    s16 tx,ty;
    if(swosMatch.ball.owner!=SWOS_NO_OWNER){
        SwosPlayer *p=&swosMatch.players[swosMatch.ball.owner]; dx=p->vx;dy=p->vy;
    }else{dx=swosMatch.ball.vx;dy=swosMatch.ball.vy;}
    targetLeadX=(s8)(sign16(dx)*8); targetLeadY=(s8)(sign16(dy)*10);
    if(swosMatch.cameraLeadX<targetLeadX)swosMatch.cameraLeadX++;else if(swosMatch.cameraLeadX>targetLeadX)swosMatch.cameraLeadX--;
    if(swosMatch.cameraLeadY<targetLeadY)swosMatch.cameraLeadY++;else if(swosMatch.cameraLeadY>targetLeadY)swosMatch.cameraLeadY--;
    tx=(s16)(renderCoord(swosMatch.ball.x)+swosMatch.cameraLeadX-(SWOS_VIEW_W/2));
    ty=(s16)(renderCoord(swosMatch.ball.y)+swosMatch.cameraLeadY-(SWOS_VIEW_H/2));
    tx=clamp16(tx,0,(s16)(SWOS_RENDER_WORLD_W-SWOS_VIEW_W));
    ty=clamp16(ty,0,(s16)(SWOS_RENDER_WORLD_H-SWOS_VIEW_H));
    /* Preserve the smooth 1-pixel tracking close to the ball. Only use larger
     * steps when a pass/shot or sudden possession change has created enough
     * camera error that the play is drifting toward the viewport edge. */
    swosMatch.cameraX=cameraCatchupAxis(swosMatch.cameraX,tx,CAMERA_CATCHUP_X2,CAMERA_CATCHUP_X3);
    swosMatch.cameraY=cameraCatchupAxis(swosMatch.cameraY,ty,CAMERA_CATCHUP_Y2,CAMERA_CATCHUP_Y3);
}

static void focusCamera(s16 x,s16 y,u8 speed){
    s16 tx=(s16)(renderCoord(x)-(SWOS_VIEW_W/2));
    s16 ty=(s16)(renderCoord(y)-(SWOS_VIEW_H/2));
    tx=clamp16(tx,0,(s16)(SWOS_RENDER_WORLD_W-SWOS_VIEW_W));
    ty=clamp16(ty,0,(s16)(SWOS_RENDER_WORLD_H-SWOS_VIEW_H));
    while(speed--){
        if(swosMatch.cameraX<tx)swosMatch.cameraX++;else if(swosMatch.cameraX>tx)swosMatch.cameraX--;
        if(swosMatch.cameraY<ty)swosMatch.cameraY++;else if(swosMatch.cameraY>ty)swosMatch.cameraY--;
    }
}

static void snapCamera(s16 x,s16 y){
    swosMatch.cameraX=clamp16((s16)(renderCoord(x)-(SWOS_VIEW_W/2)),0,(s16)(SWOS_RENDER_WORLD_W-SWOS_VIEW_W));
    swosMatch.cameraY=clamp16((s16)(renderCoord(y)-(SWOS_VIEW_H/2)),0,(s16)(SWOS_RENDER_WORLD_H-SWOS_VIEW_H));
    swosMatch.cameraLeadX=swosMatch.cameraLeadY=0;
}
#endif

void SWOS_ResetKickoff(u8 concedingTeam){
    u8 first=(u8)(concedingTeam*SWOS_TEAM_SIZE);u8 kicker=(u8)(first+9u),mate=(u8)(first+10u);
    INIT_MARK(0x40u); /* entered kickoff reset */
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        INIT_MARK((u8)(0x60u+i)); /* about to place player i */
        placePlayer(i);
    }
    INIT_MARK(0x41u); /* all 22 players placed */
    if(!playerActive(&swosMatch.players[kicker]))kicker=nearestFieldToPoint(concedingTeam,CENTER_X,CENTER_Y,SWOS_NO_OWNER);
    if(!playerActive(&swosMatch.players[mate])||mate==kicker)mate=nearestFieldToPoint(concedingTeam,CENTER_X,CENTER_Y,kicker);
    INIT_MARK(0x42u); /* kicker/mate selection completed */
    if(kicker==SWOS_NO_OWNER){INIT_MARK(0x4fu);return;}
    {u8 down=teamAttacksDown(concedingTeam);
    swosMatch.players[kicker].x=CENTER_X;swosMatch.players[kicker].y=(s16)(CENTER_Y+(down?-2:2));
    swosMatch.players[kicker].dir=attackingDir(concedingTeam);
    if(mate!=SWOS_NO_OWNER){
        swosMatch.players[mate].x=(s16)(CENTER_X+12);swosMatch.players[mate].y=(s16)(CENTER_Y+(down?8:-8));
        swosMatch.players[mate].dir=swosMatch.players[kicker].dir;
    }}
    INIT_MARK(0x43u); /* kickoff player positions completed */
    swosMatch.kickPlayer=SWOS_NO_OWNER;swosMatch.kickTimer=0;
    swosMatch.ball.x=CENTER_X;swosMatch.ball.y=CENTER_Y;swosMatch.ball.vx=swosMatch.ball.vy=0;swosMatch.ball.z=swosMatch.ball.vz=0;
    swosMatch.ball.owner=kicker;swosMatch.ball.target=SWOS_NO_OWNER;swosMatch.ball.phase=0;swosMatch.ball.ownerTicks=0;swosMatch.ball.lastTouch=kicker;swosMatch.ball.spin=0;swosMatch.ball.spinTicks=0;
    swosMatch.restartType=SWOS_RESTART_KICKOFF;swosMatch.restartTeam=concedingTeam;swosMatch.restartTimer=0;swosMatch.restartPlayer=kicker;swosMatch.restartX=CENTER_X;swosMatch.restartY=CENTER_Y;
    INIT_MARK(0x44u); /* ball/restart state completed */
    swosMatch.controlled=concedingTeam?nearestFieldToBall(0):kicker;swosMatch.controlLock=0;
#ifdef SWOS_COPROC_BUILD
    g_p2_controlled=concedingTeam?kicker:nearestFieldToBall(1u);g_p2_control_lock=0u;
#endif
    INIT_MARK(0x45u); /* controlled-player selection completed */
    snapCamera(CENTER_X,CENTER_Y);
    INIT_MARK(0x46u); /* kickoff reset completed */
}

void SWOS_Init(void){
    INIT_MARK(0x30u); /* entered SWOS_Init */
    swosMatch.score[0]=swosMatch.score[1]=0;swosMatch.seconds=0;swosMatch.subTick=0;swosMatch.paused=0;swosMatch.tick=0;swosMatch.controlLock=0;
    swosMatch.half=0;swosMatch.period=0;swosMatch.matchPhase=SWOS_MATCH_PLAY;swosMatch.breakTimer=0;swosMatch.periodOverTicks=0;
    swosMatch.restartType=SWOS_RESTART_NONE;swosMatch.restartTeam=0;swosMatch.restartPlayer=SWOS_NO_OWNER;swosMatch.restartTimer=0;swosMatch.restartX=CENTER_X;swosMatch.restartY=CENTER_Y;
    INIT_MARK(0x31u); /* basic match/restart state initialized */
    swosMatch.cameraLeadX=swosMatch.cameraLeadY=0;swosMatch.keeperAction[0]=swosMatch.keeperAction[1]=0;swosMatch.keeperTimer[0]=swosMatch.keeperTimer[1]=0;swosMatch.fouls[0]=swosMatch.fouls[1]=0;
    swosMatch.bookings[0]=swosMatch.bookings[1]=0;swosMatch.sendingsOff[0]=swosMatch.sendingsOff[1]=0;swosMatch.substitutions[0]=swosMatch.substitutions[1]=0;swosMatch.injuries[0]=swosMatch.injuries[1]=0;
    swosMatch.cardType=SWOS_CARD_NONE;swosMatch.cardPlayer=SWOS_NO_OWNER;swosMatch.cardTimer=0;swosMatch.refereeState=SWOS_REF_OFF;swosMatch.refereeX=CENTER_X;swosMatch.refereeY=CENTER_Y;
    swosMatch.pendingSubPlayer=SWOS_NO_OWNER;swosMatch.substitutionTimer=0;
    INIT_MARK(0x32u); /* discipline/referee/substitution state initialized */
    swosMatch.kickPlayer=SWOS_NO_OWNER;swosMatch.kickTimer=0;swosMatch.kickFacing=SWOS_DIR_UP;swosMatch.goalNetTimer=0;swosMatch.goalNetEnd=0;SWOS_SetPitchType((u8)SWOS_PITCH_TYPE);
    INIT_MARK(0x33u); /* pitch/kick state initialized */
    swosMatch.teamTactic[0]=TeamDb_Tactic(0u);swosMatch.teamTactic[1]=TeamDb_Tactic(1u);
    INIT_MARK(0x34u); /* demo tactics read */

    /* Pass 24I: the 24H EEPROM dump stopped at 0x34, so split the next
     * handful of stores.  The A0..B5 / C0..D5 pairs bracket each player
     * flags byte individually.  If a store itself damages execution, the
     * durable code identifies the exact slot. */
    INIT_MARK(0x50u);
    swosMatch.possessionTicks[0]=swosMatch.possessionTicks[1]=0;
    INIT_MARK(0x51u);
    swosMatch.cornersWon[0]=swosMatch.cornersWon[1]=0;
    INIT_MARK(0x52u);
    swosMatch.goalAttempts[0]=swosMatch.goalAttempts[1]=0;
    INIT_MARK(0x53u);
    swosMatch.onTarget[0]=swosMatch.onTarget[1]=0;
    INIT_MARK(0x54u);
    swosMatch.showStats=0;
    INIT_MARK(0x55u);
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
        INIT_MARK((u8)(0xa0u+i));
        swosMatch.players[i].flags=0;
        INIT_MARK((u8)(0xc0u+i));
    }
    INIT_MARK(0x56u); /* counters/player flags initialized */
    for(u8 i=0;i<sizeof(swosMatch.rosterIdentityPacked);i++)swosMatch.rosterIdentityPacked[i]=0u;
    INIT_MARK(0x36u); /* packed roster cleared */
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){u8 team=(u8)(i>=SWOS_TEAM_SIZE),role=(u8)(i%SWOS_TEAM_SIZE);setRosterLocalForSlot(i,TeamDb_InitialRosterLocal(team,role));}
    INIT_MARK(0x37u); /* roster identities assigned */
    INIT_MARK(0x3eu); /* immediately before entering SWOS_ResetKickoff */
    SWOS_ResetKickoff(0);
    INIT_MARK(0x38u); /* kickoff reset returned */
    swosMatch.cameraX=(s16)(renderCoord(CENTER_X)-SWOS_VIEW_W/2);swosMatch.cameraY=(s16)(renderCoord(CENTER_Y)-SWOS_VIEW_H/2);
    INIT_MARK(0x39u); /* SWOS_Init complete */
}

void SWOS_Tick30(u16 held,u16 pressed){
    TICK_PROBE(0x70u); /* entered first tick with TeamDb still dormant */
    if(swosMatch.showStats<4u && (pressed&SWIN_SELECT)){swosMatch.showStats++;if(swosMatch.showStats>3u)swosMatch.showStats=0u;}
    if((pressed&SWIN_START)&&swosMatch.matchPhase==SWOS_MATCH_PLAY)swosMatch.paused^=1u;
    if(swosMatch.paused){updateCamera();TICK_PROBE(0x71u);return;}
    swosMatch.tick++;
    TICK_PROBE(0x71u);
    updateInjuryTimers();
    TICK_PROBE(0x72u);
    if(swosMatch.goalNetTimer && !(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG))swosMatch.goalNetTimer--;
    TICK_PROBE(0x73u);
    {u8 r=handleMatchBreak(pressed);TICK_PROBE(0x74u);if(r)return;}

    if(swosMatch.matchPhase==SWOS_MATCH_PLAY){
        u16 end=periodEndSeconds();
        if(++swosMatch.subTick>=30u){
            swosMatch.subTick=0;
            if(swosMatch.seconds<end)swosMatch.seconds++;
        }
        if(swosMatch.seconds>=end){
            swosMatch.seconds=end;
            if(periodShouldContinue()){
                if(swosMatch.periodOverTicks<255u)swosMatch.periodOverTicks++;
            }else{
                endCurrentPeriod();
                {u8 r=handleMatchBreak(pressed);TICK_PROBE(0x75u);if(r)return;}
            }
        }
    }
    TICK_PROBE(0x75u);

    {u8 r=handleGoalSequence();TICK_PROBE(0x76u);if(r)return;}
    {u8 r=handleCardCeremony();TICK_PROBE(0x77u);if(r)return;}
    {u8 r=handleSubstitution();TICK_PROBE(0x78u);if(r)return;}
    {u8 r=handleManagement(pressed);TICK_PROBE(0x79u);if(r)return;}
    /* A confirmed voluntary substitution clears MANAGE_ACTIVE and can start its
     * walk-off immediately without allowing the restart to be taken first. */
    if(swosMatch.pendingSubPlayer!=SWOS_NO_OWNER){u8 r=handleSubstitution();TICK_PROBE(0x7au);if(r)return;}
    TICK_PROBE(0x7au);
    {u8 r=handleRestart(held,pressed);TICK_PROBE(0x7bu);if(r)return;}

    if(swosMatch.matchPhase==SWOS_MATCH_PENALTIES){
        if(!swosMatch.penaltyLive)return;
        applyBallAfterTouch(held);updateKeeper(0);updateKeeper(1);updateBall();updateCamera();return;
    }

    if(swosMatch.ball.owner!=SWOS_NO_OWNER){
        u8 t=teamOf(&swosMatch.players[swosMatch.ball.owner]);
        if(swosMatch.possessionTicks[t]!=0xffffu)swosMatch.possessionTicks[t]++;
    }
    applyBallAfterTouch(held);updateActionTimers();updateControlled();
#ifdef SWOS_COPROC_BUILD
    updateControlledP2();
#endif
    {
        u8 ch0=nearestFieldToBall(0),ch1=nearestFieldToBall(1);
        u8 ch0b=nearestFieldToPoint(0,swosMatch.ball.x,swosMatch.ball.y,ch0);
        u8 ch1b=nearestFieldToPoint(1,swosMatch.ball.x,swosMatch.ball.y,ch1);
        u8 tq0=tacticBallQuadrant(0u),tq1=tacticBallQuadrant(1u);
        u8 tid0=swosMatch.teamTactic[0],tid1=swosMatch.teamTactic[1];
        TeamDb_PrepareTacticCache(tid0,tq0,tid1,tq1);
        for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){
            u8 team;
            if(i==swosMatch.controlled)continue;
#ifdef SWOS_COPROC_BUILD
            if(g_p2_enabled && i==g_p2_controlled)continue;
#endif
            team=teamOf(&swosMatch.players[i]);
            updateAiPlayer(i,team?ch1:ch0,team?ch1b:ch0b,team?tq1:tq0,team?tid1:tid0);
        }
    }
    updateKeeper(0);updateKeeper(1);controlHuman(held,pressed);handleKickWindup(held);applyMovement();resolveAirActions();aiAirContact();
    shoulderContact();tacklePossession();if(swosMatch.restartType!=SWOS_RESTART_NONE)return;acquireLooseBall();cpuBallAction();updateBall();if(swosMatch.restartType!=SWOS_RESTART_NONE)return;acquireLooseBall();updateControlled();
#ifdef SWOS_COPROC_BUILD
    updateControlledP2();
#endif
    updateCamera();
}
#ifdef SWOS_COPROC_BUILD
void SWOS_Tick30_2P(u16 held0,u16 pressed0,u16 held1,u16 pressed1){
    g_p2_held = held1;
    g_p2_pressed = pressed1;
    SWOS_Tick30(held0, pressed0);
    g_p2_held = 0u;
    g_p2_pressed = 0u;
}
#endif
