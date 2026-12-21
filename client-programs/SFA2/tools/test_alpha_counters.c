#define main previous_main
#include "test_next_specials.c"
#undef main
static void guard(unsigned id,unsigned face,unsigned crouch,unsigned meter){
 reset(id,face);game_mode=1;
 game.fighter[0].state=crouch?G_CROUCH_BLOCK:G_BLOCK;
 game.fighter[0].age=100;game.super[0]=meter;
}
static void input(unsigned face,unsigned button){
 unsigned back=face?G_RIGHT:G_LEFT;
 GameStep(back,0);GameStep(back|G_DOWN,0);GameStep(G_DOWN|button,0);
}
int main(void){
 unsigned updates=0,contacts=0;
 const unsigned buttons[2][3]={{G_B,G_Y,G_L},{G_A,G_X,G_R}};
 for(unsigned id=0;id<FIGHTER_COUNT;id++)for(unsigned face=0;face<2;face++)for(unsigned kind=0;kind<2;kind++){
  for(unsigned strength=0;strength<3;strength++)for(unsigned crouch=0;crouch<2;crouch++){
   guard(id,face,crouch,144);input(face,buttons[kind][strength]);
   CHECK(game.fighter[0].state==G_SUPER&&sequence_move[0]==96+kind);
   CHECK(game.super[0]==96&&!Charged(0));
  }
  for(unsigned meter=0;meter<48;meter+=47){
   guard(id,face,0,meter);input(face,buttons[kind][0]);CHECK(game.fighter[0].state!=G_SUPER&&game.super[0]==meter);
  }
  guard(id,face,0,48);input(face,buttons[kind][0]);CHECK(!game.super[0]);
  SequenceProfile p=SequenceProfileAt(0,96+kind);CHECK(p.count>0&&p.count<256);
  for(unsigned age=1;age<=p.count;age++){
   CHECK(game.fighter[0].state==G_SUPER&&game.fighter[0].age==age);
   SuperFrame f=SequenceFrameAt(0,96+kind,age);
   CHECK(GamePose(0)==selected_fighters[0].pose_base+f.pose);
   CHECK(game.fighter[0].lift==f.lift);updates++;
   if(super_combat[0].impact.impact.contact)contacts++;
   GameStep(0,0);
  }
  CHECK(game.fighter[0].state==G_IDLE&&sequence_move[0]==0&&!game_super_ko);
  /* A completed motion outside blockstun, in air, or in hitstop is rejected. */
  for(unsigned state=0;state<3;state++){
   guard(id,face,0,144);
   if(state==0)game.fighter[0].state=G_IDLE;
   if(state==1)game.fighter[0].lift=20;
   if(state==2)game.hitstop=10;
   input(face,buttons[kind][0]);CHECK(sequence_move[0]<96&&game.super[0]==144);
  }
 }
 /* An actual close-range counter uses the recovered strike/launch path. */
 guard(0,0,0,144);game.fighter[1].x=game.fighter[0].x+32;
 input(0,G_B);
 for(unsigned n=0;n<180;n++)GameStep(0,0);
 CHECK(game.fighter[1].hp<G_MAX_HP);CHECK(!game_super_ko);
 printf("Alpha Counters: 18 fighters, both facings/types, all strengths, standing/crouching guard, meter/air/hitstop gates; %u source frames and %u active-contact frames; real damage passed\n",updates,contacts);
 return 0;
}
