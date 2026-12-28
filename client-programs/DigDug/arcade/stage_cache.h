#pragma once
#include <stdint.h>
#define ARCADE_CACHE_LAYOUTS 15u
#define ARCADE_CACHE_SLOT_BYTES 1024u
#define ARCADE_CACHE_MAP_BYTES 1008u
/* Debugger-visible health and last lookup: 0=disabled, 1=miss, 2=hit. */
extern uint8_t arcade_spiram_banks,arcade_spiram_ready,arcade_cache_lookup;
void ArcadeStageCacheInit(void);
uint8_t ArcadeStageCacheRead(uint8_t round);
void ArcadeStageCacheWrite(uint8_t round);
