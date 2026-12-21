#pragma once
#include <stdint.h>
typedef uint8_t (*GbStreamRead)(uint32_t,void *,uint16_t);
uint8_t GbStreamStart(GbStreamRead read);
uint8_t GbStreamFrame(void); /* one source GB video frame */
extern uint32_t GbStreamFrameIndex,GbStreamWrites,GbStreamLoops;
extern uint16_t GbStreamWriteHash;
