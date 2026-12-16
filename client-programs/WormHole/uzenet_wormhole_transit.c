#include "uzenet_wormhole_transit.h"
#include <string.h>
#ifdef UW_EXTERNAL_STORE
#include "uw_store.h"
#include "uw_secretbox.h"
#endif

static int read_exact(UzeWormholeEspTransport *esp,uint8_t *dst,size_t n,uint16_t frames)
{
    size_t got=0u;
    while(frames--){
        int16_t r;
        while(got<n&&(r=UzeWormholeEspStreamGet(esp))>=0) dst[got++]=(uint8_t)r;
        if(got==n) return 1;
        UzenetPlatformWaitFrame();
    }
    return 0;
}

static int expect_exact(UzeWormholeEspTransport *esp,const uint8_t *expected,size_t n,uint16_t frames)
{
    size_t got=0u;
    while(frames--){
        int16_t r;
        while(got<n&&(r=UzeWormholeEspStreamGet(esp))>=0){
            if((uint8_t)r!=expected[got++]) return 0;
        }
        if(got==n) return 1;
        UzenetPlatformWaitFrame();
    }
    return 0;
}

static UzeWormholeTransitResult map_transport(UzeWormholeTransportResult r)
{
    if(r==UZE_WORM_ESP_OK) return UZE_WORM_TRANSIT_OK;
    if(r==UZE_WORM_ESP_BAD_ARG) return UZE_WORM_TRANSIT_BAD_ARG;
    if(r==UZE_WORM_ESP_NO_AT) return UZE_WORM_TRANSIT_NO_AT;
    if(r==UZE_WORM_ESP_CONNECT_FAILED) return UZE_WORM_TRANSIT_CONNECT_FAILED;
    if(r==UZE_WORM_ESP_PASSTHROUGH_FAILED) return UZE_WORM_TRANSIT_PASSTHROUGH_FAILED;
    return UZE_WORM_TRANSIT_COMMAND_FAILED;
}

UzeWormholeTransitResult UzeWormholeTransitOpen(UzeWormholeTransitLink *link,
                                                uw_transit_role role,
                                                const uint8_t transit_key[32],
                                                const uint8_t side[8],
                                                const char *relay_host,
                                                uint16_t relay_port,
                                                uint16_t cmd_frames,
                                                uint16_t connect_frames)
{
    UzeWormholeTransportResult tr;
    if(!link||!transit_key||!side||!relay_host||!*relay_host||!relay_port||strlen(relay_host)>63u)
        return UZE_WORM_TRANSIT_BAD_ARG;
    memset(link,0,sizeof(*link));
    if(!uw_transit_init(&link->crypto,role,transit_key,side)) return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    tr=UzeWormholeEspOpenTcp(&link->esp,relay_host,relay_port,cmd_frames,connect_frames);
    return map_transport(tr);
}

UzeWormholeTransitResult __attribute__((noinline)) UzeWormholeTransitNegotiate(UzeWormholeTransitLink *link,
                                                     uint16_t timeout_frames)
{
    char buf[UW_TRANSIT_RELAY_HANDSHAKE_MAX];
    char expected[UW_TRANSIT_ROLE_HANDSHAKE_MAX];
    size_t n,en,i;
    static const uint8_t ok_line[3]={'o','k','\n'};
    static const uint8_t go_line[3]={'g','o','\n'};
    if(!link||(!link->esp.raw_mode&&!link->esp.passive_mode)) return UZE_WORM_TRANSIT_BAD_ARG;
    if(!uw_transit_build_relay_handshake(&link->crypto,buf,sizeof(buf),&n)) return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    if(!UzeWormholeEspStreamBegin(&link->esp,n)) return UZE_WORM_TRANSIT_IO_FAILED;
    for(i=0u;i<n;i++) UzenetPlatformUartPut((uint8_t)buf[i]);
    if(!UzeWormholeEspStreamEnd(&link->esp)) return UZE_WORM_TRANSIT_IO_FAILED;
    if(!expect_exact(&link->esp,ok_line,sizeof(ok_line),timeout_frames)) return UZE_WORM_TRANSIT_RELAY_REJECTED;
    if(!uw_transit_build_role_handshake(&link->crypto,buf,sizeof(buf),&n) ||
       !uw_transit_build_expected_peer_handshake(&link->crypto,expected,sizeof(expected),&en))
        return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    if(!UzeWormholeEspStreamBegin(&link->esp,n)) return UZE_WORM_TRANSIT_IO_FAILED;
    for(i=0u;i<n;i++) UzenetPlatformUartPut((uint8_t)buf[i]);
    if(!UzeWormholeEspStreamEnd(&link->esp)) return UZE_WORM_TRANSIT_IO_FAILED;
    if(!expect_exact(&link->esp,(const uint8_t*)expected,en,timeout_frames)) return UZE_WORM_TRANSIT_PEER_FAILED;
    if(link->crypto.role==UW_TRANSIT_SENDER){
        if(!UzeWormholeEspStreamBegin(&link->esp,sizeof(go_line))) return UZE_WORM_TRANSIT_IO_FAILED;
        for(i=0u;i<sizeof(go_line);i++) UzenetPlatformUartPut(go_line[i]);
        if(!UzeWormholeEspStreamEnd(&link->esp)) return UZE_WORM_TRANSIT_IO_FAILED;
    }else if(!expect_exact(&link->esp,go_line,sizeof(go_line),timeout_frames)){
        return UZE_WORM_TRANSIT_PEER_FAILED;
    }
    memset(buf,0,sizeof(buf));
    memset(expected,0,sizeof(expected));
    return UZE_WORM_TRANSIT_OK;
}

UzeWormholeTransitResult UzeWormholeTransitSendRecord(UzeWormholeTransitLink *link,
                                                      const uint8_t *plain,size_t plain_len,
                                                      uint8_t frame[UW_TRANSIT_FRAME_MAX])
{
    size_t n,i;
    if(!link||(!link->esp.raw_mode&&!link->esp.passive_mode)||(!plain&&plain_len)||!frame) return UZE_WORM_TRANSIT_BAD_ARG;
    if(!uw_transit_seal_record(&link->crypto,plain,plain_len,frame,UW_TRANSIT_FRAME_MAX,&n))
        return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    if(!UzeWormholeEspStreamBegin(&link->esp,n)) return UZE_WORM_TRANSIT_IO_FAILED;
    for(i=0u;i<n;i++) UzenetPlatformUartPut(frame[i]);
    if(!UzeWormholeEspStreamEnd(&link->esp)) return UZE_WORM_TRANSIT_IO_FAILED;
    return UZE_WORM_TRANSIT_OK;
}

UzeWormholeTransitResult UzeWormholeTransitReceiveRecord(UzeWormholeTransitLink *link,
                                                         uint8_t frame[UW_TRANSIT_FRAME_MAX],
                                                         size_t *plain_len,
                                                         uint16_t timeout_frames)
{
    uint32_t packet_n;
    if(plain_len) *plain_len=0u;
    if(!link||(!link->esp.raw_mode&&!link->esp.passive_mode)||!frame) return UZE_WORM_TRANSIT_BAD_ARG;
    if(!read_exact(&link->esp,frame,4u,timeout_frames)) return UZE_WORM_TRANSIT_TIMEOUT;
    packet_n=((uint32_t)frame[0]<<24)|((uint32_t)frame[1]<<16)|((uint32_t)frame[2]<<8)|frame[3];
    if(packet_n<UW_TRANSIT_PACKET_OVERHEAD||packet_n>UW_TRANSIT_PACKET_MAX) return UZE_WORM_TRANSIT_IO_FAILED;
    if(!read_exact(&link->esp,frame+4u,(size_t)packet_n,timeout_frames)) return UZE_WORM_TRANSIT_TIMEOUT;
    if(!uw_transit_open_record(&link->crypto,frame,(size_t)packet_n+4u,frame+UW_TRANSIT_FRAME_OVERHEAD,UW_TRANSIT_RECORD_MAX,plain_len))
        return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    return UZE_WORM_TRANSIT_OK;
}

#ifdef UW_EXTERNAL_STORE
UzeWormholeTransitResult UzeWormholeTransitReceiveStored(UzeWormholeTransitLink *link,
    uint8_t scratch[UW_TRANSIT_FRAME_MAX],uint32_t *plain_len,uint16_t frames)
{
    uint32_t length,done;uint8_t i;
    if(!link||!scratch||!plain_len||!link->esp.passive_mode)return UZE_WORM_TRANSIT_BAD_ARG;
    *plain_len=0;
    if(!read_exact(&link->esp,scratch,4,frames))return UZE_WORM_TRANSIT_TIMEOUT;
    length=((uint32_t)scratch[0]<<24)|((uint32_t)scratch[1]<<16)|((uint32_t)scratch[2]<<8)|scratch[3];
    if(length<40u||length>UW_STORE_PACKET_MAX)return UZE_WORM_TRANSIT_IO_FAILED;
    for(done=0;done<length;){
        size_t n=(length-done)>512u?512u:(size_t)(length-done);
        if(!read_exact(&link->esp,scratch,n,frames))return UZE_WORM_TRANSIT_TIMEOUT;
        uw_store_write(UW_STORE_RECORD+done,scratch,n);done+=n;
    }
    uw_store_read(UW_STORE_RECORD,scratch,24);
    for(i=0;i<24;i++){
        uint8_t expected=i<20u?0u:(uint8_t)(link->crypto.receive_nonce>>(8u*(23u-i)));
        if(scratch[i]!=expected)return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    }
    if(!uw_secretbox_open_store(link->crypto.receive_key,UW_STORE_RECORD,length))return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    link->crypto.receive_nonce++;*plain_len=length-40u;return UZE_WORM_TRANSIT_OK;
}
#endif

UzeWormholeTransitResult UzeWormholeTransitClose(UzeWormholeTransitLink *link,
                                                 uint16_t command_frames,
                                                 uint16_t settle_frames)
{
    UzeWormholeTransportResult tr;
    (void)settle_frames;
    if(!link) return UZE_WORM_TRANSIT_BAD_ARG;
    tr=UzeWormholeEspRestoreSavedLink(&link->esp,command_frames);
    uw_transit_wipe(&link->crypto);
    return map_transport(tr);
}

const char *UzeWormholeTransitResultText(UzeWormholeTransitResult r)
{
    switch(r){
        case UZE_WORM_TRANSIT_OK:return "ok";
        case UZE_WORM_TRANSIT_BAD_ARG:return "bad argument";
        case UZE_WORM_TRANSIT_BAUD_FAILED:return "115200 baud switch failed";
        case UZE_WORM_TRANSIT_NO_AT:return "ESP command mode unavailable";
        case UZE_WORM_TRANSIT_COMMAND_FAILED:return "ESP AT command failed";
        case UZE_WORM_TRANSIT_CONNECT_FAILED:return "Transit TCP connect failed";
        case UZE_WORM_TRANSIT_PASSTHROUGH_FAILED:return "Transit passthrough failed";
        case UZE_WORM_TRANSIT_RELAY_REJECTED:return "Transit relay rejected token";
        case UZE_WORM_TRANSIT_PEER_FAILED:return "Transit peer handshake failed";
        case UZE_WORM_TRANSIT_IO_FAILED:return "Transit framing failed";
        case UZE_WORM_TRANSIT_CRYPTO_FAILED:return "Transit authentication failed";
        case UZE_WORM_TRANSIT_TIMEOUT:return "Transit timeout";
        default:return "Transit error";
    }
}
