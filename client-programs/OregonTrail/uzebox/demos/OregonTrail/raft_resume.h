#pragma once
#include "raft_game.h"
/* Calibrated accepted-input -> restore -> compaction -> next1070 costs.
 * Numeric DALLES removal clocks are added separately, without fitting. */
typedef struct { uint32_t restore,compact,tail; } OregonRaftResumeTime;
void OregonRaftResumeEstimate(uint8_t variables,const OregonPartyState *party,
    const OregonRaftState *raft,uint8_t records,OregonRaftResumeTime *time);
#ifdef OREGON_RAFT_RESUME_TEST
void OregonRaftResumeFeatures(uint8_t variables,const OregonPartyState *party,
    const OregonRaftState *raft,uint8_t records,uint16_t *out);
#endif
