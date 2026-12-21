#pragma once
#include <stdint.h>
void GbRegistersReset(void);
void GbRegisterWrite(uint8_t reg,uint8_t value); /* FF10..FF3F low byte */
void GbRegistersTick512(void);
void GbRegistersCommit(void);
extern uint8_t GbRegisters[48];
extern uint8_t GbAudioOverrideMask;
void GbRegistersRefresh(uint8_t channels);
