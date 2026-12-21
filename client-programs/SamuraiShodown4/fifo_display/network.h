#ifndef SFA2_NETWORK_H
#define SFA2_NETWORK_H
#if SFA2_NET
#include "un_uart_avr.h"
#include "un_pad.h"
typedef struct {uint8_t phase,count,error,seat;
#if SFA2_ROLLBACK
    uint8_t frame,resume;
#endif
} SfaNetwork;
extern SfaNetwork network;
enum {NET_NAME=7,NET_NAME_READY,NET_CHECK,NET_NEXT,NET_RECHECK,NET_FENCE,NET_FENCE_DONE};
#if SFA2_ROLLBACK
enum {NET_SETTLE=14,NET_SETTLED,NET_REPAIR,NET_REPLAY,NET_REPLAY_DONE,NET_REPLAY_RUN};
void NetworkRepair(void);
void NetworkSettle(void);
void NetworkStep(const uint8_t *pads);
#endif
/* 0 offline; bit7 online, bits0/1 agreed FIGHT/round-audio holds. */
extern uint8_t game_net_hold;
void NetworkBegin(uint8_t setup[25]);
void NetworkPoll(void);
uint8_t NetworkNext(void);
void NetworkClose(void);
uint8_t NetworkRequest(uint8_t phase,uint8_t bytes);
void NetworkFence(uint8_t op,uint8_t label);
uint32_t GameNetworkState(uint8_t reset);
uint8_t AudioNetHold(void);
#endif
#endif
