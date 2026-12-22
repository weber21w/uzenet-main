/* Retained C dispatch versus standalone assembly, including callback mutation. */
#include <string.h>
#include <avr/io.h>
#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
extern void SilenceSFXIfPlaying(u8);
extern bool BirdBorn1Processing(u8);
extern void BirdBorn2Processing(u8);
extern void ProcessSkidDeceleration(u8);
extern void ProcessFootstepAnimation(u8);
#include "dispatch_reference.h"
u8 ram[JOUST7800_RAM_SIZE],CpuCarryFlag;
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile uint16_t enemy_case,enemy_difference;
static uint16_t seed=9271;
static u8 trace[384],expected_trace[384],calls,mutate,control,born_returns;
static u32 digest;
static const u8 states[]={0,3,6,7,5,2,1,255};
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static void callback(u8 id,u8 arg){
#if !defined(ENEMY_FAST_TEST)
 u8 slot=arg<10?arg:(id%10);u16 at=(u16)calls++*4;
 if(at+4>sizeof trace){enemy_result=0x5a;for(;;){}}
 trace[at]=id;trace[at+1]=arg;trace[at+2]=R8Array(GameObjectState,slot);trace[at+3]=R8Array(GameObjectAlive,slot);
 digest=digest*109u+R8(DemoMode);digest=digest*109u+CpuCarryFlag;
 digest=digest*109u+R8Array(GameObjectCountdownLo,slot);
 digest=digest*109u+R8Array(GameObjectInAir,slot);
 digest=digest*109u+R8Array(GameObjectSkidDirection,slot);
 digest=digest*109u+R8Array(GameObjectXVelocity,slot);
 if(mutate){
  W8Array(GameObjectState,slot,states[(id+arg+control)&7]);
  W8Array(GameObjectAlive,slot,(id^arg^control)&1);
  W8Array(GameObjectInAir,slot,(id+control)&1);
  W8Array(GameObjectSkidDirection,slot,((id>>1)^control)&1);
  W8Array(GameObjectXVelocity,slot,(id+arg)&1);
  W8Array(GameObjectCountdownLo,slot,(u8)(id+arg+control));
  if(slot<2)W8Array(P0Lives,slot,(id+control)&1?255:4);
  W8(DemoMode,((id>>1)+control)&1);W8(Temp60,R8(Temp60)+id);
  CpuCarryFlag^=1;
 }
#else
 (void)id;(void)arg;
#endif
 __asm__ volatile("ldi r18,91\nldi r19,92\nldi r20,93\nldi r21,94\nldi r22,95\nldi r23,96\nldi r24,97\nldi r25,98\nldi r26,99\nldi r27,100\nldi r30,101\nldi r31,102" ::: "r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31");
}
void SilenceSFXIfPlaying(u8 x){callback(1,x);}
void RunPterryCountdown(void){callback(2,255);}
void RunEggObjectProcessing(u8 x){callback(3,x);}
void RunPterryProcessing(u8 x){callback(4,x);}
void TrollAiLogic(void){callback(5,255);}
bool BirdBorn1Processing(u8 x){callback(6,x);return born_returns;}
void BirdBorn2Processing(u8 x){callback(7,x);}
void AutoPilotBirdLogic(u8 x){callback(8,x);}
void CheckPlayerEggCollision(u8 x){callback(9,x);}
void ProcessPlayerInput(u8 x){callback(10,x);}
void HandlePlayerVsPterry(u8 x){callback(11,x);}
void ProcessBirdToBirdCollisionLoop(u8 x){callback(12,x);}
void ProcessBirdPlatformInteraction(u8 x){callback(13,x);}
void UpdateAirborneObjectPhysics(u8 x){callback(14,x);}
void ProcessSkidDeceleration(u8 x){callback(15,x);}
void ProcessFootstepAnimation(u8 x){callback(16,x);}
static void run(u8 reference,u8 slot){
#if defined(ENEMY_ALL_TEST)
 if(reference)ReferenceUpdateAllGameObjects();else UpdateAllGameObjects();
#else
 if(reference)ReferenceRunAllBirdsProcessing(slot);else RunAllBirdsProcessing(slot);
#endif
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  u16 pass=enemy_case+ENEMY_CASE_START;u8 slot=pass%10;
  for(u16 n=0;n<sizeof ram;n++)ram[n]=next();
  control=pass>>5;mutate=(pass>>7)&1;born_returns=(pass>>8)&1;
  for(u8 n=0;n<10;n++){
   W8Array(GameObjectState,n,states[(pass+n)&7]);
   W8Array(GameObjectAlive,n,(pass>>1)&1);
   W8Array(GameObjectInAir,n,(pass>>2)&1);
   W8Array(GameObjectSkidDirection,n,(pass>>3)&1);
   W8Array(GameObjectXVelocity,n,(pass>>4)&1);
   W8Array(GameObjectFootstepAnimIndex,n,255);
   W8Array(GameObjectCountdownLo,n,pass);
  }
  W8(DemoMode,(pass>>6)&1);W8(P0Lives,(pass>>7)&1?255:4);W8(P1Lives,(pass>>8)&1?255:4);
#if defined(ENEMY_PATHS_TEST) || defined(ENEMY_FAST_TEST)
  /* Independent state/slot/flag axes, rather than correlated modulo bits. */
  u8 flags=pass/80;control=flags;mutate=(flags>>5)&1;born_returns=(flags>>6)&1;
  W8Array(GameObjectState,slot,states[(pass/10)&7]);
  W8Array(GameObjectAlive,slot,flags&1);W8Array(GameObjectInAir,slot,(flags>>1)&1);
  W8Array(GameObjectSkidDirection,slot,(flags>>2)&1);W8Array(GameObjectXVelocity,slot,(flags>>3)&1);
  W8(DemoMode,(flags>>4)&1);W8(P0Lives,flags&128?255:4);W8(P1Lives,flags&128?255:4);
#elif defined(ENEMY_COUNTDOWN_TEST)
  W8Array(GameObjectState,slot,State_Born1);W8Array(GameObjectCountdownLo,slot,pass/10);
#endif
#if defined(ENEMY_BIRDS_TEST)
  W8Array(GameObjectState,slot,pass/10);mutate=(pass/2560)>>1;born_returns=(pass/2560)&1;
#endif
  memcpy(expected,ram,sizeof ram);u8 carry=pass&1;CpuCarryFlag=carry;
  memset(trace,0,sizeof trace);calls=0;digest=0;
  enemy_marker=1;run(0,slot);enemy_marker=2;
  u8 actual_carry=CpuCarryFlag,actual_calls=calls;u32 actual_digest=digest;memcpy(expected_trace,trace,sizeof trace);
  for(u16 n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  CpuCarryFlag=carry;memset(trace,0,sizeof trace);calls=0;digest=0;
  enemy_marker=3;run(1,slot);enemy_marker=4;
  if(actual_carry!=CpuCarryFlag || calls!=actual_calls || digest!=actual_digest || memcmp(trace,expected_trace,sizeof trace)){enemy_difference=65535;goto fail;}
  for(u16 n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
