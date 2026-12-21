#include "../fifo_display/game.h"
#include "../fifo_display/sequence_moves.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#undef assert
#define assert(x) do {if(!(x)){fprintf(stderr,"FAILED line %u: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned face;
static unsigned forward(void){return face?G_LEFT:G_RIGHT;}
static unsigned back(void){return face?G_RIGHT:G_LEFT;}
static void step(unsigned input){GameStep(input,0);}
static void hold(unsigned input,unsigned n){while(n--)step(input);}
static void reset(unsigned identity){game_player=identity;game_opponent=0;game_menu=game_campaign=0;GameReset();game.fighter[0].x=face?220:64;game.fighter[1].x=face?64:220;game.fighter[0].face=face;game.super[0]=144;}
static void check(unsigned move){
 if(game.fighter[0].state!=G_SUPER){fprintf(stderr,"not started identity=%u move=%u state=%u\n",game_player,move,game.fighter[0].state);assert(0);}
 for(unsigned t=0;t<350&&game.fighter[0].state==G_SUPER;t++){
  unsigned actual=GamePose(0),expected=selected_fighters[0].pose_base+SequenceFrameAt(0,move,game.fighter[0].age).pose;
  if(actual!=expected){fprintf(stderr,"pose identity=%u move=%u age=%u actual=%u expected=%u\n",game_player,move,game.fighter[0].age,actual,expected);assert(0);}
  step(0);
 }
 assert(game.fighter[0].state!=G_SUPER);
}
static void quarter(unsigned direction,unsigned button){step(G_DOWN);step(G_DOWN|direction);step(direction|button);}
static void dragon(unsigned button){step(forward());step(G_DOWN);step(G_DOWN|forward()|button);}
int main(void){
 const unsigned buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};
 for(face=0;face<2;face++){
  for(unsigned id=0;id<FIGHTER_COUNT;id++){
   reset(id);Fighter *f=&game.fighter[0];f->state=G_FALL;f->x=160;f->age=1;
   game.fighter[1].x=face?200:120;game.reaction[0]=ReactionBegin(0,0,face,0,11);
   unsigned rolled=0;
   for(unsigned t=0;t<100&&f->state==G_FALL;t++){
    if(game.reaction[0].phase==6){assert(game.reaction[0].script==20);rolled++;}
    step(0);
   }
   assert(rolled==22&&f->state==G_IDLE);
  }
  for(unsigned id=5;id<FIGHTER_COUNT;id++)for(unsigned n=0;n<12;n++){reset(id);step(buttons[n%6]|(n>=6?G_DOWN:0));check(6+n);}
  reset(5);for(unsigned n=0;n<5;n++){step(G_B);step(0);}check(30);
  reset(5);dragon(G_A);check(33);
  reset(6);quarter(forward(),G_B);check(30);
  reset(6);quarter(forward(),G_A);check(33);
  reset(6);quarter(back(),G_B);check(36);
  reset(6);quarter(back(),G_A);check(39);
  reset(7);quarter(forward(),G_B);unsigned shot=0;for(unsigned t=0;t<100;t++){step(0);shot|=game.projectile[0].active;}assert(shot);
  reset(7);dragon(G_B);check(33);
  reset(7);quarter(back(),G_A);check(36);
  for(unsigned kick=0;kick<2;kick++){
   reset(8);hold(back(),65);step(forward()|(kick?G_A:G_B));check(kick?33:30);
   reset(8);hold(G_DOWN,65);step(G_UP|(kick?G_A:G_B));check(kick?36:39);
  }
  for(unsigned id=5;id<9;id++)for(unsigned kind=0;kind<2;kind++)for(unsigned level=0;level<3;level++){
   reset(id);unsigned b=(kind&&id!=5)?(G_A|(level?G_X:0)|(level==2?G_R:0)):(G_B|(level?G_Y:0)|(level==2?G_L:0));
   if(id==8){hold(back(),65);step(forward());step(back());step(forward()|b);}
   else{unsigned d=id==5&&kind?back():forward();quarter(d,0);quarter(d,b);}
   assert(game.super[0]==144-48*(level+1));check(42+kind*3+level);
  }
 }
 puts("PASS: Gen/Guy/Dan/Bison mirrored normals, special inputs, Dan projectile, both supers at all levels, exact recorded poses and recovery exits");
}
