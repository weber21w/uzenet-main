#pragma once
#include <stdint.h>

/* Bounded stage-transfer storage, shared by diagnostics and party_state.c.
 * EEPROM $0700-$07C7, separate from kernel header and boot traces. */
#define OREGON_HANDOFF_BASE 0x0700u
#define OREGON_HANDOFF_MAX 192u
uint8_t OregonHandoffSave(uint8_t destination,const uint8_t *data,uint8_t length);
uint8_t OregonHandoffLoad(uint8_t destination,uint8_t *data,uint8_t capacity,uint8_t *length);
void OregonHandoffClear(void);
