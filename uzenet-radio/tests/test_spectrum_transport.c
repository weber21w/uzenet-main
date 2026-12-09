#define main radio_daemon_main
#include "../uzenet-radio-server.c"
#undef main
#include "../../uzenet-common/uzenet-radio-pcm.h"
#include <assert.h>
int main(void)
{
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));g_room_fd=pair[0];
    radio_session_t*s=find_session_locked(7,1);
    s->protocol_ready=1;s->client_features=UZENET_RADIO_FEATURE_ALL;
    s->high_depth_link=7;s->quality_bits=4;s->quality_auto=0;s->frame_samples=240;
    s->client_buffer_capacity=119680;s->credit_valid=1;
    worker_arg_t w={0};w.uid=7;w.generation=s->generation;
    for(unsigned wide=0;wide<2;++wide){
        uint8_t request[3]={'G',30,32};handle_command(7,request,wide?3:2);
        assert(s->spectrum_rate==(wide?158:30));
        audio_output_t audio={0};audio.sample_rate=47203;audio.pending_count=240;audio.reported_playing=1;
        memset(audio.pending,128,240);audio.spectrum.count=1024;audio.spectrum.elapsed=2000;
        uzenet_radio_adpcm_state_t codec;uzenet_radio_adpcm_reset(&codec);
        assert(!send_pending_audio(&w,&codec,&audio,0));
        uint8_t header[5],data[255];assert(read_full(pair[1],header,5)==5);
        unsigned len=((unsigned)header[3]<<8)|header[4];assert(read_full(pair[1],data,len)==(int)len);
        unsigned prefix=wide?17:9;
        assert(data[0]==(wide?'Y':'X') && len==prefix+127);
        assert(len<=144 && ur_audio47_valid(data+prefix,len-prefix));
        assert(audio.pending_count==0);
    }
    /* Radio46 keeps a small EQ alive at the lowest fallback quality. */
    s->quality_bits=1;
    uint8_t low_request[3]={'G',5,32};handle_command(7,low_request,3);
    audio_output_t low={0};low.sample_rate=47203;low.pending_count=240;low.reported_playing=1;
    memset(low.pending,128,240);low.spectrum.count=1024;low.spectrum.elapsed=20000;
    uzenet_radio_adpcm_state_t low_codec;uzenet_radio_adpcm_reset(&low_codec);
    assert(!send_pending_audio(&w,&low_codec,&low,0));
    uint8_t header[5],data[255];assert(read_full(pair[1],header,5)==5);
    unsigned len=((unsigned)header[3]<<8)|header[4];assert(read_full(pair[1],data,len)==(int)len);
    assert(data[0]=='Y' && len==17+37 && ur_audio47_valid(data+17,len-17));
    handle_command(7,(const uint8_t*)"Hello 5 FFFF",12);
    assert(!(s->spectrum_rate&0x80u)); /* Older ROM after reconnect/rollback stays 16-band. */
    close(pair[0]);close(pair[1]);g_room_fd=-1;
    puts("PASS: opt-in 32-band native47 frame exactly 144 bytes; legacy 16-band frame and CRC preserved");
}
