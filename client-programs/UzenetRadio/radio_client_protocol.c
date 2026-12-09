#include "radio_client_protocol.h"
#include "../../uzenet-common/uzenet-radio-pcm.h"

#include <string.h>

#define ADPCM_MIN_SLOPE 2u
#define ADPCM_MAX_SLOPE 127u

static inline __attribute__((always_inline)) uint8_t clamp_u8(int16_t v)
{
    if(v < 0) return 0u;
    if(v > 255) return 255u;
    return (uint8_t)v;
}

static inline __attribute__((always_inline)) int16_t code_delta(uint8_t code, uint8_t bits, uint8_t slope)
{
    /* Codes are bounded to seven bits. Multiply unsigned 8-bit magnitude by
     * slope so AVR uses one MUL, rather than a signed 16-bit multiply and
     * absolute-value path for every sample. Rounding stays wire-identical. */
    const uint8_t levels = (uint8_t)(1u << bits);
    const uint8_t half = levels >> 1;
    const uint8_t positive = (code & half) != 0u;
    const uint8_t magnitude = positive ? (uint8_t)(2u * code + 1u - levels)
                                       : (uint8_t)(levels - 1u - 2u * code);
    uint8_t delta = (uint8_t)(((uint16_t)magnitude * slope + half) >> bits);
    if(!delta) delta = 1u;
    return positive ? (int16_t)delta : -(int16_t)delta;
}

static inline __attribute__((always_inline)) void adapt_after_sample(uint8_t code, uint8_t bits, uint8_t *slope,
                               uint8_t *last_sign, uint8_t *sign_run,
                               uint8_t *quiet_count)
{
    const uint8_t sign = (code & (1u << (bits - 1u))) != 0u;
    if(*sign_run && sign == *last_sign) ++(*sign_run);
    else { *last_sign = sign; *sign_run = 1u; }

    if(++(*quiet_count) >= 4u){
        *quiet_count = 0u;
        *sign_run = 0u;
        if(*slope > ADPCM_MIN_SLOPE) --(*slope);
    }
    if(*sign_run >= 2u){
        *sign_run = 0u;
        *quiet_count = 0u;
        if(*slope < ADPCM_MAX_SLOPE) ++(*slope);
    }
}

/* Byte-aligned depths avoid variable-width unpack shifts on AVR. */
static inline __attribute__((always_inline)) void decode_aligned_samples(
    const uint8_t *packet,uint8_t count,uint8_t bits,ur_sample_sink_fn sink,void *opaque)
{
    uint8_t accum=packet[3],slope=packet[4],codes=0;
    uint8_t last_sign=0,sign_run=0,quiet_count=0;
    const uint8_t per_byte=8u/bits;
    for(uint8_t i=0;i<count;++i){
        if(!(i&(per_byte-1u)))codes=packet[UR_AUDIO_HEADER+i/per_byte];
        uint8_t code=codes&((1u<<bits)-1u);codes>>=bits;
        accum=clamp_u8((int16_t)accum+code_delta(code,bits,slope));
        sink(opaque,accum);
        adapt_after_sample(code,bits,&slope,&last_sign,&sign_run,&quiet_count);
    }
}

/* Constant-depth instances let AVR-GCC use fixed shifts instead of rebuilding
 * the quantizer and looping over variable shifts for every sample. */
static inline __attribute__((always_inline)) void decode_samples(
    const uint8_t *packet, uint8_t count, uint8_t bits,
    ur_sample_sink_fn sink, void *opaque)
{
    uint8_t accum = packet[3], slope = packet[4];
    uint8_t last_sign = 0u, sign_run = 0u, quiet_count = 0u;
    uint16_t packed = 0u;
    uint8_t available = 0u, in = UR_AUDIO_HEADER;
    for(uint8_t out = 0u; out < count; ++out){
        if(available < bits){
            packed |= (uint16_t)packet[in++] << available;
            available += 8u;
        }
        const uint8_t code = packed & ((1u << bits) - 1u);
        packed >>= bits;
        available -= bits;
        accum = clamp_u8((int16_t)accum + code_delta(code, bits, slope));
        sink(opaque, accum);
        adapt_after_sample(code, bits, &slope, &last_sign, &sign_run, &quiet_count);
    }
}

#ifdef UR_INLINE_DECODER
__attribute__((always_inline)) inline
#endif
uint8_t ur_decode_audio_packet(const uint8_t *packet, uint8_t packet_len,
                               ur_sample_sink_fn sink, void *opaque,
                               uint8_t *bits_out)
{
    if(!packet || !sink || packet_len < UR_AUDIO_HEADER || packet[0] != UR_MSG_AUDIO)
        return 0u;

    const uint8_t count = packet[1];
    const uint8_t bits = packet[2] & UR_AUDIO_BITS_MASK;
    if(packet[2] & UR_AUDIO_RESERVED) return 0u;
    if(bits < UR_MIN_AUDIO_BITS || bits > UR_MAX_AUDIO_BITS || count == 0u)
        return 0u;

    uint16_t max_samples = (uint16_t)(((UR_MAX_TUNNEL_PAYLOAD - UR_AUDIO_HEADER) * 8u) / bits);
    if(max_samples > UR_MAX_AUDIO_SAMPLES) max_samples = UR_MAX_AUDIO_SAMPLES;
    if(count > max_samples) return 0u;

    const uint8_t native47=(packet[2]&UR_AUDIO_RATE_47)!=0u;
    if(native47 && !ur_audio47_valid(packet,packet_len))return 0u;
#ifdef RADIO_NATIVE47
    if(!native47)return 0u;
#endif
    const uint8_t encoded = (uint8_t)(((uint16_t)count * bits + 7u) / 8u);
    if(packet_len != (uint8_t)(UR_AUDIO_HEADER + encoded + (native47?2u:0u))) return 0u;

#ifndef RADIO_NATIVE47
    if(bits==8u){
        if(!ur_pcm_valid(packet,packet_len))return 0u;
        for(uint8_t i=0;i<count;++i)sink(opaque,packet[UR_AUDIO_HEADER+i]);
        if(bits_out)*bits_out=bits;
        return count;
    }
#endif
    uint8_t slope = packet[4];
    if(slope < ADPCM_MIN_SLOPE || slope > ADPCM_MAX_SLOPE) return 0u;

    uint8_t accum = packet[3];
    uint8_t last_sign = 0u, sign_run = 0u, quiet_count = 0u;
    /* The reliable 1-bit stream uses only +/- rounded half-slope. Keep its
     * shifts constant on AVR; variable 16-bit shifts cost a loop per sample. */
    if(bits == 1u){
        uint8_t codes = 0u;
        for(uint8_t out = 0u; out < count; ++out){
            if(!(out & 7u)) codes = packet[UR_AUDIO_HEADER + (out >> 3)];
            const uint8_t code = codes & 1u;
            codes >>= 1;
            const int16_t delta = (int16_t)((slope + 1u) >> 1);
            accum = clamp_u8((int16_t)accum + (code ? delta : -delta));
            sink(opaque, accum);
            adapt_after_sample(code, 1u, &slope, &last_sign, &sign_run, &quiet_count);
        }
        if(bits_out) *bits_out = bits;
        return count;
    }
    switch(bits){
    case 2u: decode_aligned_samples(packet, count, 2u, sink, opaque); break;
    case 3u: decode_samples(packet, count, 3u, sink, opaque); break;
    case 4u: decode_aligned_samples(packet, count, 4u, sink, opaque); break;
    case 5u: decode_samples(packet, count, 5u, sink, opaque); break;
    case 6u: decode_samples(packet, count, 6u, sink, opaque); break;
    default: decode_samples(packet, count, 7u, sink, opaque); break;
    }

    if(bits_out) *bits_out = bits;
    return count;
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
        }
#if UR_MAX_TUNNEL_PAYLOAD < 255u
        else if(byte > UR_MAX_TUNNEL_PAYLOAD){
            ++p->malformed;
            p->frame_state = ROOM_SKIP_PAYLOAD;
        }
#endif
        else{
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
