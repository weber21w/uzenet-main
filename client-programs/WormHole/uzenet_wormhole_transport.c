#include "uzenet_wormhole_transport.h"
#include "uw_progmem.h"
#ifdef UW_EXTERNAL_STORE
#include "uw_store.h"
#endif
#include <string.h>

static uint8_t token_step_p(const char *token,uint8_t pos,uint8_t byte)
{
    uint8_t wanted=uw_pgm_u8(token+pos);
    if(byte==wanted){
        ++pos;
        if(uw_pgm_u8(token+pos)==0) return 0xffu;
        return pos;
    }
    return byte==uw_pgm_u8(token)?1u:0u;
}

static void put_text(const char *s)
{
    while(*s) UzenetPlatformUartPut((uint8_t)*s++);
}

static void put_text_p(const char *s)
{
    size_t i=0; uint8_t c;
    while((c=uw_pgm_u8(s+i++))!=0) UzenetPlatformUartPut(c);
}

static void put_u16(uint16_t x)
{
    char b[5];
    uint8_t n=0;
    do{
        b[n++]=(char)('0'+(x%10u));
        x=(uint16_t)(x/10u);
    }while(x&&n<sizeof(b));
    while(n) UzenetPlatformUartPut((uint8_t)b[--n]);
}

static int wait_ok(uint16_t frames)
{
    uint8_t op=0,ep=0,fp=0;
    while(frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            uint8_t b=(uint8_t)r;
            op=token_step_p(UW_PSTR("OK\r\n"),op,b);
            ep=token_step_p(UW_PSTR("ERROR\r\n"),ep,b);
            fp=token_step_p(UW_PSTR("FAIL\r\n"),fp,b);
            if(op==0xffu) return 1;
            if(ep==0xffu||fp==0xffu) return 0;
        }
        UzenetPlatformWaitFrame();
    }
    return 0;
}

static int wait_prompt(uint16_t frames)
{
    uint8_t ep=0;
    while(frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            uint8_t b=(uint8_t)r;
            if(b=='>') return 1;
            ep=token_step_p(UW_PSTR("ERROR\r\n"),ep,b);
            if(ep==0xffu) return 0;
        }
        UzenetPlatformWaitFrame();
    }
    return 0;
}

static int command_p(const char *s,uint16_t frames)
{
    UzenetPlatformUartFlushRx();
    put_text_p(s);
    return wait_ok(frames);
}

static int enter_command_mode(uint16_t frames)
{
    uint8_t i;
    /* >20 ms guard on each side of +++, followed by ESP-AT's one-second
     * post-escape delay before the first command. */
    UzenetPlatformWaitFrame();
    UzenetPlatformWaitFrame();
    UzenetPlatformUartPut('+');
    UzenetPlatformUartPut('+');
    UzenetPlatformUartPut('+');
    UzenetPlatformWaitFrame();
    UzenetPlatformWaitFrame();
    for(i=0;i<60u;i++) UzenetPlatformWaitFrame();
    if(command_p(UW_PSTR("AT\r\n"),frames)) return 1;
    /* If no transparent connection was active, a direct AT retry can still
     * recover the command-mode case. */
    return command_p(UW_PSTR("AT\r\n"),frames);
}

static int query_sni(char out[UZE_WORM_ESP_SNI_MAX+1u],uint16_t frames)
{
    uint8_t pp=0,op=0,ep=0;
    uint8_t in_quote=0,seen_prefix=0;
    size_t n=0;
    UzenetPlatformUartFlushRx();
    put_text_p(UW_PSTR("AT+CIPSSLCSNI?\r\n"));
    out[0]=0;
    while(frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            uint8_t b=(uint8_t)r;
            op=token_step_p(UW_PSTR("OK\r\n"),op,b);
            ep=token_step_p(UW_PSTR("ERROR\r\n"),ep,b);
            if(ep==0xffu) return 0;
            if(!seen_prefix){
                pp=token_step_p(UW_PSTR("+CIPSSLCSNI:"),pp,b);
                if(pp==0xffu) seen_prefix=1;
            }else if(!in_quote){
                if(b=='"') in_quote=1;
            }else if(b=='"'){
                out[n]=0;
                in_quote=2;
            }else if(in_quote==1u){
                if(n>=UZE_WORM_ESP_SNI_MAX) return 0;
                out[n++]=(char)b;
            }
            if(op==0xffu) return seen_prefix&&in_quote==2u;
        }
        UzenetPlatformWaitFrame();
    }
    return 0;
}

static int set_sni(const char *host,uint16_t frames)
{
    if(!host||strlen(host)>UZE_WORM_ESP_SNI_MAX) return 0;
    UzenetPlatformUartFlushRx();
    put_text_p(UW_PSTR("AT+CIPSSLCSNI=\""));
    put_text(host);
    put_text_p(UW_PSTR("\"\r\n"));
    return wait_ok(frames);
}

static int close_socket(uint16_t frames)
{
    /* CIPCLOSE can report ERROR when the old saved socket has already dropped;
     * accept either result because the next CIPSTART is authoritative. */
    UzenetPlatformUartFlushRx();
    put_text_p(UW_PSTR("AT+CIPCLOSE\r\n"));
    (void)wait_ok(frames);
    return 1;
}

static UzeWormholeTransportResult prepare_public_stream(UzeWormholeEspTransport *t,
                                                         uint16_t cmd_frames,
                                                         uint16_t connect_frames)
{
    memset(t,0,sizeof(*t));
    UzenetBootOpenDefault();
    if(UzenetBootWaitForLink(connect_frames)!=UZENET_BOOT_OK) return UZE_WORM_ESP_CONNECT_FAILED;
    if(UzenetBootSetCurrentBaud(UZE_WORMHOLE_WS_RUN_BAUD,2u,cmd_frames)!=UZENET_BOOT_OK)
        return UZE_WORM_ESP_COMMAND_FAILED;
    t->fast_baud=1u;
    if(!enter_command_mode(cmd_frames)) return UZE_WORM_ESP_NO_AT;
    if(!command_p(UW_PSTR("AT+SYSSTORE=0\r\n"),cmd_frames)) return UZE_WORM_ESP_COMMAND_FAILED;
    if(!command_p(UW_PSTR("AT+CIPRECONNINTV=0\r\n"),cmd_frames)) return UZE_WORM_ESP_COMMAND_FAILED;
    if(!command_p(UW_PSTR("AT+CIPMODE=0\r\n"),cmd_frames)) return UZE_WORM_ESP_COMMAND_FAILED;
    close_socket(cmd_frames);
    if(!command_p(UW_PSTR("AT+CIPDINFO=0\r\n"),cmd_frames)||
       !command_p(UW_PSTR("AT+CIPRECVMODE=1\r\n"),cmd_frames)) return UZE_WORM_ESP_COMMAND_FAILED;
    return UZE_WORM_ESP_OK;
}

static UzeWormholeTransportResult enter_passive_stream(UzeWormholeEspTransport *t,
                                                    uint16_t cmd_frames)
{
    (void)cmd_frames;
    t->passive_mode=1u;
    return UZE_WORM_ESP_OK;
}

int UzeWormholeEspStreamBegin(UzeWormholeEspTransport *t,size_t n)
{
    if(!t||t->io_failed) return 0;
    if(!t->passive_mode) return t->raw_mode;
    put_text_p(UW_PSTR("AT+CIPSEND=")); put_u16((uint16_t)n);
    put_text_p(UW_PSTR("\r\n"));
    if(!wait_prompt(120u)){ t->io_failed=1u; return 0; }
    return 1;
}
int UzeWormholeEspStreamEnd(UzeWormholeEspTransport *t)
{
    if(!t||t->io_failed) return 0;
    if(!t->passive_mode) return t->raw_mode;
    if(!wait_ok(120u)){ t->io_failed=1u; return 0; }
    return 1;
}
int16_t UzeWormholeEspStreamGet(UzeWormholeEspTransport *t)
{
    uint8_t prefix=0,error=0,state=0,n=0,got=0;
    uint16_t frames=120u;
    if(!t||t->io_failed) return -2;
    if(!t->passive_mode) return UzenetPlatformUartGet();
    if(t->rx_pos<t->rx_len) return t->rx[t->rx_pos++];
    t->rx_pos=t->rx_len=0;
    put_text_p(UW_PSTR("AT+CIPRECVDATA=32\r\n"));
    while(frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            uint8_t c=(uint8_t)r;
            if(!state){
                prefix=token_step_p(UW_PSTR("+CIPRECVDATA:"),prefix,c);
                error=token_step_p(UW_PSTR("ERROR\r\n"),error,c);
                if(error==0xffu) return -1; /* empty/closed socket */
                if(prefix==0xffu) state=1;
            }else if(state==1u){
                if(c>='0'&&c<='9'){
                    if(n>3u||(n=(uint8_t)(n*10u+c-'0'))>sizeof(t->rx)) goto failed;
                }else if(c==','){
                    if(!n){ if(!wait_ok(120u)) goto failed; return -1; }
                    state=2;
                }else goto failed;
            }else{
                t->rx[got++]=c;
                if(got==n){
                    if(!wait_ok(120u)) goto failed;
                    t->rx_len=n; t->rx_pos=1;
                    return t->rx[0];
                }
            }
        }
        UzenetPlatformWaitFrame();
    }
failed:
    t->io_failed=1u;
    return -2;
}

UzeWormholeTransportResult UzeWormholeEspOpenTls(UzeWormholeEspTransport *t,
                                                 const char *host,uint16_t port,
                                                 uint16_t cmd_frames,
                                                 uint16_t connect_frames)
{
    UzeWormholeTransportResult r;
    if(!t||!host||!*host||strlen(host)>UZE_WORM_ESP_SNI_MAX||port==0u)
        return UZE_WORM_ESP_BAD_ARG;
    r=prepare_public_stream(t,cmd_frames,connect_frames);
    if(r!=UZE_WORM_ESP_OK) return r;
    if(!query_sni(t->saved_sni,cmd_frames)) return UZE_WORM_ESP_SNI_QUERY_FAILED;
    t->have_saved_sni=1u;
    if(!command_p(UW_PSTR("AT+CIPSSLCCONF=0\r\n"),cmd_frames)) return UZE_WORM_ESP_COMMAND_FAILED;
    if(!set_sni(host,cmd_frames)) return UZE_WORM_ESP_COMMAND_FAILED;
    UzenetPlatformUartFlushRx();
    put_text_p(UW_PSTR("AT+CIPSTART=\"SSL\",\""));
    put_text(host);
    put_text_p(UW_PSTR("\","));
    put_u16(port);
    put_text_p(UW_PSTR("\r\n"));
    if(!wait_ok(connect_frames)) return UZE_WORM_ESP_CONNECT_FAILED;
    return enter_passive_stream(t,cmd_frames);
}

UzeWormholeTransportResult UzeWormholeEspOpenTcp(UzeWormholeEspTransport *t,
                                                 const char *host,uint16_t port,
                                                 uint16_t cmd_frames,
                                                 uint16_t connect_frames)
{
    UzeWormholeTransportResult r;
    if(!t||!host||!*host||strlen(host)>UZE_WORM_ESP_SNI_MAX||port==0u)
        return UZE_WORM_ESP_BAD_ARG;
    r=prepare_public_stream(t,cmd_frames,connect_frames);
    if(r!=UZE_WORM_ESP_OK) return r;
    UzenetPlatformUartFlushRx();
    put_text_p(UW_PSTR("AT+CIPSTART=\"TCP\",\""));
    put_text(host);
    put_text_p(UW_PSTR("\","));
    put_u16(port);
    put_text_p(UW_PSTR("\r\n"));
    if(!wait_ok(connect_frames)) return UZE_WORM_ESP_CONNECT_FAILED;
    return enter_passive_stream(t,cmd_frames);
}

UzeWormholeTransportResult UzeWormholeEspRestoreSavedLink(UzeWormholeEspTransport *t,
                                                          uint16_t frames)
{
    if(!t) return UZE_WORM_ESP_BAD_ARG;
    if(t->raw_mode&&!enter_command_mode(frames)) return UZE_WORM_ESP_NO_AT;
    (void)command_p(UW_PSTR("AT+CIPMODE=0\r\n"),frames);
    close_socket(frames);
    if(t->have_saved_sni&&!set_sni(t->saved_sni,frames))
        return UZE_WORM_ESP_COMMAND_FAILED;
    if(t->fast_baud){
        uint16_t i;
        /* ESPSETUP owns UART_DEF=9600. Only this boot's UART_CUR was raised. */
        UzenetPlatformUartFlushRx();
        put_text_p(UW_PSTR("AT+UART_CUR=9600,8,1,0,0\r\n"));
        for(i=0u;i<2u;i++) UzenetPlatformWaitFrame();
        UzenetPlatformUartReopen(UZENET_BOOT_BAUD);
        UzenetPlatformUartFlushRx();
        put_text_p(UW_PSTR("AT\r\n"));
        if(!wait_ok(frames)) return UZE_WORM_ESP_COMMAND_FAILED;
        t->fast_baud=0u;
    }
    UzenetPlatformUartFlushRx();
    put_text_p(UW_PSTR("AT+RST\r\n"));
    (void)wait_ok(frames);
    t->raw_mode=0; t->passive_mode=0; t->rx_pos=t->rx_len=0;
    return UZE_WORM_ESP_OK;
}

static int read_http_header(UzeWormholeEspTransport *t,uint8_t *buf,size_t cap,size_t *n_out,uint16_t frames)
{
    size_t n=0;
    uint8_t tail=0;
    while(frames--){
        int16_t r;
        while((r=UzeWormholeEspStreamGet(t))>=0){
            uint8_t b=(uint8_t)r;
            if(n>=cap) return 0;
            buf[n++]=b;
            if((tail==0u&&b=='\r')||(tail==2u&&b=='\r')) tail++;
            else if((tail==1u&&b=='\n')||(tail==3u&&b=='\n')){
                tail++;
                if(tail==4u){
                    if(n_out) *n_out=n;
                    return 1;
                }
            }else{
                tail=(b=='\r')?1u:0u;
            }
        }
        UzenetPlatformWaitFrame();
    }
    return 0;
}

UzeWormholeTransportResult UzeWormholeWebSocketOpen(UzeWormholeWebSocket *w,
                                                    const char *host,uint16_t port,
                                                    const char *path,
                                                    UzeWormholeRandomFn random,
                                                    void *random_ctx,
                                                    uint8_t *scratch,size_t cap,
                                                    uint16_t cmd_frames,
                                                    uint16_t connect_frames,
                                                    uint16_t http_frames)
{
    uint8_t key[UW_WS_KEY_BYTES];
    char key_b64[UW_WS_KEY_B64_BYTES+1u];
    size_t n=0;
    UzeWormholeTransportResult r;
    if(!w||!host||!path||!random||!scratch||cap<256u) return UZE_WORM_ESP_BAD_ARG;
    memset(w,0,sizeof(*w));
    w->random=random;
    w->random_ctx=random_ctx;
    r=UzeWormholeEspOpenTls(&w->esp,host,port,cmd_frames,connect_frames);
    if(r!=UZE_WORM_ESP_OK) return r;
    if(!random(random_ctx,key,sizeof(key))||
       !uw_ws_build_upgrade_request(host,path,key,scratch,cap,&n,key_b64)){
        memset(key,0,sizeof(key));
        return UZE_WORM_WS_HTTP_FAILED;
    }
    memset(key,0,sizeof(key));
    {
        size_t i;
        if(!UzeWormholeEspStreamBegin(&w->esp,n)) return UZE_WORM_ESP_COMMAND_FAILED;
        for(i=0;i<n;i++) UzenetPlatformUartPut(scratch[i]);
        if(!UzeWormholeEspStreamEnd(&w->esp)) return UZE_WORM_ESP_COMMAND_FAILED;
    }
    if(!read_http_header(&w->esp,scratch,cap,&n,http_frames)||
       !uw_ws_verify_upgrade_response(scratch,n,key_b64))
        return UZE_WORM_WS_HTTP_FAILED;
    uw_ws_parser_init(&w->parser);
    return UZE_WORM_ESP_OK;
}

static UzeWormholeTransportResult send_frame_stream(UzeWormholeWebSocket *w,uint8_t opcode,
                                                    const uint8_t *p,size_t n)
{
    uint8_t mask[4];
    size_t i;
    if(!w||(!p&&n)||n>65535u||!w->random||
       (opcode>=8u&&n>125u)) return UZE_WORM_ESP_BAD_ARG;
    if(!w->random(w->random_ctx,mask,sizeof(mask))) return UZE_WORM_ESP_COMMAND_FAILED;
    if(!UzeWormholeEspStreamBegin(&w->esp,n+(n<126u?6u:8u))) return UZE_WORM_ESP_COMMAND_FAILED;
    UzenetPlatformUartPut((uint8_t)(0x80u|(opcode&0x0fu)));
    if(n<126u){
        UzenetPlatformUartPut((uint8_t)(0x80u|n));
    }else{
        UzenetPlatformUartPut(0xfeu);
        UzenetPlatformUartPut((uint8_t)(n>>8));
        UzenetPlatformUartPut((uint8_t)n);
    }
    for(i=0;i<4u;i++) UzenetPlatformUartPut(mask[i]);
    for(i=0;i<n;i++) UzenetPlatformUartPut((uint8_t)(p[i]^mask[i&3u]));
    memset(mask,0,sizeof(mask));
    return UzeWormholeEspStreamEnd(&w->esp)?UZE_WORM_ESP_OK:UZE_WORM_ESP_COMMAND_FAILED;
}

UzeWormholeTransportResult UzeWormholeWebSocketSendText(UzeWormholeWebSocket *w,
                                                        const uint8_t *text,size_t n)
{
    return send_frame_stream(w,UW_WS_OP_TEXT,text,n);
}

UzeWormholeTransportResult UzeWormholeWebSocketReceiveText(UzeWormholeWebSocket *w,
                                                           uint8_t *payload,size_t cap,
                                                           size_t *payload_len,
                                                           uint16_t frames)
{
    if(payload_len) *payload_len=0;
    if(!w||!cap) return UZE_WORM_ESP_BAD_ARG;
#ifndef UW_EXTERNAL_STORE
    if(!payload) return UZE_WORM_ESP_BAD_ARG;
#endif
    while(frames--){
        int16_t r;
        while((r=UzeWormholeEspStreamGet(&w->esp))>=0){
            uint8_t b=(uint8_t)r;
            size_t consumed=0,event_len=0;
            uint8_t opcode=0;
            int pr=uw_ws_parser_feed(&w->parser,&b,1u,&consumed,payload,cap,
                                     &event_len,&opcode);
            (void)consumed;
            if(pr==UW_WS_FEED_ERROR) return UZE_WORM_WS_PROTOCOL_FAILED;
            if(pr==UW_WS_FEED_EVENT){
                if(opcode==UW_WS_OP_TEXT){
                    if(payload_len) *payload_len=event_len;
                    return UZE_WORM_ESP_OK;
                }
                if(opcode==UW_WS_OP_BINARY)return UZE_WORM_WS_PROTOCOL_FAILED;
#ifdef UW_EXTERNAL_STORE
                /* Keep an interrupted fragmented JSON message in SPI RAM. */
                uint8_t control[125];
                const uint8_t *event=payload?payload+w->parser.event_offset:control;
                if(!payload)uw_store_read(UW_STORE_MAILBOX+w->parser.event_offset,control,event_len);
#else
                const uint8_t *event=payload+w->parser.event_offset;
#endif
                if(opcode==UW_WS_OP_PING){
                    UzeWormholeTransportResult sr=send_frame_stream(w,UW_WS_OP_PONG,
                                                                    event,event_len);
                    if(sr!=UZE_WORM_ESP_OK) return sr;
                }else if(opcode==UW_WS_OP_CLOSE){
                    (void)send_frame_stream(w,UW_WS_OP_CLOSE,event,event_len);
                    return UZE_WORM_WS_CLOSED;
                }else if(opcode==UW_WS_OP_BINARY){
                    return UZE_WORM_WS_PROTOCOL_FAILED;
                }
            }
        }
        if(w->esp.io_failed) return UZE_WORM_WS_PROTOCOL_FAILED;
        UzenetPlatformWaitFrame();
    }
    return UZE_WORM_WS_TIMEOUT;
}

UzeWormholeTransportResult UzeWormholeWebSocketClose(UzeWormholeWebSocket *w,
                                                     uint16_t frames)
{
    UzeWormholeTransportResult r;
    if(!w) return UZE_WORM_ESP_BAD_ARG;
    if(w->esp.raw_mode||w->esp.passive_mode) (void)send_frame_stream(w,UW_WS_OP_CLOSE,0,0);
    r=UzeWormholeEspRestoreSavedLink(&w->esp,frames);
    uw_ws_parser_init(&w->parser);
    return r;
}

const char *UzeWormholeTransportResultText_P(UzeWormholeTransportResult r)
{
    if(r==UZE_WORM_ESP_OK) return UW_PSTR("ok");
    if(r==UZE_WORM_ESP_BAD_ARG) return UW_PSTR("bad argument");
    if(r==UZE_WORM_ESP_NO_AT) return UW_PSTR("ESP command mode unavailable");
    if(r==UZE_WORM_ESP_SNI_QUERY_FAILED) return UW_PSTR("could not preserve saved SNI");
    if(r==UZE_WORM_ESP_COMMAND_FAILED) return UW_PSTR("ESP AT command failed");
    if(r==UZE_WORM_ESP_CONNECT_FAILED) return UW_PSTR("mailbox SSL connect failed");
    if(r==UZE_WORM_ESP_PASSTHROUGH_FAILED) return UW_PSTR("ESP passthrough failed");
    if(r==UZE_WORM_WS_HTTP_FAILED) return UW_PSTR("WebSocket upgrade failed");
    if(r==UZE_WORM_WS_PROTOCOL_FAILED) return UW_PSTR("WebSocket protocol error");
    if(r==UZE_WORM_WS_CLOSED) return UW_PSTR("WebSocket closed");
    if(r==UZE_WORM_WS_TIMEOUT) return UW_PSTR("WebSocket timeout");
    return UW_PSTR("transport error");
}
