#ifndef MT_NETWORK_H
#define MT_NETWORK_H
#include "mt_netplay.h"
enum { MT_NET_OFF, MT_NET_ENTER, MT_NET_MATCH, MT_NET_ROOM,
       MT_NET_FENCE, MT_NET_PLAY, MT_NET_ERROR };
#define MT_NET_CHANNEL 0x6du
#define MT_NET_BATCH 8u
#define MT_NET_PACKET (7u + 2u * MT_NET_BATCH)
void MT_NetworkBegin(void);
void MT_NetworkPoll(MT_Netplay *play);
void MT_NetworkLoaded(void);
void MT_NetworkClose(void);
u8 MT_NetworkPhase(void);
u32 MT_NetworkSeed(void);
u8 MT_NetworkDrained(void);
void MT_NetworkWaitVsync(MT_Netplay *play,u8 frames);
#endif
