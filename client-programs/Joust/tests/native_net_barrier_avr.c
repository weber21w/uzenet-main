#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "tools/native_net_queries_avr.h"
#ifndef BARRIER_BATCH
#define BARRIER_BATCH 0
#endif
#ifndef BARRIER_PART
#define BARRIER_PART 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.barrier_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[JN_STATE_SIZE],after[4];} state __attribute__((section(".bss.barrier_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[2],after[4];} buttons __attribute__((section(".bss.barrier_buttons")));
__asm__(".global joust_buttons\n.set joust_buttons,buttons+4");
u8 joust_network_phase;
volatile u8 barrier_result,barrier_error,barrier_marker,barrier_zero;
volatile u32 barrier_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_buttons[sizeof buttons],trace[16],expected_trace[16],calls,kind,mutate;
extern void JoustNet_Begin(void),JoustNet_End(void),RefBegin(void),RefEnd(void);
typedef void (*Gate)(void);
extern void GateInvoke(Gate,u8);
__asm__(".section .text.GateInvoke,\"ax\",@progbits\n.global GateInvoke\n.type GateInvoke,@function\nGateInvoke:\npush r16\nmov r16,r22\nmovw r30,r24\nsts barrier_marker,r16\nicall\nsts barrier_zero,r1\ninc r16\nsts barrier_marker,r16\npop r16\nret\n.size GateInvoke,.-GateInvoke\n");
static void event(u8 event,u8 phase,u8 op,u8 n){
 calls++;trace[0]=event;trace[1]=phase;trace[2]=op;trace[3]=n;trace[4]=joust_network_phase;trace[5]=net[JN_SERIAL_PENDING];trace[6]=net[JN_SERIAL_LENGTH];trace[7]=net[JN_REQUEST_ARG3];trace[8]=net[JN_SCORE_FLAGS];trace[9]=buttons.data[0];trace[10]=buttons.data[1];trace[11]=R8(DemoMode);
 if(mutate){
  joust_network_phase^=165;for(u8 i=0;i<JN_STATE_SIZE;i++)net[i]^=i*3+37;
  buttons.data[0]^=90;buttons.data[1]^=165;W8(DemoMode,R8(DemoMode)^128);
 }
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
bool JoustNet_Request(u8 phase,u8 op,u8 n){event(1,phase,op,n);return barrier_case&1;}
void JoustNet_Fail(void){event(2,0,0,0);}
static void reset(void){
 u16 c=barrier_case+32768UL*BARRIER_PART;calls=0;memset(trace,0,sizeof trace);
 memset(state.before,165,4);memset(state.after,90,4);memset(buttons.before,165,4);memset(buttons.after,90,4);
 for(u8 i=0;i<JN_STATE_SIZE;i++)net[i]=i*13+c;
 buttons.data[0]=c;buttons.data[1]=c>>8;joust_network_phase=JN_ROOM;
 net[JN_SERIAL_PENDING]=net[JN_SERIAL_LENGTH]=0;mutate=0;
 if(!BARRIER_BATCH){
  kind=c&1;mutate=(c>>1)&1;
  const u8 phases[]={3,0,7,255},pending[]={0,0,128,255},length[]={0,255,0,128};
  joust_network_phase=phases[(c>>2)&3];net[JN_SERIAL_PENDING]=pending[(c>>4)&3];net[JN_SERIAL_LENGTH]=length[(c>>6)&3];
  memset(game.before,165,4);memset(game.after,90,4);for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;
 }else if(BARRIER_BATCH<=2){kind=BARRIER_BATCH-1;net[JN_SERIAL_PENDING]=c;net[JN_SERIAL_LENGTH]=c>>8;}
 else{kind=BARRIER_BATCH-3;joust_network_phase=c;buttons.data[0]=c>>8;buttons.data[1]=~(c>>8);}
}
static void fail(u8 code){barrier_error=code;barrier_result=0x5a;for(;;){}}
static void check(void){
 reset();GateInvoke(kind?JoustNet_End:JoustNet_Begin,1);
 if(barrier_zero || calls!=1)fail(1);
 if(!BARRIER_BATCH)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_buttons,&buttons,sizeof buttons);memcpy(expected_trace,trace,sizeof trace);u8 phase=joust_network_phase;
 reset();GateInvoke(kind?RefEnd:RefBegin,3);
 if(barrier_zero || calls!=1 || phase!=joust_network_phase || memcmp(expected_state,&state,sizeof state) || memcmp(expected_buttons,&buttons,sizeof buttons) || memcmp(expected_trace,trace,sizeof trace) || (!BARRIER_BATCH && memcmp(expected_game,&game,sizeof game)))fail(2);
}
int main(void){
 memset(&game,105,sizeof game);
 for(barrier_case=0;barrier_case<(BARRIER_BATCH?32768UL:8192UL);barrier_case++)check();
 if(BARRIER_BATCH)for(u16 i=0;i<sizeof game;i++)if(((u8*)&game)[i]!=105)fail(3);
 barrier_result=0xa5;for(;;){}
}
