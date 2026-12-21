#pragma once
#include <stdint.h>
enum { VS_STAGE,VS_SKILL,VS_READY,VS_PLAY,VS_TURN,VS_RESULT,VS_QUIT };
enum { VS_GROUND,VS_HELD,VS_ROLL,VS_AIR,VS_AWAY,VS_GONE,VS_SCORED };
enum { VS_UP,VS_DOWN,VS_LEFT,VS_RIGHT };
enum { VS_HOE_HELD,VS_HOE_SWING,VS_HOE_WINDUP,VS_HOE_FLYING,VS_HOE_BOUNCE,VS_HOE_DROPPED };
enum { VS_EV_DIG=1,VS_EV_EMERGE=2,VS_EV_GRAB=4,VS_EV_CHARGE=8,VS_EV_PUSH=16,
 VS_EV_THROW=32,VS_EV_SCORE=64,VS_EV_HURT=128,VS_EV_HOE_SWING=256,VS_EV_HOE_THROW=512,
 VS_EV_HOE_LAND=1024,VS_EV_BOOT=2048,VS_EV_STUN=4096,VS_EV_MAGGIE=8192,
 VS_EV_CABBAGE_HIT=16384,VS_EV_MENU=32768u };
typedef struct {uint8_t x,y,dir,cooldown,stun,step_dir,fraction;uint16_t boost;} VsActor;
typedef struct {uint8_t x,y,home,dir,tick,state;} VsCabbage;
typedef struct {
 uint32_t frame,rng;
 uint16_t old_pad[2],seconds,left[2],round_ticks,events;
 uint8_t holes[8],tunnels[8];
 VsActor muddy,jinbe;
 VsCabbage cabbage[8];
 uint8_t phase,stage,skill[2],confirmed,round,score[2],held,charge,subsecond;
 uint8_t under,hurt,boots[2],hoe_x,hoe_y,hoe_dir,hoe_tick,hoe_state,wins[2],maggie;
 uint16_t maggie_tick;
} MoleVs;
void MoleVsInit(MoleVs *v,uint32_t seed);
void MoleVsStep(MoleVs *v,const uint16_t pads[2]);
uint8_t MoleVsFlags(const MoleVs *v,uint8_t cell);
uint8_t MoleVsHole(const MoleVs *v,uint8_t cell);
uint8_t MoleVsTunnel(const MoleVs *v,uint8_t cell);
int8_t MoleVsWinner(const MoleVs *v);
uint32_t MoleVsHash(const MoleVs *v);
void MoleVsBeginBonus(MoleVs *v);
void MoleVsStepBonus(MoleVs *v,uint16_t pad);
/* Display-only movement on an actor copy; never changes canonical state. */
void MoleVsPreviewStep(const MoleVs *v,VsActor *actor,uint8_t muddy,uint16_t pad);
