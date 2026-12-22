#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
volatile u8 shake_result,shake_error,shake_marker;
volatile u32 shake_case;
static u8 reference,calls[2],mutate,seed;
static struct Record {void *context;u8 begin,end,row; s8 shift;} trace[2][4];
extern void RefShake(void (*)(void *,u8,u8,u8,s8),void *);
static void sink(void *ctx,u8 begin,u8 end,u8 row,s8 shift){
 u8 i=calls[reference]++;if(i>=4){shake_error=1;return;}
 trace[reference][i]=(struct Record){ctx,begin,end,row,shift};
 if(mutate){W8(Platform4XCoordinate,R8(Platform4XCoordinate)^seed);W8(ESRoutineIndex+15,R8(ESRoutineIndex+15)^seed);}
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void init(u8 es,u8 delta){
 W8(ESRoutineIndex+16,es);W8(ESRoutineIndex+14,es+94);W8(ESRoutineIndex+15,es+239);
 W8(Platform0XCoordinate,0x37 + delta);W8(Platform4XCoordinate,0x2e + delta);
 W8(Platform5XCoordinate,delta);W8(Platform6XCoordinate,0x88+delta);
}
static u8 run(u8 es,u8 delta){
 seed=es^delta;void *ctx=seed&1?(void *)0xbeef:0;
 memset(trace,0,sizeof trace);calls[0]=calls[1]=0;
 reference=0;init(es,delta);shake_marker=1;JoustView_VisitShakeSpans(sink,ctx);shake_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)shake_error=2;
 reference=1;init(es,delta);shake_marker=3;RefShake(sink,ctx);shake_marker=4;
 if(calls[0]!=calls[1] || memcmp(trace[0],trace[1],sizeof trace[0]))shake_error=3;
 shake_case++;return !shake_error;
}
int main(void){
 for(u16 es=0;es<256;es++)for(u16 delta=0;delta<256;delta++)if(!run(es,delta))goto bad;
 mutate=1;
 for(u16 es=0;es<256;es++)for(u8 delta=0;delta<2;delta++)if(!run(es,delta?255:1))goto bad;
 shake_result=0xa5;for(;;){}
bad:shake_result=0x5a;for(;;){}
}
