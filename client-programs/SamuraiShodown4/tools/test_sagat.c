#include "../fifo_display/game.h"
#include "../fifo_display/sagat_moves.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 GameReset();GameStep(G_START|G_RIGHT,0);assert(game_opponent==1);
 for(unsigned n=0;n<120;n++)GameStep(0,0); /* Finish the first-fight introduction. */
 unsigned base=64+G_RYU_POSES+G_KEN_POSES,seen[81]={0},idle=0;
 for(unsigned n=0;n<100;n++){GameStep(0,0);unsigned p=GamePose(1);assert(p>=base&&p<base+81);if(!seen[p-base]++){idle++;}}
 assert(idle>=3);
 const unsigned buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};unsigned cases=0,shots=0,hits=0;
 for(unsigned phase=6;phase<51;phase++){
  game_opponent=1;GameReset();game.super[1]=144;game.random=(phase>=42?(phase-42)/3:phase%3);
  unsigned input=phase<18?buttons[(phase-6)%6]|(phase>=12?G_DOWN:0):phase<30?G_UP: G_CPU_COMMAND|(phase<33?G_Y:phase<36?G_A:phase<39?G_X:phase<42?G_B:G_L);
  game.fighter[0].x=phase>=30&&phase<36?64:110;game.fighter[1].x=150;
  GameStep(0,input);assert(game.fighter[1].state==G_SUPER);
  unsigned first=GamePose(1),changed=0,released=0,old=game.fighter[0].hp;
  for(unsigned n=0;n<240;n++){
   GameStep(0,0);unsigned p=GamePose(1);assert(p>=base&&p<base+81);changed|=p!=first;released|=!!game.projectile[1].active;
   if(game.fighter[0].hp<old){hits++;old=game.fighter[0].hp;}
  }
  assert(changed);assert(game.fighter[1].state!=G_SUPER);
  if(phase>=30&&phase<36){assert(released);shots++;}
  cases++;
 }
 assert(hits>0);
 GameStep(G_START,0);assert(game_opponent==1);GameStep(0,0);GameStep(G_START|G_LEFT,0);assert(game_opponent==0&&GamePose(1)<base);
 printf("PASS: Sagat selection, %u idle poses, %u action cases, %u projectile cases, %u contacts\n",idle,cases,shots,hits);
}

