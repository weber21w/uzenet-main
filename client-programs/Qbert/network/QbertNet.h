#ifndef QBERT_NET_H
#define QBERT_NET_H
#include "../Qbert.h"
#include "vendor/un_pad.h"
typedef struct {
    UnMinimal serial;
    UnPad pad;
    u8 body[25];
    u8 local_mask, mode, applied, checking, check_due;
    u8 error;
    u32 ticks, hash;
} QbertNetwork;
#ifdef __AVR__
#include <stddef.h>
/* Kept explicit for the emulator's read-only verification probe. */
typedef char QbertNetworkProbeLayout[(sizeof(QbertNetwork)==84 &&
    offsetof(QbertNetwork,ticks)==76 && offsetof(QbertNetwork,hash)==80) ? 1 : -1];
#endif
extern QbertNetwork qbert_net;
void QbertNetBegin(u8 mode);
void QbertNetPoll(void);
void QbertNetPause(void);
void QbertNetQuiesce(void);
void QbertNetMuxByte(u8 byte);
enum { QBERT_NET_STEPPED=1, QBERT_NET_REQUESTED=2, QBERT_NET_CONNECTED=4 };
u8 QbertNetAdvance(u8 local_input,u8 tick_ready);
u8 QbertPackPad(u16 buttons);
#endif
