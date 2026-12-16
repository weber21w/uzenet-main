#pragma once
#include "sim.h"
#ifndef MM_WORLD_SHARED_WORK
#error Shared frame workspace requires its explicit frontend lifetime contract
#endif
/* The foreground phases never overlap: one staged core, a checked history
   record, quad-stream work, then (after commit) one decoded actor. No pointer
   into this union may survive into another owning phase. */
typedef union {
    Simulation simulation;
    uint8_t bytes[MM_WORLD_CORE_BYTES+5];
} MmFrameWork;
extern MmFrameWork mm_frame_work;
#define frame_work (mm_frame_work.bytes)
typedef char mm_frame_work_external_core[sizeof(Simulation)==MM_WORLD_CORE_BYTES?1:-1];
