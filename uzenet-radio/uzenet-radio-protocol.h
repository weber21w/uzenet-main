#ifndef UZENET_RADIO_PROTOCOL_H
#define UZENET_RADIO_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UZENET_RADIO_TUNNEL_ID       1u
#define UZENET_RADIO_PROTOCOL_VERSION 5u
#define UZENET_RADIO_CAPABILITIES_LEN 8u

#define UZENET_RADIO_FEATURE_ADAPTIVE      0x0001u
#define UZENET_RADIO_FEATURE_BUFFER_TELEMETRY     0x0002u
#define UZENET_RADIO_FEATURE_METADATA      0x0004u
#define UZENET_RADIO_FEATURE_LISTS         0x0008u
#define UZENET_RADIO_FEATURE_SETTINGS      0x0010u
#define UZENET_RADIO_FEATURE_DIAGNOSTICS   0x0020u
#define UZENET_RADIO_FEATURE_HISTORY       0x0040u
#define UZENET_RADIO_FEATURE_FALLBACK      0x0080u
#define UZENET_RADIO_FEATURE_HEALTH        0x0100u
#define UZENET_RADIO_FEATURE_BUTTONS       0x0200u
#define UZENET_RADIO_FEATURE_SPECTRUM      0x0400u
#define UZENET_RADIO_MSG_SPECTRUM          ((uint8_t)'G')
#define UZENET_RADIO_FEATURE_CREDIT 0x0800u
#define UZENET_RADIO_FEATURE_HIGH_DEPTH 0x1000u
#define UZENET_RADIO_FEATURE_PCM8 0x2000u
#define UZENET_RADIO_FEATURE_COMPACT_PCM 0x4000u
#define UZENET_RADIO_FEATURE_ACK_SYNC 0x8000u
#define UZENET_RADIO_MSG_ACK_SYNC ((uint8_t)'Z')
#define UZENET_RADIO_FEATURE_ALL           0xffffu
#define UZENET_RADIO_SAMPLE_RATE     15720u
#define UZENET_RADIO_SAMPLE_RATE_HIGH 31469u
#define UZENET_RADIO_SAMPLE_RATE_47 47203u
#define UZENET_RADIO_AUDIO_RATE_HIGH  0x80u
#define UZENET_RADIO_AUDIO_BITS_MASK  0x0fu
#define UZENET_RADIO_AUDIO_RESERVED   0x30u
#define UZENET_RADIO_AUDIO_RATE_47 0x40u
#define UZENET_RADIO_MAX_TUNNEL      255u
#define UZENET_RADIO_MAX_SAMPLES     240u
#define UZENET_RADIO_AUDIO_HEADER    5u
#define UZENET_RADIO_MIN_BITS        1u
#define UZENET_RADIO_MAX_BITS        8u
#define UZENET_RADIO_MAX_AUDIO_BYTES 245u
#define UZENET_RADIO_WIDE_AUDIO_BYTES 128u
#define UZENET_RADIO_MAX_TUNNEL_PAYLOAD 255u
#define UZENET_RADIO_COMPACT_TUNNEL_PAYLOAD 144u
#define UZENET_RADIO_MSG_AUDIO_SPECTRUM ((uint8_t)'X')
#define UZENET_RADIO_AUDIO_SPECTRUM_PREFIX 9u
#define UZENET_RADIO_MSG_SPECTRUM32 ((uint8_t)'g')
#define UZENET_RADIO_MSG_AUDIO_SPECTRUM32 ((uint8_t)'Y')
#define UZENET_RADIO_AUDIO_SPECTRUM32_PREFIX 17u
#define UZENET_RADIO_LEGACY_AUDIO_BYTES 80u

#define UZENET_RADIO_MSG_AUDIO       ((uint8_t)'A')
#define UZENET_RADIO_MSG_BUFFER      ((uint8_t)'B')
/* Existing buffer flags byte: software overflow, parity, overrun, framing. */
#define UZENET_RADIO_BUFFER_UART_OVERFLOW 0x08u
#define UZENET_RADIO_BUFFER_UART_PARITY   0x20u
#define UZENET_RADIO_BUFFER_UART_OVERRUN  0x40u
#define UZENET_RADIO_BUFFER_UART_FRAMING  0x80u
#define UZENET_RADIO_BUFFER_UART_MASK     0xe8u
#define UZENET_RADIO_MSG_STATUS      ((uint8_t)'S')
#define UZENET_RADIO_MSG_METADATA    ((uint8_t)'M')
#define UZENET_RADIO_MSG_STATION     ((uint8_t)'N')
#define UZENET_RADIO_MSG_RESULT      ((uint8_t)'R')
#define UZENET_RADIO_MSG_RESULT_END  ((uint8_t)'L')
#define UZENET_RADIO_MSG_FAVORITE    ((uint8_t)'F')
#define UZENET_RADIO_MSG_FAVORITE_END ((uint8_t)'E')
#define UZENET_RADIO_MSG_RECENT      ((uint8_t)'H')
#define UZENET_RADIO_MSG_RECENT_END  ((uint8_t)'J')
#define UZENET_RADIO_MSG_DIAGNOSTIC  ((uint8_t)'D')
#define UZENET_RADIO_MSG_TRACK       ((uint8_t)'T')
#define UZENET_RADIO_MSG_TRACK_END   ((uint8_t)'K')
#define UZENET_RADIO_MSG_SETTINGS    ((uint8_t)'P')
#define UZENET_RADIO_MSG_CAPABILITIES ((uint8_t)'V')
#define UZENET_RADIO_MSG_BUTTON       ((uint8_t)'Q')
#define UZENET_RADIO_MSG_BUTTON_END   ((uint8_t)'W')

#define UZENET_RADIO_STATUS_OK       0u
#define UZENET_RADIO_STATUS_ERROR    1u
#define UZENET_RADIO_STATUS_INFO     2u
#define UZENET_RADIO_STATUS_IDLE     3u

/*
 * Variable-width adaptive delta state. The packet header stores the predictor,
 * slope and active bit depth at the start of every packet. Streak counters reset
 * at packet boundaries, making every packet independently decodable.
 */
typedef struct {
    uint8_t accum;
    uint8_t slope;
} uzenet_radio_adpcm_state_t;

void uzenet_radio_adpcm_reset(uzenet_radio_adpcm_state_t *state);

/* Largest sample count for the wide or legacy payload budget. */
size_t uzenet_radio_adpcm_max_samples(uint8_t bits);
size_t uzenet_radio_adpcm_max_samples_for_bytes(uint8_t bits, size_t bytes);

/*
 * Wire format:
 *   byte 0: 'A'
 *   byte 1: decoded sample count (1..240)
 *   byte 2: depth (bits 0..3: 1..7 ADPCM, 8 unsigned PCM), bit 7: 31469 Hz; otherwise 15720 Hz
 *   PCM8: bytes 3/4 are CRC16-CCITT-FALSE; bytes 5.. are raw samples.
 *   ADPCM byte 3: initial predictor/accumulator (unsigned 8-bit PCM)
 *   byte 4: initial slope
 *   byte 5..: little-endian packed codes, oldest code in the low bits
 *
 * Returns encoded packet size, or 0 on invalid input / insufficient space.
 */
size_t uzenet_radio_adpcm_encode_packet(uzenet_radio_adpcm_state_t *state,
                                         uint8_t bits,
                                         const uint8_t *pcm,
                                         size_t sample_count,
                                         uint8_t *packet,
                                         size_t packet_capacity);

/* Returns decoded sample count, or 0 if the packet is malformed. */
size_t uzenet_radio_adpcm_decode_packet(const uint8_t *packet,
                                         size_t packet_len,
                                         uint8_t *pcm,
                                         size_t pcm_capacity,
                                         uzenet_radio_adpcm_state_t *end_state,
                                         uint8_t *bits_out);

#ifdef __cplusplus
}
#endif

#endif
