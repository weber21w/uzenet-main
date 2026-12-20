#include <stdio.h>
#include <string.h>
#include "../uze_billiards.c"
#include "../pool_table.h"

static unsigned failures;
#define CHECK(c,msg) do{if(!(c)){fprintf(stderr,"FAIL: %s (line %d)\n",msg,__LINE__);failures++;}}while(0)
static const BilliardsParams P={
    .dt=(fix)((1L<<16)/22),.g=FX_FROM_INT(420),.mu_slide=0,.mu_roll=0,
    .e_ball=FX_ONE,.e_rail=FX_ONE-(FX_ONE>>4),.magnus_k=0
};
static void ball(Ball *b,int x,int y,int vx,int vy){
    Billiards_InitBall(b,x,y,vx,vy,0,0,0);b->kind=BALL_SOLID;b->id=1;
}
static u8 art(int x,int y){
    unsigned tile=vram[PoolVramIndex(x/8,y/8)]-POOL_TILE_BASE;
    u8 pair=pgm_read_byte(PoolTableTiles+tile*32+(y%8)*4+(x%8)/2);
    return (x&1)?pair>>4:pair&15;
}
int main(void){
    Pocket pockets[6];BuildPocketsWPA(pockets);Pool_DrawTable();
    const int cx[6]={4,188,96,96,4,188},cy[6]={36,36,36,124,124,124};
    for(int p=0;p<6;p++){
        int x=FX_TO_INT(pockets[p].cx)+TABLE_OFF_X,y=FX_TO_INT(pockets[p].cy)+TABLE_OFF_Y;
        CHECK(x==cx[p] && y==cy[p],"physics/drop target is not at the visible well");
        CHECK(art(x,y)==0,"physics pocket centre is painted felt/rail, not black hole");
    }
    /* A ball in the old phantom well must remain on the cloth. */
    Ball b;ball(&b,12,12,-20,-20);Billiards_StepWithPockets(&b,1,&P,0,6);
    CHECK(!b.pocketed,"ball vanished in the interior instead of entering a drawn pocket");
    CHECK(b.vx<0 && b.vy<0,"invisible inboard jaw bounced a ball in open felt");

    const int xs[6]={12,TABLE_W-12,TABLE_W/2,TABLE_W/2,12,TABLE_W-12};
    const int ys[6]={12,12,12,TABLE_H-12,TABLE_H-12,TABLE_H-12};
    const int dx[6]={-1,1,0,0,-1,1},dy[6]={-1,-1,-1,1,1,1};
    for(int speed=12;speed<=300;speed+=(speed==12?48:240))for(int p=0;p<6;p++){
        ball(&b,xs[p],ys[p],dx[p]*speed,dy[p]*speed);
        for(int n=0;n<100 && !b.pocketed;n++)Billiards_StepWithPockets(&b,1,&P,0,6);
        CHECK(b.pocketed==BALL_POCKETED && b.drop_pk==p,"straight shot failed to enter its visible pocket");
        if(b.pocketed==BALL_POCKETED){
            b.drop_t=1;s16 x,y;u8 size;Billiards_GetRenderXYSize(&b,0,6,&x,&y,&size);
            CHECK(art(x+size/2+TABLE_OFF_X,y+size/2+TABLE_OFF_Y)==0,"shrinking ball ends on cloth instead of in black well");
        }
    }
    ball(&b,40,40,40,10);reflect_velocity(&b,FX_ONE,0,P.e_rail,FX_ONE>>4);
    CHECK(b.vx==FX_FROM_INT(40) && b.vy==FX_FROM_INT(10),"departing ball reflected back into a jaw");
    ball(&b,40,40,-40,0);reflect_velocity(&b,FX_ONE,0,P.e_rail,0);
    CHECK(FX_ABS(b.vx-FX_MUL(FX_FROM_INT(40),P.e_rail))<8,"incoming jaw rebound violates restitution");
    Ball pair[2];ball(pair,40,40,300,0);ball(pair+1,50,40,-300,0);
    Billiards_Step(pair,2,&P);
    CHECK(pair[0].x<pair[1].x && pair[0].vx<0 && pair[1].vx>0,"opposing fast balls tunnel through one another at 22 Hz");
    ball(pair,40,40,20,0);ball(pair+1,49,40,0,0);
    pair[1].x-=FX_ONE>>1;
    Billiards_Step(pair,2,&P);
    CHECK(pair[0].vx<FX_FROM_INT(1) && pair[1].vx>FX_FROM_INT(19),"contact impulse delayed until the next displayed update");
    CHECK(FX_ABS(pair[0].vx+pair[1].vx-FX_FROM_INT(20))<32,"head-on contact changed total linear momentum");
    ball(pair,40,40,-20,0);ball(pair+1,47,40,20,0);
    collide_ball_ball(pair,pair+1,&P);
    CHECK(pair[0].vx==-FX_FROM_INT(20) && pair[1].vx==FX_FROM_INT(20),"separating overlapping balls received a second impulse");
    CHECK(pair[1].x-pair[0].x>=FX_FROM_INT(BALL_DIAM)-4,"separating balls retained visible penetration");
    for(int side=0;side<4;side++){
        int x=(side==0)?BALL_RADIUS+1:((side==1)?TABLE_W-BALL_RADIUS-1:TABLE_W/4);
        int y=(side<2)?TABLE_H/2:((side==2)?BALL_RADIUS+1:TABLE_H-BALL_RADIUS-1);
        int vx=side==0?-60:(side==1?60:0),vy=side==2?-60:(side==3?60:0);
        ball(&b,x,y,vx,vy);
        for(int n=0;n<4;n++)Billiards_StepWithPockets(&b,1,&P,0,6);
        CHECK(!b.pocketed,"ordinary cushion hit was mistaken for a pocket opening");
        CHECK(side<2?(b.vx*vx<0):(b.vy*vy<0),"solid cushion failed to return the ball toward the cloth");
    }
    ball(&b,TABLE_W/2+POCKET_MOUTH_HALF+BALL_RADIUS,6,0,-60);
    for(int n=0;n<4;n++)Billiards_StepWithPockets(&b,1,&P,0,6);
    CHECK(!b.pocketed && b.vy>0,"near miss outside the side mouth passed through solid cushion");
    if(failures){fprintf(stderr,"%u pocket/trajectory checks failed\n",failures);return 1;}
    puts("Pocket geometry: rendered wells, six slow/fast approaches, drop endpoints, departing jaws and fast head-on collisions: PASS");
    return 0;
}
