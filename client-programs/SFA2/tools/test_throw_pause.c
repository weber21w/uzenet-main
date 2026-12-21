#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
int main(void){
 unsigned records=0,pauses=0;game_mode=1;game_menu=game_campaign=0;game_opponent=0;
 for(unsigned id=0;id<FIGHTER_COUNT;id++)if(FighterEnabled(id)){
  game_player=id;GameReset();game.throw_flags=0;
  InteractionProfile ordinary=InteractionAt(0);
  for(unsigned n=0;n<ordinary.count;n++)assert(!(ThrowAt(0,n).flags&16));
  if(id<9)continue;
  for(unsigned move=30;move<96;move++){
   GameReset();CommandGrab grab=CommandGrabAt(0,move);if(!grab.profile)continue;
   command_throw_profile=grab.profile;game.throw_flags=128;
   State(&game.fighter[0],G_THROW);State(&game.fighter[1],G_THROWN);
   InteractionProfile p=InteractionAt(0);
   for(unsigned n=0;n<p.count;n++){
    ThrowFrame expected=ThrowAt(0,n);ThrowAdvance(0);
    assert(GameSuperPause()==(expected.flags&16?1:0));records++;pauses+=!!(expected.flags&16);
   }
  }
 }
 game_player=0;GameReset();game.fighter[0].x=160;game.fighter[1].x=176;
 super_frame[0].flags=1;TryThrow(0,G_RIGHT|G_Y,G_Y);
 assert(game.fighter[0].state==G_THROW&&!GameSuperPause());
 assert(pauses);printf("PASS: %u live throw frames retain %u original pause records; normal throws stay unpaused\n",records,pauses);
}
