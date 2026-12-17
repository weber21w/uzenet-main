#pragma once
#include <stdint.h>
#include "raft_game.h"
#include "data/generated/raft/audio_workspace.h"
/* Source-clock counter for original DALLES numeric calls. No game inputs,
 * framebuffer writes, flash programming, or dependency reads happen here. */
extern volatile uint8_t oregon_raft_graphics_clock_error;
void OregonRaftGraphicsClockReset(void);
/* Audio and graphics work never run together; retain persistent DPB separately. */
uint8_t *OregonRaftGraphicsClockAudioBuffer(void);
void OregonRaftGraphicsClockScratchReset(void);
uint32_t OregonRaftGraphicsClockPut(uint8_t slot,int16_t x,int16_t y);
uint32_t OregonRaftGraphicsClockImage(uint8_t image,int16_t x,int16_t y);
#if defined(OREGON_GRAPHICS_CLOCK_TEST) || defined(OREGON_GRAPHICS_CLOCK_STATE)
void OregonRaftGraphicsClockDpb(uint8_t out[48]);
void OregonRaftGraphicsClockLoadDpb(const uint8_t in[48]);
#endif

uint32_t OregonRaftGraphicsClockTick(const OregonRaftState *before,const OregonRaftState *after);
