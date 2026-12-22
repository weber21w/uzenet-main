/* Wave transition oracle. Existing wave/table setup is a shared C boundary;
 * display, score, AI setup, respawn and spawn use recording callbacks. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define SpawnNewBird UnusedGameSpawn
#include "../src/game.c"
#undef SpawnNewBird
extern void SpawnNewBird(u8);
#define SetAnyPterrysToLeaving ReferenceLeaving
#define AwardEndOfWaveBonuses ReferenceBonuses
#define DisplayLevelStartMsg ReferenceStart
#define SetupNextLevel ReferenceNext
#define InitializeWave ReferenceInitialize
#include "../src/wave.c"
#undef SetAnyPterrysToLeaving
#undef AwardEndOfWaveBonuses
#undef DisplayLevelStartMsg
#undef SetupNextLevel
#undef InitializeWave
extern void SetAnyPterrysToLeaving(void);
extern void AwardEndOfWaveBonuses(void);
extern void DisplayLevelStartMsg(void);
extern void SetupNextLevel(void);
extern void InitializeWave(void);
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
 static const u16 addresses[] PROGMEM={Level,LevelBCD,GladiatorWaveFlag,TeamWaveFlag,SurvivalWaveFlag,
  PlayerWasGladiator,PlayersWereATeam,LevelWasSurvived,Temp61,Temp62,
  ESRoutineIndex+10,ESRoutineIndex+11,ESRoutineIndex+12,PterryCountdownHi,
  PterryCountdownLo,P0EggPointLevel,P1EggPointLevel,IsEggWave,EnemyBirdCount,MaxActiveEnemyIndex,
  GameObjectState+10,GameObjectState+11,GameObjectState+12};
 for(u8 n=0;n<sizeof(addresses)/sizeof(addresses[0]);n++)events=events*109u+R8(pgm_read_word(addresses+n));
 events=events*109u+Cpu_GetCarry();
}
void DisplayGameMessage(u8 message){
 event(1,message);
 if(callback_mutate){
  W8(Level,(u8)(R8(Level)+1));W8(LevelBCD,(u8)(R8(LevelBCD)+7));
  W8(GladiatorWaveFlag,255);W8(PlayerWasGladiator,255);
 }
 clobber();
}
void UpdatePlayerScoreAndBonus(u8 x){
 event(2,x);
 if(callback_mutate){
  W8(PlayersWereATeam,(u8)(R8(PlayersWereATeam)^255));
  W8(LevelWasSurvived,(u8)(R8(LevelWasSurvived)^255));
  W8(Temp61,(u8)(R8(Temp61)+1));W8(Temp62,(u8)(R8(Temp62)+3));
  W8(Level,(u8)(R8(Level)+1));
 }
 clobber();
}
void UpdateAIParametersForLevel(void){event(3,0);if(callback_mutate)W8(Level,(u8)(R8(Level)+1));clobber();}
void UpdateScoreDisplay(void){event(4,0);clobber();}
void UpdatePlayerLivesDisplayed(void){event(5,0);clobber();}
void ScheduleSFX(u8 sound){event(6,sound);clobber();}
void UpdatePterryRespawnTimer(void){
 event(7,0);W8(PterryCountdownHi,(u8)enemy_case);W8(PterryCountdownLo,(u8)(enemy_case>>4));
 Cpu_SetCarry(enemy_case&1);clobber();
}
void SpawnNewBird(u8 x){
 event(8,x);events=events*109u+R8Array(ObjectBirdLevelAndType,x);
 W8Array(GameObjectState,x,State_Born1);
 if(callback_mutate){
  W8(MaxActiveEnemyIndex,(u8)(R8(MaxActiveEnemyIndex)+1));
  for(u8 n=0;n<8;n++)W8Array(EnemyBirdTypesForLevel,n,(u8)(R8Array(EnemyBirdTypesForLevel,n)+1));
  W8(Level,(u8)(R8(Level)+1));W8(PterryWave,(u8)(R8(PterryWave)^255));
 }
 clobber();
}
static void run(u8 reference){
#if defined(ENEMY_LEAVING_TEST)
 if(reference)ReferenceLeaving();else SetAnyPterrysToLeaving();
#elif defined(ENEMY_BONUSES_TEST)
 if(reference)ReferenceBonuses();else AwardEndOfWaveBonuses();
#elif defined(ENEMY_START_TEST)
 if(reference)ReferenceStart();else DisplayLevelStartMsg();
#elif defined(ENEMY_NEXT_TEST)
 if(reference)ReferenceNext();else SetupNextLevel();
#else
 if(reference)ReferenceInitialize();else InitializeWave();
#endif
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  callback_mutate=(pass>>8)&1;
  W8(Level,pass);W8(LevelBCD,pass>>5);W8(Difficulty,(pass>>8)&3);
  W8(GameActiveFlag,(pass&16)?(u8)(pass>>5):0);
  W8(GladiatorWaveFlag,(pass&1)?(u8)((pass>>3)|1):0);
  W8(TeamWaveFlag,(pass&2)?(u8)((pass>>3)|1):0);
  W8(SurvivalWaveFlag,(pass&4)?(u8)((pass>>3)|1):0);
  W8(PlayerWasGladiator,(pass&8)?0:(u8)(pass>>5));
  W8(PlayersWereATeam,(pass&8)?0:(u8)(pass>>5));
  W8(LevelWasSurvived,(pass&8)?0:(u8)(pass>>5));
  W8Array(ESRoutineIndex,12,(pass&32)?(u8)(pass>>5):0);
  W8(IsEggWave,(pass&64)?0:(u8)(pass>>5));
  W8(MaxActiveEnemyIndex,(pass>>4)&7);W8(PterryWave,(pass&128)?0:(u8)(pass>>5));
  for(u8 n=10;n<13;n++)W8Array(GameObjectState,n,(u8)(pass+n-10));
  u8 carry=(pass>>7)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);events=0;
  uint16_t start=TCNT1;run(0);
  enemy_asm_cycles+=(uint16_t)(TCNT1-start);u8 final_carry=Cpu_GetCarry();uint32_t asm_events=events;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);events=0;start=TCNT1;run(1);
  enemy_c_cycles+=(uint16_t)(TCNT1-start);
  if(final_carry!=Cpu_GetCarry() || events!=asm_events){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
