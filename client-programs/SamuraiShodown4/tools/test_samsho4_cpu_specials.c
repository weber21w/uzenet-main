#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
/* The CPU, against an opponent that never acts, starts special moves of
 * every kind its table holds (any special state counts). Which fighters do so
 * against a passive opponent depends on range; check_samsho4_cpu.py verifies
 * each table move connects and that every fighter uses specials in matches. */
int main(void){
    unsigned total=0;
    for(unsigned identity=0;identity<13;identity++)for(unsigned face=0;face<2;face++){
        game_player=0;game_opponent=identity;GameReset();
        game.fighter[0].x=160;game.fighter[1].x=face?190:130;
        unsigned casts=0,old=G_IDLE;
        for(unsigned tick=0;tick<6000;tick++){
            game.fighter[0].hp=252;
            uint16_t input=Ss4CpuInput();GameStep(0,input);
            unsigned state=game.fighter[1].state;
            unsigned special=state==G_FIREBALL||state==G_UPPERCUT||state==G_TATSU||state==G_AIR_TATSU||state==G_SUPER||state==SS4_G_ART;
            if(special&&old!=state){casts++;total++;}
            old=state;
        }
        printf("%u %u %u\n",identity,face,casts);
    }
    assert(total);return 0;
}
