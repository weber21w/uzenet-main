#ifndef UZENET_RADIO_CLIENT_PROTOCOL_H
#define UZENET_RADIO_CLIENT_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define UR_TUNNEL_RADIO        1u
#define UR_TUNNEL_UPDATER      5u
#define UR_PROTOCOL_VERSION     5u
#define UR_CAPABILITIES_LEN      8u

#define UR_FEATURE_ADAPTIVE      0x0001u
#define UR_FEATURE_BUFFER_TELEMETRY     0x0002u
#define UR_FEATURE_METADATA      0x0004u
#define UR_FEATURE_LISTS         0x0008u
#define UR_FEATURE_SETTINGS      0x0010u
#define UR_FEATURE_DIAGNOSTICS   0x0020u
#define UR_FEATURE_HISTORY       0x0040u
#define UR_FEATURE_FALLBACK      0x0080u
#define UR_FEATURE_HEALTH        0x0100u
#define UR_FEATURE_BUTTONS       0x0200u
#define UR_FEATURE_SPECTRUM      0x0400u
#define UR_MSG_SPECTRUM          ((uint8_t)'G')
#define UR_FEATURE_CREDIT 0x0800u
#define UR_FEATURE_HIGH_DEPTH 0x1000u
#define UR_FEATURE_PCM8 0x2000u
#define UR_FEATURE_COMPACT_PCM 0x4000u
#define UR_FEATURE_ACK_SYNC 0x8000u
#define UR_MSG_ACK_SYNC ((uint8_t)'Z')
#define UR_FEATURE_ALL           0xffffu
#define UR_ROOM_RSVP_RESULT    0x36u

#define UR_UPDATER_CMD_CHECK       0x01u
#define UR_UPDATER_MSG_CHECK       ((uint8_t)'C')
#define UR_UPDATER_CHECK_MISSING      0u
#define UR_UPDATER_CHECK_CURRENT      1u
#define UR_UPDATER_CHECK_UPDATE       2u
#define UR_UPDATER_CHECK_LOCAL_NEWER  3u
#define UR_UPDATER_CHECK_RESPONSE_LEN 6u
#define UR_MAX_TUNNEL_PAYLOAD  144u
#define UR_MAX_AUDIO_SAMPLES   240u
#define UR_AUDIO_HEADER        5u
#define UR_MIN_AUDIO_BITS      1u
#define UR_MAX_AUDIO_BITS      8u
#define UR_AUDIO_RATE_HIGH 0x80u
#define UR_AUDIO_BITS_MASK 0x0fu
#define UR_AUDIO_RESERVED 0x30u
#define UR_AUDIO_RATE_47 0x40u

#define UR_MSG_AUDIO           ((uint8_t)'A')
#define UR_MSG_AUDIO_SPECTRUM  ((uint8_t)'X')
#define UR_AUDIO_SPECTRUM_PREFIX 9u
#define UR_MSG_SPECTRUM32 ((uint8_t)'g')
#define UR_MSG_AUDIO_SPECTRUM32 ((uint8_t)'Y')
#define UR_AUDIO_SPECTRUM32_PREFIX 17u
#define UR_MSG_BUFFER          ((uint8_t)'B')
/* Buffer byte 11: bit 0 playing, bit 1 paused, bit 2 bench GPIO diagnostic.
 * Remaining diagnostics do not alter the 16-byte report or credit counter. */
#define UR_BUFFER_UART_OVERFLOW 0x08u
#define UR_BUFFER_UART_PARITY   0x20u
#define UR_BUFFER_UART_OVERRUN  0x40u
#define UR_BUFFER_UART_FRAMING  0x80u
#define UR_MSG_STATUS          ((uint8_t)'S')
#define UR_MSG_METADATA        ((uint8_t)'M')
#define UR_MSG_STATION         ((uint8_t)'N')
#define UR_MSG_RESULT          ((uint8_t)'R')
#define UR_MSG_RESULT_END      ((uint8_t)'L')
#define UR_MSG_FAVORITE        ((uint8_t)'F')
#define UR_MSG_FAVORITE_END    ((uint8_t)'E')
#define UR_MSG_RECENT          ((uint8_t)'H')
#define UR_MSG_RECENT_END      ((uint8_t)'J')
#define UR_MSG_DIAGNOSTIC      ((uint8_t)'D')
#define UR_MSG_TRACK           ((uint8_t)'T')
#define UR_MSG_TRACK_END       ((uint8_t)'K')
#define UR_MSG_SETTINGS        ((uint8_t)'P')
#define UR_MSG_BUTTON          ((uint8_t)'Q')
#define UR_MSG_BUTTON_END      ((uint8_t)'W')
#define UR_MSG_CAPABILITIES    ((uint8_t)'V')

#define UR_STATUS_OK            0u
#define UR_STATUS_ERROR         1u
#define UR_STATUS_INFO          2u
#define UR_STATUS_IDLE          3u

typedef void (*ur_sample_sink_fn)(void *opaque, uint8_t sample);
typedef void (*ur_tunnel_message_fn)(void *opaque, uint8_t tunnel,
                                     const uint8_t *payload, uint8_t length);
typedef void (*ur_tcp_byte_fn)(void *opaque, uint8_t byte);

/* Decode one 1..7-bit ADPCM or CRC-checked unsigned PCM8 audio packet. */
uint8_t ur_decode_audio_packet(const uint8_t *packet, uint8_t packet_len,
                               ur_sample_sink_fn sink, void *opaque,
                               uint8_t *bits_out);

typedef struct {
    uint8_t logged_in;
    uint8_t login_pos;
    uint8_t login[10];
    uint8_t frame_state;
    uint8_t frame_tunnel;
    uint8_t frame_len;
    uint8_t frame_pos;
    uint8_t frame_payload[UR_MAX_TUNNEL_PAYLOAD];
    uint16_t malformed;
    ur_tunnel_message_fn on_message;
    void *opaque;
} ur_room_parser_t;

void ur_room_parser_init(ur_room_parser_t *p, ur_tunnel_message_fn on_message,
                         void *opaque);
void ur_room_parser_reset(ur_room_parser_t *p);
void ur_room_parser_feed(ur_room_parser_t *p, uint8_t byte);

#define UR_ESP_EVENT_NONE   0u
#define UR_ESP_EVENT_PROMPT 1u

typedef struct {
    uint8_t state;
    uint8_t prefix_pos;
    uint8_t commas;
    uint32_t first_number;
    uint32_t second_number;
    uint32_t payload_left;
    ur_tcp_byte_fn on_tcp_byte;
    void *opaque;
} ur_esp_ipd_parser_t;

void ur_esp_ipd_parser_init(ur_esp_ipd_parser_t *p, ur_tcp_byte_fn on_tcp_byte,
                            void *opaque);
uint8_t ur_esp_ipd_parser_feed(ur_esp_ipd_parser_t *p, uint8_t byte);

#endif
