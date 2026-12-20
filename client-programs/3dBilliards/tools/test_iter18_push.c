#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

static void setup_gap(fix gap, fix side){
    u8 i;
    for(i=0;i<MAX_BALLS;i++){
        Billiards_InitBall(&gBall[i],80,60,0,0,0,0,0);
        gBall[i].id=i;
        gBall[i].kind=BALL_SOLID;
        gBall[i].pocketed=1;
    }
    gM.cue_ball_idx=0;
    gBall[0].kind=BALL_CUE;
    gBall[0].pocketed=0;
    gBall[1].pocketed=0;
    gBall[1].x=gBall[0].x+FX_FROM_INT(BALL_DIAM)+gap;
    gBall[1].y=gBall[0].y+side;
}

int main(void){
    setup_gap(0,0);
    if(!(ClassifyPushShot(0,100,0)&SHOT_EVENT_PUSH)){
        fputs("frozen direct shot was not flagged\n",stderr); return 1;
    }

    setup_gap(FX_ONE>>2,0);
    if(!(ClassifyPushShot(0,100,0)&SHOT_EVENT_PUSH)){
        fputs("quarter-pixel close shot was not flagged\n",stderr); return 2;
    }

    setup_gap(FX_ONE>>1,0);
    if(ClassifyPushShot(0,100,0)&SHOT_EVENT_PUSH){
        fputs("normal-power half-pixel gap incorrectly flagged\n",stderr); return 3;
    }

    setup_gap(FX_ONE>>1,0);
    if(!(ClassifyPushShot(0,50,0)&SHOT_EVENT_PUSH)){
        fputs("soft half-pixel push envelope was not flagged\n",stderr); return 4;
    }

    setup_gap(0,FX_FROM_INT(BALL_DIAM-1));
    if(ClassifyPushShot(0,100,0)&SHOT_EVENT_PUSH){
        fputs("thin cut incorrectly flagged as a push\n",stderr); return 5;
    }

    setup_gap(FX_ONE>>2,0);
    if(ClassifyPushShot(0,100,30)&SHOT_EVENT_PUSH){
        fputs("elevated close shot did not receive relief\n",stderr); return 6;
    }

    setup_gap(0,0);
    if(!(ClassifyPushShot(0,100,30)&SHOT_EVENT_PUSH)){
        fputs("elevated frozen direct shot was not flagged\n",stderr); return 7;
    }

    puts("iteration18 push-shot classifier: PASS");
    return 0;
}
