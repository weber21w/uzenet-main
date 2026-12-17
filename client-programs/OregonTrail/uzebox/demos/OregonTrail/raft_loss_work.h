#pragma once
#include "raft_game.h"
/* Actual native RND/FAC work observations; no extra random draws. */
typedef struct {
    uint16_t random_calls,random_exponents,random_zero_bytes,random_ones;
    uint16_t before_ones,product_exponents;
} OregonRaftLossWork;
void OregonRaftApplyLossWork(OregonPartyState *party,uint8_t type,
    OregonRaftLoss *loss,OregonRaftLossWork *work);
