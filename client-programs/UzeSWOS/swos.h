#ifndef UZESWOS_MATCH_H
#define UZESWOS_MATCH_H
#ifdef UZESWOS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
#else
#include <uzebox.h>
#endif
#include "uzeswos_config.h"

#define SWOS_TEAM_BIT  0x80u
#define SWOS_ROLE_MASK 0x0fu
#define SWOS_PLAYER_YELLOW  0x10u
#define SWOS_PLAYER_SENTOFF 0x20u
#define SWOS_PLAYER_INJURED 0x40u
#define SWOS_PLAYER_STATUS_MASK (SWOS_PLAYER_YELLOW|SWOS_PLAYER_SENTOFF|SWOS_PLAYER_INJURED)
#define SWOS_GOAL_SEQUENCE_FLAG 0x80u
#define SWOS_GOAL_TEAM_FLAG     0x02u
#define SWOS_GOAL_END_MASK      0x01u
#define SWOS_GOAL_SEQUENCE_TICKS 60u
#define SWOS_GOAL_NET_WOBBLE_TICKS 18u
#define SWOS_KEEPER_MIN_HOLD_TICKS 8u

enum {
    SWOS_DIR_UP=0, SWOS_DIR_UP_RIGHT, SWOS_DIR_RIGHT, SWOS_DIR_DOWN_RIGHT,
    SWOS_DIR_DOWN, SWOS_DIR_DOWN_LEFT, SWOS_DIR_LEFT, SWOS_DIR_UP_LEFT
};

enum { SWOS_PSTATE_NORMAL=0, SWOS_PSTATE_TACKLE=1, SWOS_PSTATE_RECOVER=2, SWOS_PSTATE_THROW=3 };
/* phase high bits are free because run animation only consumes the low 6 bits. */
#define SWOS_PHASE_DOWN       0x40u
#define SWOS_PHASE_HEADER     0x80u /* airborne strike/header action active */
#define SWOS_PHASE_COUNT      0x3fu
/* While an injured player is down, state=RECOVER and timer:phase[5:0]
 * form one 9-bit countdown. This preserves the original long injury reactions
 * without adding a byte to SwosPlayer. */
#define SWOS_INJURY_COUNT_MASK 0x3fu
/* During SWOS_PHASE_HEADER the otherwise cosmetic phase bits 4..5 encode the
 * action. They cost no SRAM and are ignored by the ordinary run-frame index. */
#define SWOS_AIR_TYPE_MASK    0x30u
#define SWOS_AIR_STATIC       0x00u
#define SWOS_AIR_JUMP         0x10u
#define SWOS_AIR_FLYING       0x20u
#define SWOS_AIR_VOLLEY       0x30u
enum { SWOS_CARD_NONE=0, SWOS_CARD_YELLOW=1, SWOS_CARD_RED=2, SWOS_CARD_SECOND_YELLOW=3 };
enum {
    SWOS_REF_OFF=0,
    SWOS_REF_INCOMING=1,
    SWOS_REF_WAITING_PLAYER=2,
    SWOS_REF_ABOUT_TO_BOOK=3,
    SWOS_REF_BOOKING=4,
    SWOS_REF_LEAVING=5
};
enum {
    SWOS_MATCH_PLAY=0,
    SWOS_MATCH_HALFTIME=1,
    SWOS_MATCH_FULLTIME=2,
    SWOS_MATCH_EXTRA_TIME=3,
    SWOS_MATCH_EXTRA_HALFTIME=4,
    SWOS_MATCH_PENALTIES=5
};
enum { SWOS_PITCH_FROZEN=0, SWOS_PITCH_MUDDY=1, SWOS_PITCH_WET=2,
       SWOS_PITCH_SOFT=3, SWOS_PITCH_NORMAL=4, SWOS_PITCH_DRY=5, SWOS_PITCH_HARD=6 };

enum {
    SWOS_RESTART_NONE=0,
    SWOS_RESTART_THROW=1,
    SWOS_RESTART_CORNER=2,
    SWOS_RESTART_GOALKICK=3,
    SWOS_RESTART_KICKOFF=4,
    SWOS_RESTART_FREEKICK=5,
    SWOS_RESTART_PENALTY=6
};

typedef struct {
    s16 x,y;
    s8 vx,vy;
    u8 flags;       /* bit7 team, low nibble role 0=GK,1..10 field */
    u8 phase;       /* run animation phase */
    unsigned char dir:3;    /* SWOS 0..7 direction order */
    unsigned char state:2;  /* normal/tackle/recover */
    unsigned char timer:3;  /* action timer, max 7 ticks */
} SwosPlayer;

typedef struct {
    s16 x,y;
    s8 vx,vy;
    s8 z,vz;
    u8 owner;
    u8 target;
    u8 phase;
    u8 ownerTicks;
    u8 lastTouch;
    s8 spin;          /* -1 left, +1 right aftertouch */
    u8 spinTicks;     /* aftertouch window after kick/pass */
} SwosBall;

typedef struct {
    SwosPlayer players[SWOS_PLAYER_COUNT];
    SwosBall ball;
    /* Camera is in 3/8-scale render pixels, independent from match coordinates. */
    s16 cameraX,cameraY;
    s8 cameraLeadX,cameraLeadY;
    u16 seconds;
    u8 subTick;
    u8 controlled;
    u8 controlLock;
    u8 score[2];
    u8 paused;
    u8 tick;
    u8 restartType;
    u8 restartTeam;
    u8 restartPlayer;
    u8 restartTimer;
    s16 restartX,restartY;
    u8 keeperAction[2]; /* 0 normal, 1 low dive, 2 high dive, 3 recovery, 4 rush, 5 smother */
    u8 keeperTimer[2];
    u8 fouls[2];
    u8 bookings[2];
    u8 sendingsOff[2];
    u8 cardType;
    u8 cardPlayer;
    u8 cardTimer;
    s16 refereeX,refereeY;
    u8 refereeState;
    u8 half;          /* which end team 0 defends; toggled between periods */
    u8 period;        /* 0=1H, 1=2H, 2=ET1, 3=ET2 */
    u8 matchPhase;
    u8 breakTimer;
    u8 periodOverTicks;
    u8 substitutions[2];
    u8 injuries[2];
    u8 pendingSubPlayer;
    u8 substitutionTimer;
    u8 penaltyGoals[2];
    u8 penaltyAttempts[2];
    u8 penaltyTeam;
    u8 penaltyLive;
    u8 kickPlayer;      /* pending shot: original SWOS commits four ticks later */
    u8 kickTimer;
    u8 kickFacing;
    u8 goalNetTimer;    /* brief goal-net wobble */
    u8 goalNetEnd;      /* bit7 goal sequence, bit1 team, bit0 end; bits2..4 pitch type */
    /* Performance fix: O(1) roster identity lookup. Two tactical slots share
     * one byte; each nibble is the current 0..15 roster identity for that slot.
     * This costs 11 bytes total (only 5 more than the Pass-10 substitution log)
     * and removes a 3-record scan from every hot attribute lookup. */
    u8 rosterIdentityPacked[(SWOS_PLAYER_COUNT+1u)/2u];
    u8 teamTactic[2];      /* original SWOS tactic IDs 0..11, one per team */
    u16 possessionTicks[2];
    u8 cornersWon[2];
    u8 goalAttempts[2];
    u8 onTarget[2];
    u8 showStats;
} SwosMatch;

extern SwosMatch swosMatch;
void SWOS_Init(void);
void SWOS_Tick30(u16 held,u16 pressed);
#ifdef SWOS_COPROC_BUILD
void SWOS_Set2PMode(u8 enabled);
u8   SWOS_GetP2Controlled(void);
void SWOS_Tick30_2P(u16 held0,u16 pressed0,u16 held1,u16 pressed1);
#endif
void SWOS_ResetKickoff(u8 concedingTeam);
u8 SWOS_GetPitchType(void);
void SWOS_SetPitchType(u8 type);

#endif
