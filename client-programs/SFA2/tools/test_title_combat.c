#include "../fifo_display/game.h"
#include "../fifo_display/sequence_moves.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
 for(unsigned face=0;face<2;face++)for(unsigned level=0;level<3;level++){
  game_player=2;game_opponent=0;game_menu=game_campaign=0;GameReset();
  game.fighter[0].x=face?176:64;game.fighter[1].x=face?64:176;game.fighter[0].face=face;game.super[0]=144;
  unsigned forward=face?G_LEFT:G_RIGHT,button=G_B|(level?G_Y:0)|(level==2?G_L:0);
  for(unsigned n=0;n<2;n++){GameStep(G_DOWN,0);GameStep(G_DOWN|forward,0);GameStep(forward|(n?button:0),0);}
  assert(game.fighter[0].state==G_SUPER&&game.super[0]==144-48*(level+1));
  unsigned release=0,seen=0,hits=0,oldhp=144;int lastx=0;unsigned moved=0;
  for(unsigned t=0;t<240;t++){
   unsigned paused=GameSuperPause();GameStep(0,0);
   if(paused&&!GameSuperPause()){
    assert(game.projectile[0].active==3+level);assert(game.shot_strength[0]==6+level);release++;
   }
   if(game.projectile[0].active){if(seen)moved|=face?game.projectile[0].x<lastx:game.projectile[0].x>lastx;seen++;lastx=game.projectile[0].x;}
   if(game.fighter[1].hp<oldhp){hits++;oldhp=game.fighter[1].hp;}
  }
  assert(release==1&&seen>2&&moved&&hits);
 }
 for(unsigned victim=0;victim<2;victim++)for(unsigned left=0;left<2;left++)for(unsigned ko=0;ko<2;ko++){
  game_player=0;game_opponent=0;GameReset();Fighter *b=&game.fighter[victim],*a=&game.fighter[victim^1];
  a->x=left?240:64;b->x=a->x+(left?-112:112);b->face=!left;b->state=ko?G_KO:G_FALL;b->age=1;
  game.reaction[victim]=ReactionBegin(0,0,left,1,0);
  if(ko){b->hp=0;game.round_delay=120;}
  int anchored=a->x;unsigned airborne=0;
  for(unsigned t=0;t<120;t++){
   GameStep(0,0);assert(a->x==anchored);assert(abs(b->x-a->x)<=128);
   airborne|=!!b->lift;
   /* The renderer's midpoint camera can never carry the anchor off screen. */
   int camera=(a->x+b->x)/2-64;if(camera<0)camera=0;if(camera>240)camera=240;camera&=~1;
   assert(a->x-camera>=0&&a->x-camera<=128);
   if(!b->lift&&t>70)break;
  }
  assert(airborne);
 }
 /* The camera may use its remaining slack, but never moves the anchor. */
 for(unsigned victim=0;victim<2;victim++)for(unsigned left=0;left<2;left++){
  GameReset();Fighter *a=&game.fighter[victim^1],*b=&game.fighter[victim];
  a->x=184;b->x=184+(left?-128:128);b->state=G_FALL;b->lift=50;b->age=1;
  game.reaction[victim]=ReactionBegin(0,0,left,1,0);
  GameStep(0,0);assert(a->x==184);assert(abs(b->x-a->x)<=128);
  int camera=(a->x+b->x)/2-64;camera&=~1;
  assert(left?a->x-camera>=126:a->x-camera<=2);
 }
 for(unsigned victim=0;victim<2;victim++)for(unsigned wall=0;wall<2;wall++){
  GameReset();int x=wall?368:0;game.fighter[0].x=game.fighter[1].x=x;
  game.fighter[victim].state=G_DOWNED;game.fighter[victim].age=40;
  GameStep(0,0);assert(game.fighter[victim^1].x==x);assert(abs(game.fighter[0].x-game.fighter[1].x)==20);
 }
 /* Hold toward throughout a launch beyond the ordinary 112-pixel limit.
  * No release/repress or direction edge may be needed to walk inward. */
 unsigned edge_cases=0;
 for(unsigned id=0;id<FIGHTER_COUNT;id++)for(unsigned standing=0;standing<2;standing++)for(unsigned left=0;left<2;left++){
  game_player=standing?0:id;game_opponent=standing?(id<3?(id+2)%3:id):0;GameReset();
  Fighter *a=&game.fighter[standing],*b=&game.fighter[standing^1];
  a->x=184;a->state=G_WALK;b->x=184+(left?-128:128);b->state=G_FALL;b->age=1;b->lift=50;
  game.reaction[standing^1]=ReactionBegin(70*256,0,left,1,0);game.reaction[standing^1].vx=0;
  unsigned held=left?G_LEFT:G_RIGHT;game.previous[standing]=held;
  for(unsigned t=0;t<10;t++){
   int before=a->x;GameStep(standing?0:held,standing?held:0);
   assert(a->state==G_WALK&&a->x==before+(left?-2:2));
  }
  a->x=184;b->x=184+(left?-128:128);int before=a->x;
  unsigned away=left?G_RIGHT:G_LEFT;GameStep(standing?0:away,standing?away:0);
  assert(a->x==before);edge_cases++;
 }
 printf("PASS: %u held-direction camera-edge escape cases across all fighters, both slots and both sides\n",edge_cases);
 puts("PASS: all six mirrored Sagat super shots spawn on pause exit, travel and hit; grounded anchor stays fixed through launches/KO and landing overlap at either wall");
}
