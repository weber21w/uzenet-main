#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#ifndef EARLY_REPLY_BATCH
#define EARLY_REPLY_BATCH 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.early_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.early_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[32],after[4];} reply;
u8 joust_network_phase;
volatile u8 early_reply_result,early_reply_error,early_reply_marker;
volatile u32 early_reply_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_reply[sizeof reply];
static u8 trace[8],expected_trace[8],count,seen,mutate,length,status,*active_reply;
extern u8 JoustNet_EarlyReply(u8,u8,u8*),RefEarlyReply(u8,u8,u8*);
static void event(u8 kind){
 count++;trace[0]=kind;trace[1]=joust_network_phase;trace[2]=net[53];trace[3]=net[54];
 trace[4]=net[50];trace[5]=net[51];trace[6]=net[52];trace[7]=count;
 if(mutate){for(u8 i=0;i<57;i++)net[i]^=i+kind;joust_network_phase=kind+26;W8(DemoMode,R8(DemoMode)^128);}
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustNet_Stop(void){event(1);}
void JoustNet_Fail(void){event(2);}
static void reset(void){
 u16 c=early_reply_case;
 count=0;memset(trace,0,sizeof trace);memset(state.before,165,4);memset(state.after,90,4);
 memset(reply.before,165,4);memset(reply.after,90,4);
 for(u8 i=0;i<57;i++)net[i]=i*13+c;
 for(u8 i=0;i<32;i++)reply.data[i]=i*17+c;
 if(!EARLY_REPLY_BATCH){
  const u8 phases[]={2,6,4,9,13,10,0,255},lens[]={10,5,3,4},statuses[]={128,16,0,8};
  joust_network_phase=phases[c&7];length=lens[(c>>3)&3];status=statuses[(c>>5)&3];mutate=(c>>7)&1;
  u8 *sources[]={net,net+47,net+48,net+49,net+50,reply.data,reply.data+8,0};
  active_reply=sources[(c>>8)&7];
  if(!active_reply && (length==4 || (status==128 && joust_network_phase==2 && length==10)))active_reply=net;
  if(active_reply){const u8 reasons[]={9,3,0,255};active_reply[3]=reasons[(c>>11)&3];active_reply[4]=(c&128)?3:1;active_reply[5]=1;}
 }else{
  mutate=0;active_reply=reply.data;
  if(EARLY_REPLY_BATCH==1){joust_network_phase=c;status=c>>8;length=4;active_reply[3]=(c&16)?9:255;}
  else if(EARLY_REPLY_BATCH==2){joust_network_phase=c;length=c>>8;status=0;active_reply[3]=2;active_reply[4]=3;active_reply[5]=1;}
  else{joust_network_phase=c;length=4;status=16;active_reply[3]=c>>8;}
 }
 if(!EARLY_REPLY_BATCH || mutate){memset(game.before,165,4);memset(game.after,90,4);for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;}
}
static void compare_case(void){
 reset();early_reply_marker=1;u8 result=JoustNet_EarlyReply(status,length,active_reply);early_reply_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(!EARLY_REPLY_BATCH)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_reply,&reply,sizeof reply);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,saved_count=count;
 seen|=1<<result;
 reset();early_reply_marker=3;u8 ref=RefEarlyReply(status,length,active_reply);early_reply_marker=4;
 if(zero || result!=ref || phase!=joust_network_phase || saved_count!=count ||
    (!EARLY_REPLY_BATCH && memcmp(expected_game,&game,sizeof game)) || memcmp(expected_state,&state,sizeof state) ||
    memcmp(expected_reply,&reply,sizeof reply) || memcmp(expected_trace,trace,sizeof trace)){
  early_reply_error=3;early_reply_result=0x5a;for(;;){}
 }
}
int main(void){
 memset(&game,105,sizeof game);
 u32 limit=EARLY_REPLY_BATCH?65536UL:8192;
 for(early_reply_case=0;early_reply_case<limit;early_reply_case++)compare_case();
 if(EARLY_REPLY_BATCH){for(u16 i=0;i<sizeof game;i++)if(((u8*)&game)[i]!=105){early_reply_error=4;early_reply_result=0x5a;for(;;){}}}
 else if(seen!=7){early_reply_error=5;early_reply_result=0x5a;for(;;){}}
 early_reply_result=0xa5;for(;;){}
}
