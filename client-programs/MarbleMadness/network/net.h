#pragma once
#include <stdint.h>
#include "un_minimal.h"
#include "sim.h"
/* The current state contains only granted inputs from both seats. */
#ifdef MM_WORLD_SHARED_WORK
const MmSimulationView *NetPresentationState(void);
#else
const Simulation *NetPresentationState(void);
#endif
enum { NET_OFF, NET_ENTER, NET_MATCH, NET_READY, NET_WAIT, NET_RUN,
       NET_REPLAY_READ, NET_REPLAY_NEXT, NET_SETTLE, NET_CHECK, NET_FAILED, NET_CLOSING, NET_CONFIRM, NET_LOADING, NET_BARRIER,
       NET_REPLAY_LOAD, NET_REPLAY_RUN };
extern UnMinimal net_serial;
extern volatile uint8_t net_rx[32], net_rx_tail, net_uart_error;
extern uint8_t net_phase, net_seat, net_error, net_repairs;
void NetBegin(uint16_t now);
void NetStop(uint8_t reason);
void NetPump(uint16_t now);
void NetFrame(uint16_t local_pad,uint16_t now);
void NetClose(uint16_t now);
/* Platform hooks. The simulation and protocol client are host-testable. */
int16_t NetReadByte(void);
uint8_t NetFreeBytes(void);
uint8_t NetIoError(void);
void NetUartEnable(uint8_t enabled);

void NetResetModule(void);

void NetFlow(void);

#ifdef MM_SIM_CAMPAIGN
/* Valid only after a settled, peer-confirmed terminal checkpoint. No further
   input grants occur until the caller loads this course and calls NetLoaded. */
uint8_t NetLoadTarget(void);
uint8_t NetLoaded(uint16_t now);
#endif

uint8_t NetExport(uint8_t out[6]);
void NetHold(void);
uint8_t NetImport(const uint8_t in[6],uint16_t now);
