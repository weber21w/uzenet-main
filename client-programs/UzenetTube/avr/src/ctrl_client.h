/*
 * ctrl_client.h - Zero-JSON binary control frame builder & parser for ATmega644.
 *
 * Frame format matches tls_server.py and uzenettube/protocol.py:
 *   [uint8 msg_type, uint16_le len, payload[len]] (3 + len <= 1,536 B)
 */
#ifndef CTRL_CLIENT_H
#define CTRL_CLIENT_H

#include <stdint.h>
#include "uzenettube_config.h"

typedef struct {
    uint8_t  proto_ver;
    uint8_t  flags;
    uint16_t tls_max_write;
    uint16_t audio_sr;
} UzenetTubePong;

typedef struct {
    uint8_t  status;
    uint8_t  audio_type;
    uint16_t duration_sec;
} UzenetTubePlayAck;

/* Frame builders — write complete [msg_type, len_lo, len_hi, payload...] into out_buf */
uint16_t ctrl_build_ping(uint8_t *out_buf);
uint16_t ctrl_build_search(uint8_t *out_buf, uint8_t max_results, const char *query);
uint16_t ctrl_build_thumb(uint8_t *out_buf, const char *video_id);
uint16_t ctrl_build_play(
    uint8_t *out_buf,
    const char *video_id,
    uint8_t target_kbps,
    uint8_t dither_u8,
    uint16_t start_sec
);
uint16_t ctrl_build_seek(uint8_t *out_buf, int16_t delta_sec);
uint16_t ctrl_build_stop(uint8_t *out_buf);

/* Response parsers — zero dynamic allocation, zero string parsing */
uint8_t ctrl_parse_pong(const uint8_t *payload, uint16_t len, UzenetTubePong *out);
uint8_t ctrl_parse_play_ack(const uint8_t *payload, uint16_t len, UzenetTubePlayAck *out);
uint8_t ctrl_parse_search_res(
    const uint8_t *payload,
    uint16_t len,
    UzenetTubeSearchEntry *entries,
    uint8_t max_entries
);

/*
 * Apply an incoming MSG_THUMB_DATA payload ([uint16_le byte_offset, slice...])
 * directly into the ATmega644's striped CCC framebuffer (ccc_fg/bg/pat_hi/pat_lo).
 * Returns total bytes written into the 2,304-byte framebuffer.
 */
uint16_t ctrl_apply_thumb_slice(const uint8_t *payload, uint16_t len);

#endif /* CTRL_CLIENT_H */
