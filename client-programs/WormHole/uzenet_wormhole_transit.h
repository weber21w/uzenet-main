#ifndef UZENET_WORMHOLE_TRANSIT_H
#define UZENET_WORMHOLE_TRANSIT_H

#include <stddef.h>
#include <stdint.h>
#include "uzenet_wormhole_transport.h"
#include "uw_transit.h"

#define UZE_WORMHOLE_RUN_BAUD 115200UL
#define UZE_WORMHOLE_TRANSIT_DEFAULT_HOST "transit.magic-wormhole.io"
#define UZE_WORMHOLE_TRANSIT_DEFAULT_PORT 4001u

typedef enum {
    UZE_WORM_TRANSIT_OK=0,
    UZE_WORM_TRANSIT_BAD_ARG,
    UZE_WORM_TRANSIT_BAUD_FAILED,
    UZE_WORM_TRANSIT_NO_AT,
    UZE_WORM_TRANSIT_COMMAND_FAILED,
    UZE_WORM_TRANSIT_CONNECT_FAILED,
    UZE_WORM_TRANSIT_PASSTHROUGH_FAILED,
    UZE_WORM_TRANSIT_RELAY_REJECTED,
    UZE_WORM_TRANSIT_PEER_FAILED,
    UZE_WORM_TRANSIT_IO_FAILED,
    UZE_WORM_TRANSIT_CRYPTO_FAILED,
    UZE_WORM_TRANSIT_TIMEOUT
} UzeWormholeTransitResult;

typedef struct {
    uw_transit crypto;
    UzeWormholeEspTransport esp;
} UzeWormholeTransitLink;

/* Starts from the normal UzeNet-ready boot state: ESP saved link at 9600.
 * The helper proves that link, changes UART_CUR (never UART_DEF) to 115200,
 * closes the saved link temporarily, and opens a plain TCP relay connection. */
UzeWormholeTransitResult UzeWormholeTransitOpen(UzeWormholeTransitLink *link,
                                                uw_transit_role role,
                                                const uint8_t transit_key[32],
                                                const uint8_t side[8],
                                                const char *relay_host,
                                                uint16_t relay_port,
                                                uint16_t cmd_frames,
                                                uint16_t connect_frames);

/* relay-v1 token + role handshake + go synchronization. */
UzeWormholeTransitResult UzeWormholeTransitNegotiate(UzeWormholeTransitLink *link,
                                                     uint16_t timeout_frames);

/* One complete <=512-byte encrypted Transit record. `frame_scratch` must be
 * UW_TRANSIT_FRAME_MAX bytes. Receive decrypts in place over the ciphertext and leaves plaintext
 * at frame_scratch[UW_TRANSIT_FRAME_OVERHEAD..+plain_len). */
UzeWormholeTransitResult UzeWormholeTransitSendRecord(UzeWormholeTransitLink *link,
                                                      const uint8_t *plain,size_t plain_len,
                                                      uint8_t frame_scratch[UW_TRANSIT_FRAME_MAX]);
UzeWormholeTransitResult UzeWormholeTransitReceiveRecord(UzeWormholeTransitLink *link,
                                                         uint8_t frame_scratch[UW_TRANSIT_FRAME_MAX],
                                                         size_t *plain_len,
                                                         uint16_t timeout_frames);

/* Close temporary relay, return UART_CUR/local UART to 9600, then reset ESP.
 * UART_DEF and ESPSETUP's saved UzeNet configuration are never changed. */
UzeWormholeTransitResult UzeWormholeTransitClose(UzeWormholeTransitLink *link,
                                                 uint16_t command_frames,
                                                 uint16_t settle_frames);

#ifdef UW_EXTERNAL_STORE
UzeWormholeTransitResult UzeWormholeTransitReceiveStored(UzeWormholeTransitLink*,
    uint8_t scratch[UW_TRANSIT_FRAME_MAX],uint32_t *plain_len,uint16_t frames);
#endif
const char *UzeWormholeTransitResultText(UzeWormholeTransitResult r);

#endif
