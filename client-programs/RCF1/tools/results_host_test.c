#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcp_results.h"
static const uint8_t order[4]={2,0,3,1};
static void advance(RcpResults *r,RcpProgress *p,unsigned frames){
    while(frames--) RcpResultsStep(r,p,order,1);
}
int main(void){
    RcpResults r={0}; RcpProgress p[4]={{0}};
    RcpResultsStart(&r);
    for(unsigned i=0;i<4;i++) p[i].lap=1;
    advance(&r,p,1);
    advance(&r,p,59); p[0].lap=2; advance(&r,p,1);
    assert(r.best[0]==60);
    p[0].lap=1; advance(&r,p,10); p[0].lap=2; advance(&r,p,10);
    assert(r.best[0]==60 && r.start[0]==61);
    p[0].lap=3; advance(&r,p,1); assert(r.best[0]==21);
    p[2].lap=4; advance(&r,p,1); assert(r.place[2]==1);
    p[0].lap=4; advance(&r,p,1); assert(r.place[0]==2 && r.deadline==r.clock+18000);
    uint16_t actual=r.total[0];
    advance(&r,p,18000);
    assert(r.complete && r.estimated==10 && r.total[0]==actual);
    assert(r.place[3]==3 && r.place[1]==4);
    assert(r.total[3]>r.clock && r.total[1]>r.total[3]);
    assert(r.points[2]==10 && r.points[0]==6 && r.points[3]==4 && r.points[1]==2);
    RcpResultsFinish(&r,order); assert(r.points[2]==10);
    uint16_t estimate=r.total[3];
    RcpResultsStart(&r); assert(r.points[2]==10 && !r.complete && !r.estimated);
    memset(p,0,sizeof(p)); r.clock=1000;
    RcpResultsFinish(&r,order);
    assert(r.estimated==15 && r.points[2]==20 && r.total[3]!=estimate);
    RcpResultsStart(&r); r.clock=65535; r.points[2]=65530;
    RcpResultsFinish(&r,order);
    assert(r.total[2]==65535 && r.points[2]==65535 && r.place[1]==4);
    puts("PASS real C results: laps, reverse crossings, timeout estimates, all placements, scoring, carry and saturation");
}
