#include <stdio.h>
#include <stdlib.h>
#include "../shared/online_engine.h"
static unsigned checks;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}checks++;}while(0)
static void init(NGame *g){nInit(g,1);g->phase=1;g->humans=3;g->wood[0]=g->food[0]=1000;}
int main(void){NGame g;uint8_t i,k,s[176],hp;uint16_t w,f;
 init(&g);CHECK(!nOrder(&g,0,R_DOCK,0,6,10));CHECK(!nTrain(&g,0,FISHING_SHIP));
 CHECK(nAddBuilding(&g,0,B_DOCK,38,12)==4);CHECK(!nTrainAt(&g,1,GALLEY,4));CHECK(!nTrainAt(&g,0,GALLEY,0));
 for(k=FISHING_SHIP;k<R_TYPES;k++){
  init(&g);CHECK(nAddBuilding(&g,0,B_DOCK,38,12)==4);CHECK(nTrainAt(&g,0,k,4));
  CHECK(g.wood[0]==1000-rCostWood(k) && g.food[0]==1000-rCostFood(k));
  nSnapshot(&g,s);CHECK(rStateValid(s));for(i=0;i<rTrainTime(k);i++)nStep(&g);
  CHECK(g.b.hp[5]==rHp(k) && g.u[5].type==k);CHECK(g.world[g.u[5].y*128+g.u[5].x]==4);
  CHECK(!nOrder(&g,0,R_MOVE,5,39,12));CHECK(nOrder(&g,0,R_MOVE,5,50,15));
  for(i=0;i<90;i++){nStep(&g);CHECK(nPassType(&g,k,g.u[5].x,g.u[5].y));}
  CHECK(g.u[5].x==50 && g.u[5].y==15);nSnapshot(&g,s);CHECK(rStateValid(s));CHECK(rUnitType(s[47])==k);
 }
 CHECK(!nOrder(&g,0,R_MOVE,0,50,15));CHECK(!nOrder(&g,0,R_CHOP,5,4,9));CHECK(!nOrder(&g,0,R_BUILD,5,6,10));
 /* Fishing is repeatable, water-only and cannot become an attack order. */
 init(&g);CHECK(nAddBuilding(&g,0,B_DOCK,38,12)==4);CHECK(nTrain(&g,0,FISHING_SHIP));for(i=0;i<8;i++)nStep(&g);
 CHECK(!nOrder(&g,0,R_ATTACK,5,8,0));CHECK(!nOrder(&g,0,R_FARM,5,13,11));CHECK(nOrder(&g,0,R_FARM,5,g.u[5].x,g.u[5].y));
 f=g.food[0];for(i=0;i<16;i++)nStep(&g);CHECK(g.food[0]==f+20);CHECK(nOrder(&g,0,R_STOP,5,0,0));for(i=0;i<8;i++)nStep(&g);CHECK(g.food[0]==f+20);
 /* Land cannot spawn from docks. Blocked water exits retain reservations. */
 init(&g);CHECK(nAddBuilding(&g,0,B_DOCK,38,12)==4);CHECK(!nTrainAt(&g,0,ARCHER,4));CHECK(nTrain(&g,0,GALLEY));
 for(i=11;i<=14;i++)g.world[i*128+40]=0;for(i=0;i<20;i++)nStep(&g);CHECK(g.train[0][0][1]==1 && !g.b.hp[5]);
 w=g.wood[0];f=g.food[0];CHECK(nCancel(&g,0,4));CHECK(g.wood[0]==w+90 && g.food[0]==f+30);CHECK(!nCancel(&g,0,4));
 CHECK(nTrain(&g,0,FIRE_SHIP));w=g.wood[0];f=g.food[0];g.b.buildings[4].hp=0;nStep(&g);CHECK(g.wood[0]==w+80 && g.food[0]==f+40);
 /* Typed construction spends at completion and rejects inland footprints. */
 init(&g);g.u[0].x=37;g.u[0].y=12;CHECK(nOrder(&g,0,R_DOCK,0,38,12));for(i=0;i<12;i++)nStep(&g);CHECK(g.wood[0]==900 && rBFromKind(g.b.buildings[4].kind)==B_DOCK);
 /* Dry shoreline on the east/south remains buildable with water north/west. */
 for(k=0;k<2;k++){
  init(&g);memset(g.world,0,16384);g.world[50*128+49]=g.world[51*128+49]=g.world[49*128+50]=g.world[49*128+51]=4;
  g.u[0].x=k?50:52;g.u[0].y=k?52:50;CHECK(nOrder(&g,0,R_DOCK,0,50,50));
  for(i=0;i<12;i++)nStep(&g);CHECK(g.wood[0]==900 && rBFromKind(g.b.buildings[4].kind)==B_DOCK);
  CHECK(nPassType(&g,VILLAGER,g.u[0].x,g.u[0].y));
 }
 /* Both initiative orders: fire ships beat galleys at contact range. */
 for(k=0;k<2;k++){
  init(&g);for(i=0;i<16;i++)g.b.hp[i]=0;g.u[0].type=FIRE_SHIP;g.u[0].x=50;g.u[0].y=15;g.b.hp[0]=rHp(FIRE_SHIP);
  g.u[8].type=GALLEY;g.u[8].x=51;g.u[8].y=15;g.b.hp[8]=rHp(GALLEY);CHECK(nOrder(&g,k,R_ATTACK,k?8:0,k?0:8,0));
  for(i=0;i<20 && g.b.hp[0] && g.b.hp[8];i++)nStep(&g);CHECK(g.b.hp[0] && !g.b.hp[8]);
 }
 /* Galleys can kite from range; cannon shots have minimum range and sight. */
 init(&g);g.u[5].type=CANNON_GALLEY;g.b.hp[5]=rHp(CANNON_GALLEY);g.u[5].x=50;g.u[5].y=15;
 g.b.buildings[3].x=58;g.b.buildings[3].y=15;CHECK(nOrder(&g,0,R_ATTACK,5,131,0));CHECK(cInRange(&g.b,g.u,g.world,5));
 hp=g.b.buildings[3].hp;cStepForTeams(&g.b,g.u,g.world,0,0);CHECK(g.b.buildings[3].hp==hp-22 && g.b.cooldown[5]==6);
 g.u[5].x=56;CHECK(!cInRange(&g.b,g.u,g.world,5));g.u[5].x=50;g.world[15*128+54]=1;CHECK(!cInRange(&g.b,g.u,g.world,5));
 for(k=0;k<R_TYPES;k++)for(i=0;i<6;i++)CHECK(rUnitType(rUnitMeta(k,1,i))==k && ((rUnitMeta(k,1,i)>>4)&7)==i);
 nSnapshot(&g,s);CHECK(rStateValid(s));s[22]=rUnitMeta(12,0,0);CHECK(!rStateValid(s));
 printf("Naval: %u checks; water-only routes/spawns, shoreline docks, fishing, refunds, counters, cannon range/sight and packed type roundtrips: PASS\n",checks);return 0;
}
