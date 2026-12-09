#include "../uzenet-radio-protocol.h"
#include "../../client-programs/UzenetRadio/radio_client_protocol.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static unsigned written;
static uint8_t client_pcm[240];
static void sink(void *unused,uint8_t v){(void)unused;client_pcm[written++]=v;}
int main(void)
{
    uint8_t input[240],packet[255],decoded[240],bits;
    for(unsigned i=0;i<240;++i)input[i]=(uint8_t)(i*73u+(i>>3));
    for(unsigned depth=1;depth<=4;++depth)for(unsigned count=1;count<=240;++count){
        uzenet_radio_adpcm_state_t state;uzenet_radio_adpcm_reset(&state);
        size_t n=uzenet_radio_adpcm_encode_packet(&state,0x40|depth,input,count,packet,sizeof packet);
        assert(n==7+(count*depth+7)/8 && n<=127);
        assert(uzenet_radio_adpcm_decode_packet(packet,n,decoded,sizeof decoded,NULL,&bits)==count && bits==depth);
        written=0;
        assert(ur_decode_audio_packet(packet,n,sink,NULL,&bits)==count && written==count && bits==depth);
        assert(!memcmp(decoded,client_pcm,count));
        for(size_t offset=0;offset<n;++offset)for(unsigned bit=0;bit<8;++bit){
            packet[offset]^=1u<<bit;written=0;
            assert(!ur_decode_audio_packet(packet,n,sink,NULL,NULL) && !written);
            assert(!uzenet_radio_adpcm_decode_packet(packet,n,decoded,sizeof decoded,NULL,NULL));
            packet[offset]^=1u<<bit;
        }
        for(unsigned length=0;length<n;++length){
            written=0;assert(!ur_decode_audio_packet(packet,length,sink,NULL,NULL) && !written);
        }
    }
    puts("PASS: native47 adaptive1..4bit server/client decode parity, every packet length and single-bit corruption; no partial publication");
}
