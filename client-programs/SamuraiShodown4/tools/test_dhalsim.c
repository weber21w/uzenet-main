#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %u move %u: %s\n",__LINE__,sequence_move[0],#x);exit(1);}}while(0)
static void reset(unsigned face){game_player=12;game_opponent=0;game_menu=game_campaign=0;GameReset();game.fighter[0].x=face?300:60;game.fighter[1].x=face?60:300;game.fighter[0].face=face;game.super[0]=144;}
static void start(unsigned move){SequenceAction a=SequenceActionAt(0,move);sequence_action[0].level=a.level;sequence_action[0].shot=a.shot;sequence_action[0].contacts=a.contacts;sequence_move[0]=move;State(&game.fighter[0],G_SUPER);}
static void motion(unsigned face,const unsigned *dirs,unsigned n,unsigned buttons,unsigned expected){
 reset(face);unsigned got=255;
 for(unsigned j=0;j<n;j++){unsigned d=dirs[j],b=j==n-1?buttons:0;unsigned input=(d&1?(face?G_RIGHT:G_LEFT):0)|(d&2?(face?G_LEFT:G_RIGHT):0)|(d&4?G_DOWN:0)|b;got=SequenceCommand(0,input,b);}
 CHECK(got==expected);SequenceAction a=SequenceActionAt(0,got);CHECK(a.cost!=255);sequence_action[0].level=a.level;sequence_action[0].shot=a.shot;sequence_action[0].contacts=a.contacts;sequence_move[0]=got;State(&game.fighter[0],G_SUPER);game.super[0]-=a.cost;
 unsigned frames=0,released=0;
 for(unsigned t=0;t<500&&game.fighter[0].state==G_SUPER;t++){GameStep(0,0);frames++;released|=game.projectile[0].active!=0;if(game.fighter[0].state==G_SUPER)CHECK(GamePose(0)==selected_fighters[0].pose_base+SequenceFrameAt(0,got,SequenceAge(0)).pose);}
 CHECK(frames>1&&game.fighter[0].state!=G_SUPER);if(a.shot!=255)CHECK(released);
}
int main(void){
 const int offsets[]={58,-58,125,-116};
 for(unsigned face=0;face<2;face++)for(unsigned kind=0;kind<4;kind++)for(unsigned gap=20;gap<=100;gap+=40){
  reset(face);game.fighter[0].x=180;game.fighter[1].x=180+(face?-(int)gap:(int)gap);start(78+kind);
  int distance=gap+offsets[kind];
  for(unsigned age=1;age<=40;age++){
   SuperAdvance(0);int dx=super_frame[0].dx;game.fighter[0].x+=face?-dx:dx;
   if(age==10)game.fighter[1].x+=face?-20:20; /* The latched destination must not chase. */
   if(age<=24)CHECK(game.fighter[0].x==180);
   if(age>=25&&age<=39)CHECK(game.fighter[0].x==180+(face?-1:1)*((distance*(int)(age-24))>>4));
   CHECK(super_frame[0].lift==0);
  }
  CHECK(game.fighter[0].face==(game.fighter[0].x>game.fighter[1].x));
 }
 /* Real collision passes must not push the stationary opponent during transit. */
 for(unsigned kind=0;kind<4;kind++){
  reset(0);game.fighter[0].x=100;game.fighter[1].x=160;start(78+kind);
  for(unsigned age=1;age<=39;age++){GameStep(0,0);CHECK(game.fighter[1].x==160);}
 }
 const unsigned duration[]={94,72,55,36,53,67,17,32,47};
 for(unsigned shot=0;shot<9;shot++){
  reset(0);game.shot_strength[0]=shot;game.projectile[0].life=254;
  CHECK((SequenceShotWord(0,shot,19)>>8)==duration[shot]);
  ProjectileFrame first=SequenceShotFrame(0,shot);SpecialImpact early=SequenceShotImpact(0,shot);
  game.projectile[0].life=254-(shot<3?3:shot<6?3:6);
  ProjectileFrame later=SequenceShotFrame(0,shot);CHECK(memcmp(&first.box,&later.box,4));
  if(shot<3){game.projectile[0].life=254-(shot==0?63:shot==1?48:39);CHECK(SequenceShotWord(0,shot,17)==(shot==0?256:shot==1?272:324));SpecialImpact late=SequenceShotImpact(0,shot);CHECK(memcmp(&early,&late,13));}
  else{
   game.fighter[0].x=100;game.fighter[1].x=210;start(30+shot);
   for(unsigned t=0;t<100&&!game.projectile[0].active;t++)GameStep(0,0);
   CHECK(game.projectile[0].active);int x=game.projectile[0].x;game.fighter[0].x+=3;GameStep(0,0);CHECK(game.projectile[0].x==x+3);
   State(&game.fighter[0],G_HIT);game.fighter[0].age=30;GameStep(0,0);CHECK(!game.projectile[0].active);
  }
 }
 const unsigned qcf[]={4,6,2},hcb[]={2,6,4,5,1},dqcf[]={4,6,2,4,6,2},dp[]={2,4,6},rdp[]={1,4,5};
 for(unsigned strength=0;strength<3;strength++){
  reset(0);game.fighter[0].x=100;game.fighter[1].x=146;start(33+strength);
  for(unsigned t=0;t<80&&game.fighter[1].hp==144;t++)GameStep(0,0);
  CHECK(game.fighter[1].hp<144&&sequence_move[0]==82+strength);
  game.hitstop=0;
  for(unsigned t=0;t<14;t++){GameStep(0,0);CHECK(game.fighter[0].state==G_SUPER);}
  GameStep(0,0);CHECK(game.fighter[0].state==G_IDLE);
 }
 for(unsigned face=0;face<2;face++)for(unsigned level=0;level<3;level++){
  reset(face);game.fighter[0].x=face?180:100;game.fighter[1].x=face?134:146;start(42+level);
  unsigned hits=0,hp=144;
  for(unsigned t=0;t<600;t++){GameStep(0,0);if(game.fighter[1].hp<hp){hits++;hp=game.fighter[1].hp;}}
  printf("Inferno facing %u level %u: %u hits, %u damage\n",face,level+1,hits,144-hp);CHECK(hits==3+5*level);
 }
 for(unsigned face=0;face<2;face++){
  for(unsigned s=0;s<3;s++){unsigned p=s==0?G_B:s==1?G_Y:G_L,k=s==0?G_A:s==1?G_X:G_R,ps=G_B|(s?G_Y:0)|(s==2?G_L:0),ks=G_A|(s?G_X:0)|(s==2?G_R:0);
   motion(face,qcf,3,p,30+s);motion(face,hcb,5,p,33+s);motion(face,hcb,5,k,36+s);motion(face,dqcf,6,ps,42+s);motion(face,dqcf,6,ks,45+s);
  }
  motion(face,dp,3,G_B|G_Y|G_L,78);motion(face,rdp,3,G_B|G_Y|G_L,79);motion(face,dp,3,G_A|G_X|G_R,80);motion(face,rdp,3,G_A|G_X|G_R,81);
 }
 for(unsigned id=0;id<FIGHTER_COUNT;id++)for(unsigned slot=0;slot<2;slot++)for(unsigned projectile=0;projectile<2;projectile++){
  game_player=slot?id:0;game_opponent=slot?2:(id<3?(id+2)%3:id);game_menu=game_campaign=0;GameReset();unsigned victim=slot?0:1,attacker=victim^1;
  Fighter *b=&game.fighter[victim];b->x=132;b->state=G_RISE;b->age=0;game.fighter[attacker].x=100;game.dizzy_pending=1<<victim;game.juggle_hits[victim]=3;game.combo_hits[victim]=4;game.special_contacts[victim]=5;game.reaction[victim].script=5;game.damage_random=15;
  GameStep(0,0);CHECK(b->state==G_DIZZY&&!game.juggle_hits[victim]&&!game.special_contacts[victim]&&!game.combo_hits[victim]);NormalShape shape;FighterShape(victim,&shape);CHECK(shape.mask&7);
  if(projectile){Projectile *p=&game.projectile[attacker];p->active=1;p->life=255;p->x=b->x+16;p->face=0;game.shot_strength[attacker]=0;GameStep(0,0);}
  else for(unsigned t=0;t<35&&b->hp==G_MAX_HP;t++)GameStep(attacker?0:t?0:G_B,attacker?(t?0:G_B):0);
  CHECK(b->hp<G_MAX_HP&&b->state!=G_DIZZY);
 }
 puts("PASS: 24 latched teleport trajectories, 4 stationary-target transits, 9 projectile phase sets, 6 interrupted flames, 3 connected recoveries, 6 Inferno combos, 38 commands, 52 roster dizzy-hit regressions");
}
