#pragma once
#include "party_state.h"

typedef struct __attribute__((packed)) {
    uint16_t tick;
    int16_t rock_x[2], rock_y[2], sign_x, sign_y, trail_x, trail_y;
    int8_t position, direction;
    uint8_t rock_active[2], sign_active, trail_active, collision, outcome, moved, visible;
} OregonRaftState;
enum { OREGON_RAFT_RUNNING, OREGON_RAFT_LANDED, OREGON_RAFT_MISSED, OREGON_RAFT_DEAD };
/* FLOAT 700/950: type 0 shore, 1 rock, 2 missed landing. */
typedef struct { uint8_t drowned; uint16_t items[7]; uint8_t destroyed; } OregonRaftLoss;
void OregonRaftBegin(OregonPartyState *party);
void OregonRaftFinishLoss(OregonPartyState *party);
void OregonRaftInit(OregonRaftState *raft);
/* FLOAT1070..1085 runs before USR(0) samples the latest steering key. */
void OregonRaftPrepare(OregonRaftState *raft,OregonPartyState *party);
void OregonRaftSteer(OregonRaftState *raft,int8_t key);
void OregonRaftTick(OregonRaftState *raft,OregonPartyState *party,int8_t key);
void OregonRaftApplyLoss(OregonPartyState *party,uint8_t type,OregonRaftLoss *loss);
/* WIN130/140 category quantity; cash stays in native 5-cent units. */
uint32_t OregonArrivalQuantity(const OregonPartyState *party,uint8_t category);
/* WIN625 explicit display scale; read-only, never edits occupation. */
uint32_t OregonArrivalPointsScaled(const OregonPartyState *party,uint8_t category,uint8_t scale);
/* Final WIN category points, including occupation multiplier. */
uint32_t OregonArrivalPoints(const OregonPartyState *party,uint8_t category);
uint32_t OregonArrivalScore(const OregonPartyState *party);
uint32_t OregonBarlowToll(const OregonPartyState *party);
uint8_t OregonBarlowPay(OregonPartyState *party);
