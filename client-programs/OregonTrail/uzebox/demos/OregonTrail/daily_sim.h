#pragma once
#include "party_state.h"

/* Production weather uses the complete original five-byte RNG. An alternate
 * callback supplies a16-bit fraction for explicit host boundary checks. */
typedef uint16_t (*OregonDailyRandom)(OregonPartyState *party);
void OregonDailyInitialize(OregonPartyState *party);
uint8_t OregonDailyWeather(const OregonPartyState *party);
void OregonDailyChooseWeather(OregonPartyState *party,OregonDailyRandom random);
/* Deterministic portion after weather resolution. Rest suppresses movement and
 * pace strain but still consumes food and advances conditions/weather/calendar. */
void OregonDailyApply(OregonPartyState *party,uint8_t resting,uint8_t acute);
void OregonDailyAdvance(OregonPartyState *party,uint8_t resting,uint8_t acute);

/* Source numeric state and the explicit GOSUB 650 factor-refresh boundary. */
void OregonDailyEnsure(OregonPartyState *party);
void OregonDailyMirror(OregonPartyState *party);
void OregonDailyRefreshFactors(OregonPartyState *party,uint8_t resting);
void OregonDailySet(OregonPartyState *party,uint8_t field,int16_t value);
void OregonDailyAdd(OregonPartyState *party,uint8_t field,int16_t value);
int8_t OregonDailyCompare(OregonPartyState *party,uint8_t field,int16_t value);
uint8_t OregonDailyTravelRemaining(const OregonPartyState *party);

uint8_t OregonDailyResting(void);
/* RIVER W1 suppresses the H>139 follow-up, including river-menu camp. */
void OregonDailyRiverAdvance(OregonPartyState *party,uint8_t days);
