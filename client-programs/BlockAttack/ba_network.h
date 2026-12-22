#ifndef BA_NETWORK_H
#define BA_NETWORK_H
#include "ba_async.h"
enum { BA_NET_OFF, BA_NET_ENTER, BA_NET_MATCH, BA_NET_ROOM,
       BA_NET_FENCE, BA_NET_PLAY, BA_NET_ERROR };
#define BA_NET_CHANNEL 0xbau
void BA_NetworkBegin(void);
void BA_NetworkPoll(BA_Async *play);
void BA_NetworkLoaded(void);
void BA_NetworkClose(void);
u8 BA_NetworkPhase(void);
u8 BA_NetworkError(void);
u32 BA_NetworkSeed(void);
const char *BA_NetworkStatusText(void);
u8 BA_NetworkStatusRev(void);
void BA_NetworkWaitVsync(BA_Async *play, u8 frames);
#endif
