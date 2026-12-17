#pragma once
#include <stdint.h>
#include "../party_state.h"
/* Decision values are the durable server values. Local phases are separate. */
enum { OT_EX_REVIEW, OT_EX_CONFIRMED, OT_EX_APPLIED, OT_EX_DONE };
typedef struct __attribute__((packed)) {
    uint32_t id;
    uint16_t peer;
    uint8_t give;uint16_t give_count;
    uint8_t take;uint16_t take_count,before_give,before_take;
    uint8_t phase;
} OregonExchange;
uint8_t OregonExchangeConfirm(OregonExchange *x,OregonPartyState *party);
uint8_t OregonExchangeDecision(OregonExchange *x,OregonPartyState *party,uint8_t decision);
/* Journal must durably save the complete party + exchange before returning 1.
 * Implementations must preserve the previous valid record on a torn write.
 * These functions run in the foreground, never in a video/network callback. */
uint8_t OregonExchangeSave(const OregonExchange *x,const OregonPartyState *party);
uint8_t OregonExchangeClear(void);
uint8_t OregonExchangeLoad(OregonExchange *x,OregonPartyState *party);

extern OregonExchange oregon_exchange;
