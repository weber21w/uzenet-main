#pragma once
#include <stdint.h>
/* Bank-zero backing framebuffer used while the local shell/menu owns display. */
#define UOS_STREAM_BACK 0x4000u
void UosStreamSetBase(uint16_t base);
uint8_t UosStreamDamage(uint8_t *top,uint8_t *bottom);
uint8_t UosStreamInit(void);
void UosStreamReset(void);
void UosStreamPoll(uint8_t *body);
uint8_t UosStreamReceive(const uint8_t *packet,uint8_t length);
void UosStreamService(void);
extern uint16_t uos_stream_received,uos_stream_applied;
extern uint8_t uos_stream_slots;
