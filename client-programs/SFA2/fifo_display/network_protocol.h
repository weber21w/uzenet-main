/* Shared AVR orchestration constants, checked against the transport C API. */
#ifndef SFA2_NETWORK_PROTOCOL_H
#define SFA2_NETWORK_PROTOCOL_H
#define NW_START 1
#define NW_EXCHANGE 3
#define NW_CHECK 18
#define NW_BARRIER 22
#define NW_SETTLE 27
#define NW_BURST 36
#define NW_BURST_ACK 37
#define NW_BURST_REPLAY 1
#define NW_AUTO_DELAY 128
#define NW_READY 6
#define NW_FAULT 7
#endif
