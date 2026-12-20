#pragma once
#include <stdint.h>
uint8_t UosRadioInit(void);
void UosRadioOpen(void);
void UosRadioPreset(uint8_t preset);
void UosRadioPause(void);
void UosRadioStop(void);
void UosRadioVolume(int8_t delta);
uint8_t UosRadioService(uint8_t connected);
void UosRadioReceive(const uint8_t *packet,uint8_t length);
void UosRadioRender(volatile uint8_t *dst,uint16_t samples);
uint8_t UosRadioActive(void);
uint8_t UosRadioPaused(void);
uint8_t UosRadioChanged(void);
void UosRadioLabel(uint8_t index,char *dst,uint8_t length);
extern uint32_t uos_radio_capacity,uos_radio_buffered,uos_radio_received;
extern uint16_t uos_radio_underruns,uos_radio_drops;
