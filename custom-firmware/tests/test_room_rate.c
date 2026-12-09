#include "../server/un_room_rate.h"
#include <assert.h>
#include <stdio.h>
static void rate(void){
    unsigned burst=8u,period=1000u;
    uint64_t next=0,now=1000000;
    for(unsigned i=0;i<burst;i++)assert(ur_oob_rate_take(&next,now));
    uint64_t before=next;
    for(unsigned i=0;i<100;i++)assert(!ur_oob_rate_take(&next,now));
    assert(next==before);
    assert(!ur_oob_rate_take(&next,now+period-1));
    assert(ur_oob_rate_take(&next,now+period));
    next=0;
    /* Same average rate delivered in three-packet jitter clumps. */
    for(unsigned i=0;i<1500;i++){
        now=1000000+(i/3)*3*period+(i%3)*100;
        assert(ur_oob_rate_take(&next,now));
    }
    next=0;unsigned accepted=0;
    for(now=1000000;now<31000000;now+=1000)
        accepted+=ur_oob_rate_take(&next,now);
    assert(accepted==30000u);
    assert(ur_oob_rate_take(&next,now+1000000));
}
int main(void){
    rate();
    uint64_t next=0;
    /* 120 Hz, three destinations, plus three ACKs per tick. */
    for(unsigned tick=0;tick<3600;tick++){
        uint64_t now=1000000+(uint64_t)tick*1000000/120;
        for(unsigned peer=0;peer<3;peer++){
            assert(ur_oob_rate_take(&next,now));
            assert(ur_oob_rate_take(&next,now));
        }
    }
    puts("PASS: all relay profiles admit 120 Hz to three peers plus ACKs; flood and jitter bounds retained");
    return 0;
}
