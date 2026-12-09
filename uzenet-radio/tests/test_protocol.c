#include "../uzenet-radio-protocol.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t rng = 0x31415926u;
static uint8_t rand8(void){ rng = rng * 1664525u + 1013904223u; return (uint8_t)(rng >> 24); }

int main(void){
    uint8_t src[UZENET_RADIO_MAX_SAMPLES];
    uint8_t encoded[UZENET_RADIO_MAX_AUDIO_BYTES];
    uint8_t decoded[UZENET_RADIO_MAX_SAMPLES];
    uzenet_radio_adpcm_state_t enc_state, dec_end;

    assert(uzenet_radio_adpcm_max_samples(1u) == 240u);
    assert(uzenet_radio_adpcm_max_samples(2u) == 240u);
    assert(uzenet_radio_adpcm_max_samples(3u) == 240u);
    assert(uzenet_radio_adpcm_max_samples(4u) == 240u);
    assert(uzenet_radio_adpcm_max_samples(0u) == 0u);

    for(uint8_t bits = 1u; bits <= 8u; ++bits){
        uzenet_radio_adpcm_reset(&enc_state);
        assert(enc_state.accum == 0x80u && enc_state.slope == 2u);
        const size_t max_samples = uzenet_radio_adpcm_max_samples(bits);

        for(unsigned packet_no = 0; packet_no < 500u; ++packet_no){
            size_t n = 1u + (rand8() % max_samples);
            for(size_t i = 0; i < n; ++i) src[i] = rand8();

            const size_t bytes = uzenet_radio_adpcm_encode_packet(
                &enc_state, bits, src, n, encoded, sizeof(encoded)
            );
            assert(bytes == UZENET_RADIO_AUDIO_HEADER + (n * bits + 7u) / 8u);
            assert(bytes <= UZENET_RADIO_MAX_AUDIO_BYTES);
            assert(encoded[2] == bits);

            uint8_t decoded_bits = 0u;
            const size_t got = uzenet_radio_adpcm_decode_packet(
                encoded, bytes, decoded, sizeof(decoded), &dec_end, &decoded_bits
            );
            assert(got == n && decoded_bits == bits);
            assert(dec_end.accum == enc_state.accum);
            assert(dec_end.slope == enc_state.slope);
        }
    }

    /* A depth change is a packet-boundary resync: the new packet carries bits,
       predictor and slope, so a dropped transition packet cannot poison later audio. */
    uzenet_radio_adpcm_reset(&enc_state);
    for(size_t i = 0; i < 240u; ++i) src[i] = (uint8_t)(64u + (i & 127u));
    size_t bytes = uzenet_radio_adpcm_encode_packet(&enc_state, 1u, src, 240u,
                                                     encoded, sizeof(encoded));
    assert(bytes == 35u);
    for(size_t i = 0; i < 150u; ++i) src[i] = (uint8_t)(128u + (i & 63u));
    bytes = uzenet_radio_adpcm_encode_packet(&enc_state, 4u, src, 150u,
                                              encoded, sizeof(encoded));
    assert(bytes == 80u); /* pretend this 1->4 transition packet was dropped */
    for(size_t i = 0; i < 240u; ++i) src[i] = (uint8_t)(32u + (i & 127u));
    bytes = uzenet_radio_adpcm_encode_packet(&enc_state, 2u, src, 240u,
                                              encoded, sizeof(encoded));
    uint8_t decoded_bits = 0u;
    assert(uzenet_radio_adpcm_decode_packet(encoded, bytes, decoded, sizeof(decoded),
                                             &dec_end, &decoded_bits) == 240u);
    assert(decoded_bits == 2u);
    assert(dec_end.accum == enc_state.accum && dec_end.slope == enc_state.slope);

    /* Sample-rate flags preserve independently decodable packets at every depth. */
    for(unsigned high=0;high<2;++high){
        for(uint8_t bits=1;bits<=8;++bits){
            uint8_t format=bits | (high?UZENET_RADIO_AUDIO_RATE_HIGH:0u);
            size_t n=uzenet_radio_adpcm_max_samples(bits);
            bytes=uzenet_radio_adpcm_encode_packet(&enc_state,format,src,n,encoded,sizeof(encoded));
            assert(bytes && encoded[2]==format);
            assert(uzenet_radio_adpcm_decode_packet(encoded,bytes,decoded,sizeof(decoded),NULL,&decoded_bits)==n);
            assert(decoded_bits==bits);
            for(uint8_t reserved=16;reserved;reserved<<=1){
                if(reserved==0x80u)break;
                encoded[2]=format|reserved;
                assert(!uzenet_radio_adpcm_decode_packet(encoded,bytes,decoded,sizeof(decoded),NULL,NULL));
            }
        }
    }
    encoded[2] = 0u;
    assert(uzenet_radio_adpcm_decode_packet(encoded, bytes, decoded, sizeof(decoded),
                                             NULL, NULL) == 0u);
    assert(uzenet_radio_adpcm_decode_packet((const uint8_t *)"bad", 3u, decoded,
                                             sizeof(decoded), NULL, NULL) == 0u);
    puts("PASS: UzeNet Radio adaptive 1/2/3/4/5/6/7-bit packet ADPCM protocol");
    return 0;
}
