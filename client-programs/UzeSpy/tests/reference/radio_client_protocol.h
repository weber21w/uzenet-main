#ifndef UZENET_RADIO_CLIENT_PROTOCOL_H
#define UZENET_RADIO_CLIENT_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define UR_TUNNEL_RADIO        1u
#define UR_ROOM_RSVP_RESULT    0x36u
#define UR_MAX_TUNNEL_PAYLOAD  80u
#define UR_MAX_AUDIO_SAMPLES   240u
#define UR_AUDIO_HEADER        4u
#define UR_MSG_AUDIO           ((uint8_t)'A')
#define UR_MSG_STATUS          ((uint8_t)'S')
#define UR_MSG_METADATA        ((uint8_t)'M')
#define UR_MSG_RESULT          ((uint8_t)'R')
#define UR_MSG_RESULT_END      ((uint8_t)'L')
#define UR_MSG_FAVORITE        ((uint8_t)'F')
#define UR_MSG_FAVORITE_END    ((uint8_t)'E')
#define UR_MSG_VERSION         ((uint8_t)'V')
#define UR_MSG_UPDATE_DATA     ((uint8_t)'U')
#define UR_MSG_UPDATE_DONE     ((uint8_t)'D')
#define UR_UPDATE_CHUNK_MAX    64u
#define UR_PADDED_UZE_BYTES    61952UL

#define UR_STATUS_OK            0u
#define UR_STATUS_ERROR         1u
#define UR_STATUS_INFO          2u
#define UR_STATUS_IDLE          3u


typedef struct {
    uint32_t version;
    uint32_t size;
    uint32_t crc32;
    char label[32];
} ur_update_info_t;

typedef struct {
    uint16_t offset;
    uint8_t length;
    const uint8_t *data;
} ur_update_chunk_t;

uint32_t ur_crc32_begin(void);
uint32_t ur_crc32_update(uint32_t state, const uint8_t *data, size_t len);
uint32_t ur_crc32_end(uint32_t state);
int ur_parse_update_info(const uint8_t *payload, uint8_t len, ur_update_info_t *info);
int ur_parse_update_chunk(const uint8_t *payload, uint8_t len, ur_update_chunk_t *chunk);
int ur_parse_update_done(const uint8_t *payload, uint8_t len, ur_update_info_t *info);

typedef void (*ur_sample_sink_fn)(void *opaque, uint8_t sample);
typedef void (*ur_tunnel_message_fn)(void *opaque, uint8_t tunnel,
                                     const uint8_t *payload, uint8_t length);
typedef void (*ur_tcp_byte_fn)(void *opaque, uint8_t byte);

/* Decode one packet-local 2-bit ADPCM audio message into a streaming sink.
 * Returns the number of decoded samples, or zero if the packet is malformed. */
uint8_t ur_decode_audio_packet(const uint8_t *packet, uint8_t packet_len,
                               ur_sample_sink_fn sink, void *opaque);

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
