#include <string.h>
#include <avr/io.h>
#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_config.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"
#include "joust7800_platform.h"
#include "birth_reference.h"
extern bool BirdBorn1Processing(u8);
extern void BirdBorn2Processing(u8);
extern void FinalizeBirdSpawnAndSetState(u8);
extern void AdvanceSpawnAnimationState(u8,u8);
u8 ram[JOUST7800_RAM_SIZE],CpuCarryFlag;
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile uint16_t enemy_case,enemy_difference;
static uint16_t seed=9271;
static u8 trace[64],expected_trace[64],calls,slot,mutate,platform;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static void callback(u8 id,u8 arg){
 u8 at=calls++*8;
 trace[at]=id;trace[at+1]=arg;
 for(u8 n=0;n<4;n++)trace[at+2+n]=R8(Temp60+n);
 trace[at+6]=R8Array(GameObjectState,slot);
 trace[at+7]=R8Array(GameObjectHunterIndex,slot);
 if(mutate){
  W8Array(GameObjectHunterIndex,slot,(u8)(arg+id*11));
  W8Array(P0CurrentFire,slot,(u8)(arg+id*19));
  W8Array(GameObjectYVelocityLo,slot,(u8)(id+calls));
  W8(Temp60,(u8)(arg^id));W8(Temp62,(u8)(arg+id));
  CpuCarryFlag^=1;
 }
 asm volatile("ldi r18,91\nldi r19,92\nldi r20,93\nldi r21,94\nldi r22,95\nldi r23,96\nldi r24,97\nldi r25,98\nldi r26,99\nldi r27,100\nldi r30,101\nldi r31,102" ::: "r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31");
}
void ScheduleSFX(u8 x){callback(1,x);}
void SilenceSFXIfPlaying(u8 x){callback(2,x);}
void SetPlayersSpawnPalette(u8 x){callback(3,x);}
void SetPlayerPaletteInRam(u8 x){callback(4,x);}
void SetPlayerSpawnInvulnerablePalette(u8 x){callback(5,x);}
void UpdatePlatformDLWithSpawnedBirdGfx(u8 x){callback(6,x);}
void SpawnPointSafetyCheck(u8 x){callback(7,x);W8(Temp60,platform);}
static u8 run(u8 ref,u8 y){
#if defined(ENEMY_BORN1_TEST)
 return ref?ReferenceBirdBorn1Processing(slot):BirdBorn1Processing(slot);
#elif defined(ENEMY_BORN2_TEST)
 if(ref)ReferenceBirdBorn2Processing(slot);else BirdBorn2Processing(slot);
#elif defined(ENEMY_FINALIZE_TEST)
 if(ref)ReferenceFinalizeBirdSpawnAndSetState(slot);else FinalizeBirdSpawnAndSetState(slot);
#else
 if(ref)ReferenceAdvanceSpawnAnimationState(slot,y);else AdvanceSpawnAnimationState(slot,y);
#endif
 return 0;
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  slot=(pass>>8)%10;u8 y=pass;
  mutate=(pass>>4)&1;platform=(pass>>3)&3;
  W8Array(GameObjectHunterIndex,slot,y);
  W8Array(BirdInvulnerable,slot,0);
  u8 control=(pass/2560)&7;
  if(control==1)W8Array(BirdInvulnerable,slot,128);
  if(control==2)W8Array(BirdInvulnerable,slot,129);
  if(control==3)W8Array(BirdInvulnerable,slot,1);
  if(control==4)W8Array(BirdInvulnerable,slot,255);
  W8Array(P0CurrentFire,slot,control==5?0:255);
  W8(SWCHA,control==6?0:255);
#if defined(ENEMY_BORN2_TEST)
  slot=pass%10;mutate=(pass>>8)&1;platform=(pass>>4)&3;
  if(pass&128)platform|=128;
  W8Array(P0Lives,slot,pass);
  W8(EnemyIsSpawning,(pass&7)==0);
  W8(PterryState1,(pass&7)==1);W8(PterryState2,(pass&7)==2);W8(PterryState3,(pass&7)==3);
#endif
  memcpy(expected,ram,sizeof ram);u8 carry=(pass>>7)&1;CpuCarryFlag=carry;
  memset(trace,0,sizeof trace);calls=0;
  enemy_marker=1;u8 actual=run(0,y);enemy_marker=2;
  u8 final_carry=CpuCarryFlag,actual_calls=calls;memcpy(expected_trace,trace,sizeof trace);
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  CpuCarryFlag=carry;memset(trace,0,sizeof trace);calls=0;
  enemy_marker=3;u8 reference=run(1,y);enemy_marker=4;
  if(actual!=reference || final_carry!=CpuCarryFlag || calls!=actual_calls || memcmp(trace,expected_trace,sizeof trace)){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
