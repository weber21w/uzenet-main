/* Exercise live aiming/contact, rather than replaying the exported path. */
#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
int main(void){
 game_mode=1;game_menu=game_campaign=0;game_player=8;game_opponent=0;
 for(unsigned face=0;face<2;face++)for(unsigned gap=20;gap<=112;gap+=23)
 for(unsigned strength=0;strength<3;strength++)for(unsigned block=0;block<2;block++){
  GameReset();Fighter *f=&game.fighter[0];
  f->x=face?280:80;game.fighter[1].x=f->x+(face?-(int)gap:(int)gap);f->face=face;
  SequenceAction a=SequenceActionAt(0,36+strength);
  sequence_action[0].level=a.level;sequence_action[0].contacts=a.contacts;
  sequence_move[0]=36+strength;State(f,G_SUPER);
  unsigned contact=0;int16_t target=game.fighter[1].x;
  for(unsigned t=0;t<180;t++){
   if(block)game.fighter[1].x=target;
   GameStep(0,block?(face?G_LEFT:G_RIGHT):0);
   contact|=!!(f->hit_done&128);
   if(f->state==G_IDLE)break;
  }
  if(!(contact&&f->state==G_IDLE&&!f->lift))fprintf(stderr,"face %u gap %u strength %u block %u contact %u state %u lift %u age %u\n",face,gap,strength,block,contact,f->state,f->lift,f->age);
  assert(contact&&f->state==G_IDLE&&!f->lift);
 }
 /* Moving after takeoff must not retarget the original launch velocity. */
 GameReset();game.fighter[0].x=80;game.fighter[1].x=160;
 sequence_move[0]=36;State(&game.fighter[0],G_SUPER);
 for(unsigned t=0;t<4;t++)SuperAdvance(0);
 int16_t vx=game.air[0].vx;game.fighter[1].x=120;
 SuperAdvance(0);assert(game.air[0].vx==vx);
 puts("PASS: 60 near/far Head Press contacts, guards and recoveries; takeoff aim stays locked");
}
