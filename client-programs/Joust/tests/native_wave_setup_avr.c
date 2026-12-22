/* Independent C wave/platform oracle plus integrated level-start sequence. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#include "../src/game.c"
#define BuildPlatformPresentBitmask ReferenceMask
#define SetupPlatformsForWave ReferencePlatforms
#define SetupWaveForCurrentLevel ReferenceSetup
#define SetAnyPterrysToLeaving ReferenceLeaving
#define AwardEndOfWaveBonuses ReferenceBonuses
#define DisplayLevelStartMsg ReferenceStart
#define SetupNextLevel ReferenceNext
#define InitializeWave ReferenceInitialize
#include "../src/wave.c"
#undef BuildPlatformPresentBitmask
#undef SetupPlatformsForWave
#undef SetupWaveForCurrentLevel
#undef SetAnyPterrysToLeaving
#undef AwardEndOfWaveBonuses
#undef DisplayLevelStartMsg
#undef SetupNextLevel
#undef InitializeWave
extern u8 BuildPlatformPresentBitmask(u8);
extern void SetupPlatformsForWave(void);
extern void SetupWaveForCurrentLevel(void);
extern void DisplayLevelStartMsg(void);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result;
volatile uint16_t enemy_case,enemy_difference;
volatile uint32_t enemy_asm_cycles,enemy_c_cycles;
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static uint32_t events;
static u8 callback_mutate;
static void clobber(void){
 __asm__ __volatile__("ldi r18,0x77\n\tldi r20,0x88\n\tldi r22,0x66\n\tldi r24,0x44\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r18","r20","r22","r24","r26","r27","r30","r31");
}
static void event(u8 kind,u8 arg){
 events=events*109u+kind;events=events*109u+arg;
 static const u16 addresses[] PROGMEM={Level,Difficulty,IsEggWave,PlatformsInLevel,
  PlatformPresentBitmask,OldPlatformPresentBitmask,SpawnPlatformDissolved3,
  MaxEnemyBirdCount,MaxActiveEnemyIndex,EggWaveEnemyType,
  TeamWaveFlag,GladiatorWaveFlag,SurvivalWaveFlag,PterryWave,
  PlayersWereATeam,PlayerWasGladiator,LevelWasSurvived,
  ESRoutineIndex+14,ESRoutineIndex+15,ESRoutineIndex+16,ESRoutineIndex+17};
 for(u8 n=0;n<sizeof(addresses)/sizeof(addresses[0]);n++)events=events*109u+R8(pgm_read_word(addresses+n));
 events=events*109u+Cpu_GetCarry();
}
void DisplayGameMessage(u8 message){
 event(1,message);
 if(callback_mutate){
  W8(Level,(u8)(R8(Level)+7));W8(Difficulty,(u8)(R8(Difficulty)^255));
  W8(IsEggWave,(u8)(R8(IsEggWave)^255));
  W8(TeamWaveFlag,0xaa);W8(SurvivalWaveFlag,0x55);
 }
 clobber();
}
void ScheduleSFX(u8 sound){
 event(2,sound);
 if(callback_mutate){
  W8(OldPlatformPresentBitmask,(u8)(R8(OldPlatformPresentBitmask)^0x46));
  W8(PlatformPresentBitmask,(u8)(R8(PlatformPresentBitmask)^0xff));
  W8(PlatformsInLevel,(u8)(R8(PlatformsInLevel)+1));
  W8Array(ESRoutineIndex,14,0x81);W8Array(ESRoutineIndex,15,0x82);W8Array(ESRoutineIndex,16,0x83);
 }
 clobber();
}
void UpdateAIParametersForLevel(void){event(3,0);if(callback_mutate)W8(Level,(u8)(R8(Level)+1));clobber();}
void UpdateScoreDisplay(void){event(4,0);clobber();}
void UpdatePlayerLivesDisplayed(void){event(5,0);clobber();}
static u8 run(u8 reference,u8 arg){
#if defined(ENEMY_MASK_TEST)
 return reference?ReferenceMask(arg):BuildPlatformPresentBitmask(arg);
#elif defined(ENEMY_PLATFORMS_TEST)
 if(reference)ReferencePlatforms();else SetupPlatformsForWave();
#elif defined(ENEMY_SETUP_TEST)
 if(reference)ReferenceSetup();else SetupWaveForCurrentLevel();
#else
 if(reference)ReferenceStart();else DisplayLevelStartMsg();
#endif
 return 0;
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  callback_mutate=(pass>>13)&1;
  W8(Level,pass);W8(Difficulty,(pass>>8)&3);
  W8(IsEggWave,(pass&4096)?(u8)((pass>>5)|1):0);
  W8(P0Lives,(pass&1024)?0xff:0);W8(P1Lives,(pass&2048)?0x80:127);
#if !defined(ENEMY_SETUP_TEST)
  callback_mutate=(pass>>12)&1;
  if(pass&2048)W8(Difficulty,pass>>5);
#endif
  W8(PlatformsInLevel,pass);W8(OldPlatformPresentBitmask,pass>>4);
  u8 carry=(pass>>7)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);events=0;
  uint16_t start=TCNT1;u8 actual=run(0,pass);
  enemy_asm_cycles+=(uint16_t)(TCNT1-start);u8 final_carry=Cpu_GetCarry();uint32_t asm_events=events;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);events=0;start=TCNT1;u8 reference=run(1,pass);
  enemy_c_cycles+=(uint16_t)(TCNT1-start);
  if(actual!=reference || final_carry!=Cpu_GetCarry() || events!=asm_events){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
