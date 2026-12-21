/*
 * ctrl_client.c - Zero-JSON binary control protocol codec for ATmega644.
 */
#include "ctrl_client.h"
#include "stream_decoder.h"
#include <string.h>

static inline void put_u16le(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)(v & 0xFF);
    dst[1] = (uint8_t)((v >> 8) & 0xFF);
}

static inline uint16_t get_u16le(const uint8_t *src) {
    return (uint16_t)src[0] | ((uint16_t)src[1] << 8);
}

static inline void put_hdr(uint8_t *out, uint8_t msg_type, uint16_t payload_len) {
    out[0] = msg_type;
    put_u16le(out + 1, payload_len);
}

uint16_t ctrl_build_ping(uint8_t *out_buf) {
    put_hdr(out_buf, MSG_PING, 0);
    return 3;
}

uint16_t ctrl_build_search(uint8_t *out_buf, uint8_t max_results, const char *query) {
    size_t qlen = strlen(query);
    if (qlen > 64) qlen = 64;
    uint16_t plen = (uint16_t)(2 + qlen);
    put_hdr(out_buf, MSG_SEARCH, plen);
    out_buf[3] = max_results;
    out_buf[4] = (uint8_t)qlen;
    memcpy(out_buf + 5, query, qlen);
    return (uint16_t)(3 + plen);
}

uint16_t ctrl_build_thumb(uint8_t *out_buf, const char *video_id) {
    size_t slen = strlen(video_id);
    if (slen > 128) slen = 128;
    uint16_t plen = (uint16_t)(1 + slen);
    put_hdr(out_buf, MSG_THUMB, plen);
    out_buf[3] = (uint8_t)slen;
    memcpy(out_buf + 4, video_id, slen);
    return (uint16_t)(3 + plen);
}

uint16_t ctrl_build_play(
    uint8_t *out_buf,
    const char *video_id,
    uint8_t target_kbps,
    uint8_t dither_u8,
    uint16_t start_sec
) {
    size_t slen = strlen(video_id);
    if (slen > 128) slen = 128;
    uint16_t plen = (uint16_t)(5 + slen);
    put_hdr(out_buf, MSG_PLAY, plen);
    out_buf[3] = target_kbps;
    out_buf[4] = dither_u8;
    put_u16le(out_buf + 5, start_sec);
    out_buf[7] = (uint8_t)slen;
    memcpy(out_buf + 8, video_id, slen);
    return (uint16_t)(3 + plen);
}

uint16_t ctrl_build_seek(uint8_t *out_buf, int16_t delta_sec) {
    put_hdr(out_buf, MSG_SEEK, 2);
    put_u16le(out_buf + 3, (uint16_t)delta_sec);
    return 5;
}

uint16_t ctrl_build_stop(uint8_t *out_buf) {
    put_hdr(out_buf, MSG_STOP, 0);
    return 3;
}

uint8_t ctrl_parse_pong(const uint8_t *payload, uint16_t len, UzenetTubePong *out) {
    if (len < 6) return 0;
    out->proto_ver     = payload[0];
    out->flags         = payload[1];
    out->tls_max_write = get_u16le(payload + 2);
    out->audio_sr      = get_u16le(payload + 4);
    return 1;
}

uint8_t ctrl_parse_play_ack(const uint8_t *payload, uint16_t len, UzenetTubePlayAck *out) {
    if (len < 4) return 0;
    out->status       = payload[0];
    out->audio_type   = payload[1];
    out->duration_sec = get_u16le(payload + 2);
    return 1;
}

uint8_t ctrl_parse_search_res(
    const uint8_t *payload,
    uint16_t len,
    UzenetTubeSearchEntry *entries,
    uint8_t max_entries
) {
    if (len < 1) return 0;
    uint8_t count = payload[0];
    uint8_t out_n = 0;
    uint16_t off = 1;
    for (uint8_t i = 0; i < count && out_n < max_entries; i++) {
        if ((uint16_t)(off + 48) > len) break;
        memcpy(entries[out_n].video_id, payload + off, 12);
        entries[out_n].video_id[11] = '\0';
        memcpy(entries[out_n].title, payload + off + 12, 32);
        entries[out_n].title[31] = '\0';
        entries[out_n].duration_sec = get_u16le(payload + off + 44);
        entries[out_n].reserved     = get_u16le(payload + off + 46);
        off += 48;
        out_n++;
    }
    return out_n;
}

uint16_t ctrl_apply_thumb_slice(const uint8_t *payload, uint16_t len) {
    if (len < 2) return 0;
    uint16_t off = get_u16le(payload);
    uint16_t data_len = (uint16_t)(len - 2);
    const uint8_t *src = payload + 2;
    if (off >= KEYFRAME_BYTES) return 0;
    if ((uint32_t)off + data_len > KEYFRAME_BYTES) {
        data_len = (uint16_t)(KEYFRAME_BYTES - off);
    }
    spiram_raw_write(SPIRAM_FB_BASE + off, src, data_len);
    return data_len;
}
