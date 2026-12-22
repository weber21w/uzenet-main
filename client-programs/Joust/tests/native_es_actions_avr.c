/* Independent verbatim C actions/scheduler/RNG versus standalone AVR. */
#include <string.h>
#include <avr/io.h>
#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_platform.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"
#include "joust_asm_offsets.h"
u8 ram[JOUST7800_RAM_SIZE],CpuCarryFlag;
u8 Cpu_GetCarry(void){return CpuCarryFlag;}
void Cpu_SetCarry(u8 carry){CpuCarryFlag=carry!=0;}
#define GetESSchedulerStartSlot ReferenceStartSlot
#define GetCancelledESRoutineIndex ReferenceCancelled
#define ESRoutineIndexIsDelayed ReferenceDelayed
#define EncodeESNextRoutineDelayIndex ReferenceEncodeNext
#define EncodeESThisRoutineDelayIndex ReferenceEncodeThis
#define DecodeESDelayedRoutineIndex ReferenceDecode
#define StepESRoutineTimer ReferenceStep
#define ESDelayTimerExpired ReferenceExpired
#define CancelESRoutine ReferenceCancel
#define ScheduleNextESRoutine ReferenceNext
#define ScheduleThisRoutineAgainAfterDelay ReferenceThis
#define ESRoutineScheduler ReferenceScheduler
#define RunActiveESRoutine ReferenceActive
#define ReturnRandInAWithCarry ReferenceRand
#include "es_actions_reference.h"
#undef GetESSchedulerStartSlot
#undef GetCancelledESRoutineIndex
#undef ESRoutineIndexIsDelayed
#undef EncodeESNextRoutineDelayIndex
#undef EncodeESThisRoutineDelayIndex
#undef DecodeESDelayedRoutineIndex
#undef StepESRoutineTimer
#undef ESDelayTimerExpired
#undef CancelESRoutine
#undef ScheduleNextESRoutine
#undef ScheduleThisRoutineAgainAfterDelay
#undef ESRoutineScheduler
#undef RunActiveESRoutine
#undef ReturnRandInAWithCarry
extern void RunActiveESRoutine(u8,u8);
extern void ESRoutineScheduler(void);
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile uint16_t enemy_case,enemy_difference;
static uint16_t seed=6271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static uint32_t events;
static u8 callback_mutate;
static void boundary(u8 kind,u8 arg){
 events=events*109u+kind;events=events*109u+arg;
 for(u8 n=0;n<18;n++){
  events=events*109u+ram[JO_ESRoutineIndex+n];
  events=events*109u+ram[JO_ESRoutineTimer+n];
 }
 events=events*109u+R8(IsEggWave);events=events*109u+CpuCarryFlag;
 if(callback_mutate){
  for(u8 n=0;n<18;n++){
   ram[JO_ESRoutineIndex+n]=(ram[JO_ESRoutineIndex+n]^0x3d)&127;
   ram[JO_ESRoutineTimer+n]+=(u8)(n+3);
  }
  W8(IsEggWave,R8(IsEggWave)^1);CpuCarryFlag^=1;
  W8(ESTemp6E,(u8)(R8(ESTemp6E)+3));
 }
 __asm__ __volatile__("ldi r18,0x77\n\tldi r20,0x88\n\tldi r22,0x66\n\tldi r24,0x44\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r18","r20","r22","r24","r26","r27","r30","r31");
}
void SetAnyPterrysToLeaving(void){boundary(1,0);}
void DisplayLevelStartMsg(void){boundary(2,0);}
void DisplayGameMessage(u8 arg){boundary(3,arg);}
void InitializeWave(void){boundary(4,0);}
void SetupEggWave(void){boundary(5,0);}
static void run(u8 reference,u8 slot,u8 index){
#if defined(ENEMY_SCHEDULER_TEST)
 if(reference)ReferenceScheduler();else ESRoutineScheduler();
#else
 if(reference)ReferenceActive(slot,index);else RunActiveESRoutine(slot,index);
#endif
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=(pass>>8)%18,index=pass,carry=(pass>>8)&1;
  callback_mutate=pass>=4608;
#if defined(ENEMY_RANDOM_TEST)
  slot=(pass/79)%18;index=pass%79;callback_mutate=(pass>>3)&1;
  W8(ESTemp6E,pass);W8(LeftFlameAnimationIndex,pass);W8(RightFlameAnimationIndex,pass>>3);
#elif defined(ENEMY_EDGES_TEST)
  static const u8 routines[]={1,4,6,8,9,11,13,15};
  index=routines[(pass>>8)&7];slot=(pass>>5)%18;
  callback_mutate=(pass>>11)&1;
  W8(ESTemp6E,pass);W8(LeftFlameAnimationIndex,pass);W8(RightFlameAnimationIndex,(u8)(255-pass));
  W8(IncrementingRandSeed,pass);
#elif defined(ENEMY_SCHEDULER_TEST)
  callback_mutate=(pass>>3)&1;
  for(u8 n=0;n<18;n++){
   u8 code=(pass+n*17)%128;
   if((pass+n)&1)code|=128;
   W8Array(ESRoutineIndex,n,code);W8Array(ESRoutineTimer,n,n%3);
  }
#endif
  W8Array(ESRoutineIndex,slot,index);
  if(!(pass&256)){W8(PterryState1,0);W8(PterryState2,0);W8(PterryState3,0);}
  W8(IsEggWave,(pass>>4)&1);
  memcpy(expected,ram,sizeof ram);CpuCarryFlag=carry;events=0;
  enemy_marker=1;run(0,slot,index);enemy_marker=2;
  u8 final_carry=CpuCarryFlag;uint32_t asm_events=events;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  CpuCarryFlag=carry;events=0;enemy_marker=3;run(1,slot,index);enemy_marker=4;
  if(final_carry!=CpuCarryFlag || events!=asm_events){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
