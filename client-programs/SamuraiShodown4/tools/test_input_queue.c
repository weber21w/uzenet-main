#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../fifo_display/input_queue.h"
#include "../fifo_display/game.h"
static uint16_t replay(unsigned tick){
    const uint16_t sequence[]={0,G_DOWN,G_DOWN|G_RIGHT,G_RIGHT|G_B,0,
        G_UP|G_RIGHT,0,G_A,0,G_LEFT,0,G_B,0,G_X,0,0};
    return sequence[tick%16];
}
int main(void){
    InputQueue q={0};
    /* A press/release entirely between render snapshots must survive. */
    InputQueuePush(&q,0);InputQueuePush(&q,0x100);InputQueuePush(&q,0);
    assert(InputQueuePop(&q)==0);assert(InputQueuePop(&q)==0x100);
    assert(InputQueuePop(&q)==0);assert(q.head==q.tail);
    /* Repeated index wrap with full queues and 16-bit button combinations. */
    for(unsigned batch=0;batch<1000;batch++){
        for(unsigned i=0;i<8;i++)InputQueuePush(&q,(uint16_t)(batch*8+i));
        assert((uint8_t)(q.head-q.tail)==8);
        for(unsigned i=0;i<8;i++)assert(InputQueuePop(&q)==(uint16_t)(batch*8+i));
    }
    assert(q.peak==8 && q.overruns==0);
    for(unsigned i=0;i<8;i++)InputQueuePush(&q,(uint16_t)i);
    for(unsigned i=0;i<300;i++)InputQueuePush(&q,65535);
    assert(q.overruns==255);
    for(unsigned i=0;i<8;i++)assert(InputQueuePop(&q)==i);
    InputQueuePush(&q,512);assert(InputQueuePop(&q)==512);
    /* Rendering delays of 1..8 ticks must yield the exact same combat state
     * as immediate fixed-tick replay, including CPU RNG and motion history. */
    Game expected[600];
    GameReset();
    for(unsigned tick=0;tick<600;tick++){GameTick(replay(tick));expected[tick]=game;}
    for(unsigned delay=1;delay<=8;delay++){
        InputQueue buffered={0};GameReset();
        for(unsigned tick=0;tick<600;){
            unsigned count=600-tick<delay?600-tick:delay;
            for(unsigned i=0;i<count;i++)InputQueuePush(&buffered,replay(tick+i));
            for(unsigned i=0;i<count;i++){
                GameTick(InputQueuePop(&buffered));
                assert(memcmp(&game,&expected[tick+i],sizeof(Game))==0);
            }
            tick+=count;
        }
        assert(buffered.overruns==0);
    }
    puts("PASS: short pulses, ordered 16-bit samples, index wrap, overflow preserves queued inputs and saturates diagnostics");
    puts("PASS: 600-tick combat replay identical with render delays of 1 through 8 ticks");
}
