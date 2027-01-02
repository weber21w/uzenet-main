#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../uzenet_boot_client.h"

static uint8_t rx[512],tx[1024];
static size_t rx_len,rx_pos,tx_len;
static unsigned waits,flushes,reopens;
static uint32_t last_baud, esp_baud;
static uint16_t esp_features;
static uint8_t raw_probe_len;

/* Minimal ESP PA7 binary session simulator */
static uint8_t avr_low, esp_ack_frames, session_active, pending_exit_mode, entered_sent;
static uint8_t pin_high_frames, pin_low_frames, exit_armed;
static uint8_t rx_frame[32], rx_flags, rx_cnt;

static uint8_t crc_buf(const uint8_t *p, uint8_t n){
    uint8_t c=0;
    for(uint8_t i=0;i<n;i++){
        c^=p[i];
        for(uint8_t b=0;b<8;b++) c=(uint8_t)((c&0x80u)?(((unsigned)c<<1)^0x07u):((unsigned)c<<1));
    }
    return c;
}
static void feed(const void*d,size_t n){ assert(rx_len+n<=sizeof(rx)); memcpy(rx+rx_len,d,n);rx_len+=n; }
static void send_un(uint8_t type, const uint8_t *payload, uint8_t len){
    uint8_t raw[32]; raw[0]=type; if(len) memcpy(raw+1,payload,len);
    uint8_t crc=crc_buf(raw,len+1); raw[len+1]=crc;
    uint8_t d=0x7e; feed(&d,1);
    for(uint8_t i=0;i<len+2;i++){
        uint8_t b=raw[i];
        if(b==0x7e || b==0x7d){ uint8_t e[2]={0x7d,(uint8_t)(b^0x20u)}; feed(e,2); }
        else feed(&b,1);
    }
    feed(&d,1);
}

static void reset_io(void){
    rx_len=rx_pos=tx_len=waits=flushes=reopens=0;
    last_baud=9600UL; esp_baud=9600UL; esp_features=0; raw_probe_len=0;
    avr_low=0; esp_ack_frames=0; session_active=0; pending_exit_mode=0; entered_sent=0;
    pin_high_frames=0; pin_low_frames=0; exit_armed=0; rx_flags=0; rx_cnt=0;
}

void UzenetPlatformLinkPin(uint8_t low){
    uint8_t was_low=avr_low;
    avr_low=low?1u:0u;
    if(!session_active && was_low && !avr_low && pin_high_frames>=6u && pin_low_frames>=2u && pin_low_frames<=6u){
        /* Valid PA7 entry pulse -> ESP drives ACK low for 2 frames then enters session */
        esp_ack_frames=2u;
        session_active=1u;
        entered_sent=0u;
        rx_flags=0; rx_cnt=0;
    }
    if(session_active && avr_low && !esp_ack_frames && !entered_sent && !exit_armed){
        /* AVR asserted READY -> ESP flushes UN_ENTERED */
        uint8_t entry[10]={'U','N',4,2,0xff,1,0,2,1,40};
        entered_sent=1u;
        send_un(0x80,entry,10);
    }
}

uint8_t UzenetPlatformLinkPinRead(void){
    if(avr_low || esp_ack_frames) return 0u;
    return 1u;
}

int16_t UzenetPlatformUartGet(void){return rx_pos<rx_len?rx[rx_pos++]:-1;}

static void handle_session_frame(const uint8_t *f, uint8_t n){
    uint8_t type=f[0];
    if(type==0x09 && n==5){
        uint32_t b=(uint32_t)f[1]|((uint32_t)f[2]<<8)|((uint32_t)f[3]<<16)|((uint32_t)f[4]<<24);
        esp_baud=b;
        uint8_t rep[5]={f[1],f[2],f[3],f[4],12};
        send_un(0x89,rep,5);
    }else if(type==0x0a && n==3){
        esp_features=(uint16_t)f[1]|((uint16_t)f[2]<<8);
        uint8_t rep[2]={f[1],f[2]};
        send_un(0x8a,rep,2);
    }else if(type==0x0b && n==2){
        uint8_t rep[8]={1,2,1,1,0x78,0x56,0x34,0x12};
        send_un(0x8b,rep,8);
    }else if(type==0x03 && (n==1 || n==2)){
        pending_exit_mode=(n==2)?f[1]:0u;
        send_un(0x83,NULL,0);
        exit_armed=1u;
    }
}

void UzenetPlatformUartPut(uint8_t b){
    assert(tx_len<sizeof(tx)); tx[tx_len++]=b;
    if(session_active){
        if(b==0x7e){
            if(rx_flags==1u && rx_cnt>=2u && crc_buf(rx_frame,rx_cnt)==0u)
                handle_session_frame(rx_frame,(uint8_t)(rx_cnt-1u));
            rx_flags=1u; rx_cnt=0;
            return;
        }
        if(!(rx_flags&1u) || (rx_flags&4u)) return;
        if(rx_flags&2u){ rx_flags&=~2u; b^=0x20u; }
        else if(b==0x7d){ rx_flags|=2u; return; }
        if(rx_cnt<sizeof(rx_frame)) rx_frame[rx_cnt++]=b; else rx_flags|=4u;
        return;
    }
    if(b==0x37 && raw_probe_len==0u){ uint8_t p=0x38; feed(&p,1); return; }
    if(++raw_probe_len==14u){ static const uint8_t r[]={0x36,0x44,0x02}; feed(r,sizeof(r)); raw_probe_len=0u; }
}

void UzenetPlatformUartReopen(uint32_t b){last_baud=b;reopens++;}
void UzenetPlatformUartFlushRx(void){rx_pos=rx_len;flushes++;}
void UzenetPlatformWaitFrame(void){
    waits++;
    if(!session_active){
        if(!avr_low){ if(pin_high_frames<255u) pin_high_frames++; pin_low_frames=0; }
        else { pin_low_frames++; }
    }else{
        if(esp_ack_frames){
            esp_ack_frames--;
        }
        if(exit_armed && avr_low){
            session_active=0; exit_armed=0;
            if(!pending_exit_mode){ esp_baud=9600UL; esp_features=0; }
            pin_high_frames=0; pin_low_frames=0; raw_probe_len=0;
        }
    }
}

int main(void){
    static const uint8_t rom[8]={'T','E','S','T','0','0','0','1'}; UzenetBootReply reply; UzenetLinkInfo info;
    reset_io(); UzenetBootOpenDefault(); assert(last_baud==9600UL&&reopens==1&&flushes==1);
    reset_io(); assert(UzenetBootWaitForLink(5)==UZENET_BOOT_OK); assert(tx_len==1&&tx[0]==0x37);
    reset_io();
    assert(UzenetBootIdentify(rom,0x1234,0x20,4,4,&reply)==UZENET_BOOT_OK);
    assert(reply.length==3&&reply.bytes[0]==0x36);
    assert(tx[0]==0x37 && tx_len==15 && tx[1]==0x20 && !memcmp(tx+2,rom,8));
    reset_io(); assert(UzenetBootRetriggerLink(4)==UZENET_BOOT_OK); assert(tx[0]==0x37);

    /* Binary PA7 UN_SET_BAUD + UN_EXIT(1) passthrough + LINK_PING */
    reset_io();
    assert(UzenetBootSetCurrentBaud(115200UL,3,90)==UZENET_BOOT_OK);
    assert(last_baud==115200UL && esp_baud==115200UL && reopens==1 && !session_active);
    assert(tx[tx_len-1]==0x37);
    assert(waits<30u); /* No 1-second +++ guard delay! */

    /* Combined binary PA7 link query + UN_SET_FEATURES + UN_SET_BAUD + UN_EXIT(1) */
    reset_io(); memset(&info,0,sizeof(info));
    assert(UzenetBootConfigurePassthrough(57600UL,1u,0x3ffeu,2u,60u,&info)==UZENET_BOOT_OK);
    assert(info.saved==1 && info.state==2 && info.wifi_connected==1 && info.tls_open==1 && info.build_id==0x12345678UL);
    assert(last_baud==57600UL && esp_baud==57600UL && esp_features==0x3ffeu && !session_active);

    /* Read-only UN_LINK_CTRL query restores session cleanly with UN_EXIT(0) */
    reset_io(); memset(&info,0,sizeof(info));
    assert(UzenetBootQueryLink(60u,&info)==UZENET_BOOT_OK);
    assert(info.saved==1 && info.build_id==0x12345678UL && !session_active);

    assert(UzenetBootSetCurrentBaud(0,1,1)==UZENET_BOOT_BAUD_FAILED);
    puts("PASS: binary PA7 saved-TLS boot probe, UN_LINK_CTRL, UN_SET_FEATURES, UN_SET_BAUD, UN_EXIT(1)");
    return 0;
}
