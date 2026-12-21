#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
int main(void){
 unsigned seen=0,count=0;
 uint8_t roster[FIGHTER_COUNT];
 game_campaign=1;game_mode=0;game_player=0;GameOpenSelect();
 do {
  assert(FighterEnabled(game_player));assert(!(seen&(1UL<<game_player)));
  seen|=1UL<<game_player;roster[count++]=game_player;
  GameTickPair(G_RIGHT,0);GameTickPair(0,0);
 }while(game_player);
 assert(count==(SFA2_FULL_ROSTER?18:14));
 for(unsigned n=0;n<count;n++){GameTickPair(G_LEFT,0);GameTickPair(0,0);assert(FighterEnabled(game_player));}
 assert(!game_player);
 /* Vertical navigation preserves columns and wraps through all rows,
  * on either active controller, including the omitted-ID gap before Sakura. */
 for(unsigned pad=0;pad<2;pad++)for(unsigned cell=0;cell<count;cell++){
  unsigned id=roster[cell];
  for(unsigned direction=0;direction<2;direction++){
   game_mode=1;game_player=id;GameOpenSelect();game_select_slot=pad;
   for(unsigned row=1;row<=count/SELECT_COLUMNS;row++){
    unsigned key=direction?G_UP:G_DOWN;
    GameTickPair(pad?0:key,pad?key:0);GameTickPair(0,0);
    unsigned wanted=(cell+(direction?count-SELECT_COLUMNS:SELECT_COLUMNS)*row)%count;
    assert(game_player==roster[wanted]);
   }
  }
 }
 game_mode=0;
 /* Campaign reaches every enabled rival once, then returns to select. */
 game_opponent=0;count=0;
 do {
  assert(FighterEnabled(FighterOpponent(game_opponent)));count++;
  game_menu=0;game_pause=0;game.match_over=1;game.round_delay=0;presentation_mode=2;
  GameTickPair(0,0);
 }while(game_menu==3);
 assert(game_menu==1);assert(count==(SFA2_FULL_ROSTER?18:14));
 /* Both pads select only enabled fighters, retaining actual archive IDs. */
 game_mode=1;game_player=15;GameOpenSelect();GameTickPair(G_START,0);GameTickPair(0,0);
 assert(game_select_slot==1);
 GameTickPair(0,G_RIGHT);GameTickPair(0,0);
 assert(game_player==(SFA2_FULL_ROSTER?16:0));
 GameTickPair(0,G_START);assert(game_menu==3);assert(game_player==15);
 assert(FighterIdentity(1)==(SFA2_FULL_ROSTER?16:0));
 puts(SFA2_FULL_ROSTER?"Full roster: 18 selections, both pads and campaign passed":"Default roster: 14 selections, both pads and campaign passed");
 return 0;
}
