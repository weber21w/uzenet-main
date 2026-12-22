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
#include "../src/enemy_ai.c"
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
#if defined(ENEMY_TIMER_TEST)
 u8 mode=R8Array(GameObjectAIMode,x),type=R8Array(ObjectBirdLevelAndType,x);
 return reference?ReferenceTimer(arg,mode,type):GetAIActionTimerForCategory(arg,mode,type);
#elif defined(ENEMY_ACTION_TEST)
 return reference?ReferenceAction(x):DetermineAIActionBasedOnProximity(x);
#else
 if(reference)ReferenceRetarget(x);else BirdAI_ReTargetOrYAdjust(x);
 return 0;
#endif
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;u8 x=(pass/2)%10,arg=pass;
  W8Array(GameObjectTurnTimerIndex,x,(pass/2)%12);
  W8Array(GameObjectTurnCheckTimerLo,x,(pass&4)?0:(u8)(pass>>1));
  W8Array(GameObjectTurnCheckTimerHi,x,(pass&8)?0:(u8)(pass>>5));
  W8Array(GameObjectDirection,x,(pass&8)?255:(pass&16)?1:next());
  W8(IncrementingRandSeed,pass>>1);
  W8Array(GameObjectAIMode,x,(pass&256)?(u8)(next()|1):0);
  W8Array(ObjectBirdLevelAndType,x,(pass&4096)?(u8)(pass>>4):(u8)((pass>>9)%8));
  W8Array(GameObjectYCoordHi,x,pass>>1);
  u8 prey=(pass/2)%25;
  W8Array(GameObjectPreyIndex,x,prey);
  W8Array(GameObjectYVelocityHi,x,(pass&4)?255:(pass&8)?0:(u8)(pass>>4));
  W8Array(GameObjectYCoordHi,prey,(pass&16)?next():(u8)(R8Array(GameObjectYCoordHi,x)+(s8)((pass>>5)%33)-16));
#if defined(ENEMY_RETARGET_TEST)
  W8Array(ObjectBirdLevelAndType,x,(pass>>7)%5);
  for(u8 n=0;n<25;n++)W8Array(GameObjectState,n,State_Dead);
  u8 kind=pass&3;
  W8Array(GameObjectPreyIndex,x,kind<2?(u8)(128|((pass>>5)&127)):prey);
  W8Array(GameObjectAITargetDelayTimer,x,kind==3?0:(u8)(1+(pass>>5)));
  W8(EnemyAITargetDelayBase,pass>>3);
  if(kind){
   W8Array(GameObjectState,0,State_Normal);W8Array(GameObjectState,2,State_Normal);
   if(pass&32){W8Array(GameObjectState,1,State_Normal);W8Array(GameObjectState,24,State_Normal);}
  }
#endif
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
