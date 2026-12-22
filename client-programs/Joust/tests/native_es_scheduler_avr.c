/* Exact retained scheduler/delay C oracle, plus shared-handler integration. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define SpawnNewBird UnusedGameSpawn
#include "../src/game.c"
#undef SpawnNewBird
extern void SpawnNewBird(u8);
extern void RunActiveESRoutine(u8,u8);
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
#if defined(ENEMY_INTEGRATED_TEST)
#include "../src/wave.c"
#else
#include "es_scheduler_reference.h"
#endif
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
extern void CancelESRoutine(u8);
extern void ScheduleNextESRoutine(u8,u8);
extern void ScheduleThisRoutineAgainAfterDelay(u8,u8);
extern void ESRoutineScheduler(void);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile uint16_t enemy_case,enemy_difference;
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static uint32_t events;
static u8 callback_mutate;
static void clobber(void){
 __asm__ __volatile__("ldi r18,0x77\n\tldi r20,0x88\n\tldi r22,0x66\n\tldi r24,0x44\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r18","r20","r22","r24","r26","r27","r30","r31");
}
static void event(u8 kind,u8 arg){
 events=events*109u+kind;events=events*109u+arg;
 for(u8 n=0;n<18;n++){
  events=events*109u+R8Array(ESRoutineIndex,n);
  events=events*109u+R8Array(ESRoutineTimer,n);
 }
 events=events*109u+R8(IncrementingRandSeed);events=events*109u+Cpu_GetCarry();
}
#if !defined(ENEMY_INTEGRATED_TEST)
void RunActiveESRoutine(u8 slot,u8 index){
 event(slot,index);
 if(callback_mutate){
  W8Array(ESRoutineIndex,slot,(u8)(index+3));
  W8Array(ESRoutineIndex,(u8)((slot+1)%18),0);
  if(slot){
   W8Array(ESRoutineIndex,slot-1,(u8)(128|(index&127)));
   W8Array(ESRoutineTimer,slot-1,(index&1)?1:0);
  }
  if(slot>1)W8Array(ESRoutineIndex,slot-2,(u8)((index&127)|1));
  W8(IncrementingRandSeed,(u8)(R8(IncrementingRandSeed)+7));
  Cpu_SetCarry(index&1);
 }
 clobber();
}
#else
static void boundary(u8 kind,u8 arg){
 event(kind,arg);
 if(callback_mutate){W8Array(ESRoutineIndex,0,0x80);W8Array(ESRoutineTimer,0,1);}
 clobber();
}
void ScheduleSFX(u8 arg){boundary(30,arg);}
void DisplayGameMessage(u8 arg){boundary(31,arg);}
void UpdateAIParametersForLevel(void){boundary(32,0);}
void UpdateScoreDisplay(void){boundary(33,0);}
void UpdatePlayerLivesDisplayed(void){boundary(34,0);}
void UpdatePterryRespawnTimer(void){boundary(35,0);W8(PterryCountdownHi,2);W8(PterryCountdownLo,17);}
void CalculateLevelDifficultyRandomTimer(void){
 boundary(36,0);W8(Temp5E,(u8)enemy_case);W8(Temp5F,(u8)(enemy_case>>4));Cpu_SetCarry(enemy_case&1);
}
void SpawnNewBird(u8 slot){boundary(37,slot);W8Array(GameObjectState,slot,State_Born1);}
#endif
static u8 run(u8 reference,u8 slot,u8 arg){
#if defined(ENEMY_HELPERS_TEST)
 u8 values[8];
 if(reference){
  values[0]=ReferenceStartSlot();values[1]=ReferenceCancelled();values[2]=ReferenceDelayed(arg);
  values[3]=ReferenceEncodeNext(arg);values[4]=ReferenceEncodeThis(arg);values[5]=ReferenceDecode(arg);
  values[6]=ReferenceStep(arg);values[7]=ReferenceExpired(arg);
 }else{
  values[0]=GetESSchedulerStartSlot();values[1]=GetCancelledESRoutineIndex();values[2]=ESRoutineIndexIsDelayed(arg);
  values[3]=EncodeESNextRoutineDelayIndex(arg);values[4]=EncodeESThisRoutineDelayIndex(arg);values[5]=DecodeESDelayedRoutineIndex(arg);
  values[6]=StepESRoutineTimer(arg);values[7]=ESDelayTimerExpired(arg);
 }
 for(u8 n=0;n<8;n++)events=events*109u+values[n];
#elif defined(ENEMY_ADAPTERS_TEST)
 switch(enemy_case%3){
  case 0:if(reference)ReferenceCancel(slot);else CancelESRoutine(slot);break;
  case 1:if(reference)ReferenceNext(slot,arg);else ScheduleNextESRoutine(slot,arg);break;
  case 2:if(reference)ReferenceThis(slot,arg);else ScheduleThisRoutineAgainAfterDelay(slot,arg);break;
 }
#else
 if(reference)ReferenceScheduler();else ESRoutineScheduler();
#endif
 return 0;
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;u8 slot=(pass>>3)%18,arg=pass;
  callback_mutate=(pass>>10)&1;
  for(u8 n=0;n<18;n++){
   u8 index=(u8)(pass+n*17);
   if(pass&16)index=(n&1)?0:(u8)(128|index);
   W8Array(ESRoutineIndex,n,index);
   W8Array(ESRoutineTimer,n,(pass&32)?(u8)(pass>>5):(n%3));
  }
  W8Array(ESRoutineIndex,slot,pass>>5);
  W8(IncrementingRandSeed,pass);
#if defined(ENEMY_INTEGRATED_TEST)
  /* Complete 128 active indices x 18 slots x mutation off/on grid. */
  for(u8 n=0;n<18;n++)W8Array(ESRoutineIndex,n,0);
  slot=(pass>>7)%18;callback_mutate=pass>=2304;
  W8Array(ESRoutineIndex,slot,pass&127);
  W8(MaxActiveEnemyIndex,(pass>>4)&7);W8(Difficulty,(pass>>5)&3);W8(Level,pass);
  W8(IsEggWave,(pass&8)?1:0);W8(PterryWave,0);
#endif
  u8 carry=(pass>>8)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);events=0;
  enemy_marker=1;u8 actual=run(0,slot,arg);enemy_marker=2;
  u8 final_carry=Cpu_GetCarry();uint32_t asm_events=events;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);events=0;enemy_marker=3;u8 reference=run(1,slot,arg);enemy_marker=4;
  if(actual!=reference || final_carry!=Cpu_GetCarry() || events!=asm_events){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
