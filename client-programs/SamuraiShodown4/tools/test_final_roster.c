/* Exercise actual dispatch and SPI-format tables for all five new fighters. */
#define main previous_roster_test_main
#include "test_next_specials.c"
#undef main
static unsigned capture_acquire(void){
 unsigned age=SequenceAge(0),face=game.fighter[0].face;
 int ax=game.fighter[0].x,bx=game.fighter[1].x;
 unsigned ay=game.fighter[0].lift,by=game.fighter[1].lift;
 unsigned found=TryCommandGrab(0);
 if(found){
  printf("ACQUIRE %u %u %u %u %d %u %d %u ",game_player,sequence_move[0],face,age,ax,ay,bx,by);
  for(unsigned n=0;n<sizeof super_combat[0];n++)printf("%02x",((unsigned char*)&super_combat[0])[n]);
  puts("");
 }
 return found;
}
int main(void){
 const unsigned qcf[]={4,6,2},qcb[]={4,5,1},dp[]={2,4,6};
 const unsigned hcf[]={1,5,4,6,2},hcb[]={2,6,4,5,1};
 const unsigned dqcf[]={4,6,2,4,6,2},dqcb[]={4,5,1,4,5,1};
 const unsigned circle[]={2,4,1,8},doublecircle[]={2,4,1,8,2,4,1,8};
 unsigned sequences=0,frames=0,grabs=0,acquisitions=0;
 CHECK(FIGHTER_COUNT==18);
 for(unsigned face=0;face<2;face++)for(unsigned s=0;s<3;s++){
  unsigned p=s==0?G_B:s==1?G_Y:G_L,k=s==0?G_A:s==1?G_X:G_R;
  unsigned ps=G_B|(s?G_Y:0)|(s==2?G_L:0),ks=G_A|(s?G_X:0)|(s==2?G_R:0);
  motion(13,face,qcf,3,k,30+s);motion(13,face,dp,3,k,33+s);motion(13,face,hcb,5,k,36+s);
  motion(13,face,dqcf,6,ks,42+s);motion(13,face,dqcf,6,ps,45+s);
  motion(14,face,hcf,5,p,30+s);motion(14,face,dp,3,p,33+s);motion(14,face,qcb,3,p,36+s);motion(14,face,qcf,3,k,39+s);
  motion(14,face,dqcb,6,ps,42+s);motion(14,face,dqcf,6,ps,45+s);motion(14,face,dqcf,6,ks,48+s);
  motion(15,face,qcf,3,p,30+s);motion(15,face,dp,3,p,36+s);motion(15,face,qcb,3,k,39+s);
  motion(15,face,dqcf,6,ps,42+s);motion(15,face,dqcb,6,ks,45+s);motion(15,face,dqcf,6,ks,48+s);
  motion(16,face,qcf,3,p,30+s);motion(16,face,circle,4,p,33+s);motion(16,face,circle,4,k,36+s);motion(16,face,dp,3,k,39+s);
  motion(16,face,dqcf,6,ps,42+s);motion(16,face,doublecircle,8,ps,45+s);
  motion(17,face,qcf,3,p,30+s);motion(17,face,qcb,3,p,33+s);motion(17,face,qcb,3,k,36+s);motion(17,face,dp,3,k,39+s);
  motion(17,face,dqcf,6,ks,42+s);motion(17,face,dqcb,6,ps,45+s);
 }
 for(unsigned id=13;id<18;id++)for(unsigned face=0;face<2;face++)for(unsigned move=0;move<96;move++){
  reset(id,face);SequenceAction a=SequenceActionAt(0,move);if(a.cost==255)continue;
  start(move);SequenceProfile p=SequenceProfileAt(0,move);CHECK(p.count>0);
  for(unsigned t=0;t<p.count;t++){
   SuperAdvance(0);SuperFrame expected=SequenceFrameAt(0,move,t+1);
   CHECK(SequenceAge(0)==t+1);CHECK(GamePose(0)==selected_fighters[0].pose_base+expected.pose);CHECK(super_frame[0].combat==expected.combat);frames++;
  }
  if(a.level&128){CommandGrab g=CommandGrabAt(0,move);CHECK(g.profile&&g.end>=g.start);InteractionProfile ip;CommandRead(g.profile,&ip,sizeof ip);CHECK(ip.count>0);unsigned damage=0;
   for(unsigned t=0;t<ip.count;t++){ThrowFrame f;CommandRead(ip.frames+t*8,&f,sizeof f);damage+=f.damage;}CHECK(damage>0);grabs++;
   /* Run acquisition and victim playback, not just descriptor reads. */
   reset(id,face);start(move);game.fighter[0].x=160;game.fighter[1].face=!face;
   for(unsigned t=0;t<g.start;t++)SuperAdvance(0);
   int16_t dx=g.dx;if(g.flags&8)CommandRead(g.alternate,&dx,2);
   game.fighter[0].lift=(g.flags&3)?32:0;
   game.fighter[1].lift=(g.flags&3)?32+g.dy*5/7:0;
   game.fighter[1].x=160+(face?-1:1)*((-dx+((g.flags&3)?0:10))*25/32);
   if(g.flags&32){
    unsigned found=0;
    CHECK(!TryCommandGrab(0)); /* A stance alone must never acquire. */
    game.fighter[1].state=G_JUMP;game.normal_move[1]=23;game.fighter[1].age=35;
    for(unsigned t=g.start;t<=g.end&&!found;t++){
     game.fighter[0].age=t;
     for(unsigned age=1;age<35&&!found;age++)for(unsigned lift=10;lift<90&&!found;lift++)for(int x=100;x<220&&!found;x++){
      game.fighter[1].x=x;game.fighter[1].lift=lift;game.fighter[1].air_attack=age;
      game.air[1].height=lift*256*7/5;
      game.fighter[1].face=face;CHECK(!CommandGrabAcquire(0,1));game.fighter[1].face=!face;
      found=CommandGrabAcquire(0,1);
     }
     if(!found)SuperAdvance(0);
    }
    CHECK(found);CHECK(game.hitstop==12);
   }else if(g.flags&4){
    /* Sodom's running throw uses the current original attack/hurt boxes. */
    unsigned found=0;
    while(SequenceAge(0)<=g.end&&!found){
     for(int x=100;x<220&&!found;x++){game.fighter[1].x=x;found=capture_acquire();}
     if(!found)SuperAdvance(0);
    }
    CHECK(found);
   }else CHECK(capture_acquire());
   CHECK(game.fighter[1].state==G_THROWN);
   for(unsigned t=0;t<ip.count&&game.fighter[0].state==G_THROW;t++)ThrowAdvance(0);
   CHECK(game.fighter[1].hp<144);CHECK(game.fighter[1].state!=G_THROWN);acquisitions++;
  }
  sequences++;
 }
 for(unsigned id=13;id<18;id++){
  reset(id,0);game_mode=1;game_opponent=id;FighterSelect();
  SequenceControl(1,G_UP,0,0);CHECK(sequence_move[1]==4);
 }
 for(unsigned face=0;face<2;face++)for(unsigned s=0;s<3;s++)for(unsigned kind=0;kind<4;kind++){
  const unsigned bases[]={33,36,39,72},next[]={75,78,81,84};
  reset(17,face);start(bases[kind]+s);
  for(unsigned t=0;t<150&&!(super_frame[0].flags&16);t++)SuperAdvance(0);
  CHECK(super_frame[0].flags&16);game.fighter[0].lift=super_frame[0].lift;
  unsigned key=kind==2?G_A:G_B;
  SequenceControl(0,key,key,key);CHECK(sequence_move[0]==next[kind]+s);
  if(kind==2){
   unsigned released=0;
   for(unsigned t=0;t<150&&game.fighter[0].state==G_SUPER;t++){
    GameStep(0,0);if(game.projectile[0].active){released=1;CHECK(game.shot_strength[0]>=3);break;}
   }
   CHECK(released);
  }
 }
 printf("PASS: final-roster mirrored motion commands, %u timelines, %u source updates, %u command-grab profiles, %u acquisitions, human P2 jumps\n",sequences,frames,grabs,acquisitions);
 return 0;
}
