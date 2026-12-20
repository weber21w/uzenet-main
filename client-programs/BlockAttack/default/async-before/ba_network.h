#ifndef BA_NETWORK_H
#define BA_NETWORK_H
#include "ba_netplay.h"
#ifndef BA_NETPLAY_INPUT_DELAY
#define BA_NETPLAY_INPUT_DELAY 6u
#endif
/* A peer can lead by delay+1 frames after receiving our newest input.
 * Its own delayed inputs must still fit our sixteen-frame receive window. */
#if BA_NETPLAY_INPUT_DELAY < 1 || (2 * BA_NETPLAY_INPUT_DELAY + 1) >= BA_NETPLAY_INPUT_BUFFER_SIZE
#error "Room input delay must leave room for asymmetric peer progress"
#endif
enum { BA_NET_OFF, BA_NET_ENTER, BA_NET_MATCH, BA_NET_ROOM,
       BA_NET_FENCE, BA_NET_PLAY, BA_NET_ERROR };
#define BA_NET_CHANNEL 0xbau
#define BA_NET_BATCH 8u
#define BA_NET_PACKET (7u + 2u * BA_NET_BATCH)
void BA_NetworkBegin(void);
void BA_NetworkPoll(BA_Netplay *play);
void BA_NetworkLoaded(void);
void BA_NetworkClose(void);
u8 BA_NetworkPhase(void);
u32 BA_NetworkSeed(void);
void BA_NetworkWaitVsync(BA_Netplay *play, u8 frames);
#endif
