#pragma once
#include "raft_work.h"
#include "raft_loss_work.h"
uint32_t OregonRaftLossEstimate(const OregonRaftWorkState *before,const OregonPartyState *after,
    uint8_t population,uint8_t type,const OregonRaftLoss *loss,const OregonRaftLossWork *work);
#ifdef OREGON_RAFT_LOSS_TEST
void OregonRaftLossFeatures(const OregonRaftWorkState *before,const OregonPartyState *after,
    uint8_t population,uint8_t type,const OregonRaftLoss *loss,const OregonRaftLossWork *work,uint16_t *out);
#endif
