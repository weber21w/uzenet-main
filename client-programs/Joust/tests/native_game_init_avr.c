/* Independent retained C, full RAM/carry and callback-order comparison. */
#include <string.h>
#include <avr/io.h>
#include "joust7800_config.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_platform.h"
struct {u8 before[4],bytes[JOUST7800_RAM_SIZE],after[4];} world __attribute__((section(".bss.fixture_world")));
__asm__(".global ram\n.set ram,world+4");
u8 CpuCarryFlag;
extern bool ProcessGameEndingDelay(void);
#include "game_init_reference.h"
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile uint16_t enemy_case,enemy_difference;
static uint16_t seed=9271;
static u8 trace[96],expected_trace[96],calls,mutate,control;
static u32 digest;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static __attribute__((noinline)) void callback(u8 id,u8 arg){
#if !defined(ENEMY_FAST_NEW_TEST) && !defined(ENEMY_FAST_COLD_TEST)
 u8 at=calls++*4;
 if(at+4>sizeof trace){enemy_result=0x5a;for(;;){}}
 trace[at]=id;trace[at+1]=arg;trace[at+2]=R8(GameActiveFlag);trace[at+3]=R8(GameEndDelayTimer);
 for(u16 n=0;n<sizeof ram;n++)digest=digest*109u+ram[n];
 digest=digest*109u+CpuCarryFlag;
 if(mutate){
  u8 slot=arg<2?arg:(id&1);
  W8(PlayerCount,(id+control)&1);W8(DemoMode,(id+calls+control)&1);
  W8(Level,id+control);W8(LevelBCD,control^id);
  W8(P0Lives,id);W8(P1Lives,id+1);W8(GameActiveFlag,id&1);
  W8(GameEndDelayTimer,id+control);W8(Temp60,R8(Temp60)+id);
  W8Array(ObjectBirdLevelAndType,slot,0xa0+id);
  W8Array(GameObjectXCoordHi,slot,0xb0+id);W8Array(GameObjectYCoordHi,slot,0xc0+id);
  W8Array(GameObjectState,slot,0xd0+id);W8Array(P0FireDebounce,slot,0xe0+id);
  CpuCarryFlag^=1;
 }
#else
 (void)id;(void)arg;
#endif
 __asm__ volatile("ldi r18,91\nldi r19,92\nldi r20,93\nldi r21,94\nldi r22,95\nldi r23,96\nldi r24,97\nldi r25,98\nldi r26,99\nldi r27,100\nldi r30,101\nldi r31,102" ::: "r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31");
}
__attribute__((noinline)) void ClearHudDisplayStringBuffer(void){callback(1,255);}
__attribute__((noinline)) void UpdateDLWithBackgroundSprites(void){callback(2,255);}
__attribute__((noinline)) void UpdateAIParametersForLevel(void){callback(3,255);}
__attribute__((noinline)) void UpdateScoreDisplay(void){callback(4,255);}
__attribute__((noinline)) void UpdatePlayerLivesDisplayed(void){callback(5,255);}
__attribute__((noinline)) void AttractModeMain(void){callback(6,255);}
__attribute__((noinline)) void DisplayLevelStartMsg(void){callback(7,255);}
__attribute__((noinline)) void SpawnNewBird(u8 slot){callback(8,slot);}
__attribute__((noinline)) void MuteAudio(void){callback(9,255);}
__attribute__((noinline)) void StartGameInDemoMode(void){callback(10,255);}
static u8 run(u8 reference){
#if defined(ENEMY_LIVES_TEST)
 if(reference)ReferenceInitPlayerLivesAndBonus();else InitPlayerLivesAndBonus();
#elif defined(ENEMY_ENDING_TEST)
 return reference?ReferenceProcessGameEndingDelay():ProcessGameEndingDelay();
#elif defined(ENEMY_NEW_TEST) || defined(ENEMY_FAST_NEW_TEST)
 if(reference)ReferenceInitializeNewGame();else InitializeNewGame();
#else
 if(reference)ReferenceColdInit();else ColdInit();
#endif
 return 0;
}
int main(void){
 static const u8 timer[]={0,1,2,63,64,127,128,255};
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  u16 pass=enemy_case+ENEMY_CASE_START;
  for(u16 n=0;n<sizeof ram;n++)ram[n]=next();
  control=pass>>9;mutate=(pass>>10)&1;
  W8(PlayerCount,pass&1);W8(DemoMode,pass>>1);
#if defined(ENEMY_LIVES_TEST)
  W8(PlayerCount,pass);
#elif defined(ENEMY_ENDING_TEST)
  W8(GameActiveFlag,pass);W8(GameEndDelayTimer,timer[(pass>>8)&7]);mutate=(pass>>11)&1;
#elif defined(ENEMY_COLD_TEST)
  mutate=pass&1;control=pass>>1;
#endif
  memset(world.before,0x5c,4);memset(world.after,0xc5,4);
  memcpy(expected,ram,sizeof ram);u8 carry=(pass>>1)&1;CpuCarryFlag=carry;
  memset(trace,0,sizeof trace);calls=0;digest=0;
  enemy_marker=1;u8 actual=run(0);enemy_marker=2;
  for(u8 n=0;n<4;n++)if(world.before[n]!=0x5c || world.after[n]!=0xc5){enemy_difference=65534;goto fail;}
  u8 actual_carry=CpuCarryFlag,actual_calls=calls;u32 actual_digest=digest;memcpy(expected_trace,trace,sizeof trace);
  for(u16 n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  CpuCarryFlag=carry;memset(trace,0,sizeof trace);calls=0;digest=0;
  enemy_marker=3;u8 reference=run(1);enemy_marker=4;
  for(u8 n=0;n<4;n++)if(world.before[n]!=0x5c || world.after[n]!=0xc5){enemy_difference=65534;goto fail;}
  if(actual!=reference || actual_carry!=CpuCarryFlag || calls!=actual_calls || digest!=actual_digest || memcmp(trace,expected_trace,sizeof trace)){enemy_difference=65535;goto fail;}
  for(u16 n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
