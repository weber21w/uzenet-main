#ifndef AMOEBAX_NETPLAY_H
#define AMOEBAX_NETPLAY_H
#include "amoebax_game.h"
#define AX_NET_QUEUE 16u
#define AX_NET_PACKET 6u
/* Leave room for a SEND reply while a received update awaits replay. */
#define AX_NET_RX_QUEUE 2u
/* Records are queued only while transport is busy; no fill threshold. */
typedef struct {
    u8 tx[AX_NET_PACKET], rx[26], stage[AX_NET_QUEUE][4];
    u16 round, local_tick, remote_tick, sent;
    u16 outgoing, incoming, earned, local_hash_high, remote_hash_high;
    u8 seat, tx_length, stage_count, rx_count;
    u8 stopped, final_sent, remote_final, failed;
} AX_Netplay;
void AX_NetplayInit(AX_Netplay *n,u8 seat,u16 round);
u8 AX_NetplayLocal(AX_Netplay *n,AX_Match *m,u16 buttons);
u8 AX_NetplayReceive(AX_Netplay *n,const u8 *data,u8 length);
void AX_NetplayRemote(AX_Netplay *n,AX_Match *m);
void AX_NetplayFlush(AX_Netplay *n,const AX_Match *m);
void AX_NetplaySent(AX_Netplay *n);
u8 AX_NetplayResult(const AX_Netplay *n,AX_Match *m);
u32 AX_NetplayHash(const AX_Match *m,u8 player);
#endif
