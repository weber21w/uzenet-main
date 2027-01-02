#ifndef QBERT_STOCK_NETWORK
#define QBERT_STOCK_NETWORK
#include "../nes/Game.h"
#include "../../network/vendor/un_pad.h"
#define QBERT_NET_RING 16
typedef struct {
 UnMinimal serial;
 UnPad pad;
 u8 body[26];
 u8 local_mask,mode,applied,buffering,check_due,error;
 u32 ticks,hash;
 u8 local[QBERT_NET_RING],remote[QBERT_NET_RING];
 u8 produced,accepted,remote_until,delay,dirty;
 u16 sample_field,upload_field;
 u32 check_hash,check_frame;
 u16 check_pos;
 u8 check_pending;
} QbertNetwork;
extern QbertNetwork qbert_net;
extern u8 stock_net_baud;
void QbertNetBegin(u8 mode);
void QbertNetPoll(void);
void QbertNetPause(void);
void QbertNetQuiesce(void);
enum {QBERT_NET_STEPPED=1,QBERT_NET_REQUESTED=2,QBERT_NET_CONNECTED=4};
u8 QbertNetAdvance(u8 local_input,u8 tick_ready);
u8 QbertPackPad(u16 buttons);
u32 StockStateHash(void);
#endif
