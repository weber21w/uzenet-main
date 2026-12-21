#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
int main(void){
 game_player=11;game_opponent=0;game_mode=1;game_menu=game_campaign=0;
 GameStartFight();
 for(unsigned tick=0;tick<21;tick++){
  assert(game_voice[0]==(tick==11?VOICE_INTRO:VOICE_NONE));
  GameStep(0,0);
 }
 for(unsigned move=36;move<42;move++)assert(SequenceActionAt(0,move).voice==VOICE_INTRO);
 for(unsigned move=42;move<45;move++){
  GameReset();command_throw_profile=CommandGrabAt(0,move).profile;
  game.throw_flags=128;State(&game.fighter[0],G_THROW);State(&game.fighter[1],G_THROWN);
  unsigned calls[5]={0};InteractionProfile profile=InteractionAt(0);
  for(unsigned t=0;t<profile.count;t++){
   game_voice[0]=VOICE_NONE;ThrowAdvance(0);
   unsigned expected=VOICE_NONE;
   if(move==42)expected=t==0?VOICE_ATOMIC:t==56?VOICE_BUSTER:t==133?VOICE_ATOMIC_FINISH:VOICE_NONE;
   if(move==43)expected=t==28?VOICE_ATOMIC:t==89?VOICE_BUSTER:t==174?VOICE_ATOMIC_FINISH:VOICE_NONE;
   if(move==44)expected=t==48?VOICE_ATOMIC:t==89?VOICE_BUSTER:t==162?VOICE_THROW:t==257?VOICE_ATOMIC_FINISH:VOICE_NONE;
   assert(game_voice[0]==expected);
   if(game_voice[0]==VOICE_INTRO)calls[0]++;
   if(game_voice[0]==VOICE_ATOMIC)calls[1]++;
   if(game_voice[0]==VOICE_BUSTER)calls[2]++;
   if(game_voice[0]==VOICE_THROW)calls[3]++;
   if(game_voice[0]==VOICE_ATOMIC_FINISH)calls[4]++;
  }
  assert(calls[1]==1&&calls[2]==1&&calls[3]==(move==44)&&calls[4]==1);
 }
 puts("PASS: original Zangief intro, both lariats and all three Final Atomic Buster call sequences");
}
