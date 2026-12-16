#ifndef UZENET_WORMHOLE_FILE_SESSION_H
#define UZENET_WORMHOLE_FILE_SESSION_H

#include <stddef.h>
#include <stdint.h>
#include "uzenet_wormhole_client.h"
#include "uzenet_wormhole_transit.h"
#include "uzenet_wormhole_filexfer.h"
#include "uw_filexfer_session.h"

#define UZE_WORM_DEFAULT_TRANSIT_HOST "transit.magic-wormhole.io"
#define UZE_WORM_DEFAULT_TRANSIT_PORT 4001u

typedef struct {
    union {
        UzeWormholeClient mailbox;
        UzeWormholeTransitLink transit;
    } link;
    uw_filexfer_session control;
    char *filename; /* Points at control.offer.filename; no duplicate SRAM copy. */
    uint32_t filesize;
    uint8_t sent_transit;
    uint8_t sent_offer_or_ack;
    uint8_t transit_open;
    uint8_t transit_attempted; /* Union now contains Transit, including failed opens. */
} UzeWormholeFileSession;

void UzeWormholeFileSessionInitSend(UzeWormholeFileSession *s,const char *filename,uint32_t filesize);
void UzeWormholeFileSessionInitReceive(UzeWormholeFileSession *s);

/* Call once after mailbox verification. Sender emits transit then offer;
 * receiver waits for peer control messages. */
int UzeWormholeFileSessionVerified(UzeWormholeFileSession *s,uint8_t *json,size_t json_cap);

/* Consume one decrypted numeric mailbox application payload. Receiver emits
 * its relay hint and file_ack as their triggering peer messages arrive. */
int UzeWormholeFileSessionApp(UzeWormholeFileSession *s,const uint8_t *app,size_t app_len,
                              uint8_t *json,size_t json_cap);
int UzeWormholeFileSessionReady(const UzeWormholeFileSession *s);

/* Close rendezvous (allowed once enough Transit information is known), derive
 * the Transit key while it is still available, then open relay-v1 at 115200. */
UzeWormholeTransitResult UzeWormholeFileSessionOpenTransit(UzeWormholeFileSession *s,
    uint8_t *json,size_t json_cap,uint8_t *body,size_t body_cap,
    uint16_t mailbox_close_frames,uint16_t cmd_frames,uint16_t connect_frames,
    uint16_t transit_frames);

UzeWormholeTransitResult UzeWormholeFileSessionTransfer(UzeWormholeFileSession *s,
    UzeWormholeFileReadFn read_fn,void *read_ctx,UzeWormholeFileWriteFn write_fn,void *write_ctx,
    UzeWormholeFileProgressFn progress,void *progress_ctx,
    uint8_t frame[UW_TRANSIT_FRAME_MAX],uint16_t timeout_frames);

UzeWormholeTransitResult UzeWormholeFileSessionCloseTransit(UzeWormholeFileSession *s,
    uint16_t command_frames,uint16_t settle_frames);

#endif
