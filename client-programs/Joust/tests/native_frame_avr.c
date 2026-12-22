#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include <string.h>
u8 ram[JOUST7800_RAM_SIZE],joust_frontend_mode;
volatile u8 frame_result,frame_error,frame_marker;
volatile u16 frame_case;
static u8 variant,count,trace[10],before[JOUST7800_RAM_SIZE],actual[JOUST7800_RAM_SIZE],saved_trace[10];
extern void RefFrame(void),RefDemo(void);
static void clobber(void){__asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");}
static void event(u8 code){if(count>=10){frame_error=1;return;}trace[count++]=code;ram[0]^=code*17;clobber();}
void NmiProcessNormalGame(void){event(1);}
bool FrontendFrameGate(void){event(2);return variant&1;}
bool ProcessGameEndingDelay(void){event(3);return variant&2;}
void UpdateAllGameObjects(void){event(4);}
void ESRoutineScheduler(void){event(5);}
void ManageMessageTimers(void){event(6);}
void DisplayRoutineInit(void){event(7);}
void CommitRenderListToDisplayLists(void){event(8);}
void ClearScores(void){event(1);memset(RP(P0Score),0,6);}
void InitializeNewGame(void){event(2);W8(Level,0);W8(LevelBCD,1);W8(ESRoutineIndex+9,10);}
void DisplayLevelStartMsg(void){event(3);W8(ESRoutineIndex+17,20);}
void InitializeWave(void){event(4);W8(EnemyBirdCount,6);}
int main(void){
 for(frame_case=0;frame_case<1024;frame_case++){
  variant=frame_case;for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+frame_case);
  memcpy(before,ram,sizeof ram);memset(trace,0,sizeof trace);count=0;joust_frontend_mode=variant;
  frame_marker=1;if(frame_case<512)Frame();else JoustFrontend_StartDemo();frame_marker=2;
  u8 saved_count=count,saved_mode=joust_frontend_mode,zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(actual,ram,sizeof ram);memcpy(saved_trace,trace,sizeof trace);
  memcpy(ram,before,sizeof ram);memset(trace,0,sizeof trace);count=0;joust_frontend_mode=variant;
  frame_marker=3;if(frame_case<512)RefFrame();else RefDemo();frame_marker=4;
  if(zero || saved_count!=count || saved_mode!=joust_frontend_mode || memcmp(actual,ram,sizeof ram) || memcmp(saved_trace,trace,sizeof trace)){frame_error=2;frame_result=0x5a;for(;;){}}
 }
 frame_result=0xa5;for(;;){}
}
