/* Shared C/AVR layout contract. Do not duplicate player offsets in assembly. */
#ifndef JNB_CORE_ABI_H
#define JNB_CORE_ABI_H
#if JNB_AUDIO
#define JNB_CORE_ANIM 12
#define JNB_CORE_TICK 13
#define JNB_CORE_STATE 9
#define JNB_CORE_PLAYER_SIZE 14
#else
#define JNB_CORE_ANIM 17
#define JNB_CORE_TICK 18
#define JNB_CORE_STATE 10
#define JNB_CORE_PLAYER_SIZE 19
#endif
#define JNB_CORE_RESPAWN (JNB_CORE_STATE+1)
#define JNB_CORE_SCORE (JNB_CORE_STATE+2)
#define JNB_CORE_BUMPED 13
#define JNB_CORE_LAST_PAD 9
#ifndef __ASSEMBLER__
#include <stddef.h>
typedef char JnbCoreAnimOffset[(offsetof(player_t,anim)==JNB_CORE_ANIM)?1:-1];
typedef char JnbCoreTickOffset[(offsetof(player_t,anim_tick)==JNB_CORE_TICK)?1:-1];
typedef char JnbMotionOffsets[(offsetof(player_t,x)==0 && offsetof(player_t,x_add)==4 && offsetof(player_t,pad)==8 && offsetof(player_t,state)==JNB_CORE_STATE)?1:-1];
#ifdef __AVR__
typedef char JnbCorePlayerSize[(sizeof(player_t)==JNB_CORE_PLAYER_SIZE)?1:-1];
typedef char JnbMotionButtons[(BTN_LEFT==64 && BTN_RIGHT==128)?1:-1];
#endif
typedef char JnbCoreMapLayout[(MAP_W==22 && MAP_H==17)?1:-1];
typedef char JnbCoreAnimationIds[(ANIM_DEAD==6 && ANIM_RUN==1)?1:-1];
void JnbTickAnimation(player_t *p);
u8 JnbRandomNext(u16 *state);
void JnbPlayerHorizontal(player_t *p,s16 x,s16 y);
void JnbIntegrateX(player_t *p);
u8 JnbPlayerJump(player_t *p,s16 x,s16 y);
void JnbMoveXCollide(player_t *p);
void JnbPlayerContacts(player_t *p);
u8 JnbMoveYCollide(player_t *p); /* event bit 0: spring; bit 1: splash */
u8 JnbPairResponse(player_t *a,player_t *b); /* 1: A stomps B, 2: B stomps A */
u8 JnbStompState(player_t *killer,player_t *victim,u8 victim_index);
u8 JnbStepPlayerCore(player_t *p); /* bits 0/1 jumps, 2 spring, 3 splash, 4 spawn */
void JnbResolvePlayers(player_t *players,u8 enabled,u8 teams,void (*kill)(u8,u8));
extern u16 jnb_bot_seed;
u8 JnbBotRandom(void);
u8 JnbBotTarget(const player_t *players,u8 idx,u8 enabled,u8 teams,u16 *distance);
u8 JnbBotHold(player_t *p,u8 enabled,u8 *hold,u8 *roam);
u8 JnbBotDecide(u8 idx);
void JnbBotInput(u8 idx); /* idx is a valid player slot, 0..3. */
void JnbCollectInput(void);
void JnbApplyInputPads(const u8 *pads,u8 human_mask); /* Pads read only for human slots. */
void JnbDispatchPlayerEvents(u8 idx,u8 events,void (*spawn)(u8),void (*sound)(u8));
void JnbStepPlayers(u8 enabled,void (*spawn)(u8),void (*sound)(u8));
void JnbUpdateSpring(void);
void JnbChooseSpawn(u8 idx,u16 *seed);
typedef char JnbSpawnConstants[(MAP_W==22 && MAP_H==17 && JNB_FP_SHIFT==6 && INVINCIBLE_FRAMES==120 && ANIM_IDLE==0)?1:-1];
extern u8 jnb_spring_tick;
extern u8 jnb_bot_hold[MAX_PLAYERS],jnb_bot_roam[MAX_PLAYERS],jnb_bot_dist[MAX_PLAYERS];
typedef char JnbResolvePlayersCount[(MAX_PLAYERS==4)?1:-1];
typedef char JnbStompLayout[(offsetof(player_t,respawn_timer)==JNB_CORE_RESPAWN && offsetof(player_t,bumps)==JNB_CORE_SCORE && STOMP_BOUNCE==-256 && RESPAWN_FRAMES==60 && STATE_DEAD==4 && STATE_INVINCIBLE==128 && COLLIDE_DIST==768 && STOMP_DY_PX==5)?1:-1];
#if !JNB_AUDIO
typedef char JnbStompCounts[(offsetof(player_t,bumped)==JNB_CORE_BUMPED)?1:-1];
typedef char JnbInputHistory[(offsetof(player_t,last_pad)==JNB_CORE_LAST_PAD)?1:-1];
#endif
typedef char JnbVerticalConstants[(JUMP_SPRING==-391 && GRAVITY_NORMAL==12 && Y_SPEED_MAX==320 && WATER_SPEED_MAX==64 && SPLASH_SPEED==32 && FALL_ANIM_SPEED==36 && ANIM_IDLE==0 && ANIM_FALL==3 && ANIM_SINK==4 && ANIM_SWIM==5)?1:-1];
typedef char JnbContactOffsets[(offsetof(player_t,y)==2 && offsetof(player_t,y_add)==6)?1:-1];
typedef char JnbJumpConstants[(JUMP_GROUND==-273 && JUMP_WATER==-192 && JUMP_ABORT_GRAV==32 && ANIM_JUMP==2 && STATE_JUMP_READY==32 && STATE_JUMP_ABORT==64 && STATE_IN_WATER==2 && STATE_GROUNDED==8 && STATE_ON_ICE==16 && BAN_SOLID==1 && BAN_ICE==3 && BAN_SPRING==4 && BAN_WATER==2 && BAN_VOID==0)?1:-1];
#ifdef __AVR__
typedef char JnbJumpButtons[(BTN_UP==16 && BTN_B==1)?1:-1];
#endif
typedef char JnbMotionConstants[(X_SPEED_MAX==96 && X_ACCEL_RUN==12 && X_ACCEL_TURN==16 && X_FRICTION==16 && STATE_DIR==1 && JNB_MAX_X_Q==21567)?1:-1];
#endif
#endif
