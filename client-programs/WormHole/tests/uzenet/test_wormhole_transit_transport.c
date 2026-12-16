#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "../../uzenet_wormhole_transit.h"
#ifdef UW_EXTERNAL_STORE
#include "../../uw_store.h"
#include "../../uw_secretbox.h"
#endif

static uint8_t uart[256],socket_rx[262144],sent[8192];
static size_t uh,ut,sh,st,sent_n,max_uart;
static char logbuf[32768],line[1024]; static size_t logn,linen,send_left;
static int raw_mode,negotiated;
static uint32_t current_baud=9600,requested_fast_baud;
#ifdef UW_EXTERNAL_STORE
static uint8_t captured_wire[262144];static size_t captured_n;
#endif
static uint8_t peer_hs[UW_TRANSIT_ROLE_HANDSHAKE_MAX];static size_t peer_hs_n;
static void q(const void *p,size_t n){
    const uint8_t *b=p;
    if(ut-uh+n>=sizeof(uart)){fprintf(stderr,"UART ring overflow\n");exit(2);}
    while(n--)uart[ut++%sizeof(uart)]=*b++;
    if(ut-uh>max_uart)max_uart=ut-uh;
}
static void peer_data(const void *p,size_t n){ memcpy(socket_rx+st,p,n);st+=n; }
static int fail(const char *s){fprintf(stderr,"FAIL: %s\n",s);return 1;}
void UzenetBootOpenDefault(void){current_baud=9600;}
UzenetBootResult UzenetBootWaitForLink(uint16_t f){(void)f;return UZENET_BOOT_OK;}
UzenetBootResult UzenetBootSetCurrentBaud(uint32_t b,uint16_t s,uint16_t v){(void)s;(void)v;requested_fast_baud=b;current_baud=b;raw_mode=1;return UZENET_BOOT_OK;}
int16_t UzenetPlatformUartGet(void){return uh==ut?-1:uart[uh++%sizeof(uart)];}
void UzenetPlatformUartFlushRx(void){uh=ut;}
void UzenetPlatformWaitFrame(void){}
void UzenetPlatformUartReopen(uint32_t b){current_baud=b;}
static void command(void){
    line[linen]=0;
    if(!strncmp(line,"AT+CIPSEND=",11)){
        send_left=strtoul(line+11,0,10);sent_n=0;q(">",1);
    }else if(!strcmp(line,"AT+CIPRECVDATA=32\r\n")){
        char h[40];size_t n=st-sh;if(n>32)n=32;
        snprintf(h,sizeof(h),"+CIPRECVDATA:%u,",(unsigned)n);q(h,strlen(h));
        q(socket_rx+sh,n);sh+=n;q("\r\nOK\r\n",6);
    }else if(!strcmp(line,"AT+CIPSSLCSNI?\r\n")){
        static const char answer[]="+CIPSSLCSNI:\"saved.test\"\r\nOK\r\n";q(answer,sizeof(answer)-1);
    }else if(!strncmp(line,"AT",2))q("OK\r\n",4);
    linen=0;
}
void UzenetPlatformUartPut(uint8_t b){
    if(logn+1<sizeof(logbuf))logbuf[logn++]=b;
    if(send_left){
        sent[sent_n++]=b;
        if(!--send_left){
#ifdef UW_EXTERNAL_STORE
            if(captured_n+sent_n<=sizeof(captured_wire)){memcpy(captured_wire+captured_n,sent,sent_n);captured_n+=sent_n;}
#endif
            q("SEND OK\r\n",9);
            if(sent_n>=4&&!memcmp(sent,"GET ",4)){
                static const char response[]="HTTP/1.1 101 Switching Protocols\r\nSec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n";
                peer_data(response,sizeof(response)-1);
            }else if(sent_n>=13&&!memcmp(sent,"please relay ",13))peer_data("ok\n",3);
            else if(!negotiated&&sent_n>2&&sent[sent_n-1]=='\n'&&sent[sent_n-2]=='\n'){
                peer_data(peer_hs,peer_hs_n);negotiated=1;
            }
        }
        return;
    }
    if(raw_mode){
        if(linen<sizeof(line)-1)line[linen++]=b;
        if(linen>=3&&line[linen-1]=='+'&&line[linen-2]=='+'&&line[linen-3]=='+'){raw_mode=0;linen=0;}
        return;
    }
    if(linen<sizeof(line)-1)line[linen++]=b;
    if(b=='\n')command();
}
static int random_bytes(void *ctx,uint8_t *out,size_t n){
    (void)ctx;if(n==16)memcpy(out,"the sample nonce",16);else memset(out,0x42,n);return 1;
}
int main(void){
    uint8_t master[32],tk[32],side[8],plain[512],frame[UW_TRANSIT_FRAME_MAX],wire[UW_TRANSIT_FRAME_MAX];
    unsigned i;size_t n,got;uw_transit peer;UzeWormholeTransitLink link;
    for(i=0;i<32;i++)master[i]=i+1;
    for(i=0;i<8;i++)side[i]=0x20+i;
    for(i=0;i<512;i++)plain[i]=i; /* includes NUL, CR/LF and every AT delimiter */
    if(!uw_transit_derive_key(master,tk)||!uw_transit_init(&peer,UW_TRANSIT_RECEIVER,tk,side)||
       !uw_transit_build_role_handshake(&peer,(char*)peer_hs,sizeof(peer_hs),&peer_hs_n))return fail("vectors");
    if(UzeWormholeTransitOpen(&link,UW_TRANSIT_SENDER,tk,side,"transit.magic-wormhole.io",4001,60,120)!=UZE_WORM_TRANSIT_OK)return fail("open");
    if(requested_fast_baud!=115200u||current_baud!=115200u||raw_mode||!link.esp.passive_mode)return fail("passive mode");
    if(UzeWormholeTransitNegotiate(&link,120)!=UZE_WORM_TRANSIT_OK)return fail("negotiate");
    if(UzeWormholeTransitSendRecord(&link,plain,sizeof(plain),frame)!=UZE_WORM_TRANSIT_OK||
       !uw_transit_open_record(&peer,sent,sent_n,wire,sizeof(wire),&got)||got!=512||memcmp(wire,plain,got))return fail("binary CIPSEND record");
    if(!uw_transit_seal_record(&peer,plain,sizeof(plain),wire,sizeof(wire),&n))return fail("peer record");
    peer_data(wire,n);q("+IPD,556\r\n",10);
    /* During arbitrarily slow AVR crypto, only the notification occupies UART. */
    for(i=0;i<60000;i++)UzenetPlatformWaitFrame();
    if(UzeWormholeTransitReceiveRecord(&link,frame,&got,120)!=UZE_WORM_TRANSIT_OK||got!=512||memcmp(frame+UW_TRANSIT_FRAME_OVERHEAD,plain,512))return fail("passive record receive");
#ifdef UW_EXTERNAL_STORE
    {
        static uint8_t big[32768],packet[32812],copy[32812];size_t len,j;uint32_t got32;
        for(j=0;j<sizeof(big);j++)big[j]=(uint8_t)(j*17u);
        /* The ordinary Python sender uses 16 KiB; exercise 32 KiB as well. */
        for(len=16384;len<=32768;len*=2){
            uint8_t nonce[24]={0};nonce[23]=(uint8_t)link.crypto.receive_nonce;
            if(!uw_secretbox_seal(link.crypto.receive_key,nonce,big,len,packet+4,sizeof(packet)-4,&n))return fail("large seal");
            packet[0]=(uint8_t)(n>>24);packet[1]=(uint8_t)(n>>16);packet[2]=(uint8_t)(n>>8);packet[3]=(uint8_t)n;
            peer_data(packet,n+4);
            if(UzeWormholeTransitReceiveStored(&link,frame,&got32,120)!=UZE_WORM_TRANSIT_OK||got32!=len)return fail("large stored receive");
            uw_store_read(40,copy,len);if(memcmp(copy,big,len))return fail("stored plaintext");
            /* Replayed nonces and forged ciphertext must fail. */
            peer_data(packet,n+4);
            if(UzeWormholeTransitReceiveStored(&link,frame,&got32,120)!=UZE_WORM_TRANSIT_CRYPTO_FAILED)return fail("replay accepted");
            nonce[23]=(uint8_t)link.crypto.receive_nonce;
            if(!uw_secretbox_seal(link.crypto.receive_key,nonce,big,len,packet+4,sizeof(packet)-4,&n))return fail("tamper vector");
            packet[n+3]^=1;memcpy(copy,packet+4,n);peer_data(packet,n+4);
            if(UzeWormholeTransitReceiveStored(&link,frame,&got32,120)!=UZE_WORM_TRANSIT_CRYPTO_FAILED)return fail("forgery accepted");
            uw_store_read(0,packet,n);if(memcmp(copy,packet,n))return fail("unauthenticated packet modified");
        }
    }
#endif
    if(UzeWormholeTransitClose(&link,60,2)!=UZE_WORM_TRANSIT_OK)return fail("close");
    logbuf[logn]=0;
    if(current_baud!=9600u||!strstr(logbuf,"AT+SYSSTORE=0\r\n")||!strstr(logbuf,"AT+CIPRECVMODE=1\r\n")||strstr(logbuf,"UART_DEF"))return fail("restore/persistence");
    if(max_uart>=96)return fail("receive chunk exceeded UART budget");
    {
        UzeWormholeWebSocket ws;uint8_t scratch[768];size_t count;
        static const uint8_t incoming[]={0x89,0,0x81,5,'h','e','l','l','o',0x81,5,'w','o','r','l','d'};
        if(UzeWormholeWebSocketOpen(&ws,"example.com",443,"/v1",random_bytes,0,scratch,sizeof(scratch),60,120,120)!=UZE_WORM_ESP_OK)return fail("passive TLS/WebSocket upgrade");
        peer_data(incoming,sizeof(incoming));
        if(UzeWormholeWebSocketReceiveText(&ws,scratch,sizeof(scratch),&count,120)!=UZE_WORM_ESP_OK||count!=5||memcmp(scratch,"hello",5))return fail("passive ping/text");
        if(sent_n!=6||sent[0]!=0x8a||sent[1]!=0x80)return fail("empty ping must send masked pong");
        if(UzeWormholeWebSocketReceiveText(&ws,scratch,sizeof(scratch),&count,120)!=UZE_WORM_ESP_OK||count!=5||memcmp(scratch,"world",5))return fail("coalesced next WebSocket frame");
        if(UzeWormholeWebSocketSendText(&ws,(const uint8_t*)"abc",3)!=UZE_WORM_ESP_OK||sent_n!=9||sent[0]!=0x81||sent[1]!=0x83||(sent[6]^sent[2])!='a')return fail("masked text send");
        if(UzeWormholeWebSocketClose(&ws,120)!=UZE_WORM_ESP_OK||current_baud!=9600u)return fail("TLS restore");
    }
    puts("PASS: passive TCP/TLS, binary Transit records, WebSocket upgrade/ping/coalescing, and 9600 restoration");
    return 0;
}

#ifdef UW_EXTERNAL_STORE
#include "../../uzenet_wormhole_filexfer.h"
int test_receive_file(const uint8_t key[32],const uint8_t *wire,size_t wire_n,uint32_t file_size,
                      UzeWormholeFileWriteFn write_fn){
    UzeWormholeTransitLink link;uint8_t side[8]={0},scratch[UW_TRANSIT_FRAME_MAX];
    captured_n=0;uh=ut=sh=st=sent_n=linen=send_left=logn=0;raw_mode=0;negotiated=1;
    if(wire_n>sizeof(socket_rx))return -1;
    peer_data(wire,wire_n);memset(&link,0,sizeof(link));
    if(!uw_transit_init(&link.crypto,UW_TRANSIT_RECEIVER,key,side))return -1;
    link.esp.passive_mode=1;
    return UzeWormholeReceiveFile(&link,file_size,write_fn,0,0,0,scratch,120);
}
size_t test_sent(uint8_t *out,size_t cap){if(sent_n>cap)return 0;memcpy(out,sent,sent_n);return sent_n;}
int test_websocket(const uint8_t *wire,size_t wire_n,uint8_t *out,size_t cap,size_t *n){
    UzeWormholeWebSocket ws;UzeWormholeTransportResult result;
    captured_n=0;uh=ut=sh=st=sent_n=linen=send_left=logn=0;raw_mode=0;negotiated=1;
    if(wire_n>sizeof(socket_rx))return -1;
    peer_data(wire,wire_n);memset(&ws,0,sizeof(ws));ws.esp.passive_mode=1;ws.random=random_bytes;
    result=UzeWormholeWebSocketReceiveText(&ws,0,UW_STORE_JSON_MAX,n,120);
    if(result==UZE_WORM_ESP_OK&&*n<=cap)uw_store_read(UW_STORE_MAILBOX,out,*n);
    return result;
}
#endif

#ifdef UW_EXTERNAL_STORE
int test_send_file(const uint8_t key[32],const uint8_t *ack,size_t ack_n,uint32_t file_size,UzeWormholeFileReadFn read_fn){
    UzeWormholeTransitLink link;uint8_t side[8]={0},scratch[UW_TRANSIT_FRAME_MAX];
    captured_n=0;uh=ut=sh=st=sent_n=linen=send_left=logn=0;raw_mode=0;negotiated=1;
    peer_data(ack,ack_n);memset(&link,0,sizeof(link));
    if(!uw_transit_init(&link.crypto,UW_TRANSIT_SENDER,key,side))return -1;
    link.esp.passive_mode=1;return UzeWormholeSendFile(&link,file_size,read_fn,0,0,0,scratch,120);
}
size_t test_output(uint8_t *out,size_t cap){if(captured_n>cap)return 0;memcpy(out,captured_wire,captured_n);return captured_n;}
#endif
