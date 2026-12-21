#include "../fifo_display/game.h"
#include "../fifo_display/voice_events.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 game_campaign=1;game_player=0;GameOpenSelect();GameTick(G_START);
 assert(game_menu==3&&game_prefight==423);
 assert(game_voice[0]==VOICE_NONE&&game_voice[1]==VOICE_NONE);
 for(unsigned t=0;t<471;t++){assert(game_menu==3);assert(!GameRoundBanner());GameTick(G_UP|G_B);}
 assert(!game_menu&&game_prefight==284);
 unsigned hp0=game.fighter[0].hp,hp1=game.fighter[1].hp;
 unsigned ai_random=game.random;
 for(unsigned t=0;t<284;t++){
  assert(GameRoundBanner()==(t<131?0:t<254?1:4));
  GameTick(G_UP|G_B);assert(game.fighter[0].hp==hp0&&game.fighter[1].hp==hp1);
  assert(game.fighter[0].state==G_IDLE);
  assert(game.random==ai_random); /* No discarded AI decisions during READY/FIGHT. */
 }
 assert(!game_prefight&&!GameRoundBanner());GameTick(G_UP);assert(game.fighter[0].state==G_JUMP);
 for(unsigned round=1;round<=2;round++){
  GameReset();game.fighter[0].wins=1;game.fighter[1].wins=round-1;game_prefight=174;
  for(unsigned t=0;t<174;t++){
   assert(GameRoundBanner()==(t<2?0:t<144?round+1:4));GameTick(0);
  }
  assert(!GameRoundBanner());
 }
 GameReset();game_prefight=1;game_fight_voice=1;
 for(unsigned t=0;t<60;t++){GameTick(G_UP|G_B);assert(game_prefight==1&&GameRoundBanner()==4&&game.fighter[0].state==G_IDLE);}
 game_fight_voice=2;
 for(unsigned t=0;t<60;t++){GameTick(G_UP|G_B);assert(game_prefight==1&&GameRoundBanner()==4&&game.fighter[0].state==G_IDLE);}
 game_fight_voice=0;GameTick(0);assert(!game_prefight&&!GameRoundBanner());GameTick(G_UP);assert(game.fighter[0].state==G_JUMP);
 puts("PASS: 48-field Z followed by 423-field versus, 284/174-field round locks with voice-completion FIGHT hold, announcement boundaries, input suppression and release");
}
