#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#include "tools/native_net_queries_avr.h"
#ifndef SCORE_LIFE_BATCH
#define SCORE_LIFE_BATCH 0
#endif
#ifndef SCORE_LIFE_PART
#define SCORE_LIFE_PART 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.score_life_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[JN_STATE_SIZE],after[4];} state __attribute__((section(".bss.score_life_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[128],after[4];} work[2];
u8 joust_network_phase;
volatile u8 score_life_result,score_life_error,score_life_marker,score_life_zero;
volatile u32 score_life_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_work[sizeof work],trace[4][28],expected_trace[4][28],count,borrows,kind,board,policy,mutate,seen;
extern void RefLocalBegin(void),RefClose(void),RefBoard(u8);
typedef void (*Lifecycle)(void);
extern void LifeInvoke(Lifecycle,u8,u8);
__asm__(".section .text.LifeInvoke,\"ax\",@progbits\n.global LifeInvoke\n.type LifeInvoke,@function\nLifeInvoke:\npush r16\nmov r16,r20\nmovw r30,r24\nmov r24,r22\nsts score_life_marker,r16\nicall\nsts score_life_zero,r1\ninc r16\nsts score_life_marker,r16\npop r16\nret\n.size LifeInvoke,.-LifeInvoke\n");
static void event(u8 type,u8 which){
 if(count>=4){score_life_error=1;return;}
 u8 *p=trace[count++];p[0]=type;p[1]=which;p[2]=joust_network_phase;p[3]=net[JN_SCORE_FLAGS];p[4]=R8(DemoMode);p[5]=net[JN_REASON];p[6]=work[0].data[0];p[7]=work[1].data[0];
 memcpy(p+8,work[0].data+104,10);memcpy(p+18,work[1].data+104,10);
 if(mutate&1){joust_network_phase^=128;net[JN_SCORE_FLAGS]^=37+count;net[JN_REASON]^=165;W8(DemoMode,R8(DemoMode)^128);}
 if(mutate&2)for(u8 k=0;k<2;k++){work[k].data[0]^=165;for(u8 i=104;i<114;i++)work[k].data[i]^=count+i;}
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustNet_Start(void){event(1,0);}
void JoustNet_Stop(void){event(2,0);}
u8 *JoustNet_Workspace(void){
 u8 ordinal=borrows++,which=policy==1?(ordinal&1):policy==2?1:policy==3?(ordinal!=0):0;
 if(mutate&4)which^=joust_network_phase&1;
 event(3,which);return work[which].data;
}
static void reset(void){
 u16 c=score_life_case+32768UL*SCORE_LIFE_PART;count=borrows=0;memset(trace,0,sizeof trace);
 memset(state.before,165,4);memset(state.after,90,4);for(u8 i=0;i<JN_STATE_SIZE;i++)net[i]=i*13+c;
 for(u8 k=0;k<2;k++){memset(work[k].before,165,4);memset(work[k].after,90,4);for(u8 i=0;i<128;i++)work[k].data[i]=i*11+c+k*19;}
 joust_network_phase=JN_SCORE_IDLE;net[JN_SCORE_FLAGS]=c;board=c>>8;policy=mutate=0;
 if(!SCORE_LIFE_BATCH){
  kind=c%3;const u8 phases[]={0,3,2,7,33,34,11,255};joust_network_phase=phases[(c>>2)&7];policy=(c>>5)&3;mutate=(c>>7)&7;board=c*17;
  memset(game.before,165,4);memset(game.after,90,4);for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;
 }else if(SCORE_LIFE_BATCH<=3){kind=SCORE_LIFE_BATCH-1;joust_network_phase=c;net[JN_SCORE_FLAGS]=c>>8;}
 else{kind=2;board=c;net[JN_SCORE_FLAGS]=c>>8;policy=(c>>6)&3;}
}
static Lifecycle select_fn(u8 reference){
 if(!kind)return (Lifecycle)(reference?RefLocalBegin:JoustScores_LocalBegin);
 if(kind==1)return (Lifecycle)(reference?RefClose:JoustScores_Close);
 return (Lifecycle)(reference?RefBoard:JoustScores_Board);
}
static void fail(u8 code){score_life_error=code;score_life_result=0x5a;for(;;){}}
static void check(void){
 reset();LifeInvoke(select_fn(0),board,1);if(score_life_zero || score_life_error)fail(2);
 if(!SCORE_LIFE_BATCH)memcpy(expected_game,&game,sizeof game);
 memcpy(expected_state,&state,sizeof state);memcpy(expected_work,work,sizeof work);memcpy(expected_trace,trace,sizeof trace);u8 phase=joust_network_phase,saved_count=count,saved_borrows=borrows;
 if(kind==2 && borrows==3)seen|=1;if(kind==2 && count==4)seen|=2;if(kind==0 && count)seen|=4;if(kind==1 && count)seen|=8;
 reset();LifeInvoke(select_fn(1),board,3);
 if(score_life_zero || score_life_error || phase!=joust_network_phase || saved_count!=count || saved_borrows!=borrows || memcmp(expected_state,&state,sizeof state) || memcmp(expected_work,work,sizeof work) || memcmp(expected_trace,trace,sizeof trace) || (!SCORE_LIFE_BATCH && memcmp(expected_game,&game,sizeof game)))fail(3);
}
int main(void){
 memset(&game,105,sizeof game);
 for(score_life_case=0;score_life_case<(SCORE_LIFE_BATCH?32768UL:8192UL);score_life_case++)check();
 if(SCORE_LIFE_BATCH)for(u16 i=0;i<sizeof game;i++)if(((u8*)&game)[i]!=105)fail(4);
 if(!SCORE_LIFE_BATCH && seen!=15)fail(5);
 score_life_result=0xa5;for(;;){}
}
