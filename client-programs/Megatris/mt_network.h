#ifndef MT_NETWORK_H
#define MT_NETWORK_H
#include "mt_netplay.h"
#include "un_minimal.h"
enum { MT_NET_OFF, MT_NET_ENTER, MT_NET_MATCH, MT_NET_ROOM,
       MT_NET_FENCE, MT_NET_PLAY, MT_NET_STATUS, MT_NET_ERROR };
#define MT_NET_CHANNEL 0x6du
typedef struct {
    UnMinimal serial;
    u8 request[26], tx[MT_NET_PACKET], rx[MT_NET_PACKET*MT_NET_RX_QUEUE];
    u32 seed;
    u16 tx_frame,rx_frame;
    u16 last_peer, sent_at, fence_at;
    u8 phase, op, tx_length, ready, seat, dirty;
    u8 entry_retries, last_phase, baud_state, err_code, err_sub;
    u8 status_len, names_done;
    u8 status_text[42];
} MT_Network;

void MT_NetworkBegin(void) __attribute__((noinline,externally_visible));
void MT_NetworkPoll(MT_Netplay *play);
void MT_NetworkLoaded(void);
void MT_NetworkClose(void);
void MT_NetworkRemote(MT_Netplay *play);
u8 MT_NetworkPhase(void);
u32 MT_NetworkSeed(void);
u8 MT_NetworkDrained(void);
u16 MT_NetworkError(void);
const u8 *MT_NetworkStatusText(void);
void MT_NetworkWaitVsync(MT_Netplay *play);
#endif
