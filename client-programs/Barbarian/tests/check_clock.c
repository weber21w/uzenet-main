#include <assert.h>
#include <stdio.h>
#include "../barbarian_clock.h"

int main(void){
    BarbarianClock clock = {1,0,0};
    unsigned ticks = 0;
    for(unsigned frame=0;frame<36000;frame++){
        uint16_t p1=0,p2=0;
        ticks += BarbarianClockPoll(&clock,&p1,&p2);
        assert(clock.phase < 6);
        /* At most one tick of phase error, including partial seconds. */
        assert(ticks == (1+(frame+1)*5)/6);
        if((frame+1)%60==0) assert(ticks == (frame+1)*5/6);
    }
    /* A one-display-frame tap must survive the skipped simulation frame. */
    clock = (BarbarianClock){0,0,0};
    uint16_t p1=0x10,p2=0x20;
    assert(!BarbarianClockPoll(&clock,&p1,&p2));
    p1=p2=0;
    assert(BarbarianClockPoll(&clock,&p1,&p2));
    assert(p1==0x10 && p2==0x20);
    p1=p2=0;
    assert(BarbarianClockPoll(&clock,&p1,&p2));
    assert(p1==0 && p2==0);
    puts("PASS: 600 nominal display seconds at 50 gameplay ticks/sec; short taps retained");
}
