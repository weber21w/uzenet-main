#pragma once
#include "native_rng.h"

/* Native state04..06,57/58,55/56,59/5A,05CC,05CD,05CB.
   Presentation oscillators remain state, even though only the two counters
   determine the post-dispatch RNG calls. No fields may be dropped on rollback. */
typedef struct __attribute__((packed)) {
    MmNativeRng random;
    uint8_t counter[2],pitch[2],voice[2],credits,available,disabled;
} MmNativeRngSchedule;
typedef struct __attribute__((packed)) {
    MmNativeRngInput entropy;
    uint8_t course,two_players,active[2],behavior[2];
} MmNativeRngScheduleFrame;
typedef char MmNativeRngScheduleSize[sizeof(MmNativeRngSchedule)==12?1:-1];
typedef char MmNativeRngScheduleFrameSize[sizeof(MmNativeRngScheduleFrame)==12?1:-1];

enum {MM_NATIVE_RNG_EXPIRED=1,MM_NATIVE_RNG_TRIGGERED=2};
/* Native9B47..9BB4, before actor/player dispatch. Expiration gives active
   players10 seconds, capped at99, via nativeA29F. Buffers are disjoint/non-null.
   Return flags expose events to the adapter; they are not nativeA on return. */
uint8_t MmNativeRngBefore(MmNativeRngSchedule *state,
    const MmNativeRngScheduleFrame *frame,uint8_t time[2]);
/* Native9C61..9CA0, after actor/player dispatch. Descending seat order matters
   when both counters cause a draw. Returns the mask of oscillator resets. */
uint8_t MmNativeRngAfter(MmNativeRngSchedule *state,
    const MmNativeRngScheduleFrame *frame);

/* Private game adapter: time storage is caller-owned. The decision and time
   award commute because FC22 never reads or writes those two time bytes. */
uint8_t MmNativeRngBeforeWork(MmNativeRngSchedule *state,const MmNativeRngScheduleFrame *frame);
