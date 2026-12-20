#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

int main(void){
    if(!StateCanPause(GS_PLACE_CUE) || !StateCanPause(GS_AIM) ||
       !StateCanPause(GS_ENGLISH) || !StateCanPause(GS_ELEVATION) ||
       !StateCanPause(GS_CALL_POCKET) || !StateCanPause(GS_SHOT_ANIM) ||
       !StateCanPause(GS_PHYSICS)){
        fputs("active gameplay state was not pauseable\n",stderr);
        return 1;
    }
    if(StateCanPause(GS_MENU) || StateCanPause(GS_HELP) ||
       StateCanPause(GS_PAUSED) || StateCanPause(GS_TURN_END) ||
       StateCanPause(GS_BREAK_OPTION) || StateCanPause(GS_GAME_OVER)){
        fputs("non-gameplay state was incorrectly pauseable\n",stderr);
        return 2;
    }
    gM.break_done=0;
    gState=GS_MENU;
    if(!UseStaticRackVisual()){
        fputs("title did not select the static rack visual\n",stderr);
        return 3;
    }
    gState=GS_AIM;
    if(!UseStaticRackVisual()){
        fputs("pre-break aim did not select the static rack visual\n",stderr);
        return 4;
    }
    gState=GS_PHYSICS;
    if(UseStaticRackVisual()){
        fputs("moving break incorrectly retained the static rack\n",stderr);
        return 5;
    }
    gState=GS_PAUSED;
    gResumeState=GS_PHYSICS;
    if(UseStaticRackVisual()){
        fputs("paused moving break incorrectly retained the static rack\n",stderr);
        return 6;
    }
    gState=GS_AIM;
    gM.break_done=1;
    if(UseStaticRackVisual()){
        fputs("post-break aim incorrectly selected the static rack\n",stderr);
        return 7;
    }
    puts("iteration32 game-shell/static-rack states: PASS");
    return 0;
}
