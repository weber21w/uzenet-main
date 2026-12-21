/* Reuse the full simulation-state digest; compare CPU behavior to Build 17. */
#define main previous_trace_main
#include "test_flash_equivalence.c"
#undef main
static void canonical_snapshot(void){
 uint16_t previous[2]={game.previous[0],game.previous[1]};
 for(unsigned i=0;i<2;i++)if(previous[i]&G_CPU_COMMAND)game.previous[i]=(previous[i]&~G_CPU_COMMAND)|G_SELECT;
 snapshot();game.previous[0]=previous[0];game.previous[1]=previous[1];
}
int main(void){
 for(unsigned identity=0;identity<FIGHTER_COUNT;identity++)for(unsigned difficulty=0;difficulty<3;difficulty++){
  game_player=(identity+5)%FIGHTER_COUNT;game_opponent=identity==0?2:identity==1?0:identity==2?1:identity;
  game_campaign=game_menu=game_mode=0;game_difficulty=difficulty;hash=2166136261UL;
  for(unsigned tick=0;tick<2400;tick++){
   if(!(tick%480)){GameReset();game.super[0]=game.super[1]=144;}
   unsigned t=tick%120,input=0;
   if(t<12)input=G_RIGHT;
   else if(t==20||t==23)input=G_DOWN;
   else if(t==21||t==24)input=G_DOWN|G_RIGHT;
   else if(t==22)input=G_RIGHT;
   else if(t==25)input=G_RIGHT|G_B;
   else if(t==50)input=G_UP;
   else if(t==56)input=G_A;
   else if(t==80)input=G_DOWN|G_R;
   game_cpu_defer=tick%67<2;GameTickPair(input,0);canonical_snapshot();
  }
  printf("%u %u %08lx\n",identity,difficulty,(unsigned long)hash);
 }
}
