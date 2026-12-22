/* Compare complete RAM and CPU carry with independent C AI and RNG paths. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define ReturnRandInA ReferenceRandom
#define ReturnRandInAWithCarry ReferenceRandomCarry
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
#include "../src/enemy_ai.c"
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
static u8 run(u8 reference,u8 x,u8 arg){
#if defined(ENEMY_REPOSITION_TEST)
 if(reference)ReferenceReposition(x);else HunterBirdRepositionAfterSlideFail(x);
#elif defined(ENEMY_CLAMP_TEST)
 if(reference)ReferenceClamp(x);else ClampHunterSeekingVerticalVelocity(x);
#elif defined(ENEMY_REACHED_TEST)
 if(reference)ReferenceReached(x,arg);else HunterBirdReachedRider(x,arg);
#else
 if(reference)ReferenceSeek(x,arg);else EnemyBirdIsSeekingRider(x,arg);
#endif
 return 0;
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;u8 x=pass%10;
  u8 prey=(pass/10)%25;
  if((pass&31)==0)prey=x;
  u8 arg=(pass&16)?(u8)(pass>>5):(u8)(State_BirdSeekingRider+(pass&3));
#if defined(ENEMY_REACHED_TEST)
  arg=prey;
#endif
  W8Array(GameObjectPreyIndex,x,prey);
  W8Array(GameObjectState,x,(pass&128)?next():arg);
  W8Array(ObjectBirdLevelAndType,x,(pass>>6)%5);
  W8Array(GameObjectAIMode,x,(pass&32)?0:next());
  W8Array(GameObjectDirection,x,(pass&8)?255:(pass&64)?1:next());
  W8Array(GameObjectXVelocity,x,(pass&4)?R8Array(GameObjectDirection,x):next());
  W8Array(GameObjectYVelocityHi,x,pass);
  W8Array(GameObjectYVelocityLo,x,pass>>5);
  W8Array(GameObjectInAir,x,(pass&256)?0:next());
  W8Array(GameObjectSkidDirection,x,(pass&512)?0:next());
  W8(EggsPresentCount,(pass&1024)?0:(u8)(pass>>5));
  u8 hy=pass>>3,hx=pass;
  W8Array(GameObjectYCoordHi,x,hy);
  W8Array(GameObjectXCoordHi,x,hx);
  W8Array(GameObjectYCoordHi,prey,(pass&64)?next():(u8)(hy+HUNTER_RIDER_Y_OFFSET+(s8)((pass>>2)%7)-3));
  W8Array(GameObjectXCoordHi,prey,(pass&128)?next():(u8)(hx+(s8)((pass>>4)%9)-4));
  u8 carry=(pass>>7)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);
  uint16_t start=TCNT1;u8 actual=run(0,x,arg);
  enemy_asm_cycles+=(uint16_t)(TCNT1-start);u8 final_carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);start=TCNT1;u8 reference=run(1,x,arg);
  enemy_c_cycles+=(uint16_t)(TCNT1-start);
  if(actual!=reference || final_carry!=Cpu_GetCarry()){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
