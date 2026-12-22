#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#ifndef SCORE_REQ_BATCH
#define SCORE_REQ_BATCH 0
#endif
#ifndef SCORE_REQ_PART
#define SCORE_REQ_PART 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.score_req_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.score_req_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[128],after[4];} work[2];
u8 joust_network_phase,joust_frontend_mode;
volatile u8 score_req_result,score_req_error,score_req_marker,score_req_zero;
volatile u32 score_req_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_work[sizeof work],trace[8][32],expected_trace[8][32],count,borrows,policy,mutate,chain,accepted,seen;
static u16 sample;
static u32 score;
extern void JoustNet_ScoreRequests(u16),RefScoreRequests(u16);
extern void RequestInvoke(void (*)(u16),u16,u8);
__asm__(".section .text.RequestInvoke,\"ax\",@progbits\n.global RequestInvoke\n.type RequestInvoke,@function\nRequestInvoke:\npush r16\nmov r16,r20\nmovw r30,r24\nmovw r24,r22\nsts score_req_marker,r16\nicall\nsts score_req_zero,r1\ninc r16\nsts score_req_marker,r16\npop r16\nret\n.size RequestInvoke,.-RequestInvoke\n");
static void clobber(void){
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u32 JoustNet_ScoreValue(u8 seat){clobber();return score^(seat?0x13579bdfUL:0);}
static void event(u8 type,u8 phase,u8 op,u8 n,u8 *body,u8 which){
 if(count>=8){score_req_error=1;return;}
 u8 *p=trace[count++];p[0]=type;p[1]=phase;p[2]=op;p[3]=n;p[4]=joust_network_phase;p[5]=net[54];p[6]=net[39];p[7]=net[40];p[8]=net[30];p[9]=net[31];p[10]=borrows;p[11]=which;
 if(body)for(u8 i=0;i<n+3;i++)p[12+i]=body[i];
 memcpy(p+21,work[0].data+104,4);memcpy(p+25,work[1].data+104,4);p[29]=work[0].data[109];p[30]=work[1].data[109];p[31]=R8(DemoMode);
 if(mutate&1){joust_network_phase^=128;net[54]^=37+count;net[30]^=count;net[31]^=count;W8(DemoMode,R8(DemoMode)^128);}
 if(mutate&2)for(u8 k=0;k<2;k++){work[k].data[0]^=165;for(u8 i=104;i<121;i++)work[k].data[i]^=count+i;}
 if(type!=3){
  if(!chain && accepted){joust_network_phase=phase;net[30]=sample+17;net[31]=(sample+17)>>8;}
  else if(chain){
   net[39]=net[40]=0;joust_frontend_mode=8;
   if(type==1){joust_network_phase=(chain==2 && count>1)?38:33;net[54]=(chain==2)?32:64;}
   else joust_network_phase=(phase==36)?38:33;
   u16 started=sample-((score_req_case&1)?99:100);net[30]=started;net[31]=started>>8;
   if(chain==3)net[39]=128;
  }
 }
 clobber();
}
bool JoustNet_Request(u8 phase,u8 op,u8 n){event(1,phase,op,n,net+42,0);return accepted;}
bool JoustNet_SendRequest(u8 phase,u8 op,u8 n,u8 *body){
 u8 which=body==work[0].data+112?1:body==work[1].data+112?2:255;
 if(which==255 || n>6)score_req_error=2;
 event(2,phase,op,n,body,which);return accepted;
}
u8 *JoustNet_Workspace(void){
 u8 ordinal=borrows++,which=policy==1?(ordinal&1):policy==2?1:policy==3?(ordinal!=0):0;
 if(mutate&1)which^=joust_network_phase&1;
 event(3,0,0,0,0,which);return work[which].data;
}
static void reset(void){
 u16 c=score_req_case+32768UL*SCORE_REQ_PART;count=borrows=0;memset(trace,0,sizeof trace);policy=mutate=chain=0;accepted=(c>>3)&1;sample=c*137;score=0xefa50000UL|c;
 memset(state.before,165,4);memset(state.after,90,4);for(u8 i=0;i<57;i++)net[i]=i*13+c;
 for(u8 k=0;k<2;k++){memset(work[k].before,165,4);memset(work[k].after,90,4);for(u8 i=0;i<128;i++)work[k].data[i]=i*11+c+k*19;}
 joust_network_phase=35;joust_frontend_mode=8;net[39]=net[40]=0;net[54]=64;
 u16 age=100;
 if(!SCORE_REQ_BATCH){
  const u8 phases[]={35,33,38,0,34,36,37,255};const u16 ages[]={0,99,100,101,32768,65535,98,102};
  joust_network_phase=phases[(c>>2)&7];chain=(c>>5)&3;policy=(c>>7)&3;mutate=(c>>11)&3;age=ages[c&7];net[54]=c*19+167;
  net[39]=((c>>9)&3)==1?128:0;net[40]=((c>>9)&3)==2?255:0;joust_frontend_mode=((c>>3)&3)==1?0:8;
  memset(game.before,165,4);memset(game.after,90,4);for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;
 }else if(SCORE_REQ_BATCH==1){joust_network_phase=c;net[54]=c>>8;}
 else if(SCORE_REQ_BATCH<=4){const u8 phases[]={35,33,38};joust_network_phase=phases[SCORE_REQ_BATCH-2];net[39]=c;net[40]=c>>8;}
 else if(SCORE_REQ_BATCH==5){joust_network_phase=38;age=c;}
 else if(SCORE_REQ_BATCH==6){net[54]=c&1;}
 else{joust_network_phase=33;net[54]=c>>8;joust_frontend_mode=c;}
 u16 started=sample-age;net[30]=started;net[31]=started>>8;
 /* These packed game bytes are set identically for both versions and remain
  * part of the full primary comparison; sweeps check their expected canary. */
 W8(Difficulty,c>>8);W8(PlayerCount,c);
}
static void fail(u8 code){score_req_error=code;score_req_result=0x5a;for(;;){}}
static void check(void){
 reset();RequestInvoke(JoustNet_ScoreRequests,sample,1);if(score_req_zero || score_req_error)fail(3);
 if(!SCORE_REQ_BATCH)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_work,work,sizeof work);memcpy(expected_trace,trace,sizeof trace);u8 phase=joust_network_phase,mode=joust_frontend_mode,saved_count=count,saved_borrows=borrows;
 if(count==8)seen|=1;for(u8 i=0;i<count;i++){if(trace[i][0]==1)seen|=2;if(trace[i][0]==2 && trace[i][1]==36)seen|=4;if(trace[i][0]==2 && trace[i][1]==37)seen|=8;}
 reset();RequestInvoke(RefScoreRequests,sample,3);
 if(score_req_zero || score_req_error || phase!=joust_network_phase || mode!=joust_frontend_mode || saved_count!=count || saved_borrows!=borrows || memcmp(expected_state,&state,sizeof state) || memcmp(expected_work,work,sizeof work) || memcmp(expected_trace,trace,sizeof trace) || (!SCORE_REQ_BATCH && memcmp(expected_game,&game,sizeof game)))fail(4);
}
int main(void){
 memset(&game,105,sizeof game);
 for(score_req_case=0;score_req_case<(SCORE_REQ_BATCH?32768UL:8192UL);score_req_case++)check();
 if(SCORE_REQ_BATCH){
  /* Restore only the two deliberately varied fields before checking every byte. */
  W8(Difficulty,105);W8(PlayerCount,105);
  for(u16 i=0;i<sizeof game;i++)if(((u8*)&game)[i]!=105)fail(5);
 }else if(seen!=15)fail(6);
 score_req_result=0xa5;for(;;){}
}
