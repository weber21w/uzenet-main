#pragma once
#include <stdint.h>
#define RCP_RACE_LAPS 3u
#define RCP_POSITION_WARMUP_FRAMES 600u
#define RCP_LAP_NOTICE_FRAMES 120u
typedef struct { uint16_t warmup; uint8_t lap,notice; } RcpRaceFeedback;
static inline void RcpRaceFeedbackInit(RcpRaceFeedback *f){
    f->warmup=RCP_POSITION_WARMUP_FRAMES; f->lap=1; f->notice=0;
}
/* Call only for a simulated driving frame, after GO. A high-water mark
 * prevents start-line/reverse jitter from replaying a completed lap. */
static inline uint8_t RcpRaceFeedbackStep(RcpRaceFeedback *f,uint8_t lap){
    if(f->warmup) f->warmup--;
    if(f->notice) f->notice--;
    if(lap>f->lap && f->lap<=RCP_RACE_LAPS){
        f->lap=lap; f->notice=RCP_LAP_NOTICE_FRAMES; return 1;
    }
    return 0;
}
