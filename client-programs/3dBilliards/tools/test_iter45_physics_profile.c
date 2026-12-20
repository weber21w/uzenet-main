#include <stdio.h>
#include <string.h>
#include "uze_billiards.h"

void PoolAudio_QueueBallHit(u8 v){(void)v;}
void PoolAudio_QueueRail(u8 v){(void)v;}
void PoolAudio_QueuePocket(void){}

static int fail(const char* msg){
    fprintf(stderr,"FAIL: %s\n",msg);
    return 1;
}

int main(void){
    Ball b[16];
    BilliardsParams P={
        .dt=(fix)((1L<<16)/60),
        .g=FX_FROM_INT(420),
        .mu_slide=(FX_ONE>>2),
        .mu_roll=(FX_ONE>>7),
        .e_ball=FX_ONE-(FX_ONE>>6),
        .e_rail=FX_ONE-(FX_ONE>>4),
        .magnus_k=FX_FROM_INT(2)
    };
    static const s16 xs[4]={32,64,112,144};
    static const s16 ys[2]={32,48};
    u8 i=0,x,y;
    memset(b,0,sizeof(b));
    for(y=0;y<2;y++) for(x=0;x<4;x++,i++){
        Billiards_InitBall(&b[i],xs[x],ys[y],200,0,0,0,0);
        b[i].id=i;
        b[i].kind=(i==0)?BALL_CUE:BALL_SOLID;
    }
    for(;i<16;i++) b[i].pocketed=BALL_POCKETED;

    _uze_expensive_pair_tests=0;
    _uze_pocket_geometry_builds=0;
    Billiards_StepWithPockets(b,16,&P,0,6);
    if(_uze_last_physics_substeps!=2)
        return fail("high-speed profile did not enter two half-steps");
    if(_uze_expensive_pair_tests!=0)
        return fail("distant pairs reached the fixed-point collision solver");
    if(_uze_pocket_geometry_builds!=0)
        return fail("interior balls generated pocket geometry");

    Billiards_InitBall(&b[0],12,12,20,0,0,0,0);
    b[0].id=0; b[0].kind=BALL_CUE;
    for(i=1;i<16;i++) b[i].pocketed=BALL_POCKETED;
    _uze_pocket_geometry_builds=0;
    Billiards_StepWithPockets(b,16,&P,0,6);
    if(_uze_pocket_geometry_builds==0)
        return fail("near-pocket ball skipped all pocket geometry");

    puts("iteration45 physics broad phase and pocket culling: PASS");
    return 0;
}
