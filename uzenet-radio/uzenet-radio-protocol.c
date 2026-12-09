#include "uzenet-radio-protocol.h"
#include "../uzenet-common/uzenet-radio-pcm.h"
#include <string.h>

#include <limits.h>

#define ADPCM_MIN_SLOPE 2u
#define ADPCM_MAX_SLOPE 127u

static uint8_t clamp_u8(int16_t v)
{
    if(v < 0) return 0u;
    if(v > 255) return 255u;
    return (uint8_t)v;
}

static int16_t code_delta(uint8_t code, uint8_t bits, uint8_t slope)
{
    const int16_t levels = (int16_t)(1u << bits);
    const int16_t signed_level = (int16_t)(((int16_t)code << 1) + 1 - levels);
    int16_t numerator = (int16_t)(signed_level * (int16_t)slope);
    const int16_t half = (int16_t)(levels >> 1);

    if(numerator > 0){
        int16_t delta = (int16_t)((numerator + half) >> bits);
        return delta ? delta : 1;
    }
    if(numerator < 0){
        int16_t delta = (int16_t)(((-numerator) + half) >> bits);
        return delta ? (int16_t)-delta : (int16_t)-1;
    }
    return 0;
}

static uint8_t apply_code(uint8_t accum, uint8_t code, uint8_t bits, uint8_t slope)
{
    return clamp_u8((int16_t)accum + code_delta(code, bits, slope));
}

static void adapt_after_sample(uint8_t code, uint8_t bits, uint8_t *slope,
                               uint8_t *last_sign, uint8_t *sign_run,
                               uint8_t *quiet_count)
{
    const uint8_t sign = (uint8_t)(code >> (bits - 1u));

    if(*sign_run && sign == *last_sign){
        ++(*sign_run);
    }else{
        *last_sign = sign;
        *sign_run = 1u;
    }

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

static uint8_t choose_code(uint8_t target, uint8_t accum, uint8_t bits, uint8_t slope,
                           uint8_t *next_accum)
{
    const uint8_t levels = (uint8_t)(1u << bits);
    uint8_t best_code = 0u;
    uint8_t best_value = apply_code(accum, 0u, bits, slope);
    unsigned best_error = (best_value > target) ? (unsigned)(best_value - target)
                                                 : (unsigned)(target - best_value);

    for(uint8_t code = 1u; code < levels; ++code){
        const uint8_t value = apply_code(accum, code, bits, slope);
        const unsigned error = (value > target) ? (unsigned)(value - target)
                                                 : (unsigned)(target - value);
        if(error < best_error){
            best_error = error;
            best_code = code;
            best_value = value;
        }
    }

    *next_accum = best_value;
    return best_code;
}

void uzenet_radio_adpcm_reset(uzenet_radio_adpcm_state_t *state)
{
    if(!state) return;
    state->accum = 0x80u;
    state->slope = ADPCM_MIN_SLOPE;
}

size_t uzenet_radio_adpcm_max_samples_for_bytes(uint8_t bits, size_t bytes)
{
    if(bytes <= UZENET_RADIO_AUDIO_HEADER || bytes > UZENET_RADIO_MAX_AUDIO_BYTES) return 0u;
    if(bits < UZENET_RADIO_MIN_BITS || bits > UZENET_RADIO_MAX_BITS) return 0u;
    size_t samples = ((bytes - UZENET_RADIO_AUDIO_HEADER) * 8u) / bits;
    if(samples > UZENET_RADIO_MAX_SAMPLES) samples = UZENET_RADIO_MAX_SAMPLES;
    return samples;
}

size_t uzenet_radio_adpcm_max_samples(uint8_t bits)
{
    return uzenet_radio_adpcm_max_samples_for_bytes(bits, UZENET_RADIO_MAX_AUDIO_BYTES);
}

size_t uzenet_radio_adpcm_encode_packet(uzenet_radio_adpcm_state_t *state,
                                         uint8_t bits,
                                         const uint8_t *pcm,
                                         size_t sample_count,
                                         uint8_t *packet,
                                         size_t packet_capacity)
{
    const uint8_t format = bits;
    if(format & UZENET_RADIO_AUDIO_RESERVED) return 0u;
    const int native47=(format & UZENET_RADIO_AUDIO_RATE_47)!=0;
    if(native47 && (format<0x41u || format>0x44u))return 0u;
    bits &= UZENET_RADIO_AUDIO_BITS_MASK;
    if(!state || !pcm || !packet ||
       bits < UZENET_RADIO_MIN_BITS || bits > UZENET_RADIO_MAX_BITS ||
       sample_count == 0u || sample_count > uzenet_radio_adpcm_max_samples(bits))
        return 0u;

    const size_t encoded_bytes = (sample_count * bits + 7u) / 8u;
    const size_t total = UZENET_RADIO_AUDIO_HEADER + encoded_bytes + (native47?2u:0u);
    if(total > UZENET_RADIO_MAX_AUDIO_BYTES || packet_capacity < total) return 0u;

    if(bits==8u){
        packet[0]=UZENET_RADIO_MSG_AUDIO;packet[1]=(uint8_t)sample_count;packet[2]=format;
        memcpy(packet+UZENET_RADIO_AUDIO_HEADER,pcm,sample_count);
        uint16_t crc=ur_pcm_crc(packet,(uint8_t)total);
        packet[3]=(uint8_t)crc;packet[4]=(uint8_t)(crc>>8);
        state->accum=pcm[sample_count-1u];state->slope=ADPCM_MIN_SLOPE;
        return total;
    }
    if(state->slope < ADPCM_MIN_SLOPE || state->slope > ADPCM_MAX_SLOPE)
        state->slope = ADPCM_MIN_SLOPE;

    packet[0] = UZENET_RADIO_MSG_AUDIO;
    packet[1] = (uint8_t)sample_count;
    packet[2] = format;
    packet[3] = state->accum;
    packet[4] = state->slope;
    for(size_t i = 0u; i < encoded_bytes; ++i) packet[UZENET_RADIO_AUDIO_HEADER + i] = 0u;

    uint8_t accum = state->accum;
    uint8_t slope = state->slope;
    uint8_t last_sign = 0u, sign_run = 0u, quiet_count = 0u;
    uint32_t bit_buffer = 0u;
    unsigned bit_count = 0u;
    size_t out = UZENET_RADIO_AUDIO_HEADER;

    for(size_t i = 0u; i < sample_count; ++i){
        uint8_t next_accum = accum;
        const uint8_t code = choose_code(pcm[i], accum, bits, slope, &next_accum);
        accum = next_accum;
        adapt_after_sample(code, bits, &slope, &last_sign, &sign_run, &quiet_count);

        bit_buffer |= (uint32_t)code << bit_count;
        bit_count += bits;
        while(bit_count >= 8u){
            packet[out++] = (uint8_t)bit_buffer;
            bit_buffer >>= 8u;
            bit_count -= 8u;
        }
    }
    if(bit_count) packet[out++] = (uint8_t)bit_buffer;

    if(native47){uint16_t crc=ur_audio47_crc(packet,(uint8_t)out);
        packet[out++]=(uint8_t)crc;packet[out++]=(uint8_t)(crc>>8);}
    state->accum = accum;
    state->slope = slope;
    return out == total ? total : 0u;
}

size_t uzenet_radio_adpcm_decode_packet(const uint8_t *packet,
                                         size_t packet_len,
                                         uint8_t *pcm,
                                         size_t pcm_capacity,
                                         uzenet_radio_adpcm_state_t *end_state,
                                         uint8_t *bits_out)
{
    if(!packet || !pcm || packet_len < UZENET_RADIO_AUDIO_HEADER ||
       packet[0] != UZENET_RADIO_MSG_AUDIO)
        return 0u;

    const size_t sample_count = packet[1];
    const uint8_t bits = packet[2] & UZENET_RADIO_AUDIO_BITS_MASK;
    if(packet[2] & UZENET_RADIO_AUDIO_RESERVED) return 0u;
    if(bits < UZENET_RADIO_MIN_BITS || bits > UZENET_RADIO_MAX_BITS ||
       sample_count == 0u || sample_count > uzenet_radio_adpcm_max_samples(bits) ||
       pcm_capacity < sample_count)
        return 0u;

    const size_t encoded_bytes = (sample_count * bits + 7u) / 8u;
    const int native47=(packet[2]&UZENET_RADIO_AUDIO_RATE_47)!=0;
    if(native47 && !ur_audio47_valid(packet,(uint8_t)packet_len))return 0u;
    if(packet_len != UZENET_RADIO_AUDIO_HEADER + encoded_bytes+(native47?2u:0u)) return 0u;

    if(bits==8u){
        if(!ur_pcm_valid(packet,(uint8_t)packet_len))return 0u;
        memcpy(pcm,packet+UZENET_RADIO_AUDIO_HEADER,sample_count);
        if(end_state){end_state->accum=pcm[sample_count-1u];end_state->slope=ADPCM_MIN_SLOPE;}
        if(bits_out)*bits_out=bits;
        return sample_count;
    }
    uint8_t accum = packet[3];
    uint8_t slope = packet[4];
    if(slope < ADPCM_MIN_SLOPE || slope > ADPCM_MAX_SLOPE) return 0u;

    uint8_t last_sign = 0u, sign_run = 0u, quiet_count = 0u;
    uint32_t bit_buffer = 0u;
    unsigned bit_count = 0u;
    size_t in = UZENET_RADIO_AUDIO_HEADER;
    const uint8_t mask = (uint8_t)((1u << bits) - 1u);

    for(size_t out = 0u; out < sample_count; ++out){
        while(bit_count < bits){
            if(in >= packet_len) return 0u;
            bit_buffer |= (uint32_t)packet[in++] << bit_count;
            bit_count += 8u;
        }
        const uint8_t code = (uint8_t)(bit_buffer & mask);
        bit_buffer >>= bits;
        bit_count -= bits;

        accum = apply_code(accum, code, bits, slope);
        pcm[out] = accum;
        adapt_after_sample(code, bits, &slope, &last_sign, &sign_run, &quiet_count);
    }

    if(end_state){
        end_state->accum = accum;
        end_state->slope = slope;
    }
    if(bits_out) *bits_out = bits;
    return sample_count;
}
