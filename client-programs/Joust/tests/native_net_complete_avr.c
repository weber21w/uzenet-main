#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#ifndef COMPLETE_SWEEP_ONLY
#define COMPLETE_SWEEP_ONLY 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.complete_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.complete_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[26],after[4];} chat __attribute__((section(".bss.complete_chat")));
__asm__(".global joust_chat\n.set joust_chat,chat+4");
struct {u8 before[4],data[32],after[4];} names;
u8 joust_network_phase,joust_frontend_mode,joust_title_option,joust_buttons[2];
u16 joust_network_frame;
volatile u8 complete_result,complete_error,complete_marker;
volatile u32 complete_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_chat[sizeof chat],expected_names[sizeof names];
static u8 trace[2][16],expected_trace[2][16],count,seen,mutate;
static u16 queue;
static u8 mismatch,raw_sweep;
extern void JoustNet_Complete(void),RefComplete(void);
static void put16(u8 at,u16 value){net[at]=value;net[at+1]=value>>8;}
static void event(u8 kind,u8 arg){
 if(count>=2){complete_error=1;return;}
 u8 *p=trace[count++];p[0]=kind;p[1]=arg;p[2]=joust_network_phase;p[3]=net[52];p[4]=net[54];
 p[5]=net[55];p[6]=net[56];p[7]=joust_network_frame;p[8]=joust_network_frame>>8;
 p[9]=chat.data[23];p[10]=joust_frontend_mode;p[11]=joust_title_option;
 p[12]=R8(P0Lives);p[13]=R8(P0Lives+1);p[14]=R8(DemoMode);p[15]=net[50];
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
const u8 *JoustNet_Name(u8 seat){
 event(1,seat);
 if(seat)complete_error=2;
 if(mutate&1){
  net[54]^=19;net[52]^=240;net[55]^=165;net[56]^=90;
  joust_network_frame^=0xa53c;chat.data[23]^=130;
  joust_title_option^=96;joust_frontend_mode^=7;
  joust_buttons[0]=42;joust_buttons[1]=165;
  W8(P0Lives,R8(P0Lives)^128);W8(P0Lives+1,R8(P0Lives+1)^128);W8(DemoMode,R8(DemoMode)^1);
 }
 return names.data+((!COMPLETE_SWEEP_ONLY && (complete_case&256))?16:0);
}
void JoustNet_CompleteStep(void){
 event(2,0);joust_network_phase=5;
 if(mutate&2){put16(50,0x3ca5);net[52]^=127;net[55]^=90;net[56]^=165;joust_frontend_mode^=240;joust_title_option^=1;}
}
static void reset(void){
 u16 c=complete_case;count=0;memset(trace,0,sizeof trace);
 memset(state.before,165,4);memset(state.after,90,4);memset(chat.before,165,4);memset(chat.after,90,4);
 memset(names.before,165,4);memset(names.after,90,4);
 for(u8 i=0;i<57;i++)net[i]=i*13+c;
 for(u8 i=0;i<26;i++)chat.data[i]=i*17+c;
 for(u8 i=0;i<32;i++)names.data[i]=i*19+c;
 if(COMPLETE_SWEEP_ONLY){
  u8 nibble=(queue&15)^(mismatch?1:0);
  u8 raw=((nibble&3)<<2)|((nibble&4)?16:0)|((nibble&8)?64:0);
  if(raw_sweep)raw=(u8)complete_case;
  joust_network_phase=8;joust_frontend_mode=2;joust_title_option=64;
  net[54]=queue&1;put16(55,queue);net[52]=queue>>8;
  joust_network_frame=queue;chat.data[23]=queue;
  joust_buttons[0]=(net[54]&1)?(u8)~raw:raw;
  joust_buttons[1]=(net[54]&1)?raw:(u8)~raw;mutate=0;
  W8(P0Lives,3);W8(P0Lives+1,3);W8(DemoMode,0);
 }else{
  const u8 phases[]={8,0,7,255};
  memset(game.before,165,4);memset(game.after,90,4);
  for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;
  joust_network_phase=phases[c&3];joust_frontend_mode=c>>4;joust_title_option=c>>1;
  net[54]=((c>>2)&239)|((c&256)?16:0);put16(55,c*7919u);
  joust_network_frame=(c&2048)?65535u:c*257u;
  joust_buttons[0]=c>>2;joust_buttons[1]=~(c>>2);mutate=((c>>9)&1)|((c>>9)&2);
  W8(P0Lives,(c&32)?128:3);W8(P0Lives+1,(c&64)?255:0);W8(DemoMode,(c&128)?1:0);
 }
}
static void compare_case(void){
 reset();u8 initial_phase=joust_network_phase;
 complete_marker=1;JoustNet_Complete();complete_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(!COMPLETE_SWEEP_ONLY)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_chat,&chat,sizeof chat);
 memcpy(expected_names,&names,sizeof names);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,mode=joust_frontend_mode,option=joust_title_option;
 u8 button0=joust_buttons[0],button1=joust_buttons[1],saved_count=count;u16 frame=joust_network_frame;
 if(count && trace[0][0]==1)seen|=1;
 if(count==2)seen|=2;
 if(phase==35)seen|=4;
 if(initial_phase!=8 && !count)seen|=8;
 if(initial_phase==8 && !count)seen|=16;
 if(count==1 && trace[0][0]==2)seen|=32;
 reset();complete_marker=3;RefComplete();complete_marker=4;
 if(complete_error || zero || phase!=joust_network_phase || mode!=joust_frontend_mode || option!=joust_title_option ||
    button0!=joust_buttons[0] || button1!=joust_buttons[1] || frame!=joust_network_frame || saved_count!=count ||
    (!COMPLETE_SWEEP_ONLY && memcmp(expected_game,&game,sizeof game)) || memcmp(expected_state,&state,sizeof state) ||
    memcmp(expected_chat,&chat,sizeof chat) || memcmp(expected_names,&names,sizeof names) || memcmp(expected_trace,trace,sizeof trace)){
  complete_error=3;complete_result=0x5a;for(;;){}
 }
}
int main(void){
 if(COMPLETE_SWEEP_ONLY){
  memset(game.before,165,4);memset(game.after,90,4);memset(game.data,105,sizeof game.data);
  complete_case=0;
  for(mismatch=0;mismatch<2;mismatch++){
   queue=0;do{compare_case();complete_case++;}while(++queue);
  }
  raw_sweep=1;
  for(u16 c=0;c<4096;c++){queue=0x1a50|(c>>8);compare_case();complete_case++;}
  for(u16 i=0;i<sizeof game.data;i++){
   u8 want=i==JoustRam_Index(P0Lives)||i==JoustRam_Index(P0Lives+1)?3:i==JoustRam_Index(DemoMode)?0:105;
   if(game.data[i]!=want){complete_error=4;complete_result=0x5a;for(;;){}}
  }
  for(u8 i=0;i<4;i++)if(game.before[i]!=165 || game.after[i]!=90){complete_error=4;complete_result=0x5a;for(;;){}}
 }else{
  for(complete_case=0;complete_case<8192;complete_case++)compare_case();
  if(seen!=63){complete_error=5;complete_result=0x5a;for(;;){}}
 }
 complete_result=0xa5;for(;;){}
}
