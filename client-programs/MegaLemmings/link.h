#ifndef MEGALEMMINGS_LINK_H
#define MEGALEMMINGS_LINK_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif

enum {
    LINK_ACTION_NONE=0,
    LINK_ACTION_ASSIGN=1,
    LINK_ACTION_RATE=2,
    LINK_ACTION_QUIT=3
};

enum {
    LINK_MODE_NONE=0,
    LINK_MODE_CABLE=1,
    LINK_MODE_UZENET=2
};

enum {
    LINK_STATUS_OFF=0,
    LINK_STATUS_CONNECTING,
    LINK_STATUS_WAITING_PLAYER,
    LINK_STATUS_MATCHED,
    LINK_STATUS_LEVEL_READY,
    LINK_STATUS_SYNCING,
    LINK_STATUS_ACTIVE,
    LINK_STATUS_ERROR
};

typedef struct LinkFrame {
    u16 tick;
    u8 player;
    u8 action;
    u8 target;
    u8 value;
} LinkFrame;

/* Both transports execute the same deterministic commands. Cable uses Pair14;
 * UART v4 UzeNet exchanges two opaque command bytes through the ESP endpoint. */
void Link_StartCable(u8 player);
/* Direct UzeLink auto-role: both peers advertise a small random token; the
 * lower token becomes canonical P1. Discovery continues through tick-0 sync so
 * a peer that enters the menu later cannot miss the first advertisement. */
void Link_StartCableAuto(void);
void Link_StartUzeNet(void);
/* Pass-35 source compatibility: Link_Start means direct cable. */
void Link_Start(u8 player);
void Link_Stop(void);
u8 Link_Active(void);
u8 Link_Mode(void);
u8 Link_Player(void);
u16 Link_Tick(void);
u8 Link_Connected(void);
u8 Link_MatchReady(void);
u8 Link_Status(void);
u8 Link_LagFields(void);
void Link_Poll(void);

/* Called only after the resident level and song are completely loaded. UzeNet
 * performs its peer-ready barrier here; cable begins the same tick-0 sync
 * directly. No gameplay state advances until the common core is synchronized. */
void Link_BeginGameplay(void);

/* At most one deterministic mutation is captured per 15-Hz input tick. Cursor,
 * camera and skill selection remain local. */
u8 Link_QueueAction(u8 action,u8 target,u8 value);

/* Returns nonzero for one agreed 15-Hz step. UzeNet requires a validated RUN
 * grant and executes its returned local AND remote input. Cable retains its
 * adaptive field scheduler and small SPI history. */
u8 Link_Field(void);
u8 Link_FrameReady(void);
u8 Link_GetFrame(u8 player,LinkFrame *out);
void Link_Advance(void);

/* Wire helpers are public for protocol/server tests. They map the full MegaLemmings
 * semantic command space plus tick modulo 16 into exactly two UART bytes. */
u8 Link_EncodeWire(u16 tick,u8 action,u8 target,u8 value,u8 out[2]);
u8 Link_DecodeWire(const u8 in[2],LinkFrame *out);

#ifdef MEGALEMMINGS_HOST
void Link_HostInjectRemote(u16 tick,u8 player,u8 action,u8 target,u8 value);
void Link_HostSetCableToken(u8 token);
void Link_HostInjectCableBeacon(u8 token);
void Link_HostInjectCableAck(u8 token);
void Link_HostSetUzeNetMatched(u8 player);
void Link_HostSetUzeNetPeerReady(void);
u16 Link_HostTxCount(void);
u16 Link_HostLastWire(void);
void Link_HostResetTxStats(void);
#endif

#endif
