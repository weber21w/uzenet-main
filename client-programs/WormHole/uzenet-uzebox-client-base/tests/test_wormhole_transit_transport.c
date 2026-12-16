#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uzenet_wormhole_transit.h"

static uint8_t rx[8192]; static size_t rh,rt;
static char logbuf[32768]; static size_t logn;
static char line[512]; static size_t linen;
static int raw_mode; static uint32_t current_baud=9600;
static uint32_t requested_fast_baud;
static uint8_t peer_hs[UW_TRANSIT_ROLE_HANDSHAKE_MAX]; static size_t peer_hs_n;
static int role_queued;

static void qbytes(const void *p,size_t n){ const uint8_t *b=(const uint8_t*)p; while(n--) rx[rt++%sizeof(rx)]=*b++; }
static int fail(const char *s){ fprintf(stderr,"FAIL: %s\n",s); return 1; }

/* Boot helpers are deliberately mocked: this test begins once the ordinary
 * UzeNet saved link is healthy and checks the temporary Transit takeover. */
void UzenetBootOpenDefault(void){ current_baud=9600; }
UzenetBootResult UzenetBootWaitForLink(uint16_t f){ (void)f; return UZENET_BOOT_OK; }
UzenetBootResult UzenetBootSetCurrentBaud(uint32_t b,uint16_t s,uint16_t v){ (void)s;(void)v; requested_fast_baud=b; current_baud=b; raw_mode=1; return UZENET_BOOT_OK; }

int16_t UzenetPlatformUartGet(void){ if(rh==rt) return -1; return rx[rh++%sizeof(rx)]; }
void UzenetPlatformUartFlushRx(void){ rh=rt; }
void UzenetPlatformWaitFrame(void){}
void UzenetPlatformUartReopen(uint32_t b){ current_baud=b; }

static void finish_command(void){
    line[linen]=0;
    if(!strcmp(line,"AT+CIPSEND\r\n")){ qbytes(">",1); raw_mode=1; }
    else if(!strncmp(line,"AT+UART_CUR=9600",16)){ qbytes("OK\r\n",4); }
    else if(!strncmp(line,"AT",2)){ qbytes("OK\r\n",4); }
    linen=0;
}

void UzenetPlatformUartPut(uint8_t b){
    if(logn+1<sizeof(logbuf)) logbuf[logn++]=(char)b;
    if(raw_mode){
        /* +++ exits transparent mode and is not itself line-oriented. */
        if(logn>=3 && logbuf[logn-3]=='+'&&logbuf[logn-2]=='+'&&logbuf[logn-1]=='+'){
            raw_mode=0; linen=0; return;
        }
        if(linen<sizeof(line)-1) line[linen++]=(char)b;
        if(linen>=13 && !memcmp(line,"please relay ",13) && b=='\n'){
            qbytes("ok\n",3); linen=0; return;
        }
        if(linen>=2 && line[linen-1]=='\n'&&line[linen-2]=='\n'&&!role_queued){
            qbytes(peer_hs,peer_hs_n); role_queued=1; linen=0; return;
        }
        if(linen==3 && !memcmp(line,"go\n",3)){ linen=0; return; }
    }else{
        if(linen<sizeof(line)-1) line[linen++]=(char)b;
        if(b=='\n') finish_command();
    }
}

int main(void){
    uint8_t master[32],tk[32],side[8]; unsigned i; size_t n;
    uw_transit peer;
    UzeWormholeTransitLink link;
    UzeWormholeTransitResult r;
    for(i=0;i<32u;i++) master[i]=(uint8_t)(i+1u);
    for(i=0;i<8u;i++) side[i]=(uint8_t)(0x20u+i);
    if(!uw_transit_derive_key(master,tk)) return fail("derive key");
    /* sender expects a receiver role handshake */
    if(!uw_transit_init(&peer,UW_TRANSIT_SENDER,tk,side) || !uw_transit_build_expected_peer_handshake(&peer,(char*)peer_hs,sizeof(peer_hs),&n)) return fail("peer vector");
    peer_hs_n=n;
    r=UzeWormholeTransitOpen(&link,UW_TRANSIT_SENDER,tk,side,"transit.magic-wormhole.io",4001,60,120);
    if(r!=UZE_WORM_TRANSIT_OK) return fail(UzeWormholeTransitResultText(r));
    if(requested_fast_baud!=115200u||current_baud!=115200u||!raw_mode) return fail("fast baud/raw mode");
    r=UzeWormholeTransitNegotiate(&link,120); if(r!=UZE_WORM_TRANSIT_OK) return fail(UzeWormholeTransitResultText(r));
    r=UzeWormholeTransitClose(&link,60,2); if(r!=UZE_WORM_TRANSIT_OK) return fail(UzeWormholeTransitResultText(r));
    logbuf[logn]=0;
    if(current_baud!=9600u) return fail("did not restore 9600");
    if(!strstr(logbuf,"AT+CIPSTART=\"TCP\",\"transit.magic-wormhole.io\",4001\r\n")) return fail("missing TCP relay command");
    if(!strstr(logbuf,"AT+SYSSTORE=0\r\n")) return fail("missing nonpersistent mode");
    if(!strstr(logbuf,"AT+UART_CUR=9600,8,1,0,0\r\n")) return fail("missing runtime baud restore");
    if(strstr(logbuf,"UART_DEF")) return fail("persistent boot baud was modified");
    puts("PASS: ESP-AT Transit takeover uses 115200 UART_CUR, raw TCP relay, and restores 9600 without touching UART_DEF");
    return 0;
}
