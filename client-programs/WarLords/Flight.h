#ifndef WARLORDS_FLIGHT_H
#define WARLORDS_FLIGHT_H
#include "WarLords.h"
typedef struct {uint16_t x,y;int16_t vx,vy;} WFlight;
uint8_t Flight_Arrival(WFlight ball,uint8_t enabled,uint16_t *ticks);
uint8_t Flight_Zone(WFlight ball,uint8_t enabled,uint8_t ahead);
#endif
