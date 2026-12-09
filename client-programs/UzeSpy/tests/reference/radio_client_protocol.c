#include "radio_client_protocol.h"

#include <string.h>


static uint16_t get_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint32_t ur_crc32_begin(void)
{
    return 0xffffffffu;
}

uint32_t ur_crc32_update(uint32_t state, const uint8_t *data, size_t len)
{
    if(!data && len) return state;
    while(len--){
        state ^= *data++;
        for(uint8_t bit = 0u; bit < 8u; ++bit)
            state = (state >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(state & 1u));
    }
    return state;
}

uint32_t ur_crc32_end(uint32_t state)
{
    return state ^ 0xffffffffu;
}

int ur_parse_update_info(const uint8_t *payload, uint8_t len, ur_update_info_t *info)
{
    if(!payload || !info || len < 13u || payload[0] != UR_MSG_VERSION) return -1;
    memset(info, 0, sizeof(*info));
    info->version = get_le32(payload + 1u);
    info->size = get_le32(payload + 5u);
    info->crc32 = get_le32(payload + 9u);
    uint8_t n = (uint8_t)(len - 13u);
    if(n >= sizeof(info->label)) n = (uint8_t)(sizeof(info->label) - 1u);
    if(n) memcpy(info->label, payload + 13u, n);
    info->label[n] = 0;
    return (info->version && info->size && info->size <= UR_PADDED_UZE_BYTES) ? 0 : -1;
}

int ur_parse_update_chunk(const uint8_t *payload, uint8_t len, ur_update_chunk_t *chunk)
{
    if(!payload || !chunk || len < 5u || payload[0] != UR_MSG_UPDATE_DATA) return -1;
    const uint8_t n = payload[3];
    if(n == 0u || n > UR_UPDATE_CHUNK_MAX || len != (uint8_t)(4u + n)) return -1;
    chunk->offset = get_le16(payload + 1u);
    chunk->length = n;
    chunk->data = payload + 4u;
    return 0;
}

int ur_parse_update_done(const uint8_t *payload, uint8_t len, ur_update_info_t *info)
{
    if(!payload || !info || len != 13u || payload[0] != UR_MSG_UPDATE_DONE) return -1;
    memset(info, 0, sizeof(*info));
    info->version = get_le32(payload + 1u);
    info->size = get_le32(payload + 5u);
    info->crc32 = get_le32(payload + 9u);
    return 0;
}


static void adapt_after_sample(uint8_t *slope, uint8_t *up_count,
                               uint8_t *down_count, uint8_t *neutral_count)
{
    if(++(*neutral_count) == 4u){
        *up_count = 0u;
        *down_count = 0u;
        *neutral_count = 0u;
        if(*slope > 2u) --(*slope);
    }
    if(*up_count == 2u || *down_count == 2u){
        *up_count = 0u;
        *down_count = 0u;
        *neutral_count = 0u;
        if(*slope < 16u) ++(*slope);
    }
}

static uint8_t decode_one(uint8_t code, uint8_t *accum, uint8_t *slope,
                          uint8_t *up_count, uint8_t *down_count,
                          uint8_t *neutral_count)
{
    if(code & 2u){
        *accum = (uint8_t)(*accum + *slope);
        ++(*up_count);
        *down_count = 0u;
    }else{
        *accum = (uint8_t)(*accum - *slope);
        ++(*down_count);
        *up_count = 0u;
    }

    if(code & 1u){
        *accum = (uint8_t)(*accum + (*slope / 2u));
        ++(*up_count);
        *down_count = 0u;
    }else{
        *accum = (uint8_t)(*accum - (*slope / 2u));
        ++(*down_count);
        *up_count = 0u;
    }

    adapt_after_sample(slope, up_count, down_count, neutral_count);
    return *accum;
}

uint8_t ur_decode_audio_packet(const uint8_t *packet, uint8_t packet_len,
                               ur_sample_sink_fn sink, void *opaque)
{
    if(!packet || !sink || packet_len < UR_AUDIO_HEADER || packet[0] != UR_MSG_AUDIO)
        return 0u;

    const uint8_t count = packet[1];
    if(count == 0u || count > UR_MAX_AUDIO_SAMPLES) return 0u;
    const uint8_t encoded = (uint8_t)((count + 3u) / 4u);
    if(packet_len != (uint8_t)(UR_AUDIO_HEADER + encoded)) return 0u;

    uint8_t accum = packet[2];
    uint8_t slope = packet[3];
    if(slope < 2u || slope > 16u) return 0u;

    uint8_t up = 0u, down = 0u, neutral = 0u, out = 0u;
    for(uint8_t b = 0u; b < encoded && out < count; ++b){
        const uint8_t packed = packet[UR_AUDIO_HEADER + b];
        for(uint8_t j = 0u; j < 4u && out < count; ++j){
            const uint8_t code = (uint8_t)((packed >> (j * 2u)) & 3u);
            sink(opaque, decode_one(code, &accum, &slope, &up, &down, &neutral));
            ++out;
        }
    }
    return out;
}

enum {
    ROOM_WAIT_TAG = 0,
    ROOM_WAIT_LEN = 1,
    ROOM_WAIT_PAYLOAD = 2,
    ROOM_SKIP_PAYLOAD = 3
};

void ur_room_parser_init(ur_room_parser_t *p, ur_tunnel_message_fn on_message,
                         void *opaque)
{
    memset(p, 0, sizeof(*p));
    p->on_message = on_message;
    p->opaque = opaque;
}

void ur_room_parser_reset(ur_room_parser_t *p)
{
    ur_tunnel_message_fn cb = p->on_message;
    void *opaque = p->opaque;
    memset(p, 0, sizeof(*p));
    p->on_message = cb;
    p->opaque = opaque;
}

void ur_room_parser_feed(ur_room_parser_t *p, uint8_t byte)
{
    if(!p) return;

    if(!p->logged_in){
        if(p->login_pos == 0u && byte != UR_ROOM_RSVP_RESULT){
            ++p->malformed;
            return;
        }
        p->login[p->login_pos++] = byte;
        if(p->login_pos == sizeof(p->login)){
            p->logged_in = 1u;
            p->frame_state = ROOM_WAIT_TAG;
        }
        return;
    }

    switch(p->frame_state){
    case ROOM_WAIT_TAG:
        if((byte & 0xF8u) != 0xF0u){
            ++p->malformed;
            return;
        }
        p->frame_tunnel = (uint8_t)(byte & 7u);
        p->frame_state = ROOM_WAIT_LEN;
        break;
    case ROOM_WAIT_LEN:
        p->frame_len = byte;
        p->frame_pos = 0u;
        if(byte == 0u){
            if(p->on_message) p->on_message(p->opaque, p->frame_tunnel, p->frame_payload, 0u);
            p->frame_state = ROOM_WAIT_TAG;
        }else if(byte > UR_MAX_TUNNEL_PAYLOAD){
            ++p->malformed;
            p->frame_state = ROOM_SKIP_PAYLOAD;
        }else{
            p->frame_state = ROOM_WAIT_PAYLOAD;
        }
        break;
    case ROOM_WAIT_PAYLOAD:
        p->frame_payload[p->frame_pos++] = byte;
        if(p->frame_pos == p->frame_len){
            if(p->on_message)
                p->on_message(p->opaque, p->frame_tunnel, p->frame_payload, p->frame_len);
            p->frame_state = ROOM_WAIT_TAG;
        }
        break;
    default: /* ROOM_SKIP_PAYLOAD */
        if(++p->frame_pos == p->frame_len) p->frame_state = ROOM_WAIT_TAG;
        break;
    }
}

enum { ESP_TEXT = 0, ESP_HEADER = 1, ESP_PAYLOAD = 2 };

void ur_esp_ipd_parser_init(ur_esp_ipd_parser_t *p, ur_tcp_byte_fn on_tcp_byte,
                            void *opaque)
{
    memset(p, 0, sizeof(*p));
    p->on_tcp_byte = on_tcp_byte;
    p->opaque = opaque;
}

uint8_t ur_esp_ipd_parser_feed(ur_esp_ipd_parser_t *p, uint8_t byte)
{
    static const uint8_t prefix[] = { '+', 'I', 'P', 'D', ',' };
    if(!p) return UR_ESP_EVENT_NONE;

    if(p->state == ESP_PAYLOAD){
        if(p->on_tcp_byte) p->on_tcp_byte(p->opaque, byte);
        if(p->payload_left && --p->payload_left == 0u) p->state = ESP_TEXT;
        return UR_ESP_EVENT_NONE;
    }

    if(p->state == ESP_HEADER){
        if(byte >= '0' && byte <= '9'){
            uint32_t *v = p->commas ? &p->second_number : &p->first_number;
            if(*v < 1000000u) *v = (*v * 10u) + (uint32_t)(byte - '0');
            return UR_ESP_EVENT_NONE;
        }
        if(byte == ',' && p->commas == 0u){
            p->commas = 1u;
            return UR_ESP_EVENT_NONE;
        }
        if(byte == ':'){
            p->payload_left = p->commas ? p->second_number : p->first_number;
            p->state = p->payload_left ? ESP_PAYLOAD : ESP_TEXT;
            p->prefix_pos = 0u;
            return UR_ESP_EVENT_NONE;
        }
        p->state = ESP_TEXT;
        p->prefix_pos = 0u;
        return UR_ESP_EVENT_NONE;
    }

    /* AT text mode: detect the binary +IPD envelope without looking inside its payload. */
    if(byte == prefix[p->prefix_pos]){
        if(++p->prefix_pos == sizeof(prefix)){
            p->state = ESP_HEADER;
            p->prefix_pos = 0u;
            p->commas = 0u;
            p->first_number = 0u;
            p->second_number = 0u;
        }
    }else{
        p->prefix_pos = (byte == prefix[0]) ? 1u : 0u;
    }

    return byte == '>' ? UR_ESP_EVENT_PROMPT : UR_ESP_EVENT_NONE;
}
