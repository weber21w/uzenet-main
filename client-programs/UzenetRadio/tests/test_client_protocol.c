#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../radio_client_protocol.h"
#include "uzenet-radio-protocol.h"
#include "../../uzenet-common/uzenet-radio-pcm.h"

typedef struct { uint8_t buf[512]; size_t n; } bytes_t;
static void sink(void *opaque, uint8_t v){ bytes_t *b = opaque; b->buf[b->n++] = v; }

typedef struct { unsigned calls; uint8_t tunnel, len, payload[UR_MAX_TUNNEL_PAYLOAD]; } msg_t;
static void on_msg(void *opaque, uint8_t t, const uint8_t *p, uint8_t n){
    msg_t *m = opaque; ++m->calls; m->tunnel=t; m->len=n; memcpy(m->payload,p,n);
}
static void on_tcp(void *opaque, uint8_t v){ ur_room_parser_feed((ur_room_parser_t *)opaque, v); }

int main(void){
    uint8_t pcm[240];
    for(unsigned i=0;i<sizeof(pcm);++i) pcm[i]=(uint8_t)(128 + ((int)(i%31)-15)*4);
    uint8_t packet[UZENET_RADIO_MAX_AUDIO_BYTES];
    uzenet_radio_adpcm_state_t enc;
    uzenet_radio_adpcm_reset(&enc);

    size_t plen = 0u;
    for(uint8_t bits=1u; bits<=8u; ++bits){
        size_t samples = uzenet_radio_adpcm_max_samples_for_bytes(bits,UZENET_RADIO_WIDE_AUDIO_BYTES);
        plen=uzenet_radio_adpcm_encode_packet(&enc,bits,pcm,samples,packet,sizeof(packet));
        assert(plen && plen<=UR_MAX_TUNNEL_PAYLOAD);
        bytes_t out={{0},0};
        uint8_t got_bits=0u;
        assert(ur_decode_audio_packet(packet,(uint8_t)plen,sink,&out,&got_bits)==samples);
        assert(out.n==samples && got_bits==bits);
    }

    /* A lost transition packet must not matter to the AVR decoder because the
       following packet contains a complete depth/predictor/slope start state. */
    uzenet_radio_adpcm_reset(&enc);
    assert(uzenet_radio_adpcm_encode_packet(&enc,1u,pcm,240u,packet,sizeof(packet))==35u);
    assert(uzenet_radio_adpcm_encode_packet(&enc,4u,pcm,150u,packet,sizeof(packet))==80u);
    plen=uzenet_radio_adpcm_encode_packet(&enc,2u,pcm,240u,packet,sizeof(packet));
    uint8_t reference[240];
    assert(uzenet_radio_adpcm_decode_packet(packet,plen,reference,sizeof(reference),NULL,NULL)==240u);
    bytes_t transition_out={{0},0};
    uint8_t transition_bits=0u;
    assert(ur_decode_audio_packet(packet,(uint8_t)plen,sink,&transition_out,&transition_bits)==240u);
    assert(transition_bits==2u && transition_out.n==240u);
    assert(memcmp(reference,transition_out.buf,240u)==0);

    /* A 140-sample seven-bit frame exercises the full 128-byte payload. */
    uzenet_radio_adpcm_reset(&enc);
    plen=uzenet_radio_adpcm_encode_packet(&enc,7u,pcm,140u,packet,sizeof(packet));
    assert(plen==UZENET_RADIO_WIDE_AUDIO_BYTES);

    msg_t msg={0};
    ur_room_parser_t room;
    ur_room_parser_init(&room,on_msg,&msg);
    const uint8_t login[10]={0x36,0,0,0,0,0,0,0,0,0};
    for(size_t i=0;i<sizeof(login);++i) ur_room_parser_feed(&room,login[i]);
    assert(room.logged_in);
    assert(UR_PROTOCOL_VERSION == 5u && UR_FEATURE_ALL == 0xffffu);
    const uint8_t capabilities[UR_CAPABILITIES_LEN] =
        {UR_MSG_CAPABILITIES, 5u, 5u, UR_MAX_TUNNEL_PAYLOAD, 0xffu, 0x03u, 1u, 4u};
    uint8_t capability_frame[UR_CAPABILITIES_LEN + 2u];
    capability_frame[0] = 0xF1u;
    capability_frame[1] = UR_CAPABILITIES_LEN;
    memcpy(capability_frame + 2u, capabilities, sizeof(capabilities));
    for(size_t i=0u; i<sizeof(capability_frame); ++i)
        ur_room_parser_feed(&room, capability_frame[i]);
    assert(msg.calls == 1u && msg.len == UR_CAPABILITIES_LEN &&
           !memcmp(msg.payload, capabilities, sizeof(capabilities)));
    msg.calls = 0u;

    uint8_t framed[UR_MAX_TUNNEL_PAYLOAD+2u]; framed[0]=0xF1; framed[1]=(uint8_t)plen; memcpy(framed+2,packet,plen);
    for(size_t i=0;i<plen+2;i++) ur_room_parser_feed(&room,framed[i]);
    assert(msg.calls==1 && msg.tunnel==1 && msg.len==plen && !memcmp(msg.payload,packet,plen));

    /* Combined analyzer/audio frame crosses the old 128-byte ceiling. */
    msg.calls=0;
    plen=uzenet_radio_adpcm_encode_packet(&enc,0x88u,pcm,123u,packet,sizeof(packet));
    assert(plen==128u);
    uint8_t combined[UR_AUDIO_SPECTRUM_PREFIX+UZENET_RADIO_MAX_AUDIO_BYTES];
    combined[0]=UR_MSG_AUDIO_SPECTRUM;
    for(unsigned i=1;i<UR_AUDIO_SPECTRUM_PREFIX;++i)combined[i]=(uint8_t)(i*17u);
    memcpy(combined+UR_AUDIO_SPECTRUM_PREFIX,packet,plen);
    unsigned combined_len=UR_AUDIO_SPECTRUM_PREFIX+plen;
    ur_room_parser_feed(&room,0xf1);ur_room_parser_feed(&room,(uint8_t)combined_len);
    for(unsigned i=0;i<combined_len;++i)ur_room_parser_feed(&room,combined[i]);
    assert(msg.calls==1 && msg.len==combined_len && !memcmp(msg.payload,combined,combined_len));
    bytes_t combined_out={{0},0};
    assert(ur_decode_audio_packet(msg.payload+UR_AUDIO_SPECTRUM_PREFIX,
        (uint8_t)(msg.len-UR_AUDIO_SPECTRUM_PREFIX),sink,&combined_out,NULL)==123);
    assert(combined_out.n==123 && !memcmp(combined_out.buf,pcm,123));

    /* Oversized records are skipped as whole messages; a legal next
     * message must still be decoded without overrunning the compact slab. */
    msg.calls=0;
    ur_room_parser_feed(&room,0xf1);ur_room_parser_feed(&room,255);
    for(unsigned i=0;i<255;++i)ur_room_parser_feed(&room,(uint8_t)i);
    ur_room_parser_feed(&room,0xf1);ur_room_parser_feed(&room,1);ur_room_parser_feed(&room,'M');
    assert(msg.calls==1 && msg.len==1 && msg.payload[0]=='M' && room.malformed==1);

    ur_room_parser_reset(&room); msg.calls=0;
    ur_esp_ipd_parser_t esp; ur_esp_ipd_parser_init(&esp,on_tcp,&room);
    char hdr[32]; int hn=snprintf(hdr,sizeof(hdr),"+IPD,%zu:",sizeof(login));
    for(int i=0;i<hn;i++) ur_esp_ipd_parser_feed(&esp,(uint8_t)hdr[i]);
    for(size_t i=0;i<sizeof(login);i++) ur_esp_ipd_parser_feed(&esp,login[i]);
    assert(room.logged_in);
    framed[1]=(uint8_t)plen;memcpy(framed+2,packet,plen);
    framed[1]=(uint8_t)plen;memcpy(framed+2,packet,plen);
    hn=snprintf(hdr,sizeof(hdr),"+IPD,%zu:",plen+2);
    for(int i=0;i<hn;i++) ur_esp_ipd_parser_feed(&esp,(uint8_t)hdr[i]);
    for(size_t i=0;i<plen+2;i++) ur_esp_ipd_parser_feed(&esp,framed[i]);
    assert(msg.calls==1 && msg.len==plen);

    bytes_t out={{0},0};
    ur_esp_ipd_parser_init(&esp,sink,&out);
    const char *mh="+IPD,4,3:";
    for(const char *q=mh;*q;q++) assert(ur_esp_ipd_parser_feed(&esp,(uint8_t)*q)==0);
    assert(ur_esp_ipd_parser_feed(&esp,'>')==0);
    ur_esp_ipd_parser_feed(&esp,1); ur_esp_ipd_parser_feed(&esp,2);
    assert(out.n==3 && out.buf[0]=='>');
    assert(ur_esp_ipd_parser_feed(&esp,'>')==UR_ESP_EVENT_PROMPT);

    uint8_t sync[7];uint32_t endpoint=0;
    ur_credit_sync_encode(sync,123456u);
    assert(ur_credit_sync_accept(sync,7,&endpoint) && endpoint==123456u);
    for(unsigned byte=0;byte<7;++byte)for(unsigned bit=0;bit<8;++bit){
        sync[byte]^=1u<<bit;endpoint=99;
        assert(!ur_credit_sync_accept(sync,7,&endpoint) && endpoint==99);
        sync[byte]^=1u<<bit;
    }
    ur_credit_sync_encode(sync,UINT32_MAX-2u);assert(ur_credit_sync_accept(sync,7,&endpoint) && endpoint==UINT32_MAX-2u);
    puts("PASS: UzeNet Radio adaptive client protocol and CRC-checked cumulative credit resync");
    return 0;
}

