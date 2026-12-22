#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#ifndef JOIN_ENTRY_SWEEP_ONLY
#define JOIN_ENTRY_SWEEP_ONLY 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.join_entry_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.join_entry_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[32],after[4];} reply;
u8 joust_network_phase,joust_frontend_mode,joust_buttons[2];
u16 joust_network_frame;
volatile u8 join_entry_result,join_entry_error,join_entry_marker;
volatile u32 join_entry_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_reply[sizeof reply];
static u8 trace[2][16],expected_trace[2][16],count,seen,mutate,accept,length,*active_reply;
static u16 clock_source;
extern u8 JoustNet_JoinEntry(u8,u8*,u16),RefJoinEntry(u8,u8*,u16);
static void put16(u8 at,u16 value){net[at]=value;net[at+1]=value>>8;}
static void event(u8 kind){
 if(count>=2){join_entry_error=1;return;}
 u8 *p=trace[count++];p[0]=kind;p[1]=joust_network_phase;p[2]=joust_frontend_mode;
 p[3]=net[50];p[4]=net[51];p[5]=net[30];p[6]=net[31];p[7]=net[53];p[8]=net[54];
 p[9]=joust_network_frame;p[10]=joust_network_frame>>8;p[11]=joust_buttons[0];p[12]=joust_buttons[1];
 p[13]=active_reply[3];p[14]=clock_source;p[15]=clock_source>>8;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
bool JoustFrontend_JoinPlayer2(void){
 event(1);
 if(mutate&1){
  joust_network_phase=29;joust_frontend_mode^=165;put16(50,0xa53c);put16(30,0x3ca5);
  net[54]^=19;active_reply[3]^=3;clock_source^=65535;joust_network_frame^=0xa53c;
  joust_buttons[0]=42;joust_buttons[1]=165;W8(DemoMode,R8(DemoMode)^128);
 }
 return accept!=0;
}
void JoustNet_Fail(void){
 event(2);joust_network_phase=11;joust_frontend_mode=4;net[53]=238;net[39]=net[40]=0;
 if(mutate&2){put16(50,0x4c97);put16(30,0x974c);joust_frontend_mode=165;clock_source^=0x3ca5;W8(DemoMode,R8(DemoMode)^64);}
}
static void reset(void){
 const u8 lengths[]={4,3,19,0,255,4,4,4},types[]={1,2,0,3,255,1,2,1};
 u16 c=join_entry_case;u8 type;
 count=0;memset(trace,0,sizeof trace);memset(state.before,165,4);memset(state.after,90,4);
 memset(reply.before,165,4);memset(reply.after,90,4);
 for(u8 i=0;i<57;i++)net[i]=i*13+c;
 for(u8 i=0;i<32;i++)reply.data[i]=i*17+c;
 joust_network_phase=6;joust_frontend_mode=c>>4;joust_network_frame=c*197u;
 joust_buttons[0]=c*13;joust_buttons[1]=~c;put16(50,c*211u);put16(30,c*257u);
 if(JOIN_ENTRY_SWEEP_ONLY){
  mutate=0;
  if(join_entry_case<131072UL){
   type=1+(join_entry_case>>16);length=4;clock_source=c;accept=(c&512)!=0;
   active_reply=(c&16)?reply.data:net;
  }else if(join_entry_case<131584UL){
   u16 q=join_entry_case-131072UL;type=1+(q>>8);length=q;clock_source=q*257u;accept=1;
   active_reply=length!=4 && (q&32)?0:reply.data;
  }else{
   type=join_entry_case-131584UL;length=4;clock_source=c*73u;accept=1;
   active_reply=(c&16)?reply.data:net;
  }
 }else{
  memset(game.before,165,4);memset(game.after,90,4);
  for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;
  length=lengths[c&7];type=types[(c>>3)&7];clock_source=(c*73u)^0xa55a;
  accept=(c&512)!=0;mutate=(c>>10)&3;
  u8 *sources[]={net,net+27,net+28,net+47,net+48,reply.data,reply.data+8,0};
  active_reply=sources[(c>>6)&7];if(!active_reply && length==4)active_reply=net+10;
 }
 if(active_reply)active_reply[3]=type;
}
static void compare_case(void){
 reset();join_entry_marker=1;u8 result=JoustNet_JoinEntry(length,active_reply,clock_source);join_entry_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(!JOIN_ENTRY_SWEEP_ONLY)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_reply,&reply,sizeof reply);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,mode=joust_frontend_mode,saved_count=count,button0=joust_buttons[0],button1=joust_buttons[1];
 u16 frame=joust_network_frame,saved_clock=clock_source;
 if(!result)seen|=1;
 if(result==1 && count)seen|=2;
 if(result==1 && !count)seen|=4;
 if(result==2 && count==2)seen|=8;
 if(mutate && count)seen|=16;
 reset();join_entry_marker=3;u8 ref=RefJoinEntry(length,active_reply,clock_source);join_entry_marker=4;
 if(join_entry_error || zero || result!=ref || phase!=joust_network_phase || mode!=joust_frontend_mode ||
    saved_count!=count || button0!=joust_buttons[0] || button1!=joust_buttons[1] || frame!=joust_network_frame || saved_clock!=clock_source ||
    (!JOIN_ENTRY_SWEEP_ONLY && memcmp(expected_game,&game,sizeof game)) || memcmp(expected_state,&state,sizeof state) ||
    memcmp(expected_reply,&reply,sizeof reply) || memcmp(expected_trace,trace,sizeof trace)){
  join_entry_error=3;join_entry_result=0x5a;for(;;){}
 }
}
int main(void){
 if(JOIN_ENTRY_SWEEP_ONLY){
  memset(game.before,165,4);memset(game.after,90,4);memset(game.data,105,sizeof game.data);
  for(join_entry_case=0;join_entry_case<131840UL;join_entry_case++)compare_case();
  for(u16 i=0;i<sizeof game.data;i++)if(game.data[i]!=105){join_entry_error=4;join_entry_result=0x5a;for(;;){}}
  for(u8 i=0;i<4;i++)if(game.before[i]!=165 || game.after[i]!=90){join_entry_error=4;join_entry_result=0x5a;for(;;){}}
 }else{
  for(join_entry_case=0;join_entry_case<8192;join_entry_case++)compare_case();
  if(seen!=31){join_entry_error=5;join_entry_result=0x5a;for(;;){}}
 }
 join_entry_result=0xa5;for(;;){}
}
