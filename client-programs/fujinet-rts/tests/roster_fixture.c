/* Deterministic test fixture, compiled only as a local tool, never a server RPC. */
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../shared/online_engine.h"
int main(int argc,char **argv){NGame g;uint8_t s[176],t,k,n;nInit(&g,1);g.phase=1;g.humans=3;
#ifdef _WIN32
_setmode(_fileno(stdout),_O_BINARY);
#endif
/* Fixture funding: test all eight types simultaneously, not game starting money. */
for(t=0;t<2;t++){g.wood[t]=g.food[t]=1000;
 for(k=B_BARRACKS;k<=B_WORKSHOP;k++)if(nAddBuilding(&g,t,k,3+(k-2)*3+t*24,18)==255)return 5;
 if(nAddBuilding(&g,t,B_HOUSE,3+t*24,22)==255)return 6;}
if(argc>1 && argv[1][0]=='q'){
 for(t=0;t<2;t++){
  g.b.buildings[t?9:4].hp=g.b.buildings[t?10:5].hp=0;
  if(nAddBuilding(&g,t,B_DOCK,38,12+t*12)==255 || nAddBuilding(&g,t,B_DOCK,38,18+t*12)==255)return 11;
  if(!nTrain(&g,t,FISHING_SHIP) || !nTrain(&g,t,CANNON_GALLEY))return 12;
 }
 nSnapshot(&g,s);return rStateValid(s) && fwrite(s,1,176,stdout)==176?0:13;
}
if(argc>1 && argv[1][0]=='n'){
 for(t=0;t<2;t++){
  g.b.buildings[t?13:8].hp=0;
  if(nAddBuilding(&g,t,B_DOCK,38,12+t*6)==255)return 9;
  for(k=0;k<8;k++){g.u[t*8+k].type=8+k%4;g.b.hp[t*8+k]=rHp(g.u[t*8+k].type);g.u[t*8+k].x=42+k;g.u[t*8+k].y=12+t*6;}
 }
 nSnapshot(&g,s);return rStateValid(s) && fwrite(s,1,176,stdout)==176?0:10;
}
if(argc>1){for(t=0;t<2;t++){if(!nTrain(&g,t,VILLAGER) || !nTrain(&g,t,SKIRMISHER))return 7;}nSnapshot(&g,s);return rStateValid(s) && fwrite(s,1,176,stdout)==176?0:8;}
for(k=SKIRMISHER;k<=TREBUCHET;k++){
 for(t=0;t<2;t++)if(!nTrain(&g,t,k))return 1;
 for(n=0;n<rTrainTime(k);n++)nStep(&g);
}
nSnapshot(&g,s);if(!rStateValid(s))return 2;
for(t=0;t<16;t++)if(!g.b.hp[t] || g.u[t].type!=t%8)return 3;
return fwrite(s,1,176,stdout)==176?0:4;}
