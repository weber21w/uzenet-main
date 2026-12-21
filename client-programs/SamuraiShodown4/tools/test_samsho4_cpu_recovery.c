/* Test real SINGLE pad generation, down-state input dispatch and recovery. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <stddef.h>
int main(int argc,char **argv){
 if(argc==2){printf("{\"motion\":%zu,\"random\":%zu,\"previous\":%zu,\"hit_age\":%zu,\"air_guard\":%zu,\"pending\":%zu,\"reaction\":%zu,\"forced\":%zu,\"reaction_size\":%zu,\"visual\":%zu,\"game_size\":%zu}\n",offsetof(Game,motion),offsetof(Game,random),offsetof(Game,previous),offsetof(Game,hit_age),offsetof(Game,air_guard),offsetof(Game,pending_normal),offsetof(Game,reaction),offsetof(ReactionMotion,forced),sizeof(ReactionMotion),offsetof(Game,visual_effect),sizeof(Game));return 0;}
 if(argc==1){
  unsigned id,seed,hp,other,clock,roll;
  while(scanf("%u %u %u %u %u %u",&id,&seed,&hp,&other,&clock,&roll)==6){
   uint8_t mood=Ss4CpuRecoveryMood(id,seed,hp,other,clock);
   printf("%u %u\n",mood,Ss4CpuRecoveryChoice(id,mood,hp,clock,roll));
  }return 0;
 }
 assert(argc==9);
 unsigned id=atoi(argv[1]),side=atoi(argv[2]),face=atoi(argv[3]),seed=atoi(argv[4]),hp=atoi(argv[5]),seconds=atoi(argv[6]),roll=atoi(argv[7]),abort=atoi(argv[8]);
 game_player=game_opponent=id;GameReset();game_prefight=0;game_seconds=seconds;
 Fighter *f=game.fighter+1;f->x=160;f->face=face;f->hp=hp;
 game.fighter[0].x=face?90:230;game.fighter[0].hp=252;game.reaction[1].forced=face;
 Ss4State(1,G_DOWNED,BYTE(ss4_down_lookup[id][side]));game.hit_age[1]=game.air_guard[1]=0;
 game.motion[1].random=128|seed;
 if(abort==1)game.round_delay=20;if(abort==2)game.match_over=1;
 unsigned began=0;printf("[");
 for(unsigned tick=0;tick<180;tick++){
  /* Invert the existing LCG to supply one requested source random byte. */
  if(f->state==G_DOWNED)game.random=(uint8_t)((roll-43)*241);
  uint16_t input=Ss4CpuInput();
  printf("%s[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u]",tick?",":"",tick,f->state,f->hp,ss4[1].clip,f->age,input,game.motion[1].dp.step,game.pending_normal[1],game.visual_effect[1].life,f->face);
  if(abort){assert(input==0&&game.motion[1].dp.step==0);break;}
  if(began&&f->state==G_IDLE)break;
  if(game.visual_effect[1].life)game.visual_effect[1].life--;
  Ss4Update(1,input,input&~game.previous[1]);game.previous[1]=input;
  if(f->state==G_RISE)began=1;
 }
 puts("]");return 0;
}
