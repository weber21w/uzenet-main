#include <string.h>
#include "joust_net.h"
#include "tools/native_net_queries_avr.h"
#ifndef ACCESSOR_BATCH
#define ACCESSOR_BATCH 0
#endif
#ifndef ACCESSOR_PART
#define ACCESSOR_PART 0
#endif
struct {u8 before[4],data[JN_STATE_SIZE],after[4];} state __attribute__((section(".bss.accessor_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
/* All raw seat offsets stay within this object, including the shifted base. */
struct {u8 before[4],data[2304],after[4];} work;
u8 joust_network_phase;
volatile u8 accessor_result,accessor_error,accessor_marker,accessor_zero;
volatile u16 accessor_raw;
volatile u32 accessor_case;
static u8 expected_state[sizeof state],trace[8],expected_trace[8],calls,kind,seat,policy;
static u16 counter;
extern u8 RefStatus(void),RefSeat(void),RefReason(void),RefPlayers(void);
extern u16 JoustNet_Seed(void),RefSeed(void);
extern bool RefStalled(void);
extern const u8 *RefName(u8);
static void clobber(void){
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 *JoustNet_Workspace(void){
 calls++;trace[0]=1;trace[1]=net[JN_STATUS];trace[2]=joust_network_phase;trace[3]=net[JN_SCORE_FLAGS];
 if(policy&1){net[JN_STATUS]^=165;net[JN_SCORE_FLAGS]^=63;joust_network_phase^=128;}
 clobber();return work.data+((policy&6)*4);
}
u16 GetVsyncCounter(void){
 calls++;trace[0]=2;trace[1]=net[JN_STATUS];trace[2]=joust_network_phase;trace[3]=net[JN_STARTED];trace[4]=net[JN_STARTED+1];
 if(policy&1){net[JN_STARTED]^=165;net[JN_STARTED+1]^=90;net[JN_STATUS]^=127;joust_network_phase^=128;net[JN_SCORE_FLAGS]^=63;}
 clobber();return counter;
}
static void reset(void){
 u16 c=accessor_case+32768UL*ACCESSOR_PART;calls=0;memset(trace,0,sizeof trace);
 memset(state.before,165,4);memset(state.after,90,4);
 for(u8 i=0;i<JN_STATE_SIZE;i++)net[i]=i*37+c;
 joust_network_phase=JNET_RUN;kind=6;seat=c;policy=0;counter=c*37;
 net[JN_STATUS]=7;u16 age=500;u16 started;
 if(ACCESSOR_BATCH==0){
  if(accessor_case<1024){kind=c>>8;net[JN_STATUS]=net[JN_SCORE_FLAGS]=net[JN_REASON]=net[JN_RX_INPUT1]=c;}
  else{kind=4;net[JN_CURSOR]=accessor_case-1024;net[JN_CURSOR+1]=(accessor_case-1024)>>8;}
 }else if(ACCESSOR_BATCH==1){kind=5;seat=c;policy=(c>>8)&7;}
 else if(ACCESSOR_BATCH==2){joust_network_phase=c;net[JN_STATUS]=c>>8;age=(c&1)?499:500;}
 else if(ACCESSOR_BATCH==3){counter=c;age=65535u-c;}
 else if(ACCESSOR_BATCH==4){counter=c*17;age=c;}
 else{
  const u16 ages[]={0,1,498,499,500,501,65534,65535};
  const u8 phases[]={0,3,4,7,11,34,35,39};
  age=ages[c&7];joust_network_phase=phases[(c>>3)&7];net[JN_STATUS]=c>>6;policy=(c>>5)&7;
 }
 started=counter*17u-age;net[JN_STARTED]=started;net[JN_STARTED+1]=started>>8;
}
typedef void (*AccessorFn)(void);
extern void AccessorInvoke(AccessorFn,u8,u8);
__asm__(".section .text.AccessorInvoke,\"ax\",@progbits\n.global AccessorInvoke\n.type AccessorInvoke,@function\nAccessorInvoke:\npush r16\nmov r16,r20\nmovw r30,r24\nmov r24,r22\nsts accessor_marker,r16\nicall\nsts accessor_raw,r24\nsts accessor_raw+1,r25\nsts accessor_zero,r1\ninc r16\nsts accessor_marker,r16\npop r16\nret\n.size AccessorInvoke,.-AccessorInvoke\n");
static AccessorFn select_fn(u8 reference){
 switch(kind){
 case 0:return (AccessorFn)(reference?RefStatus:JoustNet_Status);
 case 1:return (AccessorFn)(reference?RefSeat:JoustNet_Seat);
 case 2:return (AccessorFn)(reference?RefReason:JoustNet_Reason);
 case 3:return (AccessorFn)(reference?RefPlayers:JoustNet_Players);
 case 4:return (AccessorFn)(reference?RefSeed:JoustNet_Seed);
 case 5:return (AccessorFn)(reference?RefName:JoustNet_Name);
 default:return (AccessorFn)(reference?RefStalled:JoustNet_Stalled);
 }
}
static u16 result(void){return (kind==4 || kind==5)?accessor_raw:(u8)accessor_raw;}
static void fail(u8 code){accessor_error=code;accessor_result=0x5a;for(;;){}}
static void check(void){
 reset();AccessorInvoke(select_fn(0),seat,1);u16 actual=result();
 if(accessor_zero || (kind==6 && actual>1))fail(1);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_trace,trace,sizeof trace);u8 count=calls,phase=joust_network_phase;
 reset();AccessorInvoke(select_fn(1),seat,3);u16 expected=result();
 if(accessor_zero || expected!=actual || memcmp(expected_state,&state,sizeof state) || memcmp(expected_trace,trace,sizeof trace) || calls!=count || phase!=joust_network_phase)fail(2);
 if(!ACCESSOR_BATCH && (calls || memcmp(state.before,"\245\245\245\245",4) || memcmp(state.after,"ZZZZ",4)))fail(3);
 if(ACCESSOR_BATCH==1 && calls!=1)fail(4);
}
int main(void){
 memset(&work,105,sizeof work);
 u32 limit=ACCESSOR_BATCH==0?66560UL:ACCESSOR_BATCH==1?2048UL:ACCESSOR_BATCH==5?8192UL:32768UL;
 for(accessor_case=0;accessor_case<limit;accessor_case++)check();
 for(u16 i=0;i<sizeof work;i++)if(((u8*)&work)[i]!=105)fail(5);
 accessor_result=0xa5;for(;;){}
}
