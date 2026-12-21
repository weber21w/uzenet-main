#include "../fifo_display/game.h"
#include "../fifo_display/input_queue.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void tap(unsigned p,unsigned b){GameTickPair(p?0:b,p?b:0);GameTickPair(0,0);}
int main(void){
 game_campaign=1;GameOpenTitle();assert(game_difficulty==1&&GameRoundBanner()==9);
 tap(0,G_LEFT);assert(game_difficulty==0);tap(0,G_LEFT);assert(game_difficulty==2);
 tap(0,G_RIGHT);tap(0,G_RIGHT);assert(game_difficulty==1);
 tap(0,G_UP);assert(game_title_choice==2);
 tap(0,G_START);tap(0,G_B);assert(game_menu==2);
 tap(0,G_UP);assert(game_title_choice==1);tap(0,G_START);
 assert(game_menu==1&&game_mode==1&&!game_select_slot);
 tap(1,G_RIGHT);assert(game_player==0);tap(0,G_RIGHT);assert(game_player==1);
 tap(0,G_START);assert(game_select_slot==1&&game_menu==1);
 tap(0,G_RIGHT);assert(game_player==1);tap(1,G_RIGHT);assert(game_player==2);
 tap(1,G_START);assert(game_menu==3&&game_player==1&&game_opponent==1);
 game.tick=48;game_prefight=1;GameTickPair(0,0);assert(!game_menu&&game_prefight==284);
 for(unsigned i=0;i<300;i++)GameTickPair(0,0);
 assert(!game_prefight);
 unsigned random=game.random;int x0=game.fighter[0].x,x1=game.fighter[1].x;
 GameTickPair(G_RIGHT,G_LEFT);assert(game.fighter[0].x>x0&&game.fighter[1].x<x1&&game.random==random);
 GameTickPair(0,G_B);assert(game.fighter[1].state==G_PUNCH||game.fighter[1].state==G_SUPER);
 tap(1,G_START);assert(game_pause==1&&GameRoundBanner()==6);
 Game before=game;unsigned timer=game_seconds;
 for(unsigned i=0;i<90;i++)GameTickPair(0,0);
 assert(!memcmp(&before,&game,sizeof game)&&timer==game_seconds);
 tap(0,G_DOWN);assert(game_pause==1);
 GameTickPair(0,G_START);assert(!game_pause);
 for(unsigned i=0;i<12;i++){GameTickPair(0,G_START);assert(!game_pause);}
 GameTickPair(0,0);tap(0,G_START);tap(0,G_DOWN);assert(game_pause==2&&GameRoundBanner()==7);
 tap(0,G_START);assert(game_menu==2&&!game_pause);
 tap(0,G_UP);assert(!game_title_choice);tap(0,G_START);assert(game_mode==0&&game_menu==1);
 tap(0,G_START);game.tick=48;game_prefight=1;GameTickPair(0,0);assert(game_prefight==284);
 GameReset();game.super[0]=144;game.fighter[0].state=G_IDLE;
 GameTickPair(G_SELECT|G_L,0);GameTickPair(0,0);tap(0,G_START);assert(game_pause==1);
 before=game;for(unsigned i=0;i<40;i++)GameTickPair(0,0);assert(!memcmp(&before,&game,sizeof game));
 tap(0,G_START);assert(!game_pause);
 for(unsigned d=0;d<3;d++)for(unsigned tick=8;tick<=32;tick*=2){
  GameReset();game_difficulty=d;game.tick=tick;unsigned seed=game.random;
  GameTickPair(0,0);assert((game.random!=seed)==(tick>=(32U>>d)));
 }
 game_campaign=1;GameOpenTitle();game_title_choice=0;game.previous[0]=0;
 GameTickPair(G_DOWN,0);assert(game_gui_sound==1);
 GameTickPair(G_DOWN,0);assert(!game_gui_sound); /* Held direction is silent. */
 GameTickPair(0,0);GameTickPair(G_RIGHT,0);assert(!game_gui_sound); /* No difficulty on VS. */
 GameTickPair(0,0);GameTickPair(G_START,0);assert(game_gui_sound==2&&game_menu==1);
 GameTickPair(0,0);GameTickPair(0,G_RIGHT);assert(!game_gui_sound); /* Inactive player. */
 GameTickPair(0,0);GameTickPair(G_RIGHT,0);assert(game_gui_sound==1);
 GameTickPair(0,0);GameTickPair(G_START,0);assert(game_gui_sound==2&&game_select_slot==1);
 GameTickPair(0,0);GameTickPair(0,G_RIGHT);assert(game_gui_sound==1);
 GameTickPair(0,0);GameTickPair(0,G_START);assert(game_gui_sound==2&&game_menu==3);
 puts("PASS: menu movement/confirmation sounds, silent held/ignored inputs and both selection owners");
 InputQueue q={0};
 for(unsigned batch=0;batch<80;batch++){
  for(unsigned i=0;i<8;i++)InputQueuePushPair(&q,batch*8+i,~(batch*8+i));
  InputQueuePushPair(&q,999,999);assert(q.overruns==batch+1);
  for(unsigned i=0;i<8;i++){unsigned second=q.second[q.tail&7];unsigned first=InputQueuePop(&q);assert(first==batch*8+i&&second==(unsigned)(uint16_t)~first);}
 }
 puts("PASS: title/difficulty/UZENET, separate P1/P2 choices, human P2 combat, pause freeze/ownership/held Start, quit and 640 paired input samples");
}
