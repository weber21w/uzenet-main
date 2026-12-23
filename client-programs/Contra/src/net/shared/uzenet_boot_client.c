#include "uzenet_boot_client.h"

#include <stddef.h>
#ifdef __AVR__
#include <avr/io.h>
#endif

#define UN_BOOT_DELIM             0x7eu
#define UN_BOOT_ESCAPE            0x7du
#define UN_BOOT_PROTOCOL_VERSION  4u
#define UN_BOOT_CMD_EXIT          0x03u
#define UN_BOOT_CMD_SET_BAUD      0x09u
#define UN_BOOT_CMD_SET_FEATURES  0x0au
#define UN_BOOT_CMD_LINK_CTRL     0x0bu
#define UN_BOOT_RSP_ENTERED       0x80u
#define UN_BOOT_RSP_EXIT          0x83u
#define UN_BOOT_RSP_SET_BAUD      0x89u
#define UN_BOOT_RSP_SET_FEATURES  0x8au
#define UN_BOOT_RSP_LINK_CTRL     0x8bu
#define UN_BOOT_ARM_FRAMES        7u   /* >=100 ms high before entry pulse */
#define UN_BOOT_PULSE_FRAMES      2u   /* ~33 ms low (inside 20..100 ms window) */
#define UZENET_LINK_PULSE_FRAMES  12u  /* ~200 ms deferred-link start pulse */

__attribute__((weak)) uint8_t UzenetPlatformCancelled(void){return 0u;}

#ifdef __AVR__
__attribute__((weak)) void UzenetPlatformLinkPin(uint8_t low)
{
    /* Open drain: never driven high and no AVR pull-up (the ESP's is 3.3 V). */
    PORTA&=(uint8_t)~_BV(PA7);
    if(low)DDRA|=_BV(PA7); else DDRA&=(uint8_t)~_BV(PA7);
}
__attribute__((weak)) uint8_t UzenetPlatformLinkPinRead(void)
{
    return (PINA&_BV(PA7))?1u:0u;
}
#else
__attribute__((weak)) void UzenetPlatformLinkPin(uint8_t low){(void)low;}
__attribute__((weak)) uint8_t UzenetPlatformLinkPinRead(void){return 1u;}
#endif

void UzenetBootOpenDefault(void)
{
    UzenetPlatformUartReopen(UZENET_BOOT_BAUD);
    UzenetPlatformUartFlushRx();
}

static uint8_t wait_raw_byte(uint8_t wanted, uint16_t frames)
{
    while(frames--){
        if(UzenetPlatformCancelled())return 0u;
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            if((uint8_t)r==wanted) return 1u;
        }
        UzenetPlatformWaitFrame();
    }
    return 0u;
}

static void link_start_pulse(void)
{
    uint8_t i;
    UzenetPlatformLinkPin(1u);
    for(i=0u;i<UZENET_LINK_PULSE_FRAMES;i++)UzenetPlatformWaitFrame();
    UzenetPlatformLinkPin(0u);
}

UzenetBootResult UzenetBootWaitForLink(uint16_t timeout_frames)
{
    uint8_t windows=0u;
    while(timeout_frames){
        if(UzenetPlatformCancelled())return UZENET_BOOT_CANCELLED;
        uint16_t window=windows?15u:12u;
        if(window>timeout_frames)window=timeout_frames;
        if(windows==1u || (windows>1u && ((windows-1u)%6u)==0u))link_start_pulse();
        if(windows<255u)++windows;
        UzenetPlatformUartPut(UZENET_CMD_LINK_PING);
        if(wait_raw_byte(UZENET_EVT_LINK_PONG,window)) return UZENET_BOOT_OK;
        timeout_frames=(uint16_t)(timeout_frames-window);
    }
    return UzenetPlatformCancelled()?UZENET_BOOT_CANCELLED:UZENET_BOOT_NO_LINK;
}

UzenetBootResult UzenetBootRetriggerLink(uint16_t timeout_frames)
{
    return UzenetBootWaitForLink(timeout_frames);
}

static UzenetBootResult wait_rsvp(uint16_t timeout_frames,UzenetBootReply *reply,
                                  uint8_t expected_bytes)
{
    uint8_t stored=0u,started=0u;
    if(reply) reply->length=0u;
    if(!expected_bytes || expected_bytes>UZENET_BOOT_MAX_RSVP_BYTES)
        return UZENET_BOOT_BAD_REPLY;
    while(timeout_frames--){
        if(UzenetPlatformCancelled())return UZENET_BOOT_CANCELLED;
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            const uint8_t b=(uint8_t)r;
            if(!started){
                if(b!=UZENET_EVT_RSVP_RESULT) continue;
                started=1u;
            }
            if(reply) reply->bytes[stored]=b;
            ++stored;
            if(stored==expected_bytes){ if(reply) reply->length=stored; return UZENET_BOOT_OK; }
        }
        UzenetPlatformWaitFrame();
    }
    return UZENET_BOOT_BAD_REPLY;
}

UzenetBootResult UzenetBootIdentify(const uint8_t rom_id[8],uint16_t auto_filter,
                                    uint8_t probe_mode,uint16_t send_timeout_frames,
                                    uint16_t reply_timeout_frames,UzenetBootReply *reply)
{
    uint8_t i; UzenetBootResult result;
    if(!rom_id) return UZENET_BOOT_SEND_FAILED;
    result=UzenetBootWaitForLink(send_timeout_frames);
    if(result!=UZENET_BOOT_OK) return result;
    UzenetPlatformUartPut(UZENET_CMD_ROM_IDENTIFY);
    for(i=0u;i<8u;i++) UzenetPlatformUartPut(rom_id[i]);
    UzenetPlatformUartPut(UZENET_CMD_SET_AUTO_FILTER);
    UzenetPlatformUartPut((uint8_t)(auto_filter>>8));
    UzenetPlatformUartPut((uint8_t)auto_filter);
    UzenetPlatformUartPut(UZENET_CMD_CHECK_RSVP);
    UzenetPlatformUartPut(probe_mode);
    return wait_rsvp(reply_timeout_frames,reply,
        (probe_mode&UZENET_PROBE_MODE_TCP_GAMEPLAY)?3u:10u);
}

static uint8_t un_crc8_step(uint8_t crc, uint8_t b)
{
    uint8_t i;
    crc^=b;
    for(i=0u;i<8u;i++) crc=(uint8_t)((crc&0x80u)?(((unsigned)crc<<1)^0x07u):((unsigned)crc<<1));
    return crc;
}

static void un_tx_escaped(uint8_t b)
{
    if(b==UN_BOOT_DELIM || b==UN_BOOT_ESCAPE){
        UzenetPlatformUartPut(UN_BOOT_ESCAPE);
        UzenetPlatformUartPut((uint8_t)(b^0x20u));
    }else{
        UzenetPlatformUartPut(b);
    }
}

static void un_send_frame(uint8_t type, const uint8_t *payload, uint8_t len)
{
    uint8_t i, crc=un_crc8_step(0u,type);
    UzenetPlatformUartPut(UN_BOOT_DELIM);
    un_tx_escaped(type);
    for(i=0u;i<len;i++){
        crc=un_crc8_step(crc,payload[i]);
        un_tx_escaped(payload[i]);
    }
    un_tx_escaped(crc);
    UzenetPlatformUartPut(UN_BOOT_DELIM);
}

static uint8_t un_recv_frame(uint8_t *buf, uint8_t max_len, uint16_t timeout_frames, uint8_t *cancelled)
{
    uint8_t flags=0u, count=0u;
    *cancelled=0u;
    while(timeout_frames--){
        if(UzenetPlatformCancelled()){*cancelled=1u;return 0u;}
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            uint8_t b=(uint8_t)r;
            if(b==UN_BOOT_DELIM){
                if(flags==1u && count>=2u){
                    uint8_t i,crc=0u;
                    for(i=0u;i<count;i++) crc=un_crc8_step(crc,buf[i]);
                    if(!crc) return (uint8_t)(count-1u);
                }
                flags=1u; count=0u;
                continue;
            }
            if(!(flags&1u) || (flags&4u)) continue;
            if(flags&2u){
                flags&=(uint8_t)~2u;
                if(b!=0x5du && b!=0x5eu){flags|=4u;continue;}
                b^=0x20u;
            }else if(b==UN_BOOT_ESCAPE){
                flags|=2u; continue;
            }
            if(count>=max_len){flags|=4u;continue;}
            buf[count++]=b;
        }
        UzenetPlatformWaitFrame();
    }
    return 0u;
}

static UzenetBootResult pa7_enter(uint16_t timeout_frames)
{
    uint8_t high_frames=0u, i, cancelled=0u, rx[16];
    UzenetPlatformLinkPin(0u);
    UzenetPlatformUartFlushRx();
    while(high_frames<UN_BOOT_ARM_FRAMES){
        if(UzenetPlatformCancelled()) return UZENET_BOOT_CANCELLED;
        if(!timeout_frames) return UZENET_BOOT_BAUD_FAILED;
        --timeout_frames;
        if(UzenetPlatformLinkPinRead()) ++high_frames;
        else high_frames=0u;
        UzenetPlatformWaitFrame();
    }
    UzenetPlatformLinkPin(1u);
    for(i=0u;i<UN_BOOT_PULSE_FRAMES;i++){
        if(UzenetPlatformCancelled()){UzenetPlatformLinkPin(0u);return UZENET_BOOT_CANCELLED;}
        UzenetPlatformWaitFrame();
    }
    UzenetPlatformLinkPin(0u);
    while(UzenetPlatformLinkPinRead()){
        if(UzenetPlatformCancelled()) return UZENET_BOOT_CANCELLED;
        if(!timeout_frames) return UZENET_BOOT_BAUD_FAILED;
        --timeout_frames;
        UzenetPlatformWaitFrame();
    }
    while(!UzenetPlatformLinkPinRead()){
        if(UzenetPlatformCancelled()) return UZENET_BOOT_CANCELLED;
        if(!timeout_frames) return UZENET_BOOT_BAUD_FAILED;
        --timeout_frames;
        UzenetPlatformWaitFrame();
    }
    UzenetPlatformUartFlushRx();
    UzenetPlatformLinkPin(1u);
    i=un_recv_frame(rx,(uint8_t)sizeof(rx),timeout_frames?timeout_frames:30u,&cancelled);
    if(cancelled){UzenetPlatformLinkPin(0u);return UZENET_BOOT_CANCELLED;}
    if(i!=11u || rx[0]!=UN_BOOT_RSP_ENTERED || rx[1]!='U' || rx[2]!='N' || rx[3]!=UN_BOOT_PROTOCOL_VERSION){
        UzenetPlatformLinkPin(0u);
        return UZENET_BOOT_BAUD_FAILED;
    }
    return UZENET_BOOT_OK;
}

static UzenetBootResult pa7_exit(uint8_t mode, uint16_t timeout_frames)
{
    uint8_t cancelled=0u, rx[8], n;
    /* Keep PA7 low so ESP completes un_exit_locked() immediately after 0x83. */
    un_send_frame(UN_BOOT_CMD_EXIT,&mode,1u);
    n=un_recv_frame(rx,(uint8_t)sizeof(rx),timeout_frames,&cancelled);
    if(cancelled){UzenetPlatformLinkPin(0u);return UZENET_BOOT_CANCELLED;}
    if(n!=1u || rx[0]!=UN_BOOT_RSP_EXIT){UzenetPlatformLinkPin(0u);return UZENET_BOOT_BAUD_FAILED;}
    UzenetPlatformWaitFrame();
    UzenetPlatformLinkPin(0u);
    UzenetPlatformUartFlushRx();
    return UZENET_BOOT_OK;
}

static UzenetBootResult pa7_query_link(uint16_t timeout_frames, UzenetLinkInfo *info)
{
    uint8_t action=0u, cancelled=0u, rx[12], n;
    un_send_frame(UN_BOOT_CMD_LINK_CTRL,&action,1u);
    n=un_recv_frame(rx,(uint8_t)sizeof(rx),timeout_frames,&cancelled);
    if(cancelled) return UZENET_BOOT_CANCELLED;
    if(n!=9u || rx[0]!=UN_BOOT_RSP_LINK_CTRL) return UZENET_BOOT_BAUD_FAILED;
    if(info){
        info->saved=rx[1];
        info->state=rx[2];
        info->wifi_connected=rx[3];
        info->tls_open=rx[4];
        info->build_id=(uint32_t)rx[5]|((uint32_t)rx[6]<<8)|((uint32_t)rx[7]<<16)|((uint32_t)rx[8]<<24);
    }
    return UZENET_BOOT_OK;
}

UzenetBootResult UzenetBootQueryLink(uint16_t timeout_frames, UzenetLinkInfo *info)
{
    UzenetBootResult r;
    uint16_t cmd_frames=timeout_frames>120u?timeout_frames:120u;
    r=pa7_enter(cmd_frames);
    if(r!=UZENET_BOOT_OK) return r;
    r=pa7_query_link(cmd_frames,info);
    if(r!=UZENET_BOOT_OK){UzenetPlatformLinkPin(0u);return r;}
    return pa7_exit(0u,cmd_frames);
}

UzenetBootResult UzenetBootConfigurePassthrough(uint32_t baud,uint8_t set_features,
    uint16_t features_mask,uint16_t settle_frames,uint16_t verify_timeout_frames,
    UzenetLinkInfo *info)
{
    UzenetBootResult r;
    uint8_t cancelled=0u, rx[12], payload[4], n;
    uint16_t cmd_frames=verify_timeout_frames>120u?verify_timeout_frames:120u;
    if(baud && (baud<300UL || baud>1000000UL)) return UZENET_BOOT_BAUD_FAILED;
    r=pa7_enter(cmd_frames);
    if(r!=UZENET_BOOT_OK) return r;
    if(info){
        r=pa7_query_link(cmd_frames,info);
        if(r!=UZENET_BOOT_OK){UzenetPlatformLinkPin(0u);return r;}
    }
    if(set_features){
        payload[0]=(uint8_t)features_mask;
        payload[1]=(uint8_t)(features_mask>>8);
        un_send_frame(UN_BOOT_CMD_SET_FEATURES,payload,2u);
        n=un_recv_frame(rx,(uint8_t)sizeof(rx),cmd_frames,&cancelled);
        if(cancelled){UzenetPlatformLinkPin(0u);return UZENET_BOOT_CANCELLED;}
        if(n!=3u || rx[0]!=UN_BOOT_RSP_SET_FEATURES){UzenetPlatformLinkPin(0u);return UZENET_BOOT_BAUD_FAILED;}
    }
    if(baud){
        uint16_t wait=settle_frames<2u?2u:settle_frames;
        payload[0]=(uint8_t)baud;
        payload[1]=(uint8_t)(baud>>8);
        payload[2]=(uint8_t)(baud>>16);
        payload[3]=(uint8_t)(baud>>24);
        un_send_frame(UN_BOOT_CMD_SET_BAUD,payload,4u);
        n=un_recv_frame(rx,(uint8_t)sizeof(rx),cmd_frames,&cancelled);
        if(cancelled){UzenetPlatformLinkPin(0u);return UZENET_BOOT_CANCELLED;}
        if(n!=6u || rx[0]!=UN_BOOT_RSP_SET_BAUD){UzenetPlatformLinkPin(0u);return UZENET_BOOT_BAUD_FAILED;}
        while(wait--){
            if(UzenetPlatformCancelled()){UzenetPlatformLinkPin(0u);return UZENET_BOOT_CANCELLED;}
            UzenetPlatformWaitFrame();
        }
        UzenetPlatformUartReopen(baud);
        UzenetPlatformUartFlushRx();
    }
    r=pa7_exit(1u,cmd_frames);
    if(r!=UZENET_BOOT_OK) return r;
    if(!verify_timeout_frames) return UZENET_BOOT_OK;
    return UzenetBootWaitForLink(verify_timeout_frames);
}

UzenetBootResult UzenetBootSetCurrentBaud(uint32_t baud,uint16_t settle_frames,
                                          uint16_t verify_timeout_frames)
{
    if(baud<300UL || baud>1000000UL) return UZENET_BOOT_BAUD_FAILED;
    return UzenetBootConfigurePassthrough(baud,0u,0u,settle_frames,verify_timeout_frames,NULL);
}

UzenetBootResult UzenetBootRestoreDefaultBaud(uint16_t settle_frames,uint16_t verify_timeout_frames)
{
    return UzenetBootSetCurrentBaud(UZENET_BOOT_BAUD,settle_frames,verify_timeout_frames);
}

const char *UzenetBootResultText(UzenetBootResult result)
{
    switch(result){
        case UZENET_BOOT_OK:return "connected";
        case UZENET_BOOT_CANCELLED:return "cancelled";
        case UZENET_BOOT_NO_LINK:return "saved TLS link unavailable; run UNTool";
        case UZENET_BOOT_LINK_FAILED:return "saved TLS link failed; run UNTool";
        case UZENET_BOOT_SEND_FAILED:return "UzeNet raw send failed";
        case UZENET_BOOT_BAD_REPLY:return "UzeNet did not accept ROM identity";
        case UZENET_BOOT_BAUD_FAILED:return "ESP current-baud switch failed";
        case UZENET_BOOT_NO_WIFI:return "ESP has no Wi-Fi connection";
        case UZENET_BOOT_NOT_SET_UP:return "saved UzeNet link not configured; run UNTool";
        default:return "UzeNet startup failed";
    }
}
