#ifndef AMOEBAX_NETWORK_H
#define AMOEBAX_NETWORK_H
#include "amoebax_game.h"
#ifndef AX_NET
#define AX_NET 0
#endif
enum { AX_NETWORK_OFF,AX_NETWORK_ENTER,AX_NETWORK_MATCH,AX_NETWORK_ROOM,
       AX_NETWORK_FENCE,AX_NETWORK_PLAY,AX_NETWORK_ERROR };
#if AX_NET
void AX_NetworkBegin(void);
void AX_NetworkPoll(void);
void AX_NetworkLoaded(void);
void AX_NetworkStep(AX_Match *m,u16 joy);
void AX_NetworkClose(void);
u8 AX_NetworkPhase(void);
u8 AX_NetworkError(void);
u8 AX_NetworkWaiting(void);
u32 AX_NetworkSeed(void);
const char *AX_NetworkStatusText(void);
u8 AX_NetworkStatusRev(void);
/* Valid in ROOM only, before AX_NetworkLoaded reuses the scratch packet. */
const char *AX_NetworkName(u8 seat);
#else
#define AX_NetworkPoll() ((void)0)
#endif
#endif
