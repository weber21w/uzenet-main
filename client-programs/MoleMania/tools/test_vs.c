#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "vs_game.h"
static void step(MoleVs *v,unsigned p0,unsigned p1){uint16_t p[2]={p0,p1};MoleVsStep(v,p);}
static void tap(MoleVs *v,unsigned p0,unsigned p1){step(v,0,0);step(v,p0,p1);step(v,0,0);}
static void start(MoleVs *v,unsigned stage){
 MoleVsInit(v,12345);v->stage=stage;tap(v,256,0);assert(v->phase==VS_SKILL);
 tap(v,256,256);assert(v->phase==VS_READY);tap(v,256,256);assert(v->phase==VS_PLAY && v->seconds==60);
}
int main(void){
 MoleVs a,b;unsigned ticks=0;
 for(unsigned stage=0;stage<16;stage++){
  start(&a,stage);start(&b,stage);assert(!memcmp(&a,&b,sizeof(a)));
  for(unsigned i=0;i<7205;i++){
   /* Two complete idle rounds on each original arena, with simultaneous A
    * edges at transitions. Scores/times and seeded events must agree. */
   uint16_t p[2]={0,0};if(a.phase!=VS_PLAY && (i%2)){p[0]=p[1]=256;}
   MoleVsStep(&a,p);MoleVsStep(&b,p);assert(MoleVsHash(&a)==MoleVsHash(&b));++ticks;
   if(a.phase==VS_RESULT)break;
  }
  assert(a.phase==VS_RESULT && a.round==1 && a.left[0]==0 && a.left[1]==0);assert(MoleVsWinner(&a)==-1);
 }
 start(&a,0);a.muddy.x=16;a.muddy.y=16;a.muddy.dir=1;a.under=0;
 /* Face the first cabbage from above, grab, charge, then launch toward the
  * original hole two squares below. */
 a.muddy.y=0;step(&a,1,0);assert(a.held==0);
 for(unsigned i=0;i<100;i++)step(&a,1,0);
 assert(a.charge==96);step(&a,1|32,0);assert(a.held==255 && a.cabbage[0].state==VS_AIR);
 for(unsigned i=0;i<40;i++)step(&a,0,0);
 assert(a.cabbage[0].state==VS_SCORED && a.score[0]==1);
 /* Walking pushes; letting go of B releases without launching. */
 start(&a,0);a.under=0;a.muddy.x=16;a.muddy.y=0;a.muddy.dir=1;
 step(&a,32,0);assert(a.cabbage[0].state==VS_ROLL);
 for(unsigned i=0;i<30;i++)step(&a,0,0);
 assert(a.cabbage[0].state==VS_SCORED);
 start(&a,0);a.under=0;a.muddy.x=16;a.muddy.y=0;a.muddy.dir=1;
 step(&a,1,0);step(&a,0,0);assert(a.held==255 && a.cabbage[0].state==VS_GROUND);
 start(&a,1);a.under=0;a.muddy.x=a.cabbage[1].x;a.muddy.y=a.cabbage[1].y+16;a.muddy.dir=0;
 step(&a,1,0);assert(a.held==1);
 for(unsigned i=0;i<13;i++)step(&a,1|32,0);
 assert(a.muddy.y==48 && a.cabbage[1].y==32 && a.held==1 && a.charge<2);
 step(&a,0,0);assert(a.cabbage[1].state==VS_GROUND);
 /* A rolling cabbage stuns Jinbe and settles on the grid. */
 start(&a,0);a.under=0;a.muddy.x=16;a.muddy.y=0;a.muddy.dir=1;a.jinbe.x=16;a.jinbe.y=32;
 step(&a,32,0);for(unsigned i=0;i<3;i++)step(&a,0,0);
 assert(a.jinbe.stun && a.cabbage[0].state==VS_GROUND && a.cabbage[0].y==16);
 /* Held and unheld cabbage hits have different persistence. */
 start(&a,0);a.under=0;a.muddy.x=16;a.muddy.y=0;a.muddy.dir=1;
 step(&a,1,0);assert(a.held==0);
 a.jinbe.x=16;a.jinbe.y=32;a.jinbe.dir=0;
 step(&a,1,256);for(unsigned i=0;i<44;i++)step(&a,1,0);
 assert(a.cabbage[0].state==VS_GONE && a.held==255);
 start(&a,0);a.jinbe.x=16;a.jinbe.y=32;a.jinbe.dir=0;
 step(&a,0,256);for(unsigned i=0;i<44;i++)step(&a,0,0);
 assert(a.cabbage[0].state==VS_AWAY && a.cabbage[0].dir==0 && !MoleVsHole(&a,10));
 for(unsigned i=0;i<256;i++)step(&a,0,0);
 assert(a.cabbage[0].state==VS_AWAY && a.cabbage[0].dir==1);
 for(unsigned i=0;i<256;i++)step(&a,0,0);
 assert(a.cabbage[0].dir==2);
 for(unsigned i=0;i<256;i++)step(&a,0,0);
 assert(a.cabbage[0].state==VS_GROUND && a.score[0]==0);
 /* A direct hoe hit removes exactly five seconds and cannot repeat during
  * the invulnerability interval. */
 start(&a,0);a.muddy.x=64;a.muddy.y=48;a.jinbe.x=80;a.jinbe.y=48;a.jinbe.dir=2;
 step(&a,0,256);assert(a.seconds==60);
 for(unsigned i=0;i<44;i++)step(&a,0,0);
 assert(a.seconds==55 && a.hurt && a.muddy.stun);
 tap(&a,0,256);assert(a.seconds==55);
 /* A flying hoe passes over an underground Muddy; a surface hit hurts. */
 for(unsigned under=0;under<2;under++){
  start(&a,0);a.under=under;a.muddy.x=48;a.muddy.y=48;a.jinbe.x=80;a.jinbe.y=48;a.jinbe.dir=2;
  tap(&a,0,1);for(unsigned i=0;i<44;i++)step(&a,0,0);
  assert(a.seconds==(under?60:55));
 }
 /* Boots use their own layer, expire, and vanish when the farmer digs there. */
 start(&a,0);a.boots[1]=27;step(&a,0,0);assert(a.muddy.boost && a.boots[1]==255);
 a.boots[0]=34;a.jinbe.dir=2;step(&a,0,256);for(unsigned i=0;i<44;i++)step(&a,0,0);assert(a.boots[0]==255);
 /* Aligned pickups include the rightmost column and bottom row. */
 start(&a,0);a.jinbe.x=128;a.jinbe.y=96;a.boots[0]=62;a.muddy.y=96;a.boots[1]=54;
 step(&a,0,0);assert(a.jinbe.boost && a.muddy.boost && a.boots[0]==255 && a.boots[1]==255);
 /* A speed boost acquired between cell boundaries still permits turning. */
 start(&a,0);a.muddy.x=15;a.muddy.y=0;a.muddy.step_dir=3;a.muddy.dir=3;a.muddy.boost=30;
 step(&a,128,0);assert(a.muddy.x==16);step(&a,32,0);assert(a.muddy.y==1);
 /* Original boot countdown is 600 frames, including while standing still. */
 start(&a,0);a.boots[1]=27;step(&a,0,0);assert(a.muddy.boost==600);
 for(unsigned i=0;i<599;i++)step(&a,0,0);
 assert(a.muddy.boost==1);step(&a,0,0);assert(!a.muddy.boost);
 /* A fresh soil step takes 22 updates; a surface step takes 13. */
 start(&a,6);memset(a.tunnels,0,8);
 for(unsigned i=0;i<21;i++)step(&a,128,0);
 assert(a.muddy.x==15);step(&a,128,0);assert(a.muddy.x==16);
 start(&a,0);a.under=0;a.muddy.y=32;
 for(unsigned i=0;i<12;i++)step(&a,128,0);
 assert(a.muddy.x==15);step(&a,128,0);assert(a.muddy.x==16);
 /* The thrown hoe lands, prevents further attacks and must be retrieved. */
 start(&a,0);step(&a,0,1);for(unsigned i=0;i<180;i++)step(&a,0,0);
 assert(a.hoe_state==VS_HOE_DROPPED);
 uint8_t hx=a.hoe_x,hy=a.hoe_y;
 tap(&a,0,1);assert(a.hoe_state==VS_HOE_DROPPED && a.hoe_x==hx && a.hoe_y==hy);
 a.jinbe.x=hx;a.jinbe.y=hy;step(&a,0,0);assert(a.hoe_state==VS_HOE_HELD);
 /* Farmer movement cannot cross an open hole. */
 start(&a,0);for(unsigned i=0;i<20;i++)step(&a,0,64);assert(a.jinbe.x==128);
 /* Menu dwell never advances periodic round events. */
 start(&a,0);a.round_ticks=898;a.frame=12345;step(&a,0,0);assert(a.round_ticks==899);
 step(&a,0,0);assert(a.round_ticks==900);
 assert(a.maggie_tick==415 && a.maggie<63 && !MoleVsHole(&a,a.maggie));
 uint8_t maggie_cell=a.maggie;
 b=a;b.maggie_tick^=256;assert(MoleVsHash(&a)!=MoleVsHash(&b));
 for(unsigned i=0;i<414;i++)step(&a,0,0);
 assert(a.maggie_tick==1 && !MoleVsHole(&a,maggie_cell));
 step(&a,0,0);assert(!a.maggie_tick && MoleVsHole(&a,maggie_cell));
 assert(a.events&VS_EV_MAGGIE);
 a.boots[0]=a.boots[1]=255;
 for(unsigned i=0;i<510;i++)step(&a,0,0);
 assert(a.maggie_tick==415 && a.boots[0]==255 && a.boots[1]==255);
 a.phase=VS_TURN;tap(&a,256,256);assert(a.phase==VS_READY && a.round_ticks==0);
 /* Seven original skill positions: 90, 80, ..., 30 seconds. */
 MoleVsInit(&a,1);tap(&a,256,0);for(unsigned i=0;i<12;i++)tap(&a,64,128);
 assert(a.skill[0]==0 && a.skill[1]==6);tap(&a,256,256);assert(a.seconds==90);
 a.phase=VS_RESULT;a.score[0]=a.score[1]=3;a.left[0]=25;a.left[1]=24;assert(MoleVsWinner(&a)==0);
 a.score[1]=4;assert(MoleVsWinner(&a)==1);
 /* A completed match counts once, survives rematch and saturates at 99. */
 start(&a,0);a.round=1;a.score[0]=1;a.seconds=0;step(&a,0,0);
 assert(a.phase==VS_RESULT && a.wins[0]==1 && !a.wins[1]);
 step(&a,0,0);assert(a.wins[0]==1);
 tap(&a,256,256);assert(a.phase==VS_STAGE && a.wins[0]==1);
 start(&a,0);a.round=1;a.score[0]=1;a.seconds=0;a.wins[0]=99;step(&a,0,0);
 assert(a.wins[0]==99);
 a.phase=VS_PLAY;step(&a,12,0);assert(a.phase==VS_QUIT);
 /* Display movement must never change terrain, objects, clocks or hashes. */
 for(unsigned stage=0;stage<16;++stage)for(unsigned role=0;role<2;++role)
  for(unsigned cell=0;cell<63;++cell)for(unsigned dir=0;dir<4;++dir){
   start(&a,stage);a.under=role;a.held=255;a.hurt=0;
   VsActor *actor=role?&a.muddy:&a.jinbe;
   actor->x=cell%9*16;actor->y=cell/9*16;actor->boost=600;
   b=a;VsActor preview=*actor;
   for(unsigned i=0;i<3;++i)MoleVsPreviewStep(&a,&preview,role,16u<<dir);
   assert(!memcmp(&a,&b,sizeof(a)) && MoleVsHash(&a)==MoleVsHash(&b));
   int x=(int)preview.x-actor->x,y=(int)preview.y-actor->y;
   assert(x>=-6 && x<=6 && y>=-6 && y<=6);
   preview=*actor;MoleVsPreviewStep(&a,&preview,role,256|128);
   assert(!memcmp(&preview,actor,sizeof(preview)));
  }
 start(&a,0);a.under=0;b=a;VsActor edge=a.muddy;
 for(unsigned i=0;i<24;++i)MoleVsPreviewStep(&a,&edge,1,128);
 assert(edge.x==15 && edge.y==48 && !memcmp(&a,&b,sizeof(a)));
 a.jinbe.y=32;a.boots[0]=25;b=a;edge=a.jinbe;
 for(unsigned i=0;i<24;++i)MoleVsPreviewStep(&a,&edge,0,64);
 assert(edge.x==113 && !memcmp(&a,&b,sizeof(a)) && !edge.boost);
 for(unsigned i=0;i<offsetof(MoleVs,maggie_tick)+sizeof(a.maggie_tick);++i)
  for(unsigned bit=1;bit<256;bit<<=1){b=a;((uint8_t*)&b)[i]^=bit;assert(MoleVsHash(&a)!=MoleVsHash(&b));}
 a.muddy.x=10;a.muddy.y=20;b=a;b.muddy.x=20;b.muddy.y=10;
 assert(MoleVsHash(&a)!=MoleVsHash(&b));
 puts("PASS local movement preview: 8064 arena/role/cell/direction cases, bounded movement, action guards and immutable canonical state");
 printf("PASS VS: 16 original arenas, two rounds, %u paired ticks, roles, skills, scoring, hoe hits, cabbage persistence, boots, results\n",ticks);
 return 0;
}
