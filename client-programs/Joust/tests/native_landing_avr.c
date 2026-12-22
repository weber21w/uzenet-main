/* Complete platform response versus an independent C collision/response path. */
#include <string.h>
#include <avr/io.h>
#include "native_platform_reference.h"
void ReferenceInteraction(u8);
#define CheckIfBirdNearPlatformEdge ReferenceBirdEdge
#define SelectCollisionPointsAndCheckPlatform ReferenceBirdCollision
#define CheckForShallowPlatformCollision ReferenceShallowCollision
#define ClearSkidStateAndSound ReferenceClearSkid
#define ProcessBirdPlatformBounce ReferenceBounce
#define ProcessBirdPlatformInteraction ReferenceInteraction
#include "../src/game.c"
#undef ProcessBirdPlatformInteraction
#undef ProcessBirdPlatformBounce
#undef ClearSkidStateAndSound
#undef CheckForShallowPlatformCollision
#undef SelectCollisionPointsAndCheckPlatform
#undef CheckIfBirdNearPlatformEdge
extern void ProcessBirdPlatformBounce(u8,u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 landing_result;
volatile uint16_t landing_case,landing_difference;
volatile uint32_t landing_asm_cycles,landing_c_cycles;
static uint32_t events;
static u8 active_slot;
static void event(u8 kind,u8 sound){
 events=events*109u+kind*29u+sound;
 events=events*109u+R8Array(GameObjectXCoordHi,active_slot);
 events=events*109u+R8Array(GameObjectYCoordHi,active_slot);
 events=events*109u+R8Array(GameObjectXVelocity,active_slot);
 events=events*109u+R8Array(GameObjectSkidDirection,active_slot);
 events=events*109u+R8Array(GameObjectYVelocityHi,active_slot);
 events=events*109u+R8Array(GameObjectYVelocityLo,active_slot);
 __asm__ __volatile__("ldi r22,0x77\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r22","r26","r27","r30","r31");
}
void ScheduleSFX(u8 v){event(1,v);}
void SilenceSFXIfPlaying(u8 v){event(2,v);}
static uint16_t seed=2171;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static const u8 flags[16] PROGMEM={0,1,2,4,6,8,9,10,128,129,130,132,136,255,127,15};
int main(void){
 TCCR1B=1;
 for(landing_case=0;landing_case<8192;landing_case++){
  uint16_t pass=landing_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=pass%10,mode=(pass>>6)&3;
  active_slot=slot;
  W8Array(GameObjectXVelocity,slot,pass);
  W8Array(ObjectBirdLevelAndType,slot,(pass>>3)%8);
  W8Array(GameObjectState,slot,(pass&8)?State_Hit:State_Normal);
  W8Array(GameObjectInAir,slot,pass&1);
  W8Array(GameObjectSkidDirection,slot,(pass&2)?((pass&16)?1:255):0);
  W8Array(GameObjectPlatformSkipState,slot,(pass&4)?1:0);
  W8(PlatformPresentBitmask,(pass>>4)&127);W8(BridgeBurningWidth,(pass>>3)&63);
#ifndef LANDING_BOUNCE_TEST
  if(mode==1){
   u8 platform=(pass>>2)%7;
   u8 probe=(pass&2)?10:0;
   W8(PlatformPresentBitmask,127);
   W8Array(GameObjectXCoordHi,slot,(u8)(JOUST_READ_BYTE(PlatformXLeftEdge,platform)+(s8)((pass>>4)%64)-8));
   W8Array(GameObjectYCoordHi,slot,(u8)(JOUST_READ_BYTE(PlatformYTop,platform)-JOUST_READ_BYTE(PlatformCollisionCheckPointYLUT,probe)+(s8)((pass>>2)%8)-4));
  }
  if(mode==2){
   W8Array(GameObjectXCoordHi,slot,169+(pass>>1)%10);
   W8Array(GameObjectYCoordHi,slot,97+(pass>>4)%8);
  }
  if(mode==3){
   W8Array(GameObjectYCoordHi,slot,(pass>>1)%18);
   W8Array(GameObjectYVelocityHi,slot,(pass&32)?255:0);
   W8Array(GameObjectYVelocityLo,slot,pass);
  }
#endif
  u8 collision=pgm_read_byte(flags+((pass>>8)&15));
  memcpy(expected,ram,sizeof ram);events=0;Cpu_SetCarry(pass&1);
  uint16_t start=TCNT1;
#ifdef LANDING_BOUNCE_TEST
  ProcessBirdPlatformBounce(slot,collision);
#else
  ProcessBirdPlatformInteraction(slot);
#endif
  landing_asm_cycles+=(uint16_t)(TCNT1-start);uint32_t trace=events;u8 carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  events=0;Cpu_SetCarry(pass&1);start=TCNT1;
#ifdef LANDING_BOUNCE_TEST
  ReferenceBounce(slot,collision);
#else
  ReferenceInteraction(slot);
#endif
  landing_c_cycles+=(uint16_t)(TCNT1-start);
  if(trace!=events || carry!=Cpu_GetCarry()){landing_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){landing_difference=n;goto fail;}
 }
 landing_result=0xa5;for(;;){}
fail:landing_result=0x5a;for(;;){}
}
