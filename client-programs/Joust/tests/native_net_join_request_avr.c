#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#define CHUNKS ((JOUST7800_RAM_SIZE+3u)/16u+1u)
#define CASES (CHUNKS*256u)
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.join_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.join_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[64],after[4];} workspace;
u8 joust_network_phase;
u16 joust_network_frame;
volatile u8 join_request_result,join_request_error,join_request_marker;
volatile u16 join_request_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_workspace[sizeof workspace];
static u8 trace[3][12],expected_trace[3][12],count,carry,seen;
extern void JoustNet_JoinRequest(void),RefJoinRequest(void);
static u8 variant(void){return join_request_case/CHUNKS;}
static u16 get16(u8 at){return net[at]|((u16)net[at+1]<<8);}
static void put16(u8 at,u16 value){net[at]=value;net[at+1]=value>>8;}
static void event(u8 kind,u8 phase,u8 op,u8 n,u8 *body){
 if(count>=3){join_request_error=1;return;}
 u8 *p=trace[count++];p[0]=kind;p[1]=phase;p[2]=op;p[3]=n;p[4]=joust_network_phase;
 p[5]=net[30];p[6]=net[31];p[7]=net[50];p[8]=net[51];
 p[9]=body==net+42?1:body==workspace.data?2:body==workspace.data+32?3:0;
 p[10]=joust_network_frame;p[11]=joust_network_frame>>8;
 /* Exercise every AVR caller-saved register. r1 must stay zero. */
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 *JoustNet_Workspace(void){
 event(1,0,0,0,0);
 if(variant()&64){
  put16(50,(join_request_case&1)?0:JOUST7800_RAM_SIZE-13u);
  put16(30,get16(30)+17);joust_network_phase=(join_request_case&2)?16:15;
  net[39]=5;net[40]=3;
 }
 return workspace.data+((variant()&128)?32:0);
}
u8 Cpu_GetCarry(void){
 event(2,0,0,0,0);
 if(variant()&64){put16(50,0);put16(30,get16(30)+17);joust_network_frame^=0xa53c;}
 return carry;
}
static bool submit(u8 phase,u8 op,u8 n,u8 *body,u8 kind){
 event(kind,phase,op,n,body);
 if(op!=26 || (n!=2 && n!=4 && n!=18))join_request_error=2;
 body[0]=0x30;body[1]=n+1;body[2]=op;put16(30,get16(30)+17);
 if(variant()&32){joust_network_phase=phase;net[39]=op;net[40]=n+3;}
 return (variant()&32)!=0;
}
bool JoustNet_Request(u8 phase,u8 op,u8 n){return submit(phase,op,n,net+42,3);}
bool JoustNet_SendRequest(u8 phase,u8 op,u8 n,u8 *body){return submit(phase,op,n,body,4);}
static void reset(void){
 static const u8 phases[]={15,16,17,14,18,0,255,15};
 u8 v=variant();count=0;memset(trace,0,sizeof trace);
 memset(game.before,165,4);memset(game.after,90,4);
 memset(state.before,165,4);memset(state.after,90,4);memset(&workspace,60,sizeof workspace);
 for(u16 i=0;i<sizeof game.data;i++)game.data[i]=(u8)(i*37+join_request_case);
 for(u8 i=0;i<57;i++)net[i]=i*13+join_request_case;
 joust_network_phase=phases[v&7];net[39]=(v&8)?255:0;net[40]=(v&16)?128:0;
 put16(30,join_request_case*257u);put16(50,(join_request_case%CHUNKS)*16u);
 joust_network_frame=join_request_case*197u;carry=(v&32)?1:0;
}
int main(void){
 for(join_request_case=0;join_request_case<CASES;join_request_case++){
  reset();u16 started=get16(30);
  join_request_marker=1;JoustNet_JoinRequest();join_request_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(get16(30)!=started){join_request_error=4;join_request_result=0x5a;for(;;){}}
  memcpy(expected_game,&game,sizeof game);memcpy(expected_state,&state,sizeof state);
  memcpy(expected_workspace,&workspace,sizeof workspace);memcpy(expected_trace,trace,sizeof trace);
  u8 phase=joust_network_phase,saved_count=count;u16 frame=joust_network_frame;
  for(u8 i=0;i<count;i++){
   if(trace[i][0]==2)seen|=1|(carry?32:16);
   if(trace[i][0]>=3){if(trace[i][3]==2)seen|=2;else if(trace[i][3]==4)seen|=4;else if(trace[i][3]==18)seen|=8;}
  }
  reset();join_request_marker=3;RefJoinRequest();join_request_marker=4;
  if(join_request_error || zero || phase!=joust_network_phase || frame!=joust_network_frame || saved_count!=count ||
     memcmp(expected_game,&game,sizeof game) || memcmp(expected_state,&state,sizeof state) ||
     memcmp(expected_workspace,&workspace,sizeof workspace) || memcmp(expected_trace,trace,sizeof trace)){
   join_request_error=3;join_request_result=0x5a;for(;;){}
  }
 }
 if(seen!=63){join_request_error=5;join_request_result=0x5a;for(;;){}}
 join_request_result=0xa5;for(;;){}
}
