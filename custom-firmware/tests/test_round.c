#include "un_round.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t setup[16]={0,3,0,0,2,0x39,0x7e,0x7d,1};
static void start(UrRound *r) {
    urr_init(r);
    assert(urr_loaded(r,1,1,setup)==URR_REJECT);
    assert(urr_describe(r,1,1,setup)==URR_ACCEPT);
    assert(urr_loaded(r,1,1,setup)==URR_TRANSITION);
}
int main(void) {
    UrRound r,before;uint8_t wrong[16];memcpy(wrong,setup,16);wrong[5]^=1;
    start(&r);
    assert(urr_bound(&r,7)==URR_ACCEPT && r.active==1);
    assert(urr_finish(&r,2,1,100)==URR_REJECT); /* pending cannot vote */
    assert(urr_finish(&r,1,1,100)==URR_TRANSITION);
    assert(r.active==7 && r.epoch==2 && r.base==164 && r.phase==URR_SETUP);
    assert(urr_bound(&r,15)==URR_ACCEPT && r.active==7); /* missed this cutoff */
    before=r;assert(urr_finish(&r,1,1,100)==URR_RETRY && !memcmp(&r,&before,sizeof r));
    assert(urr_finish(&r,1,1,101)==URR_REJECT && !memcmp(&r,&before,sizeof r));
    assert(urr_finish(&r,1,3,100)==URR_REJECT && !memcmp(&r,&before,sizeof r));
    assert(urr_bound(&r,31)==URR_REJECT && !memcmp(&r,&before,sizeof r));
    assert(urr_loaded(&r,1,1,setup)==URR_REJECT);
    assert(urr_describe(&r,2,2,setup)==URR_REJECT);
    assert(urr_describe(&r,1,2,setup)==URR_ACCEPT);
    assert(urr_describe(&r,1,2,wrong)==URR_REJECT);
    assert(urr_loaded(&r,2,2,wrong)==URR_REJECT); /* scores are included */
    assert(urr_loaded(&r,8,2,setup)==URR_REJECT);
    assert(urr_loaded(&r,1,2,setup)==URR_ACCEPT);
    assert(urr_loaded(&r,2,2,setup)==URR_ACCEPT && r.phase==URR_SETUP);
    assert(urr_loaded(&r,4,2,setup)==URR_TRANSITION);
    assert(urr_finish(&r,1,1,100)==URR_RETRY);
    assert(urr_finish(&r,4,2,200)==URR_ACCEPT);
    assert(urr_finish(&r,1,2,200)==URR_ACCEPT);
    assert(urr_finish(&r,2,2,200)==URR_TRANSITION && r.active==15);
    assert(urr_describe(&r,1,3,setup)==URR_ACCEPT);
    assert(urr_loaded(&r,3,3,setup)==URR_ACCEPT); /* two local players */
    assert(urr_loaded(&r,12,3,setup)==URR_TRANSITION);
    for(unsigned round=0;round<5000;round++) {
        uint16_t epoch=r.epoch;uint32_t boundary=r.base+600;
        for(unsigned seat=0;seat<4;seat++) {
            int result=urr_finish(&r,1u<<seat,epoch,boundary);
            assert(result==(seat==3?URR_TRANSITION:URR_ACCEPT));
            assert(urr_finish(&r,1u<<seat,epoch,boundary)==URR_RETRY);
        }
        assert(urr_describe(&r,1,r.epoch,setup)==URR_ACCEPT);
        assert(urr_describe(&r,1,r.epoch,setup)==URR_RETRY);
        for(unsigned seat=0;seat<4;seat++) {
            assert(urr_loaded(&r,1u<<seat,r.epoch,setup)==(seat==3?URR_TRANSITION:URR_ACCEPT));
            assert(urr_loaded(&r,1u<<seat,r.epoch,setup)==URR_RETRY);
        }
    }
    assert(urr_finish(&r,1,r.epoch,r.base+1)==URR_ACCEPT);
    assert(urr_finish(&r,2,r.epoch,r.base+2)==URR_REJECT && r.phase==URR_FAILED);
    assert(urr_bound(&r,15)==URR_REJECT);
    start(&r);assert(urr_bound(&r,3)==URR_ACCEPT);
    assert(urr_bound(&r,1)==URR_ACCEPT); /* pending disconnect */
    assert(urr_bound(&r,0)==URR_REJECT && r.phase==URR_FAILED);
    start(&r);r.epoch=UINT16_MAX;
    assert(urr_finish(&r,1,r.epoch,100)==URR_REJECT && r.phase==URR_FAILED);
    start(&r);before=r;
    assert(urr_finish(&r,1,1,UINT32_MAX-1)==URR_REJECT && !memcmp(&r,&before,sizeof r));
    puts("PASS: solo CPUs, two simultaneous admissions, cutoff, slow load, exact setup agreement, 5000 four-seat rounds, retries, epoch/boundary checks and disconnects");
}
