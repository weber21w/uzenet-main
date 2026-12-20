#include <stdio.h>
#include <stdlib.h>
#include "../shared/online_engine.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);}checks++;}while(0)
static unsigned checks;
static void invariant(const NGame *g){uint8_t s[176],i,j;nSnapshot(g,s);CHECK(rStateValid(s));for(i=0;i<16;i++)if(g->b.hp[i]){CHECK(nPass(g,g->u[i].x,g->u[i].y));for(j=i+1;j<16;j++)if(g->b.hp[j])CHECK(g->u[i].x!=g->u[j].x || g->u[i].y!=g->u[j].y);}for(i=0;i<14;i++)CHECK(g->b.buildings[i].hp<=g->b.buildings[i].maxhp);}
int main(void){NGame g;uint8_t i,p,old[32],state[176];unsigned turns[2];
    nInit(&g,65535);g.phase=1;g.humans=3;invariant(&g);CHECK(g.b.hp[7]==0);CHECK(g.b.buildings[0].hp==50 && g.b.buildings[3].hp==50);
    CHECK(!nOrder(&g,1,R_MOVE,0,5,10));CHECK(!nOrder(&g,0,R_MOVE,16,0,0));CHECK(!nOrder(&g,0,R_MOVE,0,128,0));CHECK(!nOrder(&g,0,R_ATTACK,1,1,0));CHECK(!nOrder(&g,0,R_BUILD,0,127,127));
    CHECK(nOrder(&g,0,R_CHOP,0,4,9));for(i=0;i<8;i++){nStep(&g);invariant(&g);}CHECK(g.wood[0]==210 && g.world[9*128+4]==2);
    CHECK(nOrder(&g,0,R_BUILD,0,6,10));for(i=0;i<12;i++){nStep(&g);invariant(&g);}CHECK(g.wood[0]==170);CHECK(cBuildingAt(&g.b,6,10)==4);
    CHECK(!nOrder(&g,0,R_MOVE,0,6,10));CHECK(nOrder(&g,1,R_MOVE,8,24,11));for(i=0;i<4;i++)nStep(&g);CHECK(g.u[8].x==24 && g.u[8].y==11);
    /* Each side independently routes its ram across the bridge and wins. */
    for(p=0;p<2;p++){
        nInit(&g,1);g.phase=1;g.humans=3;CHECK(nOrder(&g,p,R_ATTACK,p?12:4,p?128:131,0));
        for(turns[p]=0;turns[p]<200 && g.phase==1;turns[p]++){
            for(i=0;i<16;i++){old[i*2]=g.u[i].x;old[i*2+1]=g.u[i].y;}
            nStep(&g);invariant(&g);for(i=0;i<16;i++)CHECK(cAbs(old[i*2],g.u[i].x)+cAbs(old[i*2+1],g.u[i].y)<=1);
        }
        CHECK(g.phase==2);nSnapshot(&g,state);CHECK(state[3]==p);
    }
    nInit(&g,2);g.phase=1;g.humans=3;
    for(unsigned z=0;z<16384;z++)g.world[z]=0;
    CHECK(nOrder(&g,0,R_MOVE,0,127,127));
    for(unsigned z=0;z<540 && (g.u[0].x!=127 || g.u[0].y!=127);z++){nStep(&g);invariant(&g);}
    CHECK(g.u[0].x==127 && g.u[0].y==127);
    g.world[126*128+127]=1;CHECK(nOrder(&g,0,R_CHOP,0,127,126));
    for(i=0;i<4;i++)nStep(&g);CHECK(g.wood[0]==210 && g.world[126*128+127]==2);
    CHECK(nOrder(&g,0,R_MOVE,0,127,126));nStep(&g);nStep(&g);CHECK(g.u[0].y==126);
    CHECK(nOrder(&g,0,R_BUILD,0,125,126));for(i=0;i<12;i++)nStep(&g);
    CHECK(cBuildingAt(&g.b,125,126)==4 && g.wood[0]==170);CHECK(!nHouse(&g,127,127));
    printf("Online engine: %u checks, bridge routing and siege wins in %u/%u ticks; bounded movement, ownership, economy and state invariants: PASS\n",checks,turns[0],turns[1]);return 0;
}
