#pragma once
#include "raft_game.h"
/* Calibrated BASIC overhead. Numeric residuals are documented in the generated
 * calibration report; the separate DALLES graphics counter is exact. */
typedef struct __attribute__((packed)){uint16_t flags;uint8_t variables;} OregonRaftWorkState;
typedef struct {uint32_t input,steering,checks,tail;} OregonRaftWorkTime;
enum {RAFT_WORK_N=1,RAFT_WORK_KEY=2,RAFT_WORK_BOX=4,RAFT_WORK_SIGN=8,RAFT_WORK_TRAIL=16,
      RAFT_WORK_LOSS=32,RAFT_WORK_SOUND_LOOP=64,RAFT_WORK_H1=128,RAFT_WORK_TEXT_ARRAY=256};
void OregonRaftWorkReset(OregonRaftWorkState *state);
uint32_t OregonRaftWorkInput(const OregonRaftWorkState *state,const OregonRaftState *before,const OregonRaftState *prepared);
void OregonRaftWorkComplete(OregonRaftWorkState *state,const OregonRaftState *before,const OregonRaftState *after,int8_t key,OregonRaftWorkTime *time);
void OregonRaftWorkLoss(OregonRaftWorkState *state,uint8_t records,uint8_t sound);
#ifdef OREGON_RAFT_WORK_TEST
void OregonRaftWorkFeatures(const OregonRaftWorkState *state,const OregonRaftState *before,const OregonRaftState *after,int8_t key,uint16_t *out);
#endif

/*960 costs between original DALLES returns/entries, excluding graphics. */
enum {RAFT_GLIDE_FIRST,RAFT_GLIDE_NEW_B,RAFT_GLIDE_NEXT,RAFT_GLIDE_END_NEW_B,RAFT_GLIDE_END};
uint16_t OregonRaftGlideWork(const OregonRaftWorkState *state,uint8_t position,uint8_t phase);
