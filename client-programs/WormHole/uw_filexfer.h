#ifndef UW_FILEXFER_H
#define UW_FILEXFER_H

#include <stddef.h>
#include <stdint.h>
#include "uw_sha256.h"
#include "uw_transit.h"

#define UW_FILEXFER_FILENAME_MAX 63u
#define UW_FILEXFER_HOST_MAX 63u
#define UW_FILEXFER_JSON_MAX 384u
#define UW_FILEXFER_ACK_MAX 104u

typedef struct {
    char relay_host[UW_FILEXFER_HOST_MAX+1u];
    uint16_t relay_port;
} uw_filexfer_relay;

typedef struct {
    char filename[UW_FILEXFER_FILENAME_MAX+1u];
    uint32_t filesize;
} uw_filexfer_offer;

typedef int (*uw_fx_read_fn)(void *ctx,uint8_t *dst,size_t cap,size_t *n);
typedef int (*uw_fx_write_fn)(void *ctx,const uint8_t *src,size_t n);
typedef int (*uw_fx_send_record_fn)(void *ctx,const uint8_t *src,size_t n);
typedef int (*uw_fx_recv_record_fn)(void *ctx,uint8_t *dst,size_t cap,size_t *n);

int uw_filexfer_build_transit_relay_only(const char *host,uint16_t port,
                                         uint8_t *out,size_t cap,size_t *out_len);
int uw_filexfer_parse_transit_relay(const uint8_t *json,size_t n,uw_filexfer_relay *relay);
int uw_filexfer_build_offer_file(const char *filename,uint32_t filesize,
                                 uint8_t *out,size_t cap,size_t *out_len);
int uw_filexfer_parse_offer_file(const uint8_t *json,size_t n,uw_filexfer_offer *offer);
int uw_filexfer_build_file_ack(uint8_t *out,size_t cap,size_t *out_len);
int uw_filexfer_parse_file_ack(const uint8_t *json,size_t n);
int uw_filexfer_build_transit_ack(const uint8_t sha256[32],uint8_t *out,size_t cap,size_t *out_len);
int uw_filexfer_parse_transit_ack(const uint8_t *json,size_t n,const uint8_t expected_sha256[32]);

/* Transfer exactly `filesize` bytes as <=512-byte Transit records. Sender then
 * waits for the receiver's Transit ack and verifies its SHA-256. */
int uw_filexfer_send_stream(uint32_t filesize,uw_fx_read_fn read_fn,void *read_ctx,
                            uw_fx_send_record_fn send_record,void *send_ctx,
                            uw_fx_recv_record_fn recv_record,void *recv_ctx,
                            uint8_t scratch[UW_TRANSIT_RECORD_MAX]);

/* Receive exactly `filesize` bytes, hash while writing, then send the JSON ack
 * as one Transit record. */
int uw_filexfer_receive_stream(uint32_t filesize,uw_fx_write_fn write_fn,void *write_ctx,
                               uw_fx_recv_record_fn recv_record,void *recv_ctx,
                               uw_fx_send_record_fn send_record,void *send_ctx,
                               uint8_t scratch[UW_TRANSIT_RECORD_MAX]);

#endif
