#ifndef WARLORDS_AUTHORITY_H
#define WARLORDS_AUTHORITY_H
#include "WarLords.h"
#ifdef WL_WITH_NETWORK
extern uint8_t wn_online;
void WN_Reset(void);
void WN_Tick(void);
void WN_AfterPhysics(void);
uint8_t WN_Local(uint8_t p);
uint8_t WN_Owns(uint8_t ball);
uint8_t WN_Ready(uint8_t ball);
void WN_VisualTick(uint8_t ball);
uint8_t WN_Guard(uint8_t ball);
uint8_t WN_VisualGuard(uint8_t ball);
uint8_t WN_Contact(uint8_t ball,uint8_t p);
uint8_t WN_TileAllowed(uint8_t ball,uint8_t p);
void WN_RecordDeath(uint8_t p,uint8_t ball);
void WN_NewSpawn(uint8_t ball);
void WN_DamageChanged(void);
uint8_t WN_Error(void);
uint8_t WN_CanFinish(void);
#else
#define wn_online 0
#endif
#endif
