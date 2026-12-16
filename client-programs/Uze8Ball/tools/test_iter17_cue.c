#include <stdio.h>
#include <stdlib.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

int main(void){
    Ball cue;
    u8 e;

    Billiards_InitBall(&cue,20,20,0,0,0,0,0);
    e=ApplyShot(&cue,0,120,0,0,30);
    if(e!=0 || cue.vz_q8<=0){
        fprintf(stderr,"legal jump classification failed: events=%u vz=%d\n",e,cue.vz_q8);
        return 1;
    }

    Billiards_InitBall(&cue,20,20,0,0,0,0,0);
    e=ApplyShot(&cue,0,120,0,-60,30);
    if(!(e&SHOT_EVENT_SCOOP) || cue.vz_q8<=0){
        fprintf(stderr,"scoop classification failed: events=%u vz=%d\n",e,cue.vz_q8);
        return 2;
    }

    Billiards_InitBall(&cue,20,20,0,0,0,0,0);
    e=ApplyShot(&cue,0,120,110,0,0);
    if(!(e&SHOT_EVENT_MISCUE)){
        fprintf(stderr,"miscue classification failed: events=%u\n",e);
        return 3;
    }

    Billiards_InitBall(&cue,20,20,0,0,0,0,0);
    e=ApplyShot(&cue,0,50,110,0,0);
    if(e&SHOT_EVENT_MISCUE){
        fprintf(stderr,"low-power edge hit incorrectly miscued: events=%u\n",e);
        return 4;
    }

    puts("iteration17 cue-strike model: PASS");
    return 0;
}
