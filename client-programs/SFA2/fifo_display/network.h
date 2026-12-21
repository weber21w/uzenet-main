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
#include "network_layout.h"
#include "network_protocol.h"
typedef char network_ring_layout[(offsetof(UnUart,rx_head)==42 &&
    offsetof(UnUart,rx_tail)==43 && offsetof(UnUart,tx_head)==44 &&
    offsetof(UnUart,tx_tail)==45 && offsetof(UnUart,rx)==46 &&
    offsetof(UnUart,tx)==78 && UM_UART_RX_SIZE==32 && UM_UART_TX_SIZE==8)?1:-1];
typedef char network_asm_layout[(offsetof(SfaNetwork,phase)==NS_PHASE &&
    offsetof(SfaNetwork,count)==NS_COUNT && offsetof(SfaNetwork,error)==NS_ERROR &&
    offsetof(SfaNetwork,seat)==NS_SEAT && offsetof(UnUart,request)==NU_REQUEST &&
    UMP_WAIT==NP_WAIT && UMP_ROOM==NP_ROOM && UMP_RUN==NP_RUN && UMP_FAILED==NP_FAILED &&
    NET_NAME==NP_NAME && NET_NAME_READY==NP_NAME_READY && NET_CHECK==NP_CHECK &&
    NET_RECHECK==NP_RECHECK && NET_FENCE==NP_FENCE &&
    offsetof(UnUart,serial.tx)==NU_TX && offsetof(UnUart,serial.since)==NU_SINCE &&
    offsetof(UnUart,serial.phase)==NU_PHASE && offsetof(UnUart,serial.pending)==NU_PENDING &&
    offsetof(UnUart,serial.length)==NU_LENGTH && UMP_ENTER==1 && UMP_CONNECT==2 &&
    NET_NEXT==10 && UM_ENTRY==5 && UM_READY==6 && UM_FAULT==7 &&
    (BTN_START|BTN_SELECT)==12)?1:-1];
#if SFA2_ROLLBACK
typedef char network_rollback_asm_layout[(offsetof(SfaNetwork,frame)==NS_FRAME &&
    offsetof(SfaNetwork,resume)==NS_RESUME && offsetof(Game,round_delay)==GAME_ROUND_DELAY &&
    NET_SETTLE==NP_SETTLE && NET_REPAIR==NP_REPAIR && NET_REPLAY==NP_REPLAY &&
    NET_REPLAY_RUN==NP_REPLAY_RUN && UM_REPLY==0xb1 && UM_OK==0x80 && UM_REPAIR==0x20 && UM_ERROR==0x10)?1:-1];
#endif
typedef char network_session_protocol[(UM_START==NW_START && UM_EXCHANGE==NW_EXCHANGE && UM_CHECK==NW_CHECK && UM_BARRIER==NW_BARRIER && UM_SETTLE==NW_SETTLE && UM_BURST==NW_BURST && UM_BURST_ACK==NW_BURST_ACK && UM_BURST_REPLAY==NW_BURST_REPLAY && UM_AUTO_DELAY==NW_AUTO_DELAY && UM_READY==NW_READY && UM_FAULT==NW_FAULT && sizeof(UnUart)==98)?1:-1];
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
