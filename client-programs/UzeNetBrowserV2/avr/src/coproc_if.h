/*
 * coproc_if.h - UzeNet Coprocessor + UMX1 transport interface for UzeNetBrowser v2.
 */
#ifndef COPROC_IF_H
#define COPROC_IF_H

#include <stdint.h>

void coproc_init(void);
uint8_t coproc_is_ready(void);
uint8_t coproc_is_turbo(void);

/* Send a raw Stream-0 framed message ([msg_type, len_u16_le, payload...]) */
void coproc_send_raw(const uint8_t *frame, uint16_t len);

/* Receive a Stream-0 message header & payload */
uint8_t coproc_recv_header(uint8_t *msg_type, uint16_t *payload_len, uint16_t timeout_ms);
uint8_t coproc_recv_payload(uint8_t *dst, uint16_t len, uint16_t max_dst);

/* Stream a BMSG_FRAME_SLICE directly into SPI RAM FB rows 2..33 (keyframe OR delta!).
 * Sets *out_fb_mode (0 or 1) and *out_is_last (0 or 1).
 * Caller must ensure g_video_spi_enable == 0 while SPI RAM writes happen. */
uint8_t coproc_recv_vp_slice_direct(uint16_t payload_len, uint8_t *out_fb_mode, uint8_t *out_is_last);

/* Stream-1 embedded video helpers */
void coproc_enter_stream_mode(uint16_t ubrr_val);
void coproc_exit_stream_mode(void);
void coproc_set_stream_rate(uint8_t kbps);

#endif /* COPROC_IF_H */
