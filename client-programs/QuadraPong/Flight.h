#ifndef QUADRA_FLIGHT_H
#define QUADRA_FLIGHT_H
#include <stdint.h>
#include "Arena.h"
typedef struct {uint16_t x,y;int16_t vx,vy;} QFlight;
/* Return the first reachable defensive lane, accounting for static walls and
 * eliminated sides. 255 means stationary or a bounded closed orbit. */
uint8_t Flight_Threat(QFlight ball,uint8_t enabled);
/* Same ray, with a conservative whole-field arrival time at that lane. */
uint8_t Flight_Arrival(QFlight ball,uint8_t enabled,uint16_t *ticks);
#endif
