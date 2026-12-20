#include <assert.h>
#include <stdio.h>
#include <string.h>
#define main DemoGameMain
#include "../billiards_game.c"
#undef main
void Pool_HideBall(u8 i){(void)i;}
static void clean_start(const Ball* balls,const Match* match){
 StartNewMatch();
 assert(gState==GS_PLACE_CUE && !memcmp(gBall,balls,sizeof gBall) && !memcmp(&gM,match,sizeof gM));
}
int main(void){
 StartNewMatch();Ball initial[16];Match fresh=gM;memcpy(initial,gBall,sizeof initial);
 RackStandard();gState=GS_MENU;gFineQuarter=0;
 int last=0,shots=0,settles=0,completed=0;u16 elapsed=0;
 for(int tick=0;tick<22*180;tick++){
  TitleDemoTick();elapsed++;
  assert(gState==GS_MENU);
  if(gM.turn_hit_any!=last){
   if(gM.turn_hit_any==0){assert(completed);break;}
   last=gM.turn_hit_any;shots++;printf("Demo shot %d launched at tick %d\n",shots,tick);
  }
  if(gM.turn_hit_any && !Billiards_IsActiveAny(gBall,16) && !any_drop_anim() && !gM.turn_pocket_any){
   settles++;printf("Demo shot %d settled at tick %d; solids %d stripes %d\n",last,tick,count_remaining(BALL_SOLID),count_remaining(BALL_STRIPE));
   if(last==6){assert(gBall[5].number==8 && gBall[5].pocketed && !count_remaining(BALL_SOLID));completed=1;}
  }
 }
 assert(shots==6 && settles==6 && completed && elapsed<22*180);
 clean_start(initial,&fresh);
 RackStandard();gState=GS_MENU;
 for(int i=0;i<65;i++)TitleDemoTick();
 assert(Billiards_IsActiveAny(gBall,16));clean_start(initial,&fresh);
 StartPractice();assert(gState==GS_PRACTICE_EDIT && gPractice&PRACTICE_ACTIVE && gM.power==70 && !gM.turn_hit_any && !gM.turn_pocket_any);
 printf("Title demo: six real-physics shots, recorded eight finish, rack loop, interrupting a break and clean local/practice starts: PASS (%u ticks)\n",elapsed);
}
