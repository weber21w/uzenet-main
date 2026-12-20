#include <stdio.h>
#include <stdlib.h>
#include "../shared/online_engine.h"
static unsigned checks;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}checks++;}while(0)
static void arena(NGame *g,uint8_t a,uint8_t d,uint8_t distance){
 uint8_t i;nInit(g,1);g->phase=1;g->humans=3;memset(g->world,0,16384);
 for(i=0;i<16;i++){g->b.hp[i]=0;cStop(&g->b,g->u,i);}
 g->u[0].x=50;g->u[0].y=50;g->u[0].type=a;g->u[0].team=0;g->b.hp[0]=rHp(a);
 g->u[8].x=50+distance;g->u[8].y=50;g->u[8].type=d;g->u[8].team=1;g->b.hp[8]=rHp(d);
}
int main(void){NGame g;uint8_t i,hp,s[176];
 CHECK(rDamage(SKIRMISHER,ARCHER,0)>rDamage(SKIRMISHER,PIKEMAN,0));
 CHECK(rDamage(PIKEMAN,SCOUT,0)>rDamage(PIKEMAN,ARCHER,0));CHECK(rDamage(PIKEMAN,KNIGHT,0)>rDamage(PIKEMAN,ARCHER,0));
 CHECK(rDamage(ARCHER,KNIGHT,0)<rDamage(ARCHER,SCOUT,0));CHECK(rDamage(ARCHER,RAM,0)==1);
 CHECK(rCostWood(SKIRMISHER)+rCostFood(SKIRMISHER)<rCostWood(KNIGHT)+rCostFood(KNIGHT));
 CHECK(rMoveTime(SCOUT)<rMoveTime(PIKEMAN));CHECK(rMoveTime(KNIGHT)<rMoveTime(ARCHER));
 /* Both initiative orders: counters must be real outcomes, not menu labels. */
 for(i=0;i<2;i++){
  arena(&g,SKIRMISHER,ARCHER,3);CHECK(cAttack(&g.b,g.u,i?8:0,i?0:8));
  for(unsigned n=0;n<30 && g.b.hp[0] && g.b.hp[8];n++)cStepForTeams(&g.b,g.u,g.world,0,0);
  CHECK(g.b.hp[0]>0 && !g.b.hp[8]);
  arena(&g,PIKEMAN,KNIGHT,1);CHECK(cAttack(&g.b,g.u,i?8:0,i?0:8));
  for(unsigned n=0;n<30 && g.b.hp[0] && g.b.hp[8];n++)cStepForTeams(&g.b,g.u,g.world,0,0);
  CHECK(g.b.hp[0]>0 && !g.b.hp[8]);
  arena(&g,KNIGHT,ARCHER,1);CHECK(cAttack(&g.b,g.u,i?8:0,i?0:8));
  for(unsigned n=0;n<30 && g.b.hp[0] && g.b.hp[8];n++)cStepForTeams(&g.b,g.u,g.world,0,0);
  CHECK(g.b.hp[0]>0 && !g.b.hp[8]);
 }
 arena(&g,TREBUCHET,KNIGHT,3);CHECK(cAttack(&g.b,g.u,0,8));CHECK(!cInRange(&g.b,g.u,g.world,0));hp=g.b.hp[8];cStepForTeams(&g.b,g.u,g.world,0,0);CHECK(g.b.hp[8]==hp);
 g.u[8].x=59;CHECK(cInRange(&g.b,g.u,g.world,0));g.world[50*128+55]=1;CHECK(cInRange(&g.b,g.u,g.world,0));g.u[8].x=60;CHECK(!cInRange(&g.b,g.u,g.world,0));
 arena(&g,TREBUCHET,ARCHER,9);g.b.buildings[3].x=59;g.b.buildings[3].y=50;CHECK(cAttack(&g.b,g.u,0,131));cStepForTeams(&g.b,g.u,g.world,0,0);CHECK(g.b.buildings[3].hp==30 && g.b.cooldown[0]==6);
 arena(&g,SKIRMISHER,ARCHER,3);g.world[50*128+51]=1;CHECK(cAttack(&g.b,g.u,0,8));CHECK(!cInRange(&g.b,g.u,g.world,0));
 /* Construction uses typed jobs and charges only after successful completion. */
 nInit(&g,3);g.phase=1;g.humans=3;CHECK(!nOrder(&g,0,R_TRAIN,SKIRMISHER,255,0));
 CHECK(nOrder(&g,0,R_RANGE,0,6,10));CHECK(g.wood[0]==200);for(i=0;i<12;i++)nStep(&g);
 CHECK(rBFromKind(g.b.buildings[4].kind)==B_RANGE && g.b.buildings[4].hp==40 && g.wood[0]==120);
 CHECK(!nOrder(&g,0,R_TRAIN,SKIRMISHER,0,0));CHECK(!nOrder(&g,1,R_TRAIN,SKIRMISHER,4,0));
 CHECK(nOrder(&g,0,R_TRAIN,SKIRMISHER,4,0));CHECK(g.wood[0]==85 && g.food[0]==85);CHECK(!nOrder(&g,0,R_TRAIN,ARCHER,4,0));
 for(i=0;i<6;i++)nStep(&g);CHECK(g.b.hp[5]==rHp(SKIRMISHER) && g.u[5].type==SKIRMISHER && g.train[0][0][0]==255);
 CHECK(!nOrder(&g,1,R_STOP,5,0,0));
 /* Two separate factories reserve different slots and train concurrently. */
 nInit(&g,4);g.phase=1;g.humans=3;g.wood[0]=g.food[0]=500;
 CHECK(nAddBuilding(&g,0,B_RANGE,6,10)==4);CHECK(nAddBuilding(&g,0,B_STABLE,10,15)==5);CHECK(nAddBuilding(&g,0,B_HOUSE,13,15)==6);
 CHECK(nTrainAt(&g,0,SKIRMISHER,4));CHECK(nTrainAt(&g,0,SCOUT,5));CHECK(nReserved(&g,0)==2);
 CHECK((g.train[0][0][3]&15)!=(g.train[0][1][3]&15));nSnapshot(&g,s);CHECK(rStateValid(s));
 for(i=0;i<6;i++)nStep(&g);CHECK(g.b.hp[5] && g.b.hp[6] && g.u[5].type==SKIRMISHER && g.u[6].type==SCOUT);
 {uint16_t w=g.wood[0],f=g.food[0];CHECK(nTrainAt(&g,0,KNIGHT,5));CHECK(nOrder(&g,0,R_CANCEL,5,0,0));CHECK(g.wood[0]==w && g.food[0]==f);CHECK(!nOrder(&g,0,R_CANCEL,5,0,0));}
 /* Loss of a producer refunds its unfinished unit. Other lanes keep running. */
 g.b.hp[5]=g.b.hp[6]=0;CHECK(nTrainAt(&g,0,SKIRMISHER,4));CHECK(nTrainAt(&g,0,SCOUT,5));
 {uint16_t w=g.wood[0],f=g.food[0];g.b.buildings[4].hp=0;nStep(&g);CHECK(g.wood[0]==w+35 && g.food[0]==f+15 && g.train[0][0][0]==255 && g.train[0][1][0]==SCOUT);}
 nSnapshot(&g,s);CHECK(rStateValid(s));s[22]=132;CHECK(!rStateValid(s));nSnapshot(&g,s);s[108+5*4+2]=B_RANGE;CHECK(!rStateValid(s));
 /* A completed queue waits if every exit is blocked. */
 nInit(&g,5);g.phase=1;g.humans=3;CHECK(nAddBuilding(&g,0,B_RANGE,8,15)==4);CHECK(nTrain(&g,0,SKIRMISHER));for(unsigned z=0;z<16384;z++)g.world[z]=1;
 for(i=0;i<20;i++)nStep(&g);CHECK(g.train[0][0][1]==1 && !g.b.hp[5]);g.world[14*128+7]=0;nStep(&g);CHECK(g.b.hp[5] && g.u[5].x==7 && g.u[5].y==14);
 /* Reservations count towards housing; Stop interrupts repeat food gathering. */
 nInit(&g,6);g.phase=1;g.humans=3;CHECK(nAddBuilding(&g,0,B_RANGE,6,10)==4);CHECK(nTrain(&g,0,SKIRMISHER));CHECK(nTrain(&g,0,VILLAGER));CHECK(!nTrain(&g,0,ARCHER));
 nInit(&g,9);g.phase=1;g.humans=3;for(i=0;i<5;i++)CHECK(nAddBuilding(&g,0,B_HOUSE,3+i*3,18)==4+i);
 CHECK(nBuildingSlot(&g,0)==255 && nBuildingSlot(&g,1)==9);CHECK(nAddBuilding(&g,1,B_HOUSE,25,18)==9);
 nSnapshot(&g,s);CHECK(rStateValid(s));s[108+9*4+2]=B_HOUSE;CHECK(!rStateValid(s));
 g.b.buildings[1].hp=0;CHECK(nAddBuilding(&g,0,B_HOUSE,22,18)==1);CHECK(nBuildingSlot(&g,0)==255);
 nInit(&g,7);g.phase=1;g.humans=3;g.u[0].x=13;g.u[0].y=10;CHECK(nOrder(&g,0,R_FARM,0,13,11));for(i=0;i<16;i++)nStep(&g);CHECK(g.food[0]==120);CHECK(nOrder(&g,0,R_STOP,0,0,0));for(i=0;i<8;i++)nStep(&g);CHECK(g.food[0]==120);
 nInit(&g,8);g.phase=1;g.humans=1;g.bots=2;for(unsigned n=0;n<80;n++)nStep(&g);CHECK(nPopulation(&g,1)>5);CHECK(nProducer(&g,1,SKIRMISHER,0)!=255);
 printf("Roster: %u checks; both-initiative counter duels, armor, minimum range, indirect siege, prices, queues, blocked spawn, farming and packed validation: PASS\n",checks);return 0;
}
