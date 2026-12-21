#include "../fifo_display/game.h"
#include "../fifo_display/super_moves.h"
#include <assert.h>
#include <stdio.h>
static unsigned actor;
static void step(unsigned a,unsigned b){GameStep(actor?b:a,actor?a:b);}
int main(void){
 FILE *file=fopen("build/recovered-combat/super-impact-vectors.txt","r");assert(file);
 unsigned data[20],count=0;
 for(;;){
  unsigned n;for(n=0;n<20;n++)if(fscanf(file,"%u",&data[n])!=1)break;
  if(!n)break;
  assert(n==20);
  SpecialImpact v;unsigned char *bytes=(unsigned char *)&v;
  for(n=0;n<13;n++)bytes[n]=data[n];
  assert(SpecialDamage(v,data[13],data[14],data[15],data[16],data[17],data[18])==data[19]);count++;
 }
 fclose(file);assert(count==9);
 unsigned total=0;
 for(actor=0;actor<2;actor++)for(unsigned kind=0;kind<2;kind++){
  if(!actor&&!kind)continue;
  for(unsigned level=1;level<=3;level++)for(unsigned face=0;face<2;face++)for(unsigned guard=0;guard<2;guard++){
   GameReset();game.super[actor]=144;
   game.fighter[actor].x=face?24:344;game.fighter[actor^1].x=face?0:368;
   unsigned forward=face?G_LEFT:G_RIGHT,direction=!actor&&kind?(face?G_RIGHT:G_LEFT):forward;
   const unsigned buttons[2][3]={{G_B,G_Y,G_L},{G_A,G_X,G_R}};unsigned press=0;
   for(unsigned n=0;n<level;n++)press|=buttons[kind][n];
   for(unsigned q=0;q<2;q++){step(G_DOWN,guard?forward:0);step(G_DOWN|direction,guard?forward:0);step(direction|(q?press:0),guard?forward:0);}
   assert(game.fighter[actor].state==G_SUPER);
   unsigned hits=0,old=game.fighter[actor^1].hp,launch=0;
   for(unsigned n=0;n<300;n++){
    unsigned paused=GameSuperPause();step(0,guard?forward:0);
    if(game.fighter[actor^1].hp<old){
     assert(!paused&&game.hitstop);hits++;old=game.fighter[actor^1].hp;
     if(guard)assert(game.fighter[actor^1].state==G_BLOCK);
    }
    launch|=game.fighter[actor^1].lift>0;
   }
   printf("%u/%u L%u face%u guard%u hits%u damage%u launch%u\n",actor,kind,level,face,guard,hits,G_MAX_HP-old,launch);
   assert(hits&&old<G_MAX_HP);
   if(guard)assert(!launch);
   else{const unsigned expected[3][3]={{4,8,12},{4,6,7},{6,7,8}};assert(hits==expected[actor?kind+1:0][level-1]);}
   total++;
  }
 }
 assert(sizeof(SuperCombat)==31&&sizeof(SuperFrame)==5);
 printf("PASS: %u melee super hit/block cases, all levels and both facings\n",total);
}
