#pragma once
#include <stdint.h>
void UosLinkInit(void);
void UosLinkService(uint8_t key);
void UosLinkPump(void);
uint8_t UosLinkOnline(void);
uint8_t UosLinkNeedsPump(void);
uint8_t UosLinkStatus(void);
