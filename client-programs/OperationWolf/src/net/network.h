#pragma once
#include "input.h"
enum { WNET_OFF,WNET_RESET,WNET_BOOT,WNET_CONNECT,WNET_ROOM,WNET_PLAY,WNET_FAILED };
extern volatile uint8_t wolf_net_state;
extern volatile uint8_t wolf_net_error,wolf_net_local;
extern uint16_t wolf_net_frame;
void WolfNetStart(uint16_t now);
void WolfNetStop(void);
void WolfNetPoll(uint16_t now);
/* Exactly one grant per successful call. A missing input never advances state. */
uint8_t WolfNetStep(const WolfInput *local,WolfInput pair[2],uint16_t now);
