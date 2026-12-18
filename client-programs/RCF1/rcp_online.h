#pragma once
#include <stdint.h>
#include "un_minimal.h"
#include "rcp_names.h"
#define RCP_NET_CONNECT 0u
#define RCP_NET_LOBBY 1u
#define RCP_NET_STATE 2u
#define RCP_NET_PLAY 3u
#define RCP_NET_ERROR 4u
#define RCP_NET_PACKET 14u
#define RCP_NET_SETUP 0x80u
#define RCP_NET_CONFIG 0x40u
#define RCP_NET_SYNC 0xc0u
#define RCP_NET_CHANNEL 0xcfu
#ifndef RCP_NET_RECOVERY
#define RCP_NET_RECOVERY 1
#endif
typedef struct {
    UnMinimal serial;
    uint8_t request[26]; /* two compact states (22 bytes) + framing/CRC */
    uint16_t sent_at,epoch;
    uint8_t stage,mask,local,seed,track;
    uint8_t op;
    uint8_t difficulty:2,turn:3,slot:2,finished:1;
    uint8_t fence,seen,phase;
    uint8_t ready:2,round:2,sync:3;
    uint8_t name:3,stream:1,capture:1;
#if RCP_NET_RECOVERY
    uint8_t host,countdown;
#endif
} RcpOnline;
void RcpOnlineBegin(RcpOnline *s,uint8_t players);
void RcpOnlineReady(RcpOnline *s,uint8_t difficulty);
uint8_t RcpOnlineHost(const RcpOnline *s);
uint8_t RcpOnlineWaitState(const RcpOnline *s);
uint8_t RcpOnlineOwned(const RcpOnline *s);
uint8_t RcpOnlineTick(RcpOnline *s,uint8_t input,uint8_t out[4]);
void RcpOnlineService(RcpOnline *s);
void RcpOnlineUartStart(void);
void RcpOnlineUartReset(void);
void RcpOnlineLeave(RcpOnline *s);
uint8_t RcpOnlineCancel(RcpOnline *s);
uint8_t RcpOnlineLoaded(RcpOnline *s);
void RcpOnlineRound(RcpOnline *s,uint8_t round);
/* Board and game hooks; all are bounded foreground operations. */
uint16_t RcpOnlineTime(void);
int16_t RcpOnlineRead(void);
uint8_t RcpOnlineFree(void);
/* Destination holds 22 bytes; returns the UART argument length (14 for
 * setup, 11/22 for one/two compact racing states). */
uint8_t RcpOnlineCapture(RcpOnline *s,uint8_t *data);
void RcpOnlineApplyCompact(RcpOnline *s,const uint8_t *data);
void RcpOnlineApply(RcpOnline *s,const uint8_t data[RCP_NET_PACKET]);
