/* Uzenet UART v4 deterministic two-seat lockstep. GPL-3.0-or-later. */
#pragma once
#include <stdint.h>
enum { NET_OFF,NET_BOOT,NET_ENTER,NET_CONNECT,NET_ROOM,NET_WAIT,NET_RUN,NET_CHECK,NET_FAILED };
extern volatile uint8_t network_phase,network_input_ready,network_step_done;
extern uint8_t network_seat,network_error;
extern volatile uint8_t network_pause_rx;
extern volatile uint8_t network_poll_due;
void NetworkJoin(void);
void NetworkClose(void);
void NetworkPoll(void);
uint8_t NetworkTick(void);
uint8_t GamePad(uint8_t seat);
