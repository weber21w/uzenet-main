#include "actor_silly.h"
typedef char SillyCoreAbi[offsetof(Simulation,world_clock)==126 && offsetof(Simulation,world_hash)==127 && sizeof(MmBlackPresentation)==4 &&
    offsetof(Simulation,black)==36 && sizeof(Marble)==13 && offsetof(Marble,previous)==6?1:-1];
uint8_t MmSillyCommit(Simulation *s,const MmBlackControlPlayer players[2],const MmBlackEffects *e){
    if(!s || !players || !e || e->draw!=1 || e->retirement || e->defeat_awards ||
       e->palette_written || e->impact_mask>3 || e->palette!=(e->impact_mask?3:0) ||
       e->sound[0] || e->sound[1] || e->sound[2] || e->sound[3])return 0;
    for(uint8_t seat=0;seat<2;++seat)if(e->impact_mask&(1u<<seat)){
        MmBlackPopupSet(&s->black,seat,26);
        if(seat)s->black.audio|=32768u;else s->black.display|=1u;
        if(players[seat].active){
            uint8_t time=SimTime(s->player+seat)+3;
            SimSetTime(s->player+seat,time<100?time:99);
        }
    }
    return 1;
}
