#include <string.h>
#include <avr/pgmspace.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#ifndef SCORE_FETCH_BATCH
#define SCORE_FETCH_BATCH 0
#endif
#ifndef SCORE_FETCH_PART
#define SCORE_FETCH_PART 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.score_fetch_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.score_fetch_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[128],after[4];} work[2];
struct {u8 before[4],data[32],after[4];} reply;
u8 joust_network_phase;
volatile u8 score_fetch_result,score_fetch_error,score_fetch_marker;
volatile u32 score_fetch_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_work[sizeof work],expected_reply[sizeof reply],trace[5][24],expected_trace[5][24];
static u8 count,length,*active_reply,policy,mutate,seen;
extern bool JoustNet_ScoreFetchReply(u8,u8*),RefFetch(u8,u8*),JoustNet_ScoreReplyHead(u8,u8,u8*),BaselineHead(u8,u8,u8*);
const u8 JoustNet_Config[25] PROGMEM={0};
bool JoustNet_Request(u8 phase,u8 op,u8 n){score_fetch_error=5;return false;}
void JoustNet_Fail(void){score_fetch_error=5;}
void JoustNet_CompleteStep(void){score_fetch_error=5;}
u8 *JoustNet_Workspace(void){
 if(count>=5){score_fetch_error=1;return work[0].data;}
 u8 ordinal=count,which=policy==1?(ordinal&1):policy==2?1:policy==3?(ordinal==0):0;
 if(mutate&4)which^=joust_network_phase&1;
 u8 *p=trace[count++];p[0]=which;p[1]=joust_network_phase;p[2]=net[54];p[3]=active_reply?active_reply[3]:0;p[4]=R8(DemoMode);
 memcpy(p+5,work[0].data+104,7);memcpy(p+12,work[1].data+104,7);p[19]=net[53];p[20]=work[0].data[116];p[21]=work[1].data[116];p[22]=work[0].data[111];p[23]=work[1].data[111];
 if(mutate&1){joust_network_phase=144+count;net[54]^=count*37;W8(DemoMode,R8(DemoMode)^128);for(u8 k=0;k<2;k++)for(u8 i=104;i<=110;i++)work[k].data[i]^=count+i;}
 if((mutate&2) && active_reply){active_reply[3]^=7;for(u8 i=4;i<8;i++)active_reply[i]^=count*13+i;}
 if(mutate&4){work[0].data[116]^=count;work[1].data[116]^=count;}
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
 return work[which].data;
}
static void reset(void){
 u16 c=score_fetch_case+(SCORE_FETCH_BATCH?32768UL*SCORE_FETCH_PART:0);count=0;memset(trace,0,sizeof trace);policy=0;mutate=0;joust_network_phase=36;
 memset(state.before,165,4);memset(state.after,90,4);for(u8 i=0;i<57;i++)net[i]=i*13+c;
 memset(reply.before,165,4);memset(reply.after,90,4);for(u8 i=0;i<32;i++)reply.data[i]=i*17+c;
 for(u8 k=0;k<2;k++){memset(work[k].before,165,4);memset(work[k].after,90,4);for(u8 i=0;i<128;i++)work[k].data[i]=i*11+c+k*19;work[k].data[116]=73;work[k].data[111]=73;}
 active_reply=reply.data;length=8;active_reply[3]=6;
 if(!SCORE_FETCH_BATCH){
  memset(game.before,165,4);memset(game.after,90,4);for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;
  const u8 lens[]={8,7,4,3,0,255,8,8},types[]={6,0,4,255};length=lens[c&7];policy=(c>>5)&3;mutate=(c>>7)&7;
  u8 *sources[]={reply.data,net,net+42,net+46,work[0].data,work[1].data+108,work[0].data+104,0};active_reply=sources[(c>>10)&7];
  if(!active_reply && length>=4)active_reply=reply.data;
  if(active_reply)active_reply[3]=types[(c>>3)&3];
  if(mutate&4){work[0].data[111]=work[1].data[111]=73^3;}
 }else if(SCORE_FETCH_BATCH==1){length=c;active_reply[3]=c>>8;}
 else if(SCORE_FETCH_BATCH==2){policy=c&3;active_reply[4]=c;active_reply[5]=c>>8;active_reply[6]=~c;active_reply[7]=~(c>>8);}
 else{policy=1;work[0].data[116]=work[1].data[116]=c;work[0].data[111]=work[1].data[111]=c>>8;}
}
static void compare_case(void){
 reset();score_fetch_marker=1;bool result=(score_fetch_case&64)?JoustNet_ScoreReplyHead(128,length,active_reply):JoustNet_ScoreFetchReply(length,active_reply);score_fetch_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(!SCORE_FETCH_BATCH)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_work,work,sizeof work);memcpy(expected_reply,&reply,sizeof reply);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,saved_count=count;if(count==2)seen|=1;if(count==3)seen|=2;if(count==5)seen|=4;if(mutate&&count)seen|=8;
 reset();score_fetch_marker=3;bool ref;if((score_fetch_case&64) && BaselineHead(128,length,active_reply))ref=true;else ref=RefFetch(length,active_reply);score_fetch_marker=4;
 if(!result || !ref || zero || score_fetch_error || phase!=joust_network_phase || saved_count!=count || memcmp(expected_state,&state,sizeof state) || memcmp(expected_work,work,sizeof work) || memcmp(expected_reply,&reply,sizeof reply) || memcmp(expected_trace,trace,sizeof trace) || (!SCORE_FETCH_BATCH && memcmp(expected_game,&game,sizeof game))){score_fetch_error=2;score_fetch_result=0x5a;for(;;){}}
}
int main(void){
 memset(&game,105,sizeof game);u32 limit=SCORE_FETCH_BATCH?32768UL:8192;
 for(score_fetch_case=0;score_fetch_case<limit;score_fetch_case++)compare_case();
 if(SCORE_FETCH_BATCH){for(u16 i=0;i<sizeof game;i++)if(((u8*)&game)[i]!=105){score_fetch_error=3;score_fetch_result=0x5a;for(;;){}}}
 else if(seen!=15){score_fetch_error=4;score_fetch_result=0x5a;for(;;){}}
 score_fetch_result=0xa5;for(;;){}
}
