/* Run the real ESP prediction protocol against the real SFA2 simulation.
 * Reuse endpoint transport helpers; no emulated UDP/Wi-Fi claims here. */
#define main endpoint_unit_main
#include "test_endpoint.c"
#undef main
#include "../fifo_display/game.h"
static uint8_t states[4096],reference_state[512];
static unsigned state_bytes;
void GameRollbackTransfer(uint16_t address,void *data,uint8_t bytes,uint8_t restore){
    unsigned end=(address&511u)+bytes;assert(end<=512);
    if(end>state_bytes)state_bytes=end;
    if(restore)memcpy(data,states+address,bytes);else memcpy(states+address,data,bytes);
}
static uint16_t buttons(unsigned frame,unsigned seat){
    const uint16_t sequence[]={0,G_RIGHT,G_RIGHT|G_B,G_DOWN,G_DOWN|G_RIGHT,
        G_RIGHT|G_Y,0,G_UP|G_A,G_LEFT,G_DOWN|G_L,G_Y,G_R,G_SELECT|G_L,0};
    return sequence[((frame/(seat+1))+(seat*5))%14];
}
static void begin_game(unsigned fighter){
    GameNetworkState(1);game_player=fighter;game_opponent=0;game_mode=1;
    GameReset();game.fighter[0].x=160;game.fighter[1].x=190;game.super[0]=game.super[1]=144;
}
static void game_tick(const uint8_t *p){
    GameTickPair(p[0]|(uint16_t)p[1]<<8,p[2]|(uint16_t)p[3]<<8);
    GameRollbackClearEvents();
}
static unsigned repair_game(unsigned done,unsigned now){
    unsigned first=e.repair_first;assert(e.repair_end==done && done-first<=4);
    GameRollbackState(first,1);
    uint8_t args[]={UE_BURST_REPLAY,4,16};
    request(UE_BURST,args,3,now);
    unsigned count=rx.data[4];
    assert(rx.data[2]==UE_OK && rx.data[3]==(uint8_t)first && count==done-first);
    retry(now+1); /* Same frozen batch, no replay cursor advance. */
    assert(e.repair_cursor==first);
    for(unsigned frame=first;frame<done;frame++){
        GameRollbackState(frame,0);game_tick(rx.data+5+(frame-first)*4);
    }
    uint8_t end=done;request(UE_BURST_ACK,&end,1,now+2);retry(now+3);
    assert(rx.data[2]==UE_OK && !e.repair);return done-first;
}
int main(void){
    unsigned repairs=0,replayed=0,waits=0;
    for(unsigned fighter=0;fighter<18;fighter++){
        if(!FighterEnabled(fighter))continue;
        begin_game(fighter);
        for(unsigned frame=0;frame<600;frame++){
            uint16_t a=buttons(frame,0),b=buttons(frame,1);uint8_t p[4]={a,a>>8,b,b>>8};game_tick(p);
        }
        GameRollbackState(0,0);memcpy(reference_state,states,state_bytes);
        begin_game(fighter);setup(3,1,2);e.window=4;
        unsigned done=0,remote=0,tick;
        for(tick=0;done<600&&tick<6000;tick++){
            unsigned now=30+tick*17;c.history.floor=c.released;
            c.pace.peer[1].seen_at=now;c.pace.peer[1].frame=done;
            if(tick%7==6)while(remote<c.next){
                uint16_t b=buttons(remote,1);uint8_t p[8]={0,0,b,b>>8};assert(ur_merge(&c.history,remote++,2,p));
            }
            uint16_t a=buttons(done,0);uint8_t p[2]={a,a>>8};
            request(UE_EXCHANGE,p,2,now);
            if(rx.data[2]&UE_REPAIR){replayed+=repair_game(done,now);repairs++;}
            else if(rx.data[2]&UE_OK){GameRollbackState(done,0);game_tick(rx.data+3);done++;}
            else {assert(!(rx.data[2]&UE_ERROR));waits++;}
        }
        assert(done==600);
        while(remote<c.next){uint16_t b=buttons(remote,1);uint8_t p[8]={0,0,b,b>>8};assert(ur_merge(&c.history,remote++,2,p));}
        request(UE_SETTLE,0,0,30+tick*17);
        if(rx.data[2]&UE_REPAIR){replayed+=repair_game(done,30+tick*17);repairs++;request(UE_SETTLE,0,0,30+tick*17);}
        assert(rx.data[2]==UE_OK && c.released==done);
        GameRollbackState(0,0);assert(!memcmp(reference_state,states,state_bytes));
    }
    printf("PASS: real SFA2 + ESP, %u repairs, %u replayed ticks, %u waits; all fighters match all-actual state (%u bytes)\n",repairs,replayed,waits,state_bytes);
    return 0;
}
