#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
static unsigned actor;
static void step(unsigned a,unsigned b){GameStep(actor?b:a,actor?a:b);}
int main(void){
 for(actor=0;actor<2;actor++)for(unsigned face=0;face<2;face++)for(unsigned guard=0;guard<2;guard++){
  GameReset();game.super[actor]=48;game.fighter[actor].x=face?120:96;game.fighter[actor^1].x=face?96:120;
  unsigned forward=face?G_LEFT:G_RIGHT,away=forward;
  step(G_B,guard?away:0);
  step(G_DOWN,guard?away:0);step(G_DOWN|forward,guard?away:0);step(forward,guard?away:0);
  for(unsigned n=0;n<15&&!game.hitstop;n++)step(0,guard?away:0);
  assert(game.hitstop&&game.fighter[actor].hit_done);
  step(G_DOWN,guard?away:0);step(G_DOWN|forward,guard?away:0);step(forward|G_B,guard?away:0);
  assert((game.pending_special[actor]&31)==G_SUPER||game.fighter[actor].state==G_SUPER);
  for(unsigned n=0;n<20&&game.fighter[actor].state!=G_SUPER;n++)step(0,0);
  assert(game.fighter[actor].state==G_SUPER&&game.super[actor]<48);
 }
 for(unsigned face=0;face<2;face++)for(unsigned level=1;level<=3;level++){
  GameReset();game.super[0]=144;game.fighter[0].x=face?160:64;game.fighter[1].x=face?64:160;
  unsigned forward=face?G_LEFT:G_RIGHT,buttons=G_B|(level>1?G_Y:0)|(level>2?G_L:0);
  for(unsigned q=0;q<2;q++){GameStep(G_DOWN,0);GameStep(G_DOWN|forward,0);GameStep(forward|(q?buttons:0),0);}
  unsigned spawned=0,hits=0,last=game.fighter[1].hp;
  for(unsigned n=0;n<240;n++){
   GameStep(0,0);
   if(game.projectile[0].active){spawned=1;assert(game.shot_strength[0]==2+level);}
   if(game.fighter[1].hp<last){hits++;last=game.fighter[1].hp;assert(game.hitstop);}
  }
  printf("Shinkuu facing %u level %u: %u hits\n",face,level,hits);
  assert(spawned&&hits==level+2);
 }
 GameReset();game.super[1]=48;game.fighter[0].x=96;game.fighter[1].x=128;
 for(unsigned n=0;n<40&&game.fighter[1].state!=G_SUPER;n++)GameTick(0);
 assert(game.fighter[1].state==G_SUPER&&!game.super[1]);
 GameReset();game.super[1]=47;game.fighter[0].x=104;game.fighter[1].x=128;
 GameStep(0,G_Y);
 for(unsigned n=0;n<60&&game.fighter[1].state!=G_SUPER;n++)GameTick(0);
 assert(game.fighter[0].hp<G_MAX_HP&&game.fighter[1].state==G_SUPER&&game.super[1]<48);
 for(unsigned threshold=48;threshold<=144;threshold+=48){
  GameReset();game.super[0]=threshold-1;GameStep(G_Y,0);assert(game_meter_event&&game.super[0]==threshold);
  GameStep(0,0);assert(!game_meter_event);
 }
 GameReset();game.super[0]=144;GameStep(G_Y,0);assert(!game_meter_event);
 puts("PASS: mirrored hit/block confirms into supers with real motions; all Shinkuu levels spawn/hit/pause; CPU supers; 3 meter thresholds and saturation");
}
