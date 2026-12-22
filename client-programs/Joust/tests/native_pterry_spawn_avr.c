/* Pterry C oracle, including its distinct scratch-preserving target search. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define ReturnRandInA ReferenceRandom
#define ReturnRandInAWithCarry ReferenceRandomCarry
#include "../src/game.c"
#define AdjustBirdYBasedOnAltitude ReferencePterryAltitude
#define FindBestTargetForGameObject ReferencePterryTarget
#define SetPterryNormalVelocity ReferenceNormalVelocity
#define SetPterryVelocityForChargingScreen ReferenceChargingVelocity
#define UpdatePterryTargetingAndVerticalVelocity ReferenceAnimation
#define ProcessPterryAIAndAnimation ReferenceAI
#define SetPterryInitialSpawnParameters ReferencePositions
#define DividePterryCountdownByTwo ReferenceDivide
#define InitializeNewPterryObject ReferenceInitialize
#define SpawnPterryFromCountdown ReferenceSpawn
#define RunPterryCountdown ReferenceCountdown
#include "../src/pterry.c"
#undef SetPterryInitialSpawnParameters
#undef DividePterryCountdownByTwo
#undef InitializeNewPterryObject
#undef SpawnPterryFromCountdown
#undef RunPterryCountdown
extern void SetPterryInitialSpawnParameters(u8);
extern void DividePterryCountdownByTwo(void);
extern void InitializeNewPterryObject(u8);
extern void SpawnPterryFromCountdown(void);
extern void RunPterryCountdown(void);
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
static u8 callback_mutate;
static void event(u8 kind){
 events=events*109u+kind;
 events=events*109u+R8(PterryAliveCount);
 events=events*109u+R8(PterryCountdownLo);
 events=events*109u+R8(PterryCountdownHi);
 for(u8 n=10;n<13;n++){
  events=events*109u+R8Array(GameObjectState,n);
  events=events*109u+R8Array(GameObjectAnimationCounter,n);
  events=events*109u+R8Array(GameObjectYVelocityHi,n);
 }
}
void ScheduleSFX(u8 sound){
 event(sound);
 if(callback_mutate){W8(PterryAliveCount,(u8)(R8(PterryAliveCount)+7));W8Array(GameObjectState,10,State_Dead);}
 __asm__ __volatile__("ldi r18,0x77\n\tldi r22,0x66\n\tldi r24,0x44\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r18","r22","r24","r26","r27","r30","r31");
}
void UpdatePterryRespawnTimer(void){
 event(99);
 W8(PterryCountdownLo,(u8)(enemy_case+1));W8(PterryCountdownHi,(u8)(enemy_case>>4));Cpu_SetCarry(enemy_case&1);
}
u16 HalvePterryCountdownTimer(u8 lo,u8 hi){return (u16)(((u16)hi<<8)|lo)>>1;}
static u8 run(u8 reference,u8 x,u8 arg){
#if defined(ENEMY_POSITIONS_TEST)
 if(reference)ReferencePositions(x);else SetPterryInitialSpawnParameters(x);
#elif defined(ENEMY_DIVIDE_TEST)
 if(reference)ReferenceDivide();else DividePterryCountdownByTwo();
#elif defined(ENEMY_INITIALIZE_TEST)
 if(reference)ReferenceInitialize(x);else InitializeNewPterryObject(x);
#elif defined(ENEMY_SPAWN_TEST)
 if(reference)ReferenceSpawn();else SpawnPterryFromCountdown();
#else
 if(reference)ReferenceCountdown();else RunPterryCountdown();
#endif
 return 0;
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;u8 x=10+pass%3,arg=0;
  W8(PlayerCount,pass&1);W8(IncrementingRandSeed,pass);
  W8(DemoMode,(pass>>5)&1);
  W8(Difficulty,(pass&4)?0:(u8)((pass>>4)|1));
  W8(PterryAliveCount,(pass&8)?3:(u8)(pass>>5));
  W8(PterryCountdownLo,(pass&512)?0:(u8)pass);
  W8(PterryCountdownHi,pass>>5);
  for(u8 n=2;n<10;n++)W8Array(GameObjectState,n,State_Normal);
  if(pass&32)W8Array(GameObjectState,2+(pass>>6)%8,(pass&64)?State_Born1:(pass&128)?State_Born2:State_Invincible);
  for(u8 n=10;n<13;n++)W8Array(GameObjectState,n,(pass&256)?PterryState_Normal:((pass+n)%3)?State_Dead:PterryState_Normal);
  W8(PterryAgressionFlag,(pass&512)?2:next());
  W8(PterryAgressionFlag+1,(pass&1024)?2:next());
  callback_mutate=(pass>>11)&1;
  u8 carry=(pass>>8)&1;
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
