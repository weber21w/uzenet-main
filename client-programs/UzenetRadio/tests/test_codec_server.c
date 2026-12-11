#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "radio_client_protocol.h"
#include "uzenet-radio-protocol.h"
static uint8_t actual[240];
static unsigned used;
static void sample(void *unused, uint8_t value) {
    (void)unused;
    assert(used < sizeof(actual)); actual[used++] = value;
}
int main(void) {
    uint8_t pcm[240], packet[UZENET_RADIO_MAX_AUDIO_BYTES], expected[240], bits_out;
    uint32_t random = 1;
    unsigned packets = 0;
    for(unsigned high=0;high<2;++high)
    for(uint8_t bits=1; bits<=8; ++bits) {
        for(unsigned count=1; count<=uzenet_radio_adpcm_max_samples_for_bytes(bits,UZENET_RADIO_WIDE_AUDIO_BYTES); ++count) {
            for(unsigned trial=0; trial<8; ++trial) {
                for(unsigned i=0; i<count; ++i) {
                    random = random * 1664525u + 1013904223u;
                    pcm[i] = (uint8_t)(random >> 24);
                }
                uzenet_radio_adpcm_state_t state = {(uint8_t)random,(uint8_t)(2+random%126)};
                size_t length = uzenet_radio_adpcm_encode_packet(&state,bits | (high?UZENET_RADIO_AUDIO_RATE_HIGH:0u),pcm,count,packet,sizeof(packet));
                assert(length && length<=UR_MAX_TUNNEL_PAYLOAD);
                assert(uzenet_radio_adpcm_decode_packet(packet,length,expected,sizeof(expected),0,0)==count);
                used=0;
                assert(ur_decode_audio_packet(packet,length,sample,0,&bits_out)==count);
                assert(used==count && bits_out==bits && !memcmp(actual,expected,count));
                if(bits==8)assert(!memcmp(actual,pcm,count));
                ++packets;
            }
        }
    }
    /* Every bit in a full raw packet, including format/count/CRC, must
     * reject corruption before calling the sink. Truncation must too. */
    uzenet_radio_adpcm_state_t state={128,2};
    unsigned len=uzenet_radio_adpcm_encode_packet(&state,0x88,pcm,123,packet,sizeof(packet));
    assert(len==128);
    for(unsigned i=0;i<len;++i)for(unsigned bit=0;bit<8;++bit){
        packet[i]^=1u<<bit;used=0;
        assert(!ur_decode_audio_packet(packet,len,sample,0,0) && !used);
        assert(!uzenet_radio_adpcm_decode_packet(packet,len,expected,sizeof(expected),0,0));
        packet[i]^=1u<<bit;
    }
    for(unsigned n=0;n<len;++n){used=0;assert(!ur_decode_audio_packet(packet,n,sample,0,0) && !used);}
    printf("PASS: %u packets match server PCM across all bit depths and lengths\n",packets);
}
