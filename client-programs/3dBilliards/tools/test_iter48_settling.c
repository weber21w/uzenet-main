#include <assert.h>
#include <stdio.h>
#include "uze_billiards.h"

static const BilliardsParams params={
    .dt=(fix)(65536L/60),.g=FX_FROM_INT(420),
    .mu_slide=FX_ONE>>2,.mu_roll=FX_ONE>>7,
    .e_ball=FX_ONE-(FX_ONE>>6),.e_rail=FX_ONE-(FX_ONE>>4),
    .magnus_k=FX_FROM_INT(2)
};

static Ball ball(fix vx,fix vy,fix wx,fix wy,fix wz){
    Ball b;
    Billiards_InitBall(&b,60,40,0,0,0,0,0);
    b.kind=BALL_CUE;b.id=0;b.number=0;b.active=1;
    b.vx=vx;b.vy=vy;b.wx=wx;b.wy=wy;b.wz=wz;
    return b;
}

static int settle(Ball *b,int limit){
    for(int frame=1;frame<=limit;frame++){
        Billiards_Step(b,1,&params);
        if(!b->active)return frame;
    }
    return 0;
}

int main(void){
    Ball b=ball(FX_ONE/2,0,0,0,0);
    Billiards_Step(&b,1,&params);
    assert(b.vx>=0 && b.vx<FX_ONE/2);
    assert(FX_ABS(b.vx+FX_FROM_INT(BALL_RADIUS)*b.wy/FX_ONE)<FX_ONE/64);
    assert(settle(&b,120));

    b=ball(FX_ONE/100,0,0,-FX_ONE/(100*BALL_RADIUS),0);
    Billiards_Step(&b,1,&params);
    assert(!b.active && b.vx==0 && b.wy==0);

    b=ball(FX_ONE,0,0,-FX_ONE/BALL_RADIUS,0);
    Billiards_Step(&b,1,&params);
    assert(b.vx>=0 && b.vx<FX_ONE);
    assert(FX_ABS(b.vx+FX_FROM_INT(BALL_RADIUS)*b.wy/FX_ONE)<FX_ONE/64);
    assert(settle(&b,120));

    b=ball(FX_FROM_INT(30),FX_FROM_INT(11),0,0,FX_ONE);
    assert(settle(&b,1800));
    assert(!b.vx && !b.vy && !b.wx && !b.wy && !b.wz);

    b=ball(0,0,0,0,FX_ONE);
    assert(settle(&b,180));
    puts("iteration48 friction cannot reverse slip/rolling speed; moving and spinning balls settle: PASS");
    return 0;
}
