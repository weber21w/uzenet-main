/* Real fighting simulation, with predicted inputs corrected by snapshot replay. */
#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char snapshots[4096];
static unsigned high;
void GameRollbackTransfer(uint16_t address,void *data,uint8_t bytes,uint8_t restore){
    assert((address&511)+bytes<=512);
    if((unsigned)(address&511)+bytes>high)high=(unsigned)(address&511)+bytes;
    if(restore)memcpy(data,snapshots+address,bytes);
    else memcpy(snapshots+address,data,bytes);
}
static uint16_t pad(unsigned tick,unsigned seat){
    static const uint16_t moves[]={0,G_RIGHT,G_DOWN,G_DOWN|G_RIGHT,G_RIGHT|G_B,
        0,G_UP|G_A,G_LEFT,0,G_B,G_Y,G_L,G_A,G_X,G_R,G_DOWN|G_L,0};
    return moves[(tick/(seat+1)+seat*7)%(sizeof moves/sizeof *moves)];
}
int main(void){
    unsigned repairs=0;
    for(unsigned fighter=0;fighter<18;fighter++){
        if(!FighterEnabled(fighter))continue;
        GameNetworkState(1);game_player=fighter;game_opponent=0;game_mode=1;
        GameReset();game.fighter[0].x=160;game.fighter[1].x=190;
        game.super[0]=game.super[1]=144;
        for(unsigned tick=0;tick<600;tick+=4){
            GameRollbackState(0,0);
            for(unsigned n=0;n<4;n++)GameTickPair(pad(tick+n,0),pad(tick+n,1));
            GameRollbackState(1,0);
            GameRollbackState(0,1);
            for(unsigned n=0;n<4;n++)GameTickPair(pad(tick+n,0),pad(tick,1));
            GameRollbackState(0,1);
            for(unsigned n=0;n<4;n++)GameTickPair(pad(tick+n,0),pad(tick+n,1));
            GameRollbackState(2,0);
            assert(!memcmp(snapshots+512,snapshots+1024,high));repairs++;
        }
    }
    printf("PASS: %u four-tick real-game rollback repairs, %u snapshot bytes\n",repairs,high);
}
