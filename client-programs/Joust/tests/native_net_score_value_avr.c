#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#ifndef SCORE_VALUE_BATCH
#define SCORE_VALUE_BATCH 0
#endif
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} game __attribute__((section(".bss.score_value_game")));
__asm__(".global ram\n.set ram,game+4");
volatile u8 score_value_result,score_value_error,score_value_marker;
volatile u32 score_value_case;
static u8 expected[sizeof game],seat;
extern u32 JoustNet_ScoreValue(u8),RefScoreValue(u8);
static void prepare(void){
 u32 c=score_value_case;u8 v[3];seat=c&1;
 if(!SCORE_VALUE_BATCH){
  memset(game.before,165,4);memset(game.after,90,4);
  for(u16 i=0;i<sizeof game.data;i++)game.data[i]=i*37+c;
  u32 bits=c*2654435761UL;v[0]=bits;v[1]=bits>>8;v[2]=bits>>16;
  if(c<8){const u8 edges[][3]={{0,0,0},{0x99,0x99,0x99},{255,255,255},{0,0x65,0x55},{0x16,0x77,0x21},{0x10,0,0},{0,0,1},{0xff,0,0xff}};memcpy(v,edges[c],3);}
 }else if(SCORE_VALUE_BATCH<=6){
  u8 fixed=(SCORE_VALUE_BATCH-1)%3;
  v[fixed]=SCORE_VALUE_BATCH>3?255:0;
  v[(fixed+1)%3]=c;v[(fixed+2)%3]=c>>8;
 }else{
  u32 decimal=(SCORE_VALUE_BATCH-7)*50000UL+(c>>1);
  for(u8 i=3;i;i--){u8 lo=decimal%10;decimal/=10;u8 hi=decimal%10;decimal/=10;v[i-1]=(hi<<4)|lo;}
 }
 memcpy(RP(P0Score)+seat*(P1Score-P0Score),v,3);
}
static void compare_case(void){
 prepare();if(!SCORE_VALUE_BATCH)memcpy(expected,&game,sizeof game);
 u8 before[6];memcpy(before,RP(P0Score),3);memcpy(before+3,RP(P1Score),3);
 score_value_marker=1;u32 result=JoustNet_ScoreValue(seat);score_value_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 score_value_marker=3;u32 ref=RefScoreValue(seat);score_value_marker=4;
 u32 decimal=(SCORE_VALUE_BATCH-7)*50000UL+(score_value_case>>1);
 if(zero || result!=ref || (!SCORE_VALUE_BATCH && memcmp(expected,&game,sizeof game)) ||
    memcmp(before,RP(P0Score),3) || memcmp(before+3,RP(P1Score),3) ||
    (SCORE_VALUE_BATCH>=7 && result!=decimal*10UL) || result>16666650UL){
  score_value_error=1;score_value_result=0x5a;for(;;){}
 }
}
int main(void){
 memset(&game,105,sizeof game);
 u32 limit=!SCORE_VALUE_BATCH?8192:SCORE_VALUE_BATCH<=6?65536UL:100000UL;
 for(score_value_case=0;score_value_case<limit;score_value_case++)compare_case();
 if(SCORE_VALUE_BATCH){for(u16 i=0;i<sizeof game;i++){
  u16 at=i-4;
  if((at>=JoustRam_Index(P0Score) && at<JoustRam_Index(P0Score)+3) || (at>=JoustRam_Index(P1Score) && at<JoustRam_Index(P1Score)+3))continue;
  if(((u8*)&game)[i]!=105){score_value_error=2;score_value_result=0x5a;for(;;){}}
 }}
 score_value_result=0xa5;for(;;){}
}
