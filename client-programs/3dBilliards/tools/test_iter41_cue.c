#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

int main(void){
    u8 p[7];
    u8 i;
    gM.power=70;
    for(i=0;i<7;i++){
        gShotAnimFrame=i;
        p[i]=CueAnimationPullback();
    }
    if(!(p[0]<p[1] && p[1]<p[2])){
        fputs("cue did not pull back before the strike\n",stderr);
        return 1;
    }
    if(!(p[2]>p[3] && p[3]>=p[4] && p[4]>=p[5] && p[6]==0)){
        fputs("cue did not advance monotonically to contact\n",stderr);
        return 2;
    }
    if(!StateCanPause(GS_SHOT_ANIM)){
        fputs("shot animation is not pause-safe\n",stderr);
        return 3;
    }
    gM.break_done=0;
    gState=GS_SHOT_ANIM;
    if(!UseStaticRackVisual()){
        fputs("pre-break stroke removed the static rack too early\n",stderr);
        return 4;
    }
    gM.break_done=1;
    if(UseStaticRackVisual()){
        fputs("post-break stroke incorrectly selected the static rack\n",stderr);
        return 5;
    }
    puts("iteration41 cue-stick animation: PASS");
    return 0;
}
