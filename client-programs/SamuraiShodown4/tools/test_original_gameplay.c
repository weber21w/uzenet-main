#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    /* Initialization, 3/2/2/4 entry ticks, terminal entry, next-dispatch exit.
     * Whiff fixtures keep authored hitstop/cancels out of this timer check. */
    for(unsigned fighter=0;fighter<2;fighter++){
        GameReset();
        for(unsigned tick=1;tick<=13;tick++){
            GameStep(fighter?0:(tick==1?G_B:0),fighter?(tick==1?G_B:0):0);
            Fighter *f=&game.fighter[fighter];
            if(tick<=12){
                assert(f->state==G_PUNCH&&f->age==tick);
                unsigned pose=tick==12?3:tick>=4&&tick<=7?2:1;
                assert(GamePose(fighter)==64+fighter*G_RYU_POSES+pose);
            }else assert(f->state==G_IDLE);
        }
    }
    /* Boundary from original torso: D+3-25 < 17+13, hence D<52.
     * Existing coordinate projection makes display gaps 40/41 straddle it. */
    for(unsigned mirror=0;mirror<2;mirror++)for(unsigned gap=40;gap<=41;gap++){
        GameReset();game.fighter[mirror].x=100;game.fighter[mirror^1].x=100+gap;
        for(unsigned tick=1;tick<=4;tick++){
            GameStep(mirror?0:(tick==1?G_B:0),mirror?(tick==1?G_B:0):0);
            assert(game.fighter[mirror^1].hp==(tick==4&&gap==40?139:G_MAX_HP));
        }
    }
    /* Mirrored left-facing attack has the same strict contact boundary. */
    for(unsigned gap=40;gap<=41;gap++){
        GameReset();game.fighter[0].x=100+gap;game.fighter[1].x=100;
        for(unsigned tick=0;tick<4;tick++)GameStep(tick?0:G_B,0);
        assert(game.fighter[1].hp==(gap==40?139:G_MAX_HP));
    }
    puts("PASS: both original normal entry sequences, terminal exit, active onset and mirrored strict reach boundary");
}
