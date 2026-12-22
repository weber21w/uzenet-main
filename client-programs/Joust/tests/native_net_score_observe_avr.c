#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_asm_offsets.h"
#ifndef SCORE_OBSERVE_BATCH
#define SCORE_OBSERVE_BATCH 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.score_observe_game")));
__asm__(".global ram\n.set ram,game+4");
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.score_observe_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
u8 joust_frontend_mode;
volatile u8 score_observe_result,score_observe_error,score_observe_marker;
volatile u32 score_observe_case;
static u8 expected_game[sizeof game],expected_state[sizeof state];
extern void JoustScores_Observe(void),RefObserve(void);
static const u16 fields[]={JO_DemoMode,JO_PlayerCount,JO_Difficulty,JO_P0Lives,JO_P0Lives+1,JO_P0Score,JO_P0Score+1,JO_P0Score+2,JO_P1Score,JO_P1Score+1,JO_P1Score+2};
static u8 observed[sizeof fields/sizeof fields[0]];
static void reset(void){
 u16 c=score_observe_case;
 memset(state.before,165,4);memset(state.after,90,4);
 for(u8 i=0;i<57;i++)net[i]=i*13+c;
 if(!SCORE_OBSERVE_BATCH){memset(game.before,165,4);memset(game.after,90,4);for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;}
 const u32 boundaries[]={0,123449,123450,123451,5432099,5432100,5432101,16777215};
 u32 old=boundaries[SCORE_OBSERVE_BATCH==4?(c>>8)&7:c&7];
 net[50]=213;net[51]=old;net[52]=old>>8;net[53]=old>>16;net[54]=c;
 W8(DemoMode,0);W8(PlayerCount,1);W8(Difficulty,c>>14);W8(P0Lives,255);W8(P1Lives,255);joust_frontend_mode=2;
 const u8 score0[]={1,0x23,0x45},score1[]={0x54,0x32,0x10};memcpy(RP(P0Score),score0,3);memcpy(RP(P1Score),score1,3);
 if(!SCORE_OBSERVE_BATCH){
  const u8 modes[]={2,3,0,8};joust_frontend_mode=modes[(c>>8)&3];W8(DemoMode,(c&1024)!=0);W8(PlayerCount,(c>>11)&1);
  W8(P0Lives,(c&4096)?255:1);W8(P1Lives,(c&1)?255:1);
  if(c&128){u32 bits=c*2654435761UL;RP(P0Score)[0]=bits;RP(P0Score)[1]=bits>>8;RP(P0Score)[2]=bits>>16;RP(P1Score)[0]=~bits;RP(P1Score)[1]=~(bits>>8);RP(P1Score)[2]=~(bits>>16);}
  if((c&192)==128){memset(RP(P0Score),(c&1)?255:0,3);memset(RP(P1Score),(c&1)?255:0,3);}
 }else if(SCORE_OBSERVE_BATCH==1){W8(DemoMode,c>>8);joust_frontend_mode=2+(c&1);}
 else if(SCORE_OBSERVE_BATCH==2){net[54]=8;W8(PlayerCount,c);W8(P0Lives,c>>8);W8(P1Lives,(c&1)?128:127);}
 else if(SCORE_OBSERVE_BATCH==3){joust_frontend_mode=c>>8;}
 else{W8(P0Lives,(c&2048)?128:127);W8(P1Lives,(c&4096)?128:127);W8(PlayerCount,(c>>13)&1);}
}
static void compare_case(void){
 reset();if(!SCORE_OBSERVE_BATCH)memcpy(expected_game,&game,sizeof game);
 for(u8 i=0;i<sizeof observed;i++)observed[i]=game.data[fields[i]];
 u8 mode=joust_frontend_mode;
 score_observe_marker=1;JoustScores_Observe();score_observe_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(zero || mode!=joust_frontend_mode || (!SCORE_OBSERVE_BATCH && memcmp(expected_game,&game,sizeof game))){score_observe_error=4;score_observe_result=0x5a;for(;;){}}
 memcpy(expected_state,&state,sizeof state);
 for(u8 i=0;i<sizeof observed;i++)if(observed[i]!=game.data[fields[i]]){score_observe_error=1;score_observe_result=0x5a;for(;;){}}
 reset();score_observe_marker=3;RefObserve();score_observe_marker=4;
 if(zero || mode!=joust_frontend_mode || memcmp(expected_state,&state,sizeof state) || (!SCORE_OBSERVE_BATCH && memcmp(expected_game,&game,sizeof game))){score_observe_error=2;score_observe_result=0x5a;for(;;){}}
}
int main(void){
 memset(&game,105,sizeof game);
 u32 limit=SCORE_OBSERVE_BATCH?65536UL:8192;
 for(score_observe_case=0;score_observe_case<limit;score_observe_case++)compare_case();
 if(SCORE_OBSERVE_BATCH){for(u16 i=0;i<sizeof game;i++){
  u8 skip=0;for(u8 k=0;k<sizeof observed;k++)if(i==4+fields[k])skip=1;
  if(!skip && ((u8*)&game)[i]!=105){score_observe_error=3;score_observe_result=0x5a;for(;;){}}
 }}
 score_observe_result=0xa5;for(;;){}
}
