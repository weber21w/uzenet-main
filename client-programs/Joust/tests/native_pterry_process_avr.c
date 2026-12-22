/* Pterry C oracle, including its distinct scratch-preserving target search. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#include "../src/game.c"
#define AdjustBirdYBasedOnAltitude ReferencePterryAltitude
#define FindBestTargetForGameObject ReferencePterryTarget
#define SetPterryNormalVelocity ReferenceNormalVelocity
#define SetPterryVelocityForChargingScreen ReferenceChargingVelocity
#define UpdatePterryTargetingAndVerticalVelocity ReferenceAnimation
#define ProcessPterryAIAndAnimation ReferenceAI
#define ProcessPterryPlatformCollision ReferenceCollision
#define RunPterryDefeatedVisual ReferenceDefeated
#define RunPterryProcessing ReferenceProcessing
#include "../src/pterry.c"
#undef ProcessPterryPlatformCollision
#undef RunPterryDefeatedVisual
#undef RunPterryProcessing
extern bool ProcessPterryPlatformCollision(u8);
extern void RunPterryDefeatedVisual(u8);
extern void RunPterryProcessing(u8);
#undef AdjustBirdYBasedOnAltitude
#undef FindBestTargetForGameObject
#undef SetPterryNormalVelocity
#undef SetPterryVelocityForChargingScreen
#undef UpdatePterryTargetingAndVerticalVelocity
#undef ProcessPterryAIAndAnimation
extern void PterryFindBestTarget(u8);
extern void SetPterryNormalVelocity(u8);
extern void SetPterryVelocityForChargingScreen(u8);
extern void UpdatePterryTargetingAndVerticalVelocity(u8,u8);
extern void ProcessPterryAIAndAnimation(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result;
volatile uint16_t enemy_case,enemy_difference;
volatile uint32_t enemy_asm_cycles,enemy_c_cycles;
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static const u8 states[8] PROGMEM={0,1,3,4,5,10,19,20};
static uint32_t events;
static u8 active_slot,collision_bits,motion_state,callback_mutate;
static void clobber(void){
 __asm__ __volatile__("ldi r18,0x77\n\tldi r22,0x66\n\tldi r24,0x44\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r18","r22","r24","r26","r27","r30","r31");
}
static void event(u8 kind,u8 arg){
 events=events*109u+kind;events=events*109u+arg;
 events=events*109u+R8Array(GameObjectState,active_slot);
 events=events*109u+R8Array(GameObjectXCoordHi,active_slot);
 events=events*109u+R8Array(GameObjectYCoordHi,active_slot);
 events=events*109u+R8Array(GameObjectXVelocity,active_slot);
 events=events*109u+R8Array(GameObjectDirection,active_slot);
 events=events*109u+R8Array(GameObjectAnimationFrame,active_slot);
 events=events*109u+R8Array(GameObjectChargingTimer,active_slot);
 events=events*109u+R8Array(PterryDefeatedFlag,active_slot);
 events=events*109u+R8(PterryAliveCount);
 events=events*109u+R8(Temp65);events=events*109u+R8(Temp66);
 events=events*109u+R8(Temp5E);events=events*109u+R8(Temp5F);events=events*109u+R8(Temp60);
 events=events*109u+Cpu_GetCarry();
}
u8 CheckPterryPlatformCollision(u8 x){
 event(1,x);W8(Temp65,(u8)(enemy_case+3));W8(Temp66,(u8)(enemy_case>>4));clobber();return collision_bits;
}
void ScheduleSFX(u8 sound){
 event(2,sound);
 if(callback_mutate){
  W8(Temp65,(u8)(R8(Temp65)+7));W8(Temp66,(u8)(R8(Temp66)-5));
  W8Array(GameObjectDirection,active_slot,(u8)(R8Array(GameObjectDirection,active_slot)^255));
  W8Array(GameObjectState,active_slot,State_Dead);
 }
 clobber();
}
void UpdateAirborneObjectPhysics(u8 x){
 event(3,x);
 W8Array(GameObjectXCoordHi,x,(u8)(R8Array(GameObjectXCoordHi,x)+1));
 W8Array(GameObjectYCoordHi,x,(u8)(R8Array(GameObjectYCoordHi,x)-1));
 W8Array(GameObjectState,x,motion_state);clobber();
}
void CreateScorePopupAtObjectLocation(void){
 event(4,R8(TempPterryScoreValue));
 if(callback_mutate)W8Array(GameObjectState,active_slot,PterryState_Normal);
 clobber();
}
void Video_AddSpriteStub(u8 x){event(5,x);clobber();}
static u8 run(u8 reference,u8 x,u8 arg){
#if defined(ENEMY_COLLISION_TEST)
 return reference?ReferenceCollision(x):ProcessPterryPlatformCollision(x);
#elif defined(ENEMY_DEFEATED_TEST)
 if(reference)ReferenceDefeated(x);else RunPterryDefeatedVisual(x);
#else
 if(reference)ReferenceProcessing(x);else RunPterryProcessing(x);
#endif
 return 0;
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;u8 x=10+pass%3,arg=0;
  active_slot=x;collision_bits=pass;callback_mutate=(pass>>8)&1;
  static const u8 phases[8] PROGMEM={0,10,11,12,13,255,4,10};
  motion_state=pgm_read_byte(phases+((pass>>3)&7));
  W8Array(GameObjectState,x,pgm_read_byte(phases+(pass&7)));
  W8Array(ObjectBirdLevelAndType,x,(pass>>5)%5);
  W8Array(GameObjectXCoordHi,x,pass);W8Array(GameObjectYCoordHi,x,pass>>5);
  W8Array(GameObjectDirection,x,pass>>1);W8Array(GameObjectXVelocity,x,pass);
  W8Array(GameObjectXCoordLo,x,(pass&16)?1:(u8)pass);
  W8Array(GameObjectYCoordLo,x,(pass&32)?1:(u8)(pass>>5));
  W8Array(GameObjectAnimationFrame,x,pass);
  W8Array(GameObjectAnimationCounter,x,pass>>5);
  W8Array(GameObjectAnimationDelay,x,(pass&64)?0:(u8)(pass>>3));
  W8Array(GameObjectChargingTimer,x,(pass&128)?0:(u8)(pass>>5));
  W8Array(GameObjectAITimerLo,x,(pass&256)?0:(u8)(pass>>4));
  W8(PterryAliveCount,(pass&512)?0:(u8)pass);
  W8Array(GameObjectState,0,(pass&1024)?State_Dead:State_Normal);
  W8Array(GameObjectState,1,(pass&1024)?State_Dead:PterryState_Normal);
  u8 carry=(pass>>7)&1;
  memcpy(expected,ram,sizeof ram);events=0;Cpu_SetCarry(carry);
  uint16_t start=TCNT1;u8 actual=run(0,x,arg);
  enemy_asm_cycles+=(uint16_t)(TCNT1-start);u8 final_carry=Cpu_GetCarry();uint32_t trace=events;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  events=0;Cpu_SetCarry(carry);start=TCNT1;u8 reference=run(1,x,arg);
  enemy_c_cycles+=(uint16_t)(TCNT1-start);
  if(actual!=reference || trace!=events || final_carry!=Cpu_GetCarry()){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
