/* Human controller boundary versus the private CPU command source. */
#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void reset(unsigned identity,unsigned slot){
 game_player=slot?0:identity;game_opponent=slot?(identity==0?2:identity==1?0:identity==2?1:identity):2;
 game_mode=1;game_menu=game_campaign=0;GameReset();game.super[slot]=144;
 game.fighter[0].x=64;game.fighter[1].x=220;
}
static void step(unsigned slot,unsigned input){GameTickPair(slot?0:input,slot?input:0);}
int main(void){
 unsigned checked=0;
 const unsigned buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};
 for(unsigned id=0;id<FIGHTER_COUNT;id++)for(unsigned slot=0;slot<2;slot++)for(unsigned b=0;b<6;b++){
  reset(id,slot);step(slot,buttons[b]);Game expected=game;unsigned pose=GamePose(slot);
  for(unsigned tag=0;tag<3;tag++){
   unsigned modifier=(tag!=1?G_SELECT:0)|(tag?G_CPU_COMMAND:0);
   reset(id,slot);step(slot,buttons[b]|modifier);
   assert(!(game.previous[slot]&G_CPU_COMMAND));
   assert(!!(game.previous[slot]&G_SELECT)==!!(modifier&G_SELECT));
   Game actual=game;actual.previous[slot]&=~G_SELECT;
   assert(!memcmp(&actual,&expected,sizeof game));assert(GamePose(slot)==pose);
   assert(game.super[slot]==144&&game_voice[slot]!=VOICE_TAUNT);
   if(modifier&G_SELECT){
    step(slot,G_SELECT);assert(game_voice[slot]!=VOICE_TAUNT);
    step(slot,G_SELECT);assert(game_voice[slot]!=VOICE_TAUNT);
   }
   checked++;
  }
 }
 for(unsigned slot=0;slot<2;slot++){
  reset(0,slot);step(slot,G_SELECT);assert(game_voice[slot]==VOICE_TAUNT);
  step(slot,G_SELECT);assert(game_voice[slot]==VOICE_NONE);
  step(slot,0);step(slot,G_SELECT);assert(game_voice[slot]==VOICE_TAUNT);
  for(unsigned level=0;level<3;level++){
   reset(0,slot);unsigned forward=slot?G_LEFT:G_RIGHT;
   for(unsigned q=0;q<2;q++){
    step(slot,G_DOWN);step(slot,G_DOWN|forward);
    step(slot,forward|(q?(G_B|(level?G_Y:0)|(level==2?G_L:0)):0));
   }
   assert(game.fighter[slot].state==G_SUPER&&game.super[slot]==144-48*(level+1));
  }
 }
 /* Internal command requests remain available to the AI and low-level
  * combat fixtures, without being accepted by the human tick interface. */
 reset(0,0);GameStep(G_CPU_COMMAND|G_L,0);assert(game.fighter[0].state==G_SUPER&&game.super[0]==96);
 printf("PASS: %u human shortcut/private-bit rejection cases, both slots/all fighters; SELECT edge retention, taunts, real level-1/2/3 motions, internal CPU commands\n",checked);
}
