#ifndef UZENET_WORMHOLE_CLIENT_H
#define UZENET_WORMHOLE_CLIENT_H

#include <stddef.h>
#include <stdint.h>
#include "uzenet_wormhole_transport.h"
#include "../src/uw_mailbox_handshake.h"

#define UZE_WORM_CLIENT_JSON_BYTES 768u
#define UZE_WORM_CLIENT_BODY_BYTES 320u
#define UZE_WORM_MAILBOX_HOST "relay.magic-wormhole.io"
#define UZE_WORM_MAILBOX_PORT 443u
#define UZE_WORM_MAILBOX_PATH "/v1"

typedef enum {
    UZE_WORM_CLIENT_OK=0,
    UZE_WORM_CLIENT_BAD_ARG,
    UZE_WORM_CLIENT_TRANSPORT,
    UZE_WORM_CLIENT_HANDSHAKE,
    UZE_WORM_CLIENT_TIMEOUT,
    UZE_WORM_CLIENT_CLOSED
} UzeWormholeClientResult;

typedef struct {
    UzeWormholeWebSocket ws;
    uw_mailbox_handshake hs;
    UzeWormholeRandomFn random;
    void *random_ctx;
    UzeWormholeTransportResult last_transport;
} UzeWormholeClient;

UzeWormholeClientResult UzeWormholeClientStartAllocate(UzeWormholeClient *c,
    UzeWormholeRandomFn random,void *random_ctx,uint8_t *json,size_t json_cap,
    uint16_t cmd_frames,uint16_t connect_frames,uint16_t http_frames);
UzeWormholeClientResult UzeWormholeClientStartJoin(UzeWormholeClient *c,const char *code,
    UzeWormholeRandomFn random,void *random_ctx,uint8_t *json,size_t json_cap,
    uint16_t cmd_frames,uint16_t connect_frames,uint16_t http_frames);

/* One server WebSocket message per call. app may alias body. */
UzeWormholeClientResult UzeWormholeClientPoll(UzeWormholeClient *c,
    uint8_t *json,size_t json_cap,uint8_t *body,size_t body_cap,
    uint8_t *app,size_t app_cap,size_t *app_len,int *hs_result,
    uint16_t timeout_frames);

int UzeWormholeClientSend(UzeWormholeClient *c,const uint8_t *plain,size_t plain_len,
                          uint8_t *json,size_t json_cap);

/* Sends rendezvous close, waits for `closed` when possible, then restores the
 * saved UzeNet link. body is caller scratch and may be the normal 320-byte
 * mailbox body buffer. */
UzeWormholeClientResult UzeWormholeClientClose(UzeWormholeClient *c,const char *mood,
    uint8_t *json,size_t json_cap,uint8_t *body,size_t body_cap,uint16_t frames);

const char *UzeWormholeClientResultText(UzeWormholeClientResult r);

#endif
