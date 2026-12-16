#ifndef UZENET_WORMHOLE_FILEXFER_H
#define UZENET_WORMHOLE_FILEXFER_H

#include <stddef.h>
#include <stdint.h>
#include "uzenet_wormhole_transit.h"
#include "../src/uw_filexfer.h"

typedef int (*UzeWormholeFileReadFn)(void *ctx,uint8_t *dst,size_t wanted,size_t *actual);
typedef int (*UzeWormholeFileWriteFn)(void *ctx,const uint8_t *src,size_t n);
typedef void (*UzeWormholeFileProgressFn)(void *ctx,uint32_t done,uint32_t total);

/* These bulk helpers require an already-negotiated Transit link. They use a
 * single 556-byte work buffer: file plaintext occupies frame[44..] while
 * sealing, and receive decrypts into frame[0..]. */
UzeWormholeTransitResult UzeWormholeSendFile(UzeWormholeTransitLink *link,
                                             uint32_t filesize,
                                             UzeWormholeFileReadFn read_fn,void *read_ctx,
                                             UzeWormholeFileProgressFn progress,void *progress_ctx,
                                             uint8_t frame[UW_TRANSIT_FRAME_MAX],
                                             uint16_t timeout_frames);

UzeWormholeTransitResult UzeWormholeReceiveFile(UzeWormholeTransitLink *link,
                                                uint32_t filesize,
                                                UzeWormholeFileWriteFn write_fn,void *write_ctx,
                                                UzeWormholeFileProgressFn progress,void *progress_ctx,
                                                uint8_t frame[UW_TRANSIT_FRAME_MAX],
                                                uint16_t timeout_frames);

#endif
