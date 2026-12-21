#include "../fifo_display/game.h"
#include "../fifo_display/sequence_moves.h"
#include <assert.h>
#include <stdio.h>
static unsigned face;
static unsigned forward(void){return face?G_LEFT:G_RIGHT;}
static unsigned back(void){return face?G_RIGHT:G_LEFT;}
static void step(unsigned input){GameStep(input,0);}
static void hold(unsigned input,unsigned n){while(n--)step(input);}
static void reset(unsigned identity){game_player=identity;game_opponent=0;game_menu=game_campaign=0;GameReset();game.fighter[0].x=face?220:64;game.fighter[1].x=face?64:220;game.fighter[0].face=face;game.super[0]=144;}
static void check(unsigned move){
 assert(game.fighter[0].state==G_SUPER);
 assert(GamePose(0)==selected_fighters[0].pose_base+SequenceFrameAt(0,move,game.fighter[0].age).pose);
 for(unsigned t=0;t<300;t++)step(0);
 assert(game.fighter[0].state!=G_SUPER);
}
static void horizontal(unsigned button){hold(back(),65);step(forward());step(back());step(forward()|button);}
static void vertical(unsigned button){hold(back()|G_DOWN,65);step(forward()|G_DOWN);step(back()|G_DOWN);step(forward()|G_UP|button);}
int main(void){
 for(face=0;face<2;face++){
  reset(3);hold(back(),65);step(forward()|G_B);assert(game.fighter[0].state==G_SUPER);unsigned shot=0;for(unsigned t=0;t<70;t++){step(0);shot|=game.projectile[0].active;}assert(shot);
  reset(3);hold(G_DOWN,65);step(G_UP|G_A);check(36);
  reset(3);horizontal(G_B);assert(game.super[0]==96);check(42);
  reset(3);horizontal(G_A|G_X);assert(game.super[0]==48);check(49);
  reset(3);vertical(G_A|G_X|G_R);assert(game.super[0]==0);check(47);
  reset(4);step(back());step(back()|G_DOWN);step(G_DOWN);step(forward()|G_DOWN);step(forward()|G_B);check(30);
  reset(4);hold(G_DOWN,65);step(G_UP|G_A);check(36);
  reset(4);step(forward());step(forward()|G_DOWN);step(G_DOWN);step(back()|G_DOWN);step(back()|G_A);check(39);
  reset(4);for(unsigned n=0;n<5;n++){step(G_A);step(0);}assert(GamePose(0)==selected_fighters[0].pose_base+SequenceFrameAt(0,33,game.fighter[0].age).pose);check(33);
  reset(4);for(unsigned n=0;n<2;n++){step(G_DOWN);step(G_DOWN|forward());step(forward()|(n?G_B:0));}assert(game.super[0]==96);check(42);
  reset(4);horizontal(G_A|G_X);assert(game.super[0]==48);check(46);
  reset(4);vertical(G_A|G_X|G_R);assert(game.super[0]==0);check(50);
  /* Insufficient charge and expired input sequences cannot spend meter. */
  reset(3);hold(back(),20);step(forward()|G_B);assert(game.super[0]==144);check(6);
 }
 for(face=0;face<2;face++)for(unsigned level=0;level<3;level++){
  reset(4);
  unsigned button=G_B|(level?G_Y:0)|(level==2?G_L:0);
  for(unsigned n=0;n<2;n++){step(G_DOWN);step(G_DOWN|forward());step(forward()|(n?button:0));}
  game.fighter[0].x=face?110:64;game.fighter[1].x=face?64:110;
  unsigned hits=0,old=game.fighter[1].hp;
  for(unsigned t=0;t<240;t++){step(0);if(game.fighter[1].hp<old){hits++;old=game.fighter[1].hp;}}
  assert(hits&&old<144);
 }
 puts("PASS: mirrored Charlie/Chun-Li normal specials and all three supers, charge rejection, rapid kicks, meter levels, terminal exits, projectile release and Kikosho contacts at every level");
}


