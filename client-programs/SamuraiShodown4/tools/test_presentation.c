#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 for(unsigned opponent=0;opponent<2;opponent++){
  game_opponent=opponent;GameStartFight();
  unsigned pose=GamePose(0);assert(pose==64+158);
  unsigned other=GamePose(1);assert(other==(opponent?64+G_RYU_POSES+G_KEN_POSES+85:64+G_RYU_POSES+105));
  for(unsigned t=0;t<2;t++){GameStep(G_UP|G_B,G_UP|G_B);assert(GamePose(0)==pose);}
  GameStep(G_UP|G_B,G_UP|G_B);assert(GamePose(0)==64+159);
  for(unsigned t=3;t<(opponent?82:77);t++){
   GameStep(G_UP|G_B,G_UP|G_B);
   assert(game.fighter[0].hp==144&&game.fighter[1].hp==144);
   assert(!game.tick&&!game.fighter[0].lift&&!game.fighter[1].lift);
  }
  for(unsigned t=0;t<40;t++)GameStep(0,0);
  assert(game.tick>0&&GamePose(0)<64+153);
  /* One-round win: celebration must complete before Round resets HP.
   * Second-round startup immediately accepts a jump, with no repeat intro. */
  game.fighter[1].hp=0;game.fighter[1].state=G_KO;game.reaction[1].phase=5;game.round_delay=120;
  GameStep(0,0);assert(game.round_delay==179);
  unsigned changed=0;pose=GamePose(0);
  for(unsigned t=0;t<178;t++){GameStep(0,0);changed|=GamePose(0)!=pose;assert(!game.fighter[1].hp);}
  assert(changed);GameStep(0,0);assert(game.fighter[1].hp==144);
  GameStep(G_UP,0);assert(game.fighter[0].state==G_JUMP);
 }
 const unsigned ids[]={15,13},cues[]={21,62},poses[]={23,24};
 for(unsigned n=0;n<2;n++){
  game_player=ids[n];game_opponent=2;game_mode=1;GameStartFight();
  assert(game_voice[0]==VOICE_NONE);
  unsigned heard=0;
  for(unsigned tick=0;tick<180;tick++){
   if(game_voice[0]!=VOICE_NONE){
    assert(game_voice[0]==VOICE_INTRO&&tick==cues[n]);
    assert(GamePose(0)==selected_fighters[0].pose_base+poses[n]);heard++;
   }
   GameStep(0,0);
  }
  assert(heard==1);
 }
 puts("PASS: first-fight intros, exact opening holds, input lock, victory loop, full celebration, no intro between rounds; Sakura/Adon single pose-timed calls");
}
