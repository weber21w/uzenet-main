#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#define CHUNKS ((JOUST7800_RAM_SIZE+3u)/16u)
#define PRIMARY (CHUNKS*144u)
#define CASES (PRIMARY+1536u+512u)
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.join_reply_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.join_reply_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[32],after[4];} reply;
u8 joust_network_phase,joust_frontend_mode,joust_buttons[2];
u16 joust_network_frame;
volatile u8 join_reply_result,join_reply_error,join_reply_marker;
volatile u16 join_reply_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_reply[sizeof reply];
static u8 trace[24],expected_trace[24],count,carry,carry_argument,mutate,seen;
static u8 status,length,*active_reply;
extern bool JoustNet_JoinReply(u8,u8,u8*),RefJoinReply(u8,u8,u8*);
static u16 get16(u8 at){return net[at]|((u16)net[at+1]<<8);}
static void put16(u8 at,u16 value){net[at]=value;net[at+1]=value>>8;}
static void event(u8 kind,u8 value){
 if(count++){join_reply_error=1;return;}
 trace[0]=kind;trace[1]=value;trace[2]=joust_network_phase;trace[3]=net[50];trace[4]=net[51];
 trace[5]=net[52];trace[6]=net[55];trace[7]=net[56];trace[8]=joust_buttons[0];trace[9]=joust_buttons[1];
 trace[10]=joust_frontend_mode;trace[11]=R8(JOUST_LOBBY_TIMER);
 trace[12]=joust_network_frame;trace[13]=joust_network_frame>>8;
 trace[14]=game.data[JOUST7800_RAM_SIZE-13u];trace[15]=game.data[JOUST7800_RAM_SIZE-1u];
 trace[16]=active_reply[16];trace[17]=active_reply[17];trace[18]=active_reply[18];
 trace[19]=net[30];trace[20]=net[31];
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void Cpu_SetCarry(u8 value){
 event(1,value);carry_argument=value;carry=value&1;
 if(mutate){put16(50,0);put16(30,get16(30)+17);joust_network_phase=15;net[52]^=240;
  joust_network_frame^=0xa53c;active_reply[17]^=126;active_reply[18]^=33;}
}
void JoustNet_Fail(void){
 event(2,0);joust_network_phase=11;joust_frontend_mode=4;net[52]=10;
 if(mutate){put16(50,0xa53c);joust_network_frame^=0x3ca5;joust_buttons[0]=42;}
}
static void reset(void){
 const u8 statuses[]={0,128,16},lengths[]={3,19,0,255};
 u16 c=join_reply_case,q=c/CHUNKS,cursor=(c%CHUNKS)*16u;
 u8 source;
 if(c<PRIMARY){
  joust_network_phase=15+q%3;q/=3;status=statuses[q%3];q/=3;length=lengths[q%4];q/=4;
  mutate=q&1;source=(q>>1)&1;
 }else if(c<PRIMARY+1536u){
  q=c-PRIMARY;joust_network_phase=15+(q/256u)%3;cursor=JOUST7800_RAM_SIZE-13u;
  status=q<768u?(u8)q:128;length=q<768u?19:(u8)q;mutate=(q>>3)&1;source=(q>>4)&1;
 }else{
  q=c-PRIMARY-1536u;joust_network_phase=16;cursor=JOUST7800_RAM_SIZE-13u;
  status=128;length=19;mutate=q>>8;source=(q>>3)&1;
 }
 count=0;memset(trace,0,sizeof trace);memset(game.before,165,4);memset(game.after,90,4);
 memset(state.before,165,4);memset(state.after,90,4);memset(reply.before,165,4);memset(reply.after,90,4);
 for(u16 i=0;i<sizeof game.data;i++)game.data[i]=(u8)(i*37+c);
 for(u8 i=0;i<57;i++)net[i]=i*13+c;
 for(u8 i=0;i<32;i++)reply.data[i]=i*17+c;
 put16(50,cursor);put16(30,c*257u);joust_network_frame=c*197u;
 carry=c&1;carry_argument=0xa5;joust_frontend_mode=c>>4;joust_buttons[0]=c*13;joust_buttons[1]=~c;
 W8(JOUST_LOBBY_TIMER,(c&1)?0:(u8)c|1);
 active_reply=source?reply.data:net;
 if(c>=PRIMARY+1536u)active_reply[16]=(u8)q;
}
int main(void){
 for(join_reply_case=0;join_reply_case<CASES;join_reply_case++){
  reset();u8 phase_before=joust_network_phase;
  join_reply_marker=1;bool result=JoustNet_JoinReply(status,length,active_reply);join_reply_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(expected_game,&game,sizeof game);memcpy(expected_state,&state,sizeof state);
  memcpy(expected_reply,&reply,sizeof reply);memcpy(expected_trace,trace,sizeof trace);
  u8 phase=joust_network_phase,mode=joust_frontend_mode,button0=joust_buttons[0],button1=joust_buttons[1];
  u8 saved_count=count,saved_carry=carry,saved_argument=carry_argument;u16 frame=joust_network_frame;
  if(count && trace[0]==1)seen|=1;
  if(count && trace[0]==2)seen|=2;
  if(result && status==0)seen|=4;
  if(result && status==128 && phase_before==15)seen|=8;
  if(result && status==128 && phase_before==16)seen|=16;
  if(result && status==128 && phase_before==17)seen|=mode==7?32:64;
  reset();join_reply_marker=3;bool ref=RefJoinReply(status,length,active_reply);join_reply_marker=4;
  if(join_reply_error || zero || result!=ref || phase!=joust_network_phase || mode!=joust_frontend_mode ||
     button0!=joust_buttons[0] || button1!=joust_buttons[1] || frame!=joust_network_frame || saved_count!=count ||
     saved_carry!=carry || saved_argument!=carry_argument || memcmp(expected_game,&game,sizeof game) ||
     memcmp(expected_state,&state,sizeof state) || memcmp(expected_reply,&reply,sizeof reply) || memcmp(expected_trace,trace,sizeof trace)){
   join_reply_error=3;join_reply_result=0x5a;for(;;){}
  }
 }
 if(seen!=127){join_reply_error=4;join_reply_result=0x5a;for(;;){}}
 join_reply_result=0xa5;for(;;){}
}
