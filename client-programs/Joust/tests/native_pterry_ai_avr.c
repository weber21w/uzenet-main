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
#include "../src/pterry.c"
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
static u8 run(u8 reference,u8 x,u8 arg){
#if defined(ENEMY_VELOCITY_TEST)
 if(enemy_case&1){if(reference)ReferenceChargingVelocity(x);else SetPterryVelocityForChargingScreen(x);}
 else {if(reference)ReferenceNormalVelocity(x);else SetPterryNormalVelocity(x);}
#elif defined(ENEMY_ANIMATION_TEST)
 if(reference)ReferenceAnimation(x,arg);else UpdatePterryTargetingAndVerticalVelocity(x,arg);
#elif defined(ENEMY_TARGET_TEST)
 if(reference)ReferencePterryTarget(x);else PterryFindBestTarget(x);
#else
 if(reference)ReferenceAI(x);else ProcessPterryAIAndAnimation(x);
#endif
 return 0;
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;u8 x=10+pass%3,arg=pass;
#ifdef ENEMY_TARGET_TEST
  x=pass%25;
#endif
  for(u8 n=0;n<25;n++){
   W8Array(GameObjectState,n,pgm_read_byte(states+((pass+n)&7)));
   if(pass&32){W8Array(GameObjectXCoordHi,n,pass);W8Array(GameObjectYCoordHi,n,pass>>5);}
  }
  W8Array(ObjectBirdLevelAndType,x,(pass>>4)%5);
  W8Array(GameObjectDirection,x,pass>>1);
  W8Array(GameObjectYCoordHi,x,pass>>1);
  W8Array(GameObjectAnimationDelay,x,(pass&16)?0:(u8)(pass>>3));
  W8Array(GameObjectAnimationCounter,x,pass>>5);
  W8Array(GameObjectAnimationFrame,x,pass);
  W8Array(GameObjectAITimerLo,x,(pass&4)?0:(u8)(pass>>5));
  W8(Temp60,pass);
#if defined(ENEMY_AI_TEST)
  W8Array(GameObjectState,0,(pass&8)?State_Dead:State_Normal);
  W8Array(GameObjectState,1,(pass&8)?State_Dead:(pass&16)?State_Dead:PterryState_Normal);
  W8Array(GameObjectYCoordHi,0,pass);
  W8Array(GameObjectYCoordHi,1,pass>>3);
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
