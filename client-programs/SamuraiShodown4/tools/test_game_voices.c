#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
static void step(unsigned c,unsigned input){GameStep(c?0:input,c?input:0);}
int main(void){
    for(unsigned c=0;c<2;c++)for(unsigned move=0;move<3;move++){
        GameReset();game.fighter[c].x=180;game.fighter[c^1].x=300;
        if(move==1){step(c,G_RIGHT);step(c,G_DOWN);step(c,G_DOWN|G_RIGHT|G_B);}
        else {step(c,G_DOWN);step(c,G_DOWN|(move==2?G_LEFT:G_RIGHT));step(c,(move==2?G_LEFT|G_A:G_RIGHT|G_B));}
        assert(game_voice[c]==(move==0?VOICE_FIREBALL:move==1?VOICE_UPPERCUT:VOICE_TATSU));
        step(c,0);assert(game_voice[c]==VOICE_NONE);
    }
    for(unsigned c=0;c<2;c++){
        GameReset();
        for(unsigned hit=0;hit<4;hit++){
            game.fighter[c].x=343;game.fighter[c^1].x=368;
            for(unsigned t=0;t<40&&!game.hitstop;t++)step(c,t?0:G_B);
            assert(game.hitstop);assert(game_voice[c^1]==VOICE_HIT1+hit%3);
            step(c,0);assert(game_voice[c^1]==VOICE_NONE);
            for(unsigned t=0;t<100;t++)step(c,0);
        }
        GameReset();game.fighter[c].x=343;game.fighter[c^1].x=368;
        for(unsigned t=0;t<40&&!game.hitstop;t++)GameStep(c?G_RIGHT:(t?0:G_B),c?(t?0:G_B):G_RIGHT);
        assert(game.hitstop&&game_voice[c^1]==VOICE_NONE);
        GameReset();game.fighter[c].x=343;game.fighter[c^1].x=368;game.fighter[c^1].hp=1;
        for(unsigned t=0;t<40&&game.fighter[c^1].hp;t++)step(c,t?0:G_B);
        assert(game.fighter[c^1].hp==0&&game_voice[c^1]==VOICE_DEFEAT);
    }
    GameReset();assert(game_voice[0]==VOICE_NONE&&game_voice[1]==VOICE_NONE);
    puts("PASS: both fighters' special calls, single emission, damage voice cycling, silent blocking, KO and reset");
}

