#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

void Pool_HideBall(u8 ball_id){ (void)ball_id; }

static int expect(int cond, const char* msg, int code){
    if(!cond){ fputs(msg,stderr); fputc('\n',stderr); return code; }
    return 0;
}

int main(void){
    int rc;
    gRaceIndex=1; /* race to 3 */
    gRackWins[0]=gRackWins[1]=0;
    gMatchFlags=0;
    gNextBreaker=1;

    if((rc=expect(RaceToValue()==3,"race index did not select race to 3",1))) return rc;
    FinishRack(0,FOUL_NONE);
    if((rc=expect(gRackWins[0]==1 && gRackWins[1]==0,"first rack score incorrect",2))) return rc;
    if((rc=expect(!(gMatchFlags&MATCH_FLAG_OVER),"match ended after one rack",3))) return rc;
    if((rc=expect(gState==GS_GAME_OVER && gWinner==0,"rack winner state incorrect",4))) return rc;

    StartNextRack();
    if((rc=expect(gM.player==1,"second rack breaker did not alternate to player 2",5))) return rc;
    if((rc=expect(gNextBreaker==0,"next-breaker phase did not advance",6))) return rc;
    if((rc=expect(gRackWins[0]==1 && gRackWins[1]==0,"starting next rack reset score",7))) return rc;

    FinishRack(1,FOUL_NONE);
    StartNextRack();
    if((rc=expect(gM.player==0,"third rack breaker did not alternate to player 1",8))) return rc;
    FinishRack(0,FOUL_NONE);
    if((rc=expect(gRackWins[0]==2 && gRackWins[1]==1,"mid-match score incorrect",9))) return rc;
    StartNextRack();
    FinishRack(0,FOUL_NONE);
    if((rc=expect((gMatchFlags&MATCH_FLAG_OVER)!=0,"race-to-three match did not end",10))) return rc;
    if((rc=expect(gRackWins[0]==3,"winning score was not retained",11))) return rc;

    StartNewMatch();
    if((rc=expect(gRackWins[0]==0 && gRackWins[1]==0,"new match did not reset scores",12))) return rc;
    if((rc=expect(!(gMatchFlags&MATCH_FLAG_OVER),"new match retained match-over flag",13))) return rc;
    if((rc=expect(gM.player==0 && gNextBreaker==1,"new match breaker sequence incorrect",14))) return rc;

    gRaceIndex=0;
    CycleRace(-1);
    if((rc=expect(RaceToValue()==5,"race selector did not wrap backward",15))) return rc;
    CycleRace(1);
    if((rc=expect(RaceToValue()==1,"race selector did not wrap forward",16))) return rc;

    puts("iteration43 race scoring and alternating breakers: PASS");
    return 0;
}
