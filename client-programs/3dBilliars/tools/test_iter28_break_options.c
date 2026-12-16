#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

void Pool_HideBall(u8 ball_id){ (void)ball_id; }

static u8 eight_index(void){
    u8 i;
    for(i=0;i<MAX_BALLS;i++) if(gBall[i].kind==BALL_EIGHT) return i;
    return 0xff;
}

static void setup_break(void){
    u8 eight=5;
    RackStandard();
    gM.player=0;
    gM.break_done=0;
    gM.turn_hit_any=1;
    gM.turn_pocket_any=1;
    gTurnFlags=TURN_POCKET_EIGHT;
    gTurnShotEvents=0;
    gLastFoul=FOUL_NONE;
    gWinner=0xff;
    _uze_turn_first_hit_kind=BALL_SOLID;
    _uze_turn_rail_after_contact=1;
    _uze_ball_touched_rail_bits=0;
    gBall[eight].pocketed=BALL_POCKETED;
    gBall[eight].active=0;
    gBall[eight].drop_t=0;
    /* Clear the foot spot so the first respot case can verify the exact spot. */
    if(eight!=1){
        gBall[1].pocketed=BALL_POCKETED;
        gBall[1].active=0;
    }
}

int main(void){
    u8 eight;
    s16 foot=FootSpotX();

    setup_break();
    ResolveTurn();
    if(gState!=GS_BREAK_OPTION || gBreakOption!=BREAK_OPTION_EIGHT || gM.player!=0){
        fputs("clean 8-ball break option failed\n",stderr);
        return 1;
    }
    AcceptBreakOption();
    eight=eight_index();
    if(gBall[eight].pocketed || FX_TO_INT(gBall[eight].x)!=foot ||
       FX_TO_INT(gBall[eight].y)!=TABLE_H/2 || gState!=GS_AIM || gM.player!=0){
        fputs("clean 8-ball respot/continue failed\n",stderr);
        return 2;
    }

    setup_break();
    gTurnFlags|=TURN_POCKET_CUE;
    gBall[0].pocketed=BALL_POCKETED;
    ResolveTurn();
    if(gState!=GS_BREAK_OPTION || gBreakOption!=BREAK_OPTION_EIGHT_SCRATCH ||
       gM.player!=1 || gLastFoul!=FOUL_SCRATCH){
        fputs("8-ball plus scratch option failed\n",stderr);
        return 3;
    }
    AcceptBreakOption();
    eight=eight_index();
    if(gBall[eight].pocketed || gState!=GS_PLACE_CUE ||
       gM.place_mode!=PLACE_KITCHEN || gM.player!=1){
        fputs("8-ball scratch accept failed\n",stderr);
        return 4;
    }

    RackStandard();
    gM.break_done=0;
    gM.player=0;
    gM.turn_hit_any=1;
    gM.turn_pocket_any=0;
    gTurnFlags=0;
    gTurnShotEvents=0;
    _uze_ball_touched_rail_bits=0;
    ResolveTurn();
    if(gState!=GS_BREAK_OPTION || gBreakOption!=BREAK_OPTION_ILLEGAL || gM.player!=1){
        fputs("illegal break choice failed\n",stderr);
        return 5;
    }
    AcceptBreakOption();
    if(gState!=GS_AIM || gM.player!=1 || gM.ball_in_hand){
        fputs("illegal break accept-table failed\n",stderr);
        return 6;
    }

    RackStandard();
    gM.player=1;
    RerackForCurrentPlayer();
    if(gM.player!=1 || gState!=GS_PLACE_CUE || gM.place_mode!=PLACE_KITCHEN || gM.break_done){
        fputs("incoming-player rerack failed\n",stderr);
        return 7;
    }

    puts("iteration28 break options and 8-ball respot: PASS");
    return 0;
}
