#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
int main(void){
 unsigned cases=0;
 for(unsigned id=0;id<FIGHTER_COUNT;id++)if(FighterEnabled(id)){
  for(unsigned mode=0;mode<2;mode++)for(unsigned winner=1;winner<3;winner++){
   game_player=id;game_campaign=1;game_mode=mode;GameReset();game_menu=0;
   game_opponent=FIGHTER_COUNT-1;game.match_over=winner;game.round_delay=0;presentation_mode=2;
   GameTickPair(0,0);
   assert(game_menu==(!mode&&winner==1?3:1));
   if(game_menu==3){game.tick=48;game_prefight=1;GameTickPair(0,0);assert(game_menu==1);}
   cases++;
  }
 }
 printf("PASS: %u final-match outcomes, all 14 endings and return to selection; losses and versus excluded\n",cases);
}
