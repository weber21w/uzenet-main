/* Exercise the actual runtime, including its private sequence dispatch. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %u id %u move %u: %s\n",__LINE__,game_player,sequence_move[0],#x);exit(1);}}while(0)
static void reset(unsigned id,unsigned face){
 game_player=id;game_opponent=0;game_menu=game_campaign=0;GameReset();
 game.fighter[0].x=face?300:60;game.fighter[1].x=face?60:300;
 game.fighter[0].face=face;game.super[0]=144;
}
static void start(unsigned move){
 SequenceAction a=SequenceActionAt(0,move);CHECK(a.cost!=255);
 sequence_action[0].level=a.level;sequence_action[0].shot=a.shot;sequence_action[0].contacts=a.contacts;
 sequence_move[0]=move;State(&game.fighter[0],G_SUPER);game.super[0]-=a.cost;
}
static unsigned command(unsigned dir,unsigned button,unsigned face){
 unsigned input=(dir&1?(face?G_RIGHT:G_LEFT):0)|(dir&2?(face?G_LEFT:G_RIGHT):0)|(dir&4?G_DOWN:0)|(dir&8?G_UP:0)|button;
 return SequenceCommand(0,input,button);
}
static void motion(unsigned id,unsigned face,const unsigned *dirs,unsigned n,unsigned button,unsigned expected){
 reset(id,face);unsigned got=255;
 for(unsigned i=0;i<n;i++)got=command(dirs[i],i==n-1?button:0,face);
 CHECK(got==expected);
}
/* Independent 65816 carry/borrow reconstruction of C105B4 and C10719. */
static unsigned source_axis(int delta,unsigned radius,unsigned air){
 unsigned sum=(unsigned)(uint16_t)delta+radius+(delta>=0),carry=sum>65535;
 unsigned value=sum&65535;
 if(!air)return value<=radius*2;
 sum=value+(65535-radius*2)+carry;value=sum&65535;
 return !value||sum<=65535;
}
int main(void){
 unsigned sequences=0,grabs=0;
 /* Charge is per held button, releases only; triples take precedence. */
 for(unsigned face=0;face<2;face++)for(unsigned kick=0;kick<2;kick++)for(unsigned chord=0;chord<4;chord++)for(unsigned hold=32;hold<=34;hold++){
  const unsigned masks[]={3,5,6,7};unsigned bits=masks[chord];
  unsigned held=(bits&1?(kick?G_A:G_B):0)|(bits&2?(kick?G_X:G_Y):0)|(bits&4?(kick?G_R:G_L):0);
  reset(9,face);
  for(unsigned t=0;t<hold;t++)CHECK(SequenceCommand(0,held,t?0:held)==255);
  CHECK(SequenceCommand(0,0,held)==(hold>=33?(chord==3?72:33+chord):255));
  CHECK(SequenceCommand(0,0,0)==255);
 }
 /* Hyakki accepts press/release events only on its captured descent gate. */
 for(unsigned face=0;face<2;face++)for(unsigned strength=0;strength<3;strength++)for(unsigned kick=0;kick<2;kick++){
  reset(10,face);start(84+strength);SuperAdvance(0);game.fighter[0].lift=super_frame[0].lift;
  unsigned button=kick?G_A:G_B;
  SequenceControl(0,button,button,button);CHECK(sequence_move[0]==84+strength);
  for(unsigned t=0;t<100&&!(super_frame[0].flags&16);t++)SuperAdvance(0);
  CHECK(super_frame[0].flags&16);game.fighter[0].lift=super_frame[0].lift;
  SequenceControl(0,button,button,button);CHECK(sequence_move[0]==(kick?93:90)+strength);
 }

 /* Original calls punch first; kick overrides only a failed punch grab. */
 for(unsigned face=0;face<2;face++)for(unsigned kind=0;kind<3;kind++){
  reset(10,face);start(84);super_frame[0].flags=16;
  game.fighter[0].lift=kind==1?27:48;
  if(kind<2)game.fighter[1].x=game.fighter[0].x+(face?-4:4);
  SequenceControl(0,G_B|G_A,G_B|G_A,G_B|G_A);CHECK(sequence_move[0]==90);
  CHECK(TryCommandGrab(0)==(kind<2));
  CHECK(sequence_move[0]==(kind?93:90));
 }
 for(unsigned air=0;air<2;air++)for(unsigned face=0;face<2;face++)for(int offset=-80;offset<=80;offset++){
  reset(air?11:9,face);start(air?45:36);CommandGrab g=CommandGrabAt(0,sequence_move[0]);
  game.fighter[0].x=160;game.fighter[1].x=160+offset;game.fighter[0].age=g.start;
  game.fighter[0].lift=air?32:0;game.fighter[1].lift=air?68:0;
  int delta=(160*32+12)/25-((160+offset)*32+12)/25+(face?g.dx:-g.dx);
  if(!air)delta-=offset<0?10:-10;
  CHECK(TryCommandGrab(0)==source_axis(delta,g.rx,air));
 }
 const unsigned qcf[]={4,6,2},qcb[]={4,5,1},dp[]={2,4,6},hcb[]={2,6,4,5,1},dqcf[]={4,6,2,4,6,2},dhcb[]={2,6,4,5,1,2,6,4,5,1},circle[]={2,4,1,8},doublecircle[]={2,4,1,8,2,4,1,8};
 for(unsigned face=0;face<2;face++)for(unsigned strength=0;strength<3;strength++){
  unsigned p=strength==0?G_B:strength==1?G_Y:G_L,k=strength==0?G_A:strength==1?G_X:G_R;
  unsigned ps=G_B|(strength?G_Y:0)|(strength==2?G_L:0),ks=G_A|(strength?G_X:0)|(strength==2?G_R:0);
  motion(10,face,qcf,3,p,30+strength);motion(10,face,hcb,5,p,33+strength);
  motion(10,face,dp,3,p,36+strength);motion(10,face,qcb,3,k,39+strength);
  motion(10,face,dhcb,10,ps,42+strength);motion(10,face,dqcf,6,ps,45+strength);
  motion(9,face,circle,4,p,36+strength);motion(9,face,circle,4,k,39+strength);
  motion(9,face,dqcf,6,ps,45+strength);motion(9,face,dqcf,6,ks,48+strength);
  motion(11,face,circle,4,p,30+strength);motion(11,face,circle,4,k,33+strength);
  motion(11,face,doublecircle,8,ps,42+strength);motion(11,face,dqcf,6,ks,45+strength);motion(11,face,dp,3,p,72+strength);
 }
 for(unsigned face=0;face<2;face++)for(unsigned kind=0;kind<5;kind++)for(unsigned strength=0;strength<3;strength++){
  const unsigned moves[]={30,33,42,48,72};unsigned move=moves[kind]+strength;
  reset(10,face);start(move);unsigned released=0;
  for(unsigned t=0;t<250;t++){
   GameStep(0,0);
   if(game.projectile[0].active){
    unsigned expected=kind==0||kind==4?1:kind==1?strength+1:4+strength*2;
    CHECK(game.projectile[0].active==expected);unsigned height=GameShotHeight(0);
    for(unsigned j=0;j<3;j++)GameStep(0,0);
    if(kind>=3)CHECK(GameShotHeight(0)<height);else CHECK(GameShotHeight(0)==height);
    released=1;break;
   }
  }
  CHECK(released);
 }
 for(unsigned id=9;id<12;id++)for(unsigned face=0;face<2;face++)for(unsigned move=30;move<96;move++){
  reset(id,face);SequenceAction a=SequenceActionAt(0,move);
  if((move>=51&&move<72)||a.cost==255)continue;
  start(move);SequenceProfile p=SequenceProfileAt(0,move);
  for(unsigned t=0;t<p.count;t++){
   SuperAdvance(0);SuperFrame expected=SequenceFrameAt(0,move,t+1);
   CHECK(SequenceAge(0)==t+1);CHECK(GamePose(0)==selected_fighters[0].pose_base+expected.pose);
   CHECK(super_frame[0].combat==expected.combat);
  }
  sequences++;
  if(!(a.level&128))continue;
  CommandGrab g=CommandGrabAt(0,move);CHECK(g.profile&&g.end>=g.start);
  reset(id,face);start(move);game.fighter[0].age=g.start&255;sequence_age_high[0]=g.start>>8;
  CHECK(!TryCommandGrab(0));
  game.fighter[1].x=game.fighter[0].x+(face?-1:1)*((-g.dx+10)*25/32);
  game.fighter[0].lift=g.flags==2?(-g.dy)*5/7:g.flags==1?32:0;
  game.fighter[1].lift=g.flags==1?game.fighter[0].lift+g.dy*5/7:0;
  if(g.flags)game.fighter[1].x=game.fighter[0].x+(face?-1:1)*(-g.dx*25/32);
  uint16_t age=g.start;
  game.fighter[0].age=(g.end+1)&255;sequence_age_high[0]=(g.end+1)>>8;CHECK(!TryCommandGrab(0));
  if(g.start){game.fighter[0].age=(g.start-1)&255;sequence_age_high[0]=(g.start-1)>>8;CHECK(!TryCommandGrab(0));}
  if(g.alternate){for(unsigned t=1;t<g.alternate_start;t++){game.fighter[0].age=t;sequence_age_high[0]=0;CHECK(!TryCommandGrab(0));}}
  game.fighter[0].age=age&255;sequence_age_high[0]=age>>8;
  CHECK(TryCommandGrab(0));CHECK(game.fighter[1].state==G_THROWN);
  InteractionProfile ip=InteractionAt(0);unsigned damage=0;
  for(unsigned t=0;t<ip.count;t++){ThrowFrame f=ThrowAt(0,t);damage+=f.damage;}
  ThrowEscape(1,G_LEFT|G_Y,G_Y);CHECK(!(game.throw_flags&2));
  unsigned updates=1;
  while(game.fighter[0].state==G_THROW&&updates<700){ThrowAdvance(0);updates++;}
  CHECK(updates==(unsigned)ip.count+1);CHECK(game.fighter[0].state==G_IDLE);
  CHECK(game.fighter[1].hp==(damage>=144?0:144-damage));CHECK(game.fighter[1].state!=G_THROWN);
  reset(id,face);start(move);unsigned connected=0;
  for(unsigned t=0;t<600;t++){
   if(game.fighter[0].state==G_SUPER){
    game.fighter[1].x=game.fighter[0].x+(face?-1:1)*((-g.dx+(g.flags?0:10))*25/32);
    if(g.flags==2)game.fighter[0].lift=(-g.dy)*5/7;
    game.fighter[1].lift=g.flags==1?game.fighter[0].lift+g.dy*5/7:0;
   }
   GameStep(0,0);
   if(game.fighter[0].state==G_THROW){connected=1;break;}
  }
  CHECK(connected);
  grabs++;
 }
 printf("PASS: %u mirrored source timelines; %u command throws, whiffs, damage, release, no normal-throw escape, and 16-bit duration\n",sequences,grabs);
 return 0;
}
