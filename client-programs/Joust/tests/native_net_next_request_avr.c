#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include "joust_uzebox_input.h"
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.next_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
u8 joust_network_phase;
volatile u8 next_result,next_error,next_marker;
volatile u16 next_case;
static u8 expected_state[sizeof state],trace[4][12],expected_trace[4][12],count,seen,sweep;
extern bool JoustNet_NextRequest(void),RefNext(void);
static void event(u8 kind,u8 a,u8 b,u8 c){
 if(count>=4){next_error=1;return;}
 u8 *p=trace[count++];p[0]=kind;p[1]=a;p[2]=b;p[3]=c;p[4]=joust_network_phase;p[5]=net[39];p[6]=net[40];p[7]=net[45];p[8]=net[50];p[9]=net[51];p[10]=net[55];p[11]=net[56];
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 JoustChat_Op(void){
 event(1,0,0,0);
 if(!sweep && (next_case&256)){joust_network_phase^=77;net[39]=3;net[40]=7;}
 return (!sweep && (next_case&16))?(u8)((next_case>>5)|1):0;
}
UzeboxRawInput UzeboxInput_ReadRaw(void){
 event(2,0,0,0);
 if(!sweep && (next_case&512)){net[55]^=165;net[56]^=90;}
 UzeboxRawInput raw={next_case*7919u,(u16)~next_case};return raw;
}
bool JoustNet_Request(u8 phase,u8 op,u8 n){
 event(3,phase,op,n);
 if(!sweep && (next_case&1024)){net[50]^=91;net[51]^=31;net[55]^=89;net[56]^=173;}
 if(sweep || (next_case&1))joust_network_phase=phase;
 return sweep || (next_case&1);
}
static void reset(void){
 const u8 phases[]={5,0,7,30};
 count=0;memset(trace,0,sizeof trace);memset(state.before,165,4);memset(state.after,90,4);
 for(u8 i=0;i<57;i++)net[i]=i*13+next_case;
 joust_network_phase=phases[(next_case>>1)&3];
 u16 q=next_case*7919u;net[55]=q;net[56]=q>>8;
 net[39]=(next_case&8)?(u8)((next_case>>7)|1):0;
 net[40]=(next_case&32)?(u8)((next_case>>8)|1):0;
 if(sweep){joust_network_phase=5;net[39]=net[40]=0;net[55]=next_case;net[56]=next_case>>8;}
}
static void compare_case(void){
 reset();next_marker=1;u8 a=JoustNet_NextRequest();next_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 memcpy(expected_state,&state,sizeof state);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,saved_count=count;
 if(count==3 && (next_case&1) && !a)seen|=1;
 if(a && !(next_case&1))seen|=2;
 if(count==3 && !a && !(next_case&1))seen|=4;
 reset();next_marker=3;u8 b=RefNext();next_marker=4;
 if(next_error || zero || a!=b || phase!=joust_network_phase || saved_count!=count || memcmp(expected_state,&state,sizeof state) || memcmp(expected_trace,trace,sizeof trace)){
 next_error=2;next_result=0x5a;for(;;){}
 }
}
int main(void){
 for(next_case=0;next_case<16384;next_case++)compare_case();
 sweep=1;next_case=0;
 do{compare_case();}while(++next_case);
 if(seen!=7){next_error=3;next_result=0x5a;for(;;){}}
 next_result=0xa5;for(;;){}
}
