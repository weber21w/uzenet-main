#pragma once
#include "party_state.h"

enum { OT_TRADE_UNAVAILABLE, OT_TRADE_INSUFFICIENT, OT_TRADE_OFFER };
typedef struct {
    uint16_t give_count,receive_count;
    uint8_t give_item,receive_item,status,female;
} OregonTradeOffer;

/* TRADE.LIB 50010..50032. Preparing changes only the primary RNG. Returning
 * from the trade UI always costs a rest day, even without an available offer. */
void OregonTradePrepare(OregonPartyState *party,OregonTradeOffer *offer);
uint8_t OregonTradeAccept(OregonPartyState *party,const OregonTradeOffer *offer);
