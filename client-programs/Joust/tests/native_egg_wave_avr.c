/* Complete C egg-placement oracle, using independent C RNG and timers. */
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
#define EggWaveCandidateLocationIsValid ReferenceCandidate
#define SetupEggWave ReferenceSetup
#include "../src/wave.c"
#undef EggWaveCandidateLocationIsValid
#undef SetupEggWave
#undef ReturnRandInA
#undef ReturnRandInAWithCarry
#undef CalculateLevelDifficultyRandomTimer
#undef UpdatePterryRespawnTimer
extern bool EggWaveCandidateLocationIsValid(u8);
extern void SetupEggWave(void);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result;
volatile uint16_t enemy_case,enemy_difference;
volatile u8 enemy_marker;
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static u8 run(u8 reference,u8 slot){
#if defined(ENEMY_CANDIDATE_TEST)
 return reference?ReferenceCandidate(slot):EggWaveCandidateLocationIsValid(slot);
#else
 if(reference)ReferenceSetup();else SetupEggWave();
 return 0;
#endif
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  u8 slot=pass%12;
  W8(IncrementingRandSeed,pass);W8(Level,pass>>3);W8(Difficulty,(pass>>9)&3);
  W8(EggWaveEnemyType,pass>>3);
#if defined(ENEMY_CANDIDATE_TEST)
  u8 scene=(pass>>4)&7;
  for(u8 n=0;n<12;n++){
   if(scene==1){W8Array(EggY,n,0xe0);W8Array(EggX,n,n*10);}
   else if(scene>=2){W8Array(EggY,n,n);}
  }
  if(scene>=3){
   W8Array(EggY,slot,0xe0);W8Array(EggY,11,0xe0);
   W8Array(EggX,slot,pass);
   u8 delta=scene==3?(u8)pass:scene==4?4:scene==5?5:scene==6?128:255;
   if(slot!=11)W8Array(EggX,11,(u8)(pass-delta));
  }
#endif
  u8 carry=(pass>>8)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);
  enemy_marker=1;u8 actual=run(0,slot);enemy_marker=2;
  u8 final_carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);enemy_marker=3;u8 reference=run(1,slot);enemy_marker=4;
  if(actual!=reference || final_carry!=Cpu_GetCarry()){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
