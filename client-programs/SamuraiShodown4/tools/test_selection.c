#include "../fifo_display/game.h"
#include "../fifo_display/sequence_moves.h"
#include <assert.h>
#include <stdio.h>
static void win(void){
 game.fighter[1].hp=0;game.fighter[1].state=G_KO;game.reaction[1].phase=5;
 game.fighter[0].state=G_IDLE;game.fighter[0].lift=0;game.round_delay=1;game.match_over=1;
 for(unsigned n=0;n<182;n++)GameTick(0);
}
int main(void){
 game_campaign=1;game_player=0;GameOpenTitle();assert(game_menu==2);
 GameTick(G_RIGHT);assert(game_menu==2&&game_player==0&&game_difficulty==2);
 GameTick(0);GameTick(G_START);assert(game_menu==1&&game_player==0);
 for(unsigned n=0;n<8;n++)GameTick(G_START);
 assert(game_menu==1); /* Holding Start cannot also confirm character select. */
 GameTick(0);GameTick(G_START);assert(game_menu==3&&game_opponent==0);
 for(unsigned selected=0;selected<FIGHTER_COUNT;selected++){
  game_player=0;game_opponent=0;game_campaign=1;GameOpenSelect();
  for(unsigned n=0;n<selected;n++){GameTick(G_RIGHT);GameTick(0);}
  assert(game_menu&&game_player==selected);GameTick(G_START);
  assert(game_menu==3&&game_player==selected&&game_opponent==0);
  for(unsigned rival=0;rival<FIGHTER_COUNT;rival++){
   assert(game_opponent==rival);for(unsigned n=0;n<1000;n++)GameTick(0);
   assert(FighterIdentity(0)==selected&&FighterIdentity(1)==(rival<3?(rival+1)%3:rival));
   win();
  }
  assert(game_menu&&game_player==selected);
  /* Selection advances only its clock; its SPI idle cache needs no combat bank. */
  unsigned before=game.tick;
  for(unsigned t=0;t<180;t++)GameTick(0);
  assert(game.tick==(uint16_t)(before+180));
 }
 game_campaign=game_menu=0;
 /* Every legacy normal must have the same pose sequence in either controller slot. */
 const unsigned buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};
 for(unsigned identity=0;identity<2;identity++)for(unsigned move=0;move<12;move++){
  unsigned poses[100];
  for(unsigned slot=0;slot<2;slot++){
   game_player=slot?0:identity;game_opponent=slot?(identity+2)%3:0;GameReset();
   game.fighter[slot].x=64;game.fighter[slot^1].x=160;
   unsigned input=buttons[move%6]|(move>=6?G_DOWN:0);
   GameStep(slot?0:input,slot?input:0);
   for(unsigned t=0;t<100;t++){
    if(!slot)poses[t]=GamePose(slot);else assert(GamePose(slot)==poses[t]);
    GameStep(0,0);
   }
  }
 }
 game_player=2;game_opponent=1;GameReset();
 GameStep(G_B,G_R);unsigned first=GamePose(0),other=GamePose(1);
 assert(first!=other);for(unsigned t=0;t<12;t++)GameStep(0,0);
 assert(GamePose(0)!=GamePose(1));
 /* Human Sagat: neutral jump, then real QCF punch produces a projectile. */
 GameReset();GameStep(G_UP,0);unsigned lift=0;
 for(unsigned t=0;t<60;t++){GameStep(0,0);if(game.fighter[0].lift)lift++;}
 assert(lift>20&&game.fighter[0].state==G_IDLE);
 GameReset();GameStep(G_DOWN,0);GameStep(G_DOWN|G_RIGHT,0);GameStep(G_RIGHT|G_B,0);
 unsigned shot=0;for(unsigned t=0;t<70;t++){GameStep(0,0);shot|=game.projectile[0].active;}
 assert(shot);
 puts("PASS: all roster choices, Ken/Sagat/Ryu ladder, all 24 normal slot permutations, independent Sagat mirror moves, human jump and QCF shot");
}
