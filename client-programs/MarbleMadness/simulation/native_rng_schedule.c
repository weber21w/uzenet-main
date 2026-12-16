#include "native_rng_schedule.h"

uint8_t MmNativeRngBeforeWork(MmNativeRngSchedule *state,
    const MmNativeRngScheduleFrame *frame){
    uint8_t events=0;
    if(state->disabled){
        state->disabled=(state->disabled+1)&127;
        if(!state->disabled){
            events=MM_NATIVE_RNG_EXPIRED;
        }
    }
    if(frame->course && frame->course!=5 && state->available && state->credits){
        uint8_t value=MmNativeRngNext(&state->random,&frame->entropy);
        if(value==0x52 && (frame->entropy.clock&31)==13){
            if(frame->two_players){
                for(uint8_t seat=0;seat<2;++seat)
                    if(frame->active[seat] && frame->behavior[seat]!=1)return events;
            }else if(!frame->active[0] || frame->behavior[0]!=1)return events;
            state->disabled=1;--state->credits;--state->available;
            events|=MM_NATIVE_RNG_TRIGGERED;
        }
    }
    return events;
}

uint8_t MmNativeRngBefore(MmNativeRngSchedule *state,
    const MmNativeRngScheduleFrame *frame,uint8_t time[2]){
    uint8_t events=MmNativeRngBeforeWork(state,frame);
    if(events&MM_NATIVE_RNG_EXPIRED)for(uint8_t seat=0;seat<2;++seat)if(frame->active[seat]){
        uint8_t next=time[seat]+10;time[seat]=next<100?next:99;
    }
    return events;
}

uint8_t MmNativeRngAfter(MmNativeRngSchedule *state,
    const MmNativeRngScheduleFrame *frame){
    uint8_t changed=0;
    if(frame->entropy.clock&1)for(uint8_t seat=2;seat--;){
        ++state->counter[seat];
        if(state->counter[seat]>=28){
            state->pitch[seat]=(MmNativeRngNext(&state->random,&frame->entropy)&7)|8;
            state->counter[seat]=16;
            state->voice[seat]=(state->random.tail&3)|0x7c;
            changed|=1u<<seat;
        }else if((frame->entropy.clock&15)==1){
            if(state->pitch[seat]<12)--state->pitch[seat];
            else ++state->pitch[seat];
        }
    }
    return changed;
}
