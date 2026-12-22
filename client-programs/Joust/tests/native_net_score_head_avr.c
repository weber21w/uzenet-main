#include <string.h>
#include <avr/pgmspace.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#ifndef SCORE_HEAD_BATCH
#define SCORE_HEAD_BATCH 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.score_head_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.score_head_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[32],after[4];} reply;
/* Padded flash makes all 256 offset bytes defined in the fixture. Production
 * reaches offsets 0..7 and has a 25-byte config. Both cross-page arithmetic
 * and the special two-byte copy at offset 6 are checked here. */
const u8 JoustNet_Config[261] PROGMEM={
#define B(x) x,x+1,x+2,x+3,x+4,x+5,x+6,x+7,x+8,x+9,x+10,x+11,x+12,x+13,x+14,x+15
 B(0),B(16),B(32),B(48),B(64),B(80),B(96),B(112),B(128),B(144),B(160),B(176),B(192),B(208),B(224),B(240),81,37,142,19,253
#undef B
};
u8 joust_network_phase;
volatile u8 score_head_result,score_head_error,score_head_marker;
volatile u32 score_head_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_reply[sizeof reply],trace[64],expected_trace[64];
static u8 count,status,length,*active_reply,mutate,accept,direct,offset,seen;
extern bool JoustNet_ScoreReplyHead(u8,u8,u8*),RefHead(u8,u8,u8*);
extern void JoustNet_ScoreOpen(u8),RefOpen(u8);
static void event(u8 kind,u8 phase,u8 op,u8 n){
 if(count++){score_head_error=1;return;}
 trace[0]=kind;trace[1]=joust_network_phase;trace[2]=phase;trace[3]=op;trace[4]=n;memcpy(trace+5,net,57);trace[62]=R8(DemoMode);
 if(mutate){for(u8 i=0;i<57;i++)net[i]^=i+kind;joust_network_phase=kind+20;W8(DemoMode,R8(DemoMode)^128);}
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
bool JoustNet_Request(u8 phase,u8 op,u8 n){event(1,phase,op,n);return accept;}
void JoustNet_Fail(void){event(2,0,0,0);}
void JoustNet_CompleteStep(void){event(3,0,0,0);}
bool JoustNet_ScoreFetchReply(u8 n,u8 *v){if(n!=length || v!=active_reply)score_head_error=5;event(4,0,0,n);return true;}
static void reset(void){
 u16 c=score_head_case;count=0;memset(trace,0,sizeof trace);mutate=0;accept=1;direct=0;
 memset(state.before,165,4);memset(state.after,90,4);memset(reply.before,165,4);memset(reply.after,90,4);
 for(u8 i=0;i<57;i++)net[i]=i*13+c;
 for(u8 i=0;i<32;i++)reply.data[i]=i*17+c;
 if(!SCORE_HEAD_BATCH){memset(game.before,165,4);memset(game.after,90,4);for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;}
 active_reply=reply.data;status=128;length=4;joust_network_phase=32;net[54]=c;
 if(!SCORE_HEAD_BATCH){
  if(c>=8192){direct=1;offset=c;mutate=(c>>8)&1;accept=(c>>9)&1;}
  else{
   const u8 phases[]={31,32,34,35,36,37,0,255},lens[]={7,4,8,3},statuses[]={128,16,0,255},types[]={1,0,6,255};
   joust_network_phase=phases[(c>>8)&7];length=lens[(c>>11)&3];status=statuses[(c>>6)&3];mutate=(c>>4)&1;accept=(c>>5)&1;
   u8 *sources[]={net,net+42,net+51,net+47,reply.data,reply.data+8,net+10,0};active_reply=sources[(c>>3)&7];
   bool reads=status==128 && ((joust_network_phase==31 && length==7) || (joust_network_phase==32 && length==4) || (joust_network_phase==34 && !(net[54]&8) && length==8));
   if(!active_reply && reads)active_reply=reply.data;
   if(active_reply)active_reply[3]=types[(c>>1)&3];
  }
 }else if(SCORE_HEAD_BATCH==1){joust_network_phase=c;status=c>>8;const u8 lens[]={7,4,8,3};length=lens[c&3];active_reply[3]=(c&16)?6:0;}
 else if(SCORE_HEAD_BATCH<=4){joust_network_phase=SCORE_HEAD_BATCH==2?31:SCORE_HEAD_BATCH==3?32:34;net[54]=0;length=c;active_reply[3]=c>>8;}
 else{joust_network_phase=(c&1)?34:32;net[45]=c>>8;length=(c&1)?8:4;active_reply[3]=(c&1)?6:0;}
}
static void compare_case(void){
 reset();score_head_marker=1;bool result=direct?(JoustNet_ScoreOpen(offset),true):JoustNet_ScoreReplyHead(status,length,active_reply);score_head_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(!SCORE_HEAD_BATCH)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_reply,&reply,sizeof reply);memcpy(expected_trace,trace,64);
 u8 phase=joust_network_phase,saved_count=count;
 if(!result)seen|=1;else seen|=2;if(count)seen|=4;if(direct)seen|=8;if(mutate&&count)seen|=16;
 reset();score_head_marker=3;bool ref=direct?(RefOpen(offset),true):RefHead(status,length,active_reply);score_head_marker=4;
 if(zero || score_head_error || result!=ref || phase!=joust_network_phase || saved_count!=count || memcmp(expected_state,&state,sizeof state) || memcmp(expected_reply,&reply,sizeof reply) || memcmp(expected_trace,trace,64) || (!SCORE_HEAD_BATCH && memcmp(expected_game,&game,sizeof game))){score_head_error=2;score_head_result=0x5a;for(;;){}}
}
int main(void){
 memset(&game,105,sizeof game);
 u32 limit=SCORE_HEAD_BATCH?65536UL:9216;
 for(score_head_case=0;score_head_case<limit;score_head_case++)compare_case();
 if(SCORE_HEAD_BATCH){for(u16 i=0;i<sizeof game;i++)if(((u8*)&game)[i]!=105){score_head_error=3;score_head_result=0x5a;for(;;){}}}
 else if(seen!=31){score_head_error=4;score_head_result=0x5a;for(;;){}}
 score_head_result=0xa5;for(;;){}
}
