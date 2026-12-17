#pragma once
#include "party_state.h"
typedef struct __attribute__((packed)) {
    uint16_t route;
    uint8_t remaining[5];
    char name[10],epitaph[30];
} OregonGrave;
/* Two264-byte EEPROM slots, separate from the stage handoff and score table. */
#define OREGON_GRAVE_EEPROM_BASE 0x0400u
void OregonGraveInitialize(void); /* caller blanks rendering for asset reads */
void OregonGraveRead(uint8_t side,uint8_t slot,OregonGrave *grave);
void OregonGraveBegin(const OregonPartyState *party);
uint8_t OregonGravePassed(const OregonPartyState *party);
uint8_t OregonGraveCurrent(void);
/* Terminal journey death only; repeated visits only read persistent data. */
void OregonGraveSave(const OregonPartyState *party,const char *epitaph);
