#include "uzenet_wormhole_client.h"
#include "../src/uw_wormhole_params.h"
#include "../src/uw_progmem.h"
#include <string.h>

static int emit_json(void *ctx,const uint8_t *json,size_t n)
{
    UzeWormholeClient *c=(UzeWormholeClient*)ctx;
    return c&&UzeWormholeWebSocketSendText(&c->ws,json,n)==UZE_WORM_ESP_OK;
}

static UzeWormholeClientResult start_common(UzeWormholeClient *c,const char *code,
    uint8_t allocate,UzeWormholeRandomFn random,void *random_ctx,
    uint8_t *json,size_t json_cap,uint16_t cmd_frames,uint16_t connect_frames,
    uint16_t http_frames)
{
    char side[11];
    UzeWormholeTransportResult tr;
    if(!c||!random||!json||json_cap<UZE_WORM_CLIENT_JSON_BYTES) return UZE_WORM_CLIENT_BAD_ARG;
    memset(c,0,sizeof(*c)); c->random=random; c->random_ctx=random_ctx;
    if(!uw_hs_make_side((uw_random_fn)random,random_ctx,side)) return UZE_WORM_CLIENT_HANDSHAKE;
    if(allocate){
        if(!uw_hs_init_allocate_pgm(&c->hs,UW_PSTR(UW_WORMHOLE_FILE_APPID),side,
                                    (uw_random_fn)random,random_ctx)) return UZE_WORM_CLIENT_HANDSHAKE;
    }else{
        if(!code||!uw_hs_init_join_pgm(&c->hs,UW_PSTR(UW_WORMHOLE_FILE_APPID),side,code,
                                       (uw_random_fn)random,random_ctx)) return UZE_WORM_CLIENT_HANDSHAKE;
    }
    tr=UzeWormholeWebSocketOpen(&c->ws,UZE_WORM_MAILBOX_HOST,UZE_WORM_MAILBOX_PORT,
                                UZE_WORM_MAILBOX_PATH,random,random_ctx,json,json_cap,
                                cmd_frames,connect_frames,http_frames);
    c->last_transport=tr;
    if(tr!=UZE_WORM_ESP_OK) return UZE_WORM_CLIENT_TRANSPORT;
    if(!uw_hs_ws_open(&c->hs,json,json_cap,emit_json,c)) return UZE_WORM_CLIENT_HANDSHAKE;
    return UZE_WORM_CLIENT_OK;
}

UzeWormholeClientResult UzeWormholeClientStartAllocate(UzeWormholeClient *c,
    UzeWormholeRandomFn random,void *random_ctx,uint8_t *json,size_t json_cap,
    uint16_t cmd_frames,uint16_t connect_frames,uint16_t http_frames)
{
    return start_common(c,0,1u,random,random_ctx,json,json_cap,cmd_frames,connect_frames,http_frames);
}

UzeWormholeClientResult UzeWormholeClientStartJoin(UzeWormholeClient *c,const char *code,
    UzeWormholeRandomFn random,void *random_ctx,uint8_t *json,size_t json_cap,
    uint16_t cmd_frames,uint16_t connect_frames,uint16_t http_frames)
{
    return start_common(c,code,0u,random,random_ctx,json,json_cap,cmd_frames,connect_frames,http_frames);
}

UzeWormholeClientResult UzeWormholeClientPoll(UzeWormholeClient *c,
    uint8_t *json,size_t json_cap,uint8_t *body,size_t body_cap,
    uint8_t *app,size_t app_cap,size_t *app_len,int *hs_result,
    uint16_t timeout_frames)
{
    size_t n=0; int hr; UzeWormholeTransportResult tr;
    if(app_len) *app_len=0;
    if(hs_result) *hs_result=UW_HS_RESULT_OK;
    if(!c||!json||!body||!json_cap||!body_cap) return UZE_WORM_CLIENT_BAD_ARG;
    tr=UzeWormholeWebSocketReceiveText(&c->ws,json,json_cap,&n,timeout_frames);
    c->last_transport=tr;
    if(tr==UZE_WORM_WS_TIMEOUT) return UZE_WORM_CLIENT_TIMEOUT;
    if(tr==UZE_WORM_WS_CLOSED) return UZE_WORM_CLIENT_CLOSED;
    if(tr!=UZE_WORM_ESP_OK) return UZE_WORM_CLIENT_TRANSPORT;
    hr=uw_hs_receive_json(&c->hs,json,n,body,body_cap,json,json_cap,emit_json,c,
                          app,app_cap,app_len);
    if(hs_result) *hs_result=hr;
    if(hr==UW_HS_RESULT_ERROR) return UZE_WORM_CLIENT_HANDSHAKE;
    if(hr==UW_HS_RESULT_CLOSED) return UZE_WORM_CLIENT_CLOSED;
    return UZE_WORM_CLIENT_OK;
}

int UzeWormholeClientSend(UzeWormholeClient *c,const uint8_t *plain,size_t plain_len,
                          uint8_t *json,size_t json_cap)
{
    return c&&json&&uw_hs_send_app(&c->hs,plain,plain_len,json,json_cap,emit_json,c);
}

UzeWormholeClientResult UzeWormholeClientClose(UzeWormholeClient *c,const char *mood,
    uint8_t *json,size_t json_cap,uint8_t *body,size_t body_cap,uint16_t frames)
{
    UzeWormholeTransportResult tr;
    if(!c||!mood||!json||!body) return UZE_WORM_CLIENT_BAD_ARG;
    if(!uw_hs_close(&c->hs,mood,json,json_cap,emit_json,c)) return UZE_WORM_CLIENT_HANDSHAKE;
    while(c->hs.state!=UW_HS_CLOSED&&frames--){
        size_t n=0; int hr;
        tr=UzeWormholeWebSocketReceiveText(&c->ws,json,json_cap,&n,1u);
        if(tr==UZE_WORM_WS_TIMEOUT) continue;
        if(tr==UZE_WORM_WS_CLOSED) break;
        if(tr!=UZE_WORM_ESP_OK) break;
        hr=uw_hs_receive_json(&c->hs,json,n,body,body_cap,json,json_cap,emit_json,c,body,body_cap,0);
        if(hr==UW_HS_RESULT_CLOSED) break;
    }
    tr=UzeWormholeWebSocketClose(&c->ws,120u);
    c->last_transport=tr;
    return tr==UZE_WORM_ESP_OK?UZE_WORM_CLIENT_OK:UZE_WORM_CLIENT_TRANSPORT;
}

const char *UzeWormholeClientResultText(UzeWormholeClientResult r)
{
    switch(r){
        case UZE_WORM_CLIENT_OK:return "ok";
        case UZE_WORM_CLIENT_BAD_ARG:return "bad argument";
        case UZE_WORM_CLIENT_TRANSPORT:return "mailbox transport failed";
        case UZE_WORM_CLIENT_HANDSHAKE:return "wormhole handshake failed";
        case UZE_WORM_CLIENT_TIMEOUT:return "mailbox timeout";
        case UZE_WORM_CLIENT_CLOSED:return "mailbox closed";
        default:return "wormhole client error";
    }
}
