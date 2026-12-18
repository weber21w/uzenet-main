#include <assert.h>
#include <stdio.h>
#include "rcp_race_feedback.h"
int main(void){
    RcpRaceFeedback f;
    RcpRaceFeedbackInit(&f);
    /* The initial forward crossing is the start of lap 1, not completion. */
    assert(!RcpRaceFeedbackStep(&f,0));
    assert(!RcpRaceFeedbackStep(&f,1));
    for(unsigned i=2;i<600;i++){
        assert(f.warmup); assert(!RcpRaceFeedbackStep(&f,1));
    }
    assert(!f.warmup); assert(!f.notice);
    assert(RcpRaceFeedbackStep(&f,2)); assert(f.notice==120);
    /* Pause/link waiting does not call Step and consumes no race time. */
    assert(f.notice==120);
    assert(!RcpRaceFeedbackStep(&f,1));
    assert(!RcpRaceFeedbackStep(&f,2));
    for(unsigned i=2;i<120;i++) assert(!RcpRaceFeedbackStep(&f,2));
    assert(!f.notice);
    assert(RcpRaceFeedbackStep(&f,RCP_RACE_LAPS));
    assert(RcpRaceFeedbackStep(&f,RCP_RACE_LAPS+1));
    for(unsigned i=0;i<70000;i++) assert(!RcpRaceFeedbackStep(&f,RCP_RACE_LAPS+2));
    assert(!f.warmup); assert(!f.notice);
    RcpRaceFeedbackInit(&f); assert(f.warmup==600 && f.lap==1 && !f.notice);
    puts("PASS race timing, lap crossings, reverse jitter, finish, reset and long runs");
}
