/* Compare complete RAM and CPU carry with independent C AI and RNG paths. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define ReturnRandInA ReferenceRandom
#define ReturnRandInAWithCarry ReferenceRandomCarry
#define ApplyBirdFlapPhysics ReferenceFlap
#include "../src/game.c"
#define SetBirdRandomTurnTimers ReferenceSetTurn
#define DecrementAndProcessBirdTurnTimer ReferenceStepTurn
#define AdjustBirdYBasedOnAltitude ReferenceAltitude
#define AdjustBirdYBasedOnAltitudeAndResetEventTimer ReferenceResetAltitude
#define CalculateProximityCategoryIndexForAI ReferenceProximity
#define GetAIActionTimerForCategory ReferenceTimer
#define DetermineAIActionBasedOnProximity ReferenceAction
#define BirdAI_ReTargetOrYAdjust ReferenceRetarget
#define FindBestTargetForGameObject ReferenceTarget
#define HunterBirdRepositionAfterSlideFail ReferenceReposition
#define ClampHunterSeekingVerticalVelocity ReferenceClamp
#define HunterBirdReachedRider ReferenceReached
#define EnemyBirdIsSeekingRider ReferenceSeek
#define BirdFlapOrAction ReferenceBirdFlap
#define AutoPilotBirdLogic ReferenceAutopilot
#define UpdateAIParametersForLevel ReferenceSetup
#include "../src/enemy_ai.c"
#undef BirdFlapOrAction
#undef AutoPilotBirdLogic
#undef UpdateAIParametersForLevel
#undef ApplyBirdFlapPhysics
extern void BirdFlapOrAction(u8);
extern void AutoPilotBirdLogic(u8);
extern void UpdateAIParametersForLevel(void);
#undef HunterBirdRepositionAfterSlideFail
#undef ClampHunterSeekingVerticalVelocity
#undef HunterBirdReachedRider
#undef EnemyBirdIsSeekingRider
extern void HunterBirdRepositionAfterSlideFail(u8);
extern void ClampHunterSeekingVerticalVelocity(u8);
extern void HunterBirdReachedRider(u8,u8);
extern void EnemyBirdIsSeekingRider(u8,u8);
#undef GetAIActionTimerForCategory
#undef DetermineAIActionBasedOnProximity
#undef BirdAI_ReTargetOrYAdjust
#undef FindBestTargetForGameObject
extern u8 GetAIActionTimerForCategory(u8,u8,u8);
extern u8 DetermineAIActionBasedOnProximity(u8);
extern void BirdAI_ReTargetOrYAdjust(u8);
#undef ReturnRandInA
#undef ReturnRandInAWithCarry
#undef SetBirdRandomTurnTimers
#undef DecrementAndProcessBirdTurnTimer
#undef AdjustBirdYBasedOnAltitude
#undef AdjustBirdYBasedOnAltitudeAndResetEventTimer
#undef CalculateProximityCategoryIndexForAI
extern void SetBirdRandomTurnTimers(u8,u8);
extern void DecrementAndProcessBirdTurnTimer(u8);
extern u8 AdjustBirdYBasedOnAltitude(u8);
extern void AdjustBirdYBasedOnAltitudeAndResetEventTimer(u8);
extern u8 CalculateProximityCategoryIndexForAI(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result;
volatile uint16_t enemy_case,enemy_difference;
volatile uint32_t enemy_asm_cycles,enemy_c_cycles;
static uint16_t seed=9271;
#ifndef ENEMY_CASE_COUNT
#define ENEMY_CASE_COUNT 8192
#define ENEMY_CASE_START 0
#endif
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static uint32_t events;
static u8 active_slot,callback_mutate;
void ScheduleSFX(u8 sound){
 events=events*109u+sound;
 events=events*109u+R8Array(GameObjectState,active_slot);
 events=events*109u+R8Array(GameObjectXVelocity,active_slot);
 events=events*109u+R8Array(GameObjectYVelocityHi,active_slot);
 events=events*109u+R8Array(GameObjectEventTimer1,active_slot);
 events=events*109u+R8Array(GameObjectAnimationFrame,active_slot);
 if(callback_mutate){
  W8Array(GameObjectState,active_slot,(callback_mutate&2)?State_BirdSeekingRider:State_Normal);
  W8Array(GameObjectPreyIndex,active_slot,13);
 }
 __asm__ __volatile__("ldi r18,0x77\n\tldi r22,0x66\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r18","r22","r26","r27","r30","r31");
}
static u8 run(u8 reference,u8 x,u8 arg){
#if defined(ENEMY_SETUP_TEST)
 if(reference)ReferenceSetup();else UpdateAIParametersForLevel();
#elif defined(ENEMY_FLAP_TEST)
 if(reference)ReferenceBirdFlap(x);else BirdFlapOrAction(x);
#else
 if(reference)ReferenceAutopilot(x);else AutoPilotBirdLogic(x);
#endif
 return 0;
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;u8 x=pass%10,arg=0;
  for(u8 n=0;n<25;n++)W8Array(GameObjectState,n,State_Dead);
  W8Array(GameObjectState,0,State_Normal);W8Array(GameObjectState,2,State_Normal);
  u8 state=pass%8;
  if(state==0)state=State_Normal;
  else if(state==1)state=State_TrollHasBird;
  else if(state<6)state=State_BirdSeekingRider+state-2;
  else if(state==6)state=255;
  else state=State_Dead;
  W8Array(GameObjectState,x,state);
  W8Array(GameObjectPreyIndex,x,13+(pass>>4)%12);
  W8Array(ObjectBirdLevelAndType,x,(pass>>5)%5);
  W8Array(GameObjectDirection,x,(pass&32)?255:(pass&64)?1:next());
  W8Array(GameObjectXVelocity,x,(pass&16)?0:next());
  W8Array(GameObjectYCoordHi,x,pass>>1);
  W8Array(GameObjectYVelocityLo,x,pass);
  W8Array(GameObjectYVelocityHi,x,pass>>5);
  W8Array(GameObjectInAir,x,(pass&128)?0:next());
  W8Array(GameObjectSkidDirection,x,(pass&256)?0:next());
  W8Array(GameObjectAnimationFrame,x,(pass&512)?(u8)((pass>>3)%3):next());
  W8Array(GameObjectEventTimer1,x,(pass&1024)?0:next());
  W8Array(GameObjectAITimerLo,x,(pass&8)?0:(u8)(pass>>1));
  W8Array(GameObjectAITimerHi,x,(pass&16)?0:(u8)(pass>>5));
  W8Array(GameObjectAlive,x,(pass&2048)?0:1);
  W8Array(GameObjectTurnTimerIndex,x,(pass>>3)%12);
  W8Array(GameObjectAITargetDelayTimer,x,(pass&4)?0:next());
  W8(Level,pass);W8(Difficulty,(pass&1024)?0:(u8)(pass>>5));
  active_slot=x;callback_mutate=(pass>>11)&3;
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
