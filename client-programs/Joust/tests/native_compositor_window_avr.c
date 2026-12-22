#include <string.h>
#include "joust7800_types.h"
volatile u8 window_result,window_error,window_marker;
volatile u32 window_case;
u16 planned_work;
u8 planned_blits,joust_native_sprite_overflow;
static u8 needed,remaining,flags,seed;
struct Trace {u8 events[4],count,budgets,gets,blanks,waits;u16 work;u8 tiles,blits;};
static struct Trace trace;
extern void JoustWaitCompositorWindow(void),RefWindow(void);
static void event(u8 value){if(trace.count>=4){window_error=1;return;}trace.events[trace.count++]=value;}
static void clobber(void){
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 JoustCompositorLines(u16 work,u8 tiles,u8 blits){
 event(1);trace.budgets++;trace.work=work;trace.tiles=tiles;trace.blits=blits;
 if(work!=((u16)needed<<8 | remaining) || tiles!=(seed&127) || blits!=(u8)(needed*73+remaining))window_error=2;
 planned_work=0xabcd;planned_blits=0xee;joust_native_sprite_overflow=0xff;clobber();return needed;
}
u8 GetVsyncFlag(void){event(2);trace.gets++;clobber();return flags;}
u8 JoustBlankLinesRemaining(void){event(3);trace.blanks++;planned_work^=0x5a5a;clobber();return remaining;}
void JoustWaitFreshVsync(void){event(4);trace.waits++;planned_blits^=0x55;clobber();}
static void init(void){
 memset(&trace,0,sizeof trace);planned_work=(u16)needed<<8 | remaining;planned_blits=needed*73+remaining;joust_native_sprite_overflow=seed;
}
static u8 run(void){
 seed=needed+remaining;init();window_marker=1;JoustWaitCompositorWindow();window_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)window_error=3;
 struct Trace actual=trace;u16 after_work=planned_work;u8 after_blits=planned_blits,after_overflow=joust_native_sprite_overflow;
 init();window_marker=3;RefWindow();window_marker=4;
 if(memcmp(&actual,&trace,sizeof trace) || after_work!=planned_work || after_blits!=planned_blits || after_overflow!=joust_native_sprite_overflow)window_error=4;
 if(trace.budgets!=1 || trace.gets!=1 || trace.blanks!=(flags==0) || trace.waits!=(flags!=0 || remaining<needed))window_error=5;
 window_case++;return !window_error;
}
int main(void){
 for(u16 need=0;need<256;need++)for(u16 lines=0;lines<256;lines++)for(u8 flag=0;flag<2;flag++){
  needed=need;remaining=lines;flags=flag?(need^lines)|1:0;if(!run())goto bad;
 }
 static const u8 edges[]={0,1,254,255};
 for(u16 flag=0;flag<256;flag++)for(u8 need=0;need<4;need++)for(u8 lines=0;lines<4;lines++){
  needed=edges[need];remaining=edges[lines];flags=flag;if(!run())goto bad;
 }
 window_result=0xa5;for(;;){}
bad:window_result=0x5a;for(;;){}
}
