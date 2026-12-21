#ifndef GAW_NETWORK_H
#define GAW_NETWORK_H
#include "game/core.h"
void network_toggle(Game *g);
void network_poll(Game *g);
uint8_t network_sounds(void);
extern volatile uint8_t net_phase;
#endif
