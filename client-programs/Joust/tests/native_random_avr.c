/* Independent portable RNG/timer oracle, executed on the same AVR core. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define ReturnRandInA ReferenceRandom
#define ReturnRandInAWithCarry ReferenceRandomCarry
#define CalculateLevelDifficultyRandomTimer ReferenceDifficulty
#define UpdatePterryRespawnTimer ReferenceRespawn
#include "../src/game.c"
#define adc8 physics_adc8
#include "../src/physics.c"
#undef adc8
#undef ReturnRandInA
#undef ReturnRandInAWithCarry
#undef CalculateLevelDifficultyRandomTimer
#undef UpdatePterryRespawnTimer
extern u8 ReturnRandInA(void);
extern u8 ReturnRandInAWithCarry(u8);
extern void CalculateLevelDifficultyRandomTimer(void);
extern void UpdatePterryRespawnTimer(void);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 random_result;
volatile uint16_t random_case,random_difference;
volatile uint32_t random_asm_cycles,random_c_cycles;
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static u8 run(u8 reference,u8 arg){
#if defined(RANDOM_DIFFICULTY_TEST)
 if(reference)ReferenceDifficulty();else CalculateLevelDifficultyRandomTimer();
 return 0;
#elif defined(RANDOM_RESPAWN_TEST)
 if(reference)ReferenceRespawn();else UpdatePterryRespawnTimer();
 return 0;
#else
 if(random_case&1)return reference?ReferenceRandom():ReturnRandInA();
 return reference?ReferenceRandomCarry(arg):ReturnRandInAWithCarry(arg);
#endif
}
int main(void){
 TCCR1B=1;
 for(random_case=0;random_case<8192;random_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  /* Each seed, level and difficulty byte is exercised, including wrapped
   * subtraction, long-loop counters and all ROM-page crossings. */
  W8(IncrementingRandSeed,random_case>>1);
  W8(Level,random_case);
  W8(Difficulty,(random_case>>5)+(random_case&31)*17);
  W8(DemoMode,(random_case&7)==0?next():0);
  u8 arg=(random_case&2)?next():0,carry=(random_case>>8)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);
  uint16_t start=TCNT1;u8 actual=run(0,arg);
  random_asm_cycles+=(uint16_t)(TCNT1-start);u8 final_carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);start=TCNT1;u8 reference=run(1,arg);
  random_c_cycles+=(uint16_t)(TCNT1-start);
  if(actual!=reference || final_carry!=Cpu_GetCarry()){random_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){random_difference=n;goto fail;}
 }
 random_result=0xa5;for(;;){}
fail:random_result=0x5a;for(;;){}
}
