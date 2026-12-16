#pragma once
#include <stdint.h>

#define MM_COURSE_COUNT 6
/* Basic static course rules. Actor scripts and moving surfaces
   are separate from this descriptor and are not implied by loading it. */
typedef struct __attribute__((packed)) {
    uint16_t height,finish_score;
    int16_t spawn[2][2];
    uint8_t time;
} MmCourseRules;
uint8_t MmCourseRulesRead(uint8_t course,MmCourseRules *rules);
/* Native $D055 placements use cell centers (coarse coordinate * 8 + 4).
   $D04F first follows fallback, then uses the same placement routine.
   The matching MHT4 terrain must be loaded. Reads borrow the foreground SPI
   preparation window; failure preserves the caller's point and latches I/O
   or malformed-data status. Initial IDs are cached during the load. */
typedef struct __attribute__((packed)) {uint8_t u,v,fallback;} MmCheckpoint;
uint8_t MmCheckpointRead(uint8_t course,uint8_t checkpoint,MmCheckpoint *point);
uint8_t MmCheckpointInitial(uint8_t course,uint8_t seat);
/* Native placement supplies finite depth at void/off-strip points. This
   returns those verified raw samples, or SURFACE_VOID for other IDs. */
int16_t MmCheckpointRawDepth(uint8_t course,uint8_t checkpoint);
