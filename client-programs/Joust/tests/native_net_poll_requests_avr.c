#include <string.h>
#include <stdbool.h>
#include <stdint.h>
typedef uint8_t u8;
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.poll_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
u8 joust_network_phase;
volatile u8 poll_result,poll_error,poll_marker;
volatile uint16_t poll_case;
static u8 expected_state[sizeof state],trace[5][12],expected_trace[5][12],count,chain_seen;
extern void JoustNet_PollRequests(void),RefPoll(void);
bool JoustNet_Request(u8 phase,u8 op,u8 n){
 if(count>=5){poll_error=1;return false;}
 u8 *p=trace[count++];p[0]=phase;p[1]=op;p[2]=n;p[3]=joust_network_phase;p[4]=net[30];p[5]=net[31];p[6]=net[39];p[7]=net[40];p[8]=net[45];p[9]=net[46];p[10]=net[50];p[11]=net[54];
 net[30]=(u8)(poll_case*3+count);net[31]=(u8)(poll_case>>3);
 if(poll_case&1)joust_network_phase=phase;
 if(poll_case&128){
  switch(op){case 31:joust_network_phase=24;break;case 2:case 3:joust_network_phase=30;break;case 30:joust_network_phase=14;break;case 23:joust_network_phase=4;break;default:joust_network_phase=7;break;}
 }
 if(poll_case&256)net[39]=count&1;
 if(poll_case&512)net[40]=count&1;
 if(poll_case&1024)net[45]^=count;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
 return poll_case&1;
}
static void reset(void){
 const u8 phases[]={23,25,24,26,30,14,4,13,10,0,7,15,17,39,255,5};
 count=0;memset(trace,0,sizeof trace);memset(state.before,165,4);memset(state.after,90,4);
 for(u8 i=0;i<57;i++)net[i]=i*13+poll_case;
 joust_network_phase=phases[(poll_case>>1)&15];
 net[39]=(poll_case&32)?(u8)((poll_case>>8)|1):0;
 net[40]=(poll_case&64)?(u8)((poll_case>>7)|1):0;
 net[45]=(poll_case&2048)?0:(u8)(poll_case>>4);
}
int main(void){
 for(poll_case=0;poll_case<16384;poll_case++){
 reset();poll_marker=1;JoustNet_PollRequests();poll_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 memcpy(expected_state,&state,sizeof state);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,saved_count=count;
 if(count==5)chain_seen|=(poll_case&1)?2:1;
 reset();poll_marker=3;RefPoll();poll_marker=4;
 if(poll_error || zero || phase!=joust_network_phase || saved_count!=count || memcmp(expected_state,&state,sizeof state) || memcmp(expected_trace,trace,sizeof trace)){
 poll_error=2;poll_result=0x5a;for(;;){}
 }
 }
 if(chain_seen!=3){poll_error=3;poll_result=0x5a;for(;;){}}
 poll_result=0xa5;for(;;){}
}
