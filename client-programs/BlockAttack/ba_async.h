#ifndef BA_ASYNC_H
#define BA_ASYNC_H
#include "ba_game.h"

#define BA_ASYNC_LOCAL 128u
#define BA_ASYNC_REMOTE 64u
#define BA_ASYNC_ATTACKS 32u
#define BA_HASH_INTERVAL 8u
#define BA_NET_PACKET 5u
#define BA_ASYNC_GARBAGE 0x0040u
/* Bit 6 means loss in a final record, garbage acceptance in an input record. */
#define BA_ASYNC_LOST 0x0040u
#define BA_ASYNC_FINAL 0x0080u

typedef struct {
    u8 local[BA_ASYNC_LOCAL], remote[BA_ASYNC_REMOTE];
    u16 local_hash[BA_ASYNC_LOCAL / BA_HASH_INTERVAL];
    u16 remote_hash[BA_ASYNC_REMOTE / BA_HASH_INTERVAL];
    u16 captured, sent, received, played;
    u32 ticks[2];
    u8 attacks[2][BA_ASYNC_ATTACKS], attack_head[2], attack_count[2];
    u8 role, failed, done, lost;
} BA_Async;

void BA_AsyncInit(BA_Async *n, u8 role);
u8 BA_AsyncCapture(BA_Async *n, u16 record, const BA_Game *g);
u8 BA_AsyncFlush(BA_Async *n, u8 *data);
u8 BA_AsyncReceive(BA_Async *n, const u8 *data, u8 length);
u8 BA_AsyncRemote(BA_Async *n, u16 *record);
u8 BA_AsyncCheck(BA_Async *n, const BA_Game *g);
void BA_AsyncOffer(BA_Async *n, u8 source, BA_Game *g);
u8 BA_AsyncAccept(BA_Async *n, u8 player, BA_Game *g);
u16 BA_AsyncHash(const BA_Game *g);
#endif
