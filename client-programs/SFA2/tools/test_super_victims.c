#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
static void input(unsigned slot,unsigned joy){GameStep(slot?0:joy,slot?joy:0);}
static void setup_roll(unsigned identity,unsigned slot,unsigned face){
 game_player=identity;game_opponent=identity;game_campaign=0;game_menu=0;GameReset();
 Fighter *f=&game.fighter[slot];f->state=G_FALL;f->x=160;f->face=face;f->age=1;f->lift=8;
 game.fighter[slot^1].x=face?120:200;
 game.reaction[slot]=ReactionBegin(3000,0,!face,1,7);game.reaction[slot].vy=0;
}
static void recovery_rolls(void){
 unsigned cases=0;
 for(unsigned id=0;id<FIGHTER_COUNT;id++)for(unsigned slot=0;slot<2;slot++)for(unsigned face=0;face<2;face++)for(unsigned strength=0;strength<3;strength++){
  setup_roll(id,slot,face);Fighter *f=&game.fighter[slot];ReactionMotion *r=&game.reaction[slot];
  unsigned back=face?G_RIGHT:G_LEFT,punch=strength==0?G_B:strength==1?G_Y:G_L;
  input(slot,back);input(slot,back|G_DOWN);
  r->height=1;r->vy=-1000;input(slot,G_DOWN|punch);
  assert(r->phase==6&&r->profile==7+strength&&!f->lift);
  unsigned poses=0;int start=f->x;unsigned crossed=0;
  while(f->state==G_FALL){
   if(r->phase==6){assert(GamePose(slot)>0);poses++;}
   input(slot,0);if(face?f->x<game.fighter[slot^1].x:f->x>game.fighter[slot^1].x)crossed=1;
   assert(poses<=34);
  }
  assert(poses==22+6*strength&&f->state==G_IDLE&&crossed);
  assert(face?f->x<start:f->x>start);cases++;
 }
 /* No accidental roll from a held punch or reversed/incomplete directions. */
 for(unsigned mode=0;mode<3;mode++){
  setup_roll(0,0,0);input(0,mode==0?G_B:G_DOWN);input(0,G_LEFT|G_DOWN|(mode==0?G_B:0));
  if(mode==2)for(unsigned t=0;t<20;t++)input(0,0);
  game.reaction[0].height=1;game.reaction[0].vy=-1000;input(0,G_DOWN|(mode==0?G_B:G_Y));
  assert(game.reaction[0].phase!=6);
 }
 /* Buffer a completed command briefly before contact. */
 setup_roll(0,0,0);input(0,G_LEFT);input(0,G_LEFT|G_DOWN);input(0,G_DOWN|G_B);
 for(unsigned t=0;t<3;t++)input(0,0);
 game.reaction[0].height=1;game.reaction[0].vy=-1000;input(0,0);assert(game.reaction[0].phase==6);
 printf("PASS: %u manual recovery rolls, both slots/facings, all punch strengths, cross-through, rejection and landing buffer\n",cases);
 game_player=0;game_opponent=0;GameReset();
}
int main(void){
 recovery_rolls();
 FILE *f=fopen("build/recovered-combat/super-launch-vectors.txt","r");assert(f);
 unsigned launch,reaction,face,count=0;int vx,vy,ay;
 while(fscanf(f,"%u %u %u %d %d %d",&launch,&reaction,&face,&vx,&vy,&ay)==6){
  ReactionMotion r=ReactionBegin(0,launch,face,1,reaction);assert(r.vx==vx&&r.vy==vy);
  ReactionAdvance(&r);assert(r.vy==vy+ay);count++;
 }fclose(f);assert(count==25);
 f=fopen("build/recovered-combat/super-victim-vectors.txt","r");assert(f);
 unsigned phase,steps=0;long h,eh;int evy;
 while(fscanf(f,"%u %u %u %ld %d %d %ld %d",&launch,&reaction,&phase,&h,&vx,&vy,&eh,&evy)==8){
  for(unsigned mirror=0;mirror<2;mirror++){
   ReactionMotion r=ReactionBegin(h,launch,0,1,reaction);r.vx=mirror?-vx:vx;r.vy=vy;r.phase=phase;
   ReactionAdvance(&r);assert(r.height==eh&&r.vy==evy);
  }steps++;
 }fclose(f);assert(steps==675);
 /* Landing roll: 22 displayed updates, 21 movements, terminal exit hold. */
 for(unsigned c=0;c<2;c++)for(unsigned face=0;face<2;face++){
  GameReset();Fighter *b=&game.fighter[c];b->state=G_FALL;b->x=160;
  game.fighter[c^1].x=face?240:80;
  game.reaction[c]=ReactionBegin(0,0,face,0,11);b->age=1;
  unsigned rolled=0;int first=0;
  for(unsigned t=0;t<100&&b->state==G_FALL;t++){
   if(game.reaction[c].phase==6){
    if(!rolled){
     first=b->x;
     /* Isolate the source roll from the separate shared-screen boundary.
      * Grounded-anchor coverage exercises the intentionally clamped case. */
     game.fighter[c^1].x=b->x+(face?40:-40);
    }
    assert(!b->lift&&game.reaction[c].script==20);
    assert(GamePose(c)==64+(c?G_RYU_POSES:0)+ReactionFrameAt(c,20,b->age).pose);rolled++;
   }
   GameStep(0,0);
  }
  assert(rolled==22&&b->state==G_IDLE);
  assert(face?b->x<first:b->x>first);
 }
 printf("PASS: %u original super launches, %u mirrored physics vectors, four complete landing rolls\n",count,steps*2);
}

