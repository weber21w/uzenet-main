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
#include "../src/enemy_ai.c"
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
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static u8 run(u8 reference,u8 x,u8 arg){
#if defined(ENEMY_TURN_TEST)
 if(enemy_case&1){if(reference)ReferenceStepTurn(x);else DecrementAndProcessBirdTurnTimer(x);}
 else {if(reference)ReferenceSetTurn(x,arg);else SetBirdRandomTurnTimers(x,arg);}
 return 0;
#elif defined(ENEMY_ALTITUDE_TEST)
 if(enemy_case&1){if(reference)ReferenceResetAltitude(x);else AdjustBirdYBasedOnAltitudeAndResetEventTimer(x);return 0;}
 return reference?ReferenceAltitude(x):AdjustBirdYBasedOnAltitude(x);
#else
 return reference?ReferenceProximity(x):CalculateProximityCategoryIndexForAI(x);
#endif
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<8192;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case;u8 x=(pass/2)%10,arg=pass>>1;
  W8Array(GameObjectTurnTimerIndex,x,(pass/2)%12);
  W8Array(GameObjectTurnCheckTimerLo,x,(pass&4)?0:(u8)(pass>>1));
  W8Array(GameObjectTurnCheckTimerHi,x,pass>>5);
  W8Array(GameObjectDirection,x,(pass&8)?255:(pass&16)?1:next());
  W8(IncrementingRandSeed,pass>>1);
  W8Array(ObjectBirdLevelAndType,x,(pass/512)%5);
  W8Array(GameObjectYCoordHi,x,pass>>1);
  u8 prey=(pass/2)%25;
  W8Array(GameObjectPreyIndex,x,prey);
  W8Array(GameObjectYVelocityHi,x,(pass&4)?255:(pass&8)?0:(u8)(pass>>4));
#if !defined(ENEMY_TURN_TEST) && !defined(ENEMY_ALTITUDE_TEST)
  W8Array(GameObjectYCoordHi,prey,(pass&16)?next():(u8)(R8Array(GameObjectYCoordHi,x)+(s8)((pass>>5)%33)-16));
#endif
  u8 carry=pass&1;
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
