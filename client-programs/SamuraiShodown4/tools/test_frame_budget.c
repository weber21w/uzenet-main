#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../fifo_display/frame_budget.h"
#include "../fifo_display/game.h"

static void reset(void){game_menu=game_campaign=0;GameReset();}
int main(void){
    /* Exhaust every late/on-time sequence for 16 ticks. A second overrun
     * cannot renew a deferral, including when the queue indices wrap. */
    for(unsigned pattern=0;pattern<65536;pattern++){
        uint8_t skipped=0;unsigned run=0;
        for(unsigned tick=0;tick<16;tick++){
            uint8_t late=(pattern>>tick)&1,old=skipped;
            uint8_t defer=FrameBudgetDefer(&skipped,late);
            if(defer)assert(++run<=2);else run=0;
            if(old==2)assert(!defer&&!skipped);
            if(!old&&!late)assert(!defer&&!skipped);
        }
    }
    /* A batch containing any mandatory CPU refresh must refresh the HUD,
     * even when the final tick starts the next two-tick deferral. */
    for(unsigned batch=1;batch<=8;batch++){
        uint8_t skipped=0;unsigned hud_age=0;
        for(unsigned scene=0;scene<100;scene++){
            uint8_t defer_hud=1;
            for(unsigned i=0;i<batch;i++)if(!FrameBudgetDefer(&skipped,batch>1))defer_hud=0;
            if(defer_hud)hud_age+=batch;else hud_age=0;
            assert(hud_age<=2);
        }
    }
    /* GameTick still performs the complete deterministic simulation when
     * AI is deferred: human motion/button edges, attacks, timers and hits. */
    static const uint16_t inputs[]={G_DOWN,G_DOWN|G_RIGHT,G_RIGHT|G_B,0,G_UP,G_LEFT,G_A,0};
    Game expected[8];reset();game.previous[1]=G_RIGHT;
    for(unsigned i=0;i<8;i++){GameStep(inputs[i],G_RIGHT);expected[i]=game;}
    reset();game.previous[1]=G_RIGHT;game_cpu_defer=1;
    for(unsigned i=0;i<8;i++){
        GameTick(inputs[i]);assert(!memcmp(&expected[i],&game,sizeof game));
    }
    /* A decision due on tick 16 must run on 18, not disappear until tick 32. */
    reset();game.tick=16;game_cpu_defer=1;
    GameTick(G_UP);GameTick(0);
    assert(game.tick==18&&game.random==37&&game.fighter[0].state==G_JUMP&&game.fighter[0].age==2);
    game_cpu_defer=0;GameTick(0);
    assert(game.random==(uint8_t)(37*17+43));
    uint8_t random=game.random;GameTick(0);assert(game.random==random);
    /* Deferred cancel checks re-evaluate the live normal's legal window. */
    reset();game.tick=4;game.normal_move[1]=0;
    game.fighter[1].state=G_PUNCH;game.fighter[1].age=3;game.fighter[1].hit_done=1;
    game_cpu_defer=1;GameTick(0);GameTick(0);
    game_cpu_defer=0;GameTick(0);assert(game.fighter[1].state==G_FIREBALL);
    /* Hitstop still ticks down and samples input, while its simulation clock
     * stays frozen. Fresh rounds clear pending decisions and scheduling hints. */
    reset();game.hitstop=2;game_cpu_defer=1;GameTick(G_DOWN);GameTick(G_RIGHT);
    assert(!game.hitstop&&!game.tick&&game.previous[0]==G_RIGHT);
    GameReset();assert(!game_cpu_defer);game.tick=1;GameTick(0);assert(game.random==37);
    puts("PASS: 65,536 lateness patterns, bounded CPU/HUD deferral across 1..8-tick batches");
    puts("PASS: simulation/input equivalence, pending attack/cancel decisions, hitstop and reset");
}
