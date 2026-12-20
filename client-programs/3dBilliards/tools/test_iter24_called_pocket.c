#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

void Pool_HideBall(u8 ball_id){ (void)ball_id; }

static void setup_eight_shot(u8 called, u8 actual){
    u8 i;
    for(i=0;i<MAX_BALLS;i++){
        Billiards_InitBall(&gBall[i],80,60,0,0,0,0,0);
        gBall[i].id=i;
        gBall[i].kind=BALL_SOLID;
        gBall[i].pocketed=1;
        gBall[i].drop_t=0;
    }
    gBall[0].kind=BALL_CUE;
    gBall[0].pocketed=0;
    gBall[1].kind=BALL_EIGHT;
    gBall[1].number=8;
    gBall[1].pocketed=1;
    gBall[1].drop_pk=actual;

    gM.player=0;
    gM.group[0]=GRP_SOLIDS;
    gM.group[1]=GRP_STRIPES;
    gM.break_done=1;
    gM.called_pocket=called;
    gM.turn_hit_any=1;
    gM.turn_pocket_any=1;
    gTurnFlags=TURN_POCKET_EIGHT;
    gTurnShotEvents=0;
    gLastFoul=FOUL_NONE;
    gWinner=0xff;
    _uze_turn_first_hit_kind=BALL_EIGHT;
    _uze_turn_rail_after_contact=1;
}

int main(void){
    u8 p=0;
    u8 i;
    const u8 expected[6]={0,2,1,5,3,4};

    for(i=0;i<6;i++){
        if(p!=expected[i]){
            fputs("clockwise pocket order failed\n",stderr);
            return 1;
        }
        p=NextCalledPocket(p);
    }
    if(p!=0 || PrevCalledPocket(0)!=4){
        fputs("pocket cycle did not wrap\n",stderr);
        return 2;
    }

    setup_eight_shot(2,2);
    ResolveTurn();
    if(gState!=GS_GAME_OVER || gWinner!=0 || gLastFoul!=FOUL_NONE){
        fputs("correct called 8-ball pocket did not win\n",stderr);
        return 3;
    }

    setup_eight_shot(2,1);
    ResolveTurn();
    if(gState!=GS_GAME_OVER || gWinner!=1 || gLastFoul!=FOUL_EIGHT_WRONG_POCKET){
        fputs("wrong 8-ball pocket did not lose\n",stderr);
        return 4;
    }

    setup_eight_shot(POCKET_NONE,1);
    ResolveTurn();
    if(gState!=GS_GAME_OVER || gWinner!=1 || gLastFoul!=FOUL_EIGHT_WRONG_POCKET){
        fputs("uncalled 8-ball did not lose\n",stderr);
        return 5;
    }

    /* The first-hit rule depends on the balls present before the shot. The
     * newly pocketed last solid is no longer counted after physics settles. */
    setup_eight_shot(POCKET_NONE,0);
    gBall[1].pocketed=0;
    gTurnFlags=TURN_POCKET_SOLID;
    _uze_turn_first_hit_kind=BALL_SOLID;
    ResolveTurn();
    if(gM.player!=0 || gState!=GS_CALL_POCKET || gLastFoul!=FOUL_NONE){
        fputs("legal last-group pot did not retain turn and enter 8-ball call\n",stderr);
        return 6;
    }

    setup_eight_shot(POCKET_NONE,0);
    gBall[1].pocketed=0;
    gTurnFlags=TURN_POCKET_SOLID;
    _uze_turn_first_hit_kind=BALL_EIGHT;
    ResolveTurn();
    if(gM.player!=1 || gState!=GS_PLACE_CUE || gLastFoul!=FOUL_WRONG_FIRST){
        fputs("8-ball-first shot that clears the group did not foul\n",stderr);
        return 7;
    }

    setup_eight_shot(2,2);
    gTurnFlags=TURN_POCKET_SOLID|TURN_POCKET_EIGHT;
    _uze_turn_first_hit_kind=BALL_SOLID;
    ResolveTurn();
    if(gState!=GS_GAME_OVER || gWinner!=1 || gLastFoul!=FOUL_EIGHT_EARLY){
        fputs("last group ball plus 8-ball in one shot was not an early loss\n",stderr);
        return 8;
    }

    puts("iteration24 called-pocket rules: PASS");
    return 0;
}
