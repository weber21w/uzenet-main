#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

void Pool_HideBall(u8 ball_id){ (void)ball_id; }

static void remove_objects(void){
    u8 i;
    for(i=1;i<MAX_BALLS;i++){
        gBall[i].pocketed=BALL_POCKETED;
        gBall[i].active=0;
        gBall[i].drop_t=0;
    }
}

static void place_ball(u8 i, s16 x, s16 y, BallKind kind, u8 number){
    Billiards_InitBall(&gBall[i],x,y,0,0,0,0,0);
    gBall[i].kind=kind;
    gBall[i].id=i;
    gBall[i].number=number;
}

int main(void){
    CpuCandidate candidate;
    s16 bx,by;

    RackStandard();
    gVsCpu=1;
    gM.player=1;
    gM.break_done=1;
    gM.group[0]=GRP_STRIPES;
    gM.group[1]=GRP_SOLIDS;
    remove_objects();
    place_ball(0,40,48,BALL_CUE,0);
    place_ball(1,112,40,BALL_SOLID,1);

    if(!CpuBallLegal(1)){
        fputs("CPU rejected its legal solid\n",stderr);
        return 1;
    }
    place_ball(5,140,40,BALL_EIGHT,8);
    if(CpuBallLegal(5)){
        fputs("CPU selected 8-ball before clearing group\n",stderr);
        return 2;
    }
    CpuPlanShot();
    if(gM.power<CPU_MIN_POWER || gM.power>CPU_MAX_POWER ||
       gM.called_pocket!=POCKET_NONE || gCpuPlan!=CPU_PLAN_DIRECT){
        fputs("CPU direct-pot planner failed\n",stderr);
        return 3;
    }
    CpuEnterThink();
    if(gState!=GS_CPU_THINK || gCpuDelay!=CPU_THINK_FRAMES ||
       gCpuPlan!=CPU_PLAN_DIRECT){
        fputs("CPU think-state setup failed\n",stderr);
        return 4;
    }

    /* Reflection geometry should produce a safe top-cushion contact point for
       this target/pocket pair. */
    if(!CpuBankPoint(CPU_RAIL_TOP,80,40,12,12,&bx,&by) ||
       by!=BALL_RADIUS || bx<22 || bx>27){
        fprintf(stderr,"CPU bank geometry failed: %d,%d\n",bx,by);
        return 5;
    }

#if POOL_CPU_BANK_SHOTS
    remove_objects();
    place_ball(0,42,60,BALL_CUE,0);
    place_ball(1,92,42,BALL_SOLID,1);
    if(!CpuFindBankShot(42,60,&candidate) || candidate.ball!=1 ||
       candidate.pocket==POCKET_NONE || candidate.travel==0){
        fputs("CPU one-cushion bank search failed\n",stderr);
        return 6;
    }
#endif

#if POOL_CPU_COMBO_SHOTS
    /* A legal two-ball combination must identify distinct first and second
       object balls and preserve a real pocket/contact route. */
    remove_objects();
    place_ball(0,96,52,BALL_CUE,0);
    place_ball(1,35,20,BALL_SOLID,1);
    place_ball(3,65,16,BALL_SOLID,2);
    /* Block direct lanes to the rail-mounted wells while leaving a combo. */
    place_ball(8,80,41,BALL_STRIPE,9);
    place_ball(9,146,46,BALL_STRIPE,10);
    place_ball(10,87,74,BALL_STRIPE,11);
    place_ball(5,126,36,BALL_EIGHT,8);
    if(CpuFindDirectShot(96,52,&candidate) ||
       !CpuFindComboShot(96,52,&candidate) || candidate.ball==0xff ||
       candidate.combo==0xff || candidate.ball==candidate.combo ||
       candidate.pocket==POCKET_NONE || candidate.travel==0 ||
       candidate.bx<0 || candidate.by<0){
        fputs("CPU two-ball combination search failed\n",stderr);
        return 10;
    }

    gCpuPlan=CPU_PLAN_SAFETY;
    CpuPlanShot();
    if(gCpuPlan!=CPU_PLAN_COMBO || gCpuTargetBall==0xff ||
       gCpuComboBall==0xff || gM.called_pocket==POCKET_NONE){
        fputs("CPU combination plan integration failed\n",stderr);
        return 11;
    }
#endif

    /* The safety planner must produce an intentional legal-ball contact and
       cushion route rather than the old hard-coded zero-degree shot. */
    remove_objects();
    place_ball(0,36,40,BALL_CUE,0);
    place_ball(1,104,36,BALL_SOLID,1);
    if(!CpuFindSafetyShot(36,40,&candidate) || candidate.ball!=1 ||
       candidate.travel==0 || (candidate.gx==36 && candidate.gy==40)){
        fputs("CPU legal safety fallback failed\n",stderr);
        return 7;
    }

    /* Once the CPU's group is gone, the 8-ball must become legal and acquire
       a valid called pocket. */
    remove_objects();
    place_ball(0,40,48,BALL_CUE,0);
    place_ball(5,140,40,BALL_EIGHT,8);
    CpuPlanShot();
    if(!CpuBallLegal(5) || gM.called_pocket==POCKET_NONE ||
       gM.called_pocket>5){
        fputs("CPU 8-ball call failed\n",stderr);
        return 8;
    }

    /* Ball in hand is placed automatically, then transitions directly into
       visible CPU aiming rather than waiting for human input. */
    RackStandard();
    gVsCpu=1;
    gM.player=1;
    gM.break_done=1;
    gM.group[0]=GRP_STRIPES;
    gM.group[1]=GRP_SOLIDS;
    EnterPlaceCue(PLACE_ANY);
    if(gState!=GS_CPU_THINK || gM.ball_in_hand || gBall[0].pocketed ||
       !PositionAllowedForCue((s16)FX_TO_INT(gBall[0].x),
                             (s16)FX_TO_INT(gBall[0].y),PLACE_ANY)){
        fputs("CPU ball-in-hand placement failed\n",stderr);
        return 9;
    }

    puts("iteration36 CPU combinations, banks, and legal safety planning: PASS");
    return 0;
}
