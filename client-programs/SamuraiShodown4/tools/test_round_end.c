#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    for(unsigned c=0;c<2;c++){
        GameReset();game.fighter[c].x=343;game.fighter[c^1].x=368;
        game.fighter[c].wins=1;game.fighter[c^1].hp=1;
        for(unsigned t=0;t<40&&game.fighter[c^1].hp;t++)GameStep(c?0:(t?0:G_B),c?(t?0:G_B):0);
        assert(game.match_over==c+1&&game.round_delay==120);
        assert(game_display_wins[c]==0); /* Fixture injected the first win directly. */
        uint16_t tick=game.tick,pose=GamePose(c^1);unsigned moved=0,changed=0;
        game.hitstop=0;
        for(unsigned t=0;t<64;t++){
            GameStep(G_UP|G_B,G_UP|G_B);
            assert(game.tick==tick+(t+1)/3);
            moved|=game.fighter[c^1].lift>0;changed|=GamePose(c^1)!=pose;
            assert(game.fighter[c].wins==2&&game.fighter[c^1].hp==0);
            assert(game_display_wins[c]==0);
        }
        assert(moved);
        for(unsigned t=0;t<480;t++){GameStep(G_UP|G_B,G_UP|G_B);changed|=GamePose(c^1)!=pose;}
        assert(changed);
        assert(game_display_wins[c]==2);
        assert(game.fighter[c^1].state==G_KO&&!game.fighter[c^1].lift&&game.reaction[c^1].phase==5);
        assert(game.fighter[c].state==G_IDLE&&!game.fighter[c].lift&&game.fighter[c].wins==2);
        pose=GamePose(c);changed=0;
        for(unsigned t=0;t<60;t++){GameStep(0,0);changed|=GamePose(c)!=pose;}
        if(!c)assert(changed); /* Ryu loops; Ken holds his raised fist. */
        GameStep(G_START,0);assert(!game.match_over&&game.fighter[c^1].hp==G_MAX_HP);
        assert(!game_display_wins[0]&&!game_display_wins[1]);
    }
    puts("PASS: mirrored KO flight/bounce/rest, one-third-speed updates, winner recovery/idle, input lock, single award, match restart");
}
