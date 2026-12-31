#pragma once
#include <stdint.h>
extern volatile uint8_t nhl_net_error,nhl_net_mask,nhl_net_local;
uint8_t NhlNetStart(uint32_t *seed);
uint8_t NhlNetBarrier(void);
void NhlNetPoll(void);
void NhlNetByte(uint8_t b);
uint8_t NhlNetBusy(void);
void NhlNetFlush(void);
uint8_t NhlNetFrame(uint16_t local_pad,uint8_t pads[8]);
uint8_t NhlNetQuiescent(void);
