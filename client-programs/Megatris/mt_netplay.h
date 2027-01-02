#ifndef MT_NETPLAY_H
#define MT_NETPLAY_H
#include <uzebox.h>
#define MT_NET_QUEUE 16u
#define MT_NET_PACKET 6u
#define MT_NET_RX_QUEUE 4u
#define MT_NET_LEAD 12 /* owner ticks ahead of the peer before easing off */
enum { MT_NETPLAY_STATE_RUNNING, MT_NETPLAY_STATE_STALLED, MT_NETPLAY_STATE_TIMED_OUT, MT_NETPLAY_STATE_DESYNC };
typedef struct {
    u8 stage[MT_NET_QUEUE][4];
    u16 local_tick, remote_tick, sent, outgoing, incoming, earned;
    u8 role,state,stage_count,stopped,final_sent,remote_final,rx_count;
    u8 local_hash_high,remote_hash_high;
} MT_Netplay;
void MT_NetplayInit(MT_Netplay*,u8);
u8 MT_NetplayCaptureLocalInput(MT_Netplay*,u16) __attribute__((noinline,externally_visible));
u8 MT_NetplayPaced(const MT_Netplay*,u8 frame);
u8 MT_NetplayFlush(MT_Netplay*,u8*);
u8 MT_NetplayReceive(MT_Netplay*,const u8*,u8);
void MT_NetplayRemote(MT_Netplay*,const u8*);
u8 MT_GameStep(u8,u16,u8);
u16 MT_GameHash(u8);
u8 MT_GameLost(u8);
#endif
