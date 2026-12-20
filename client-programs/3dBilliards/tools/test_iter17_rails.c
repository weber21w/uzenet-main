#include <stdio.h>
#include <stdlib.h>
#include "uze_billiards.h"

static const BilliardsParams P={
    .dt=(fix)((1L<<16)/60),
    .g=FX_FROM_INT(420),
    .mu_slide=(FX_ONE>>2),
    .mu_roll=(FX_ONE>>7),
    .e_ball=FX_ONE-(FX_ONE>>6),
    .e_rail=FX_ONE-(FX_ONE>>4),
    .magnus_k=FX_FROM_INT(2)
};

static void init_one(Ball *b, int x, int y){
    Billiards_InitBall(b,x,y,0,0,0,0,0);
    b->kind=BALL_CUE; b->id=0; b->number=0; b->active=1;
}

int main(void){
    Ball b[1];
    int frames;

    /* Low airborne ball must hit the cushion, not pass through it. */
    init_one(&b[0],BALL_RADIUS-1,TABLE_H/2);
    b[0].vx=-FX_FROM_INT(60);
    b[0].z_q8=(s16)(2<<8);
    Billiards_Step(b,1,&P);
    if(b[0].pocketed || b[0].vx<=0){
        fprintf(stderr,"low rail collision failed: pocket=%u vx=%ld z=%d\n",
            b[0].pocketed,(long)b[0].vx,b[0].z_q8);
        return 1;
    }

    /* A ball clearly above the cushion must be able to leave the table. */
    init_one(&b[0],BALL_RADIUS,TABLE_H/2);
    b[0].vx=-FX_FROM_INT(120);
    b[0].z_q8=(s16)(12<<8);
    b[0].vz_q8=0;
    for(frames=0;frames<20 && !b[0].pocketed;frames++) Billiards_Step(b,1,&P);
    if(b[0].pocketed!=BALL_OFF_TABLE_EVENT){
        fprintf(stderr,"high rail clearance failed: state=%u x=%ld z=%d frames=%d\n",
            b[0].pocketed,(long)b[0].x,b[0].z_q8,frames);
        return 2;
    }

    /* A very hard grounded cushion impact should acquire upward velocity. */
    init_one(&b[0],BALL_RADIUS,TABLE_H/2);
    b[0].vx=-FX_FROM_INT(180);
    Billiards_Step(b,1,&P);
    if(b[0].vz_q8<=0 || b[0].vx<=0){
        fprintf(stderr,"cushion lift failed: vx=%ld vz=%d\n",(long)b[0].vx,b[0].vz_q8);
        return 3;
    }

    puts("iteration17 rail physics: PASS");
    return 0;
}
