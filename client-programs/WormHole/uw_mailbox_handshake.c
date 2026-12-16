#include "uw_mailbox_handshake.h"
#include "uw_wormhole_params.h"
#include "uw_progmem.h"
#include <string.h>

static uint8_t hx(uint8_t n)
{
    n&=15u;
    return (uint8_t)(n<10u ? (uint8_t)('0'+n) : (uint8_t)('a'+n-10u));
}

static int rnd(uw_mailbox_handshake *h,uint8_t *out,size_t n)
{
    return h&&h->random&&h->random(h->random_ctx,out,n);
}

static int new_id(uw_mailbox_handshake *h,uint8_t id[2])
{
    return rnd(h,id,2u);
}

static int code_valid(const char *code)
{
    const char *p;
    size_t n=0;
    if(!code||!*code) return 0;
    for(p=code;*p;p++){
        if(*p==' '||++n>UW_HS_CODE_MAX) return 0;
    }
    p=strchr(code,'-');
    if(!p||p==code) return 0;
    {
        char np[UW_RV_NAMEPLATE_MAX+1u];
        size_t l=(size_t)(p-code);
        if(l>UW_RV_NAMEPLATE_MAX) return 0;
        memcpy(np,code,l);
        np[l]=0;
        return uw_rv_nameplate_valid(np);
    }
}

static int copy_np_from_code(uw_mailbox_handshake *h)
{
    const char *p=strchr(h->code,'-');
    size_t n;
    if(!p) return 0;
    n=(size_t)(p-h->code);
    if(n>UW_RV_NAMEPLATE_MAX) return 0;
    memcpy(h->nameplate,h->code,n);
    h->nameplate[n]=0;
    return uw_rv_nameplate_valid(h->nameplate);
}

int uw_hs_make_side(uw_random_fn random,void *ctx,char side[11])
{
    uint8_t b[5],i;
    if(!random||!side||!random(ctx,b,5u)) return 0;
    for(i=0;i<5u;i++){
        side[2u*i]=(char)hx(b[i]>>4);
        side[2u*i+1u]=(char)hx(b[i]);
    }
    side[10]=0;
    memset(b,0,sizeof(b));
    return 1;
}

static int init_common(uw_mailbox_handshake *h,const char *appid,const char *side,
                       uw_random_fn random,void *ctx,uint8_t appid_pgm)
{
    uint8_t first;
    if(!h||!appid||!uw_rv_side_valid(side)||!random) return 0;
    first=appid_pgm ? uw_pgm_u8(appid) : (uint8_t)*appid;
    if(!first) return 0;
    memset(h,0,sizeof(*h));
    h->appid=appid;
    h->appid_pgm=appid_pgm;
    h->random=random;
    h->random_ctx=ctx;
    memcpy(h->side,side,11u);
    return 1;
}

static int init_join_common(uw_mailbox_handshake *h,const char *appid,const char *side,
                            const char *code,uw_random_fn random,void *ctx,uint8_t appid_pgm)
{
    if(!code_valid(code)||!init_common(h,appid,side,random,ctx,appid_pgm)) return 0;
    strcpy(h->code,code);
    if(!copy_np_from_code(h)) return 0;
    h->role=UW_HS_ROLE_JOIN;
    return 1;
}

int uw_hs_init_join(uw_mailbox_handshake *h,const char *appid,const char *side,
                    const char *code,uw_random_fn random,void *ctx)
{
    return init_join_common(h,appid,side,code,random,ctx,0u);
}

int uw_hs_init_join_pgm(uw_mailbox_handshake *h,const char *appid,const char *side,
                        const char *code,uw_random_fn random,void *ctx)
{
    return init_join_common(h,appid,side,code,random,ctx,1u);
}

static int init_allocate_common(uw_mailbox_handshake *h,const char *appid,const char *side,
                                uw_random_fn random,void *ctx,uint8_t appid_pgm)
{
    uint8_t b[2];
    if(!init_common(h,appid,side,random,ctx,appid_pgm)||!random(ctx,b,2u)) return 0;
    h->tail[0]=(char)hx(b[0]>>4);
    h->tail[1]=(char)hx(b[0]);
    h->tail[2]='-';
    h->tail[3]=(char)hx(b[1]>>4);
    h->tail[4]=(char)hx(b[1]);
    h->tail[5]=0;
    h->role=UW_HS_ROLE_ALLOCATE;
    memset(b,0,sizeof(b));
    return 1;
}

int uw_hs_init_allocate(uw_mailbox_handshake *h,const char *appid,const char *side,
                        uw_random_fn random,void *ctx)
{
    return init_allocate_common(h,appid,side,random,ctx,0u);
}

int uw_hs_init_allocate_pgm(uw_mailbox_handshake *h,const char *appid,const char *side,
                            uw_random_fn random,void *ctx)
{
    return init_allocate_common(h,appid,side,random,ctx,1u);
}

static int emit_bind(uw_mailbox_handshake *h,uint8_t *s,size_t cap,
                     uw_json_emit_fn e,void *c)
{
    uint8_t id[2];
    char appid_ram[64];
    const char *appid=h->appid;
    size_t n,an;
    if(h->appid_pgm){
        an=uw_pgm_strlen(h->appid);
        if(an>=sizeof(appid_ram)) return 0;
        uw_pgm_copy((uint8_t*)appid_ram,h->appid,an+1u);
        appid=appid_ram;
    }
    if(!new_id(h,id)||!uw_rv_build_bind(id,appid,h->side,s,cap,&n)) return 0;
    return e(c,s,n);
}

static int emit_claim(uw_mailbox_handshake *h,uint8_t *s,size_t cap,
                      uw_json_emit_fn e,void *c)
{
    uint8_t id[2];
    size_t n;
    if(!new_id(h,id)||!uw_rv_build_claim(id,h->nameplate,s,cap,&n)) return 0;
    return e(c,s,n);
}

static int emit_open(uw_mailbox_handshake *h,uint8_t *s,size_t cap,
                     uw_json_emit_fn e,void *c)
{
    uint8_t id[2];
    size_t n;
    if(!new_id(h,id)||!uw_rv_build_open(id,h->mailbox,s,cap,&n)) return 0;
    return e(c,s,n);
}

static int emit_release(uw_mailbox_handshake *h,uint8_t *s,size_t cap,
                        uw_json_emit_fn e,void *c)
{
    uint8_t id[2];
    size_t n;
    if(h->release_sent) return 1;
    if(!new_id(h,id)||!uw_rv_build_release(id,h->nameplate,s,cap,&n)||!e(c,s,n)) return 0;
    h->release_sent=1;
    return 1;
}

static int emit_add(uw_mailbox_handshake *h,const char *phase,const uint8_t *body,
                    size_t body_len,uint8_t *s,size_t cap,uw_json_emit_fn e,void *c)
{
    uint8_t id[2];
    size_t n;
    if(!new_id(h,id)||!uw_rv_build_add(id,phase,body,body_len,s,cap,&n)) return 0;
    return e(c,s,n);
}

int uw_hs_ws_open(uw_mailbox_handshake *h,uint8_t *scratch,size_t cap,
                  uw_json_emit_fn emit,void *ctx)
{
    uint8_t id[2];
    size_t n;
    if(!h||h->state!=UW_HS_IDLE||!scratch||!emit||
       !emit_bind(h,scratch,cap,emit,ctx)) goto bad;
    h->state=UW_HS_BOUND;
    if(h->role==UW_HS_ROLE_ALLOCATE){
        if(!new_id(h,id)||!uw_rv_build_allocate(id,scratch,cap,&n)||
           !emit(ctx,scratch,n)) goto bad;
    }else{
        if(!emit_claim(h,scratch,cap,emit,ctx)) goto bad;
        h->state=UW_HS_CLAIMING;
    }
    return 1;
bad:
    if(h) h->state=UW_HS_ERROR;
    return 0;
}

static int __attribute__((noinline)) start_pake(uw_mailbox_handshake *h,uint8_t *tx,size_t cap,
                      uw_json_emit_fn emit,void *ctx)
{
#ifdef UW_CRYPTO_WORKSPACE
    /* Point temporaries occupy tx[0..639]; entropy lives beyond them until
     * PAKE completes, then the JSON emitter owns the whole buffer again. */
    uint8_t *entropy=tx+640u;
    if(cap<640u+UW_SPAKE2_RANDOM_BYTES) return 0;
#else
    uint8_t entropy[UW_SPAKE2_RANDOM_BYTES];
#endif
    uint8_t pake[UW_WORMHOLE_PAKE_BODY_BYTES];
    char phase[5];
    size_t pn=0;
    if(h->pake_sent) return 1;
    uw_pgm_copy((uint8_t*)phase,UW_PSTR("pake"),sizeof(phase));
    if(!rnd(h,entropy,UW_SPAKE2_RANDOM_BYTES)||
       !uw_wormhole_begin(&h->crypto,h->side,(const uint8_t*)h->code,
                          strlen(h->code),entropy,pake,sizeof(pake),&pn)||
       !emit_add(h,phase,pake,pn,tx,cap,emit,ctx)){
        memset(entropy,0,UW_SPAKE2_RANDOM_BYTES);
        memset(pake,0,sizeof(pake));
        return 0;
    }
    memset(entropy,0,UW_SPAKE2_RANDOM_BYTES);
    memset(pake,0,sizeof(pake));
    h->pake_sent=1;
    h->state=UW_HS_PAKE;
    return 1;
}

static int phase_numeric(const char *p,uint16_t *v)
{
    uint32_t n=0;
    if(!p||!*p) return 0;
    while(*p){
        if(*p<'0'||*p>'9') return 0;
        n=n*10u+(uint8_t)(*p-'0');
        if(n>65535u) return 0;
        p++;
    }
    if(v) *v=(uint16_t)n;
    return 1;
}

int __attribute__((noinline)) uw_hs_receive_json(uw_mailbox_handshake *h,const uint8_t *json,size_t json_len,
                       uint8_t *body,size_t body_cap,uint8_t *tx,size_t tx_cap,
                       uw_json_emit_fn emit,void *ctx,uint8_t *app,size_t app_cap,
                       size_t *app_len)
{
    uw_rv_event ev;
    uint16_t ph;
    size_t plain_len=0;
    if(app_len) *app_len=0;
    if(!h||h->state==UW_HS_ERROR||h->state==UW_HS_CLOSED||
       !uw_rv_parse(json,json_len,&ev,body,body_cap)) goto bad;

    switch(ev.type){
        case UW_RV_EVENT_WELCOME:
        case UW_RV_EVENT_ACK:
        case UW_RV_EVENT_PONG:
            return UW_HS_RESULT_OK;

        case UW_RV_EVENT_ALLOCATED:
            if(h->role!=UW_HS_ROLE_ALLOCATE||h->state!=UW_HS_BOUND) goto bad;
            strcpy(h->nameplate,ev.nameplate);
            if(strlen(h->nameplate)+1u+strlen(h->tail)>UW_HS_CODE_MAX) goto bad;
            {
                size_t cn=strlen(h->nameplate);
                strcpy(h->code,h->nameplate);
                h->code[cn]='-';
                h->code[cn+1u]=0;
                {
                    size_t ti=0;
                    while(h->tail[ti]){ h->code[cn+1u+ti]=h->tail[ti]; ti++; }
                    h->code[cn+1u+ti]=0;
                }
            }
            if(!emit_claim(h,tx,tx_cap,emit,ctx)) goto bad;
            h->state=UW_HS_CLAIMING;
            return UW_HS_RESULT_OK;

        case UW_RV_EVENT_CLAIMED:
            if(h->state!=UW_HS_CLAIMING) goto bad;
            strcpy(h->mailbox,ev.mailbox);
            if(!emit_open(h,tx,tx_cap,emit,ctx)) goto bad;
            h->opened=1;
            h->state=UW_HS_OPEN;
            if(!start_pake(h,tx,tx_cap,emit,ctx)) goto bad;
            return UW_HS_RESULT_OK;

        case UW_RV_EVENT_RELEASED:
            h->released=1;
            return UW_HS_RESULT_OK;

        case UW_RV_EVENT_CLOSED:
            h->state=UW_HS_CLOSED;
            return UW_HS_RESULT_CLOSED;

        case UW_RV_EVENT_ERROR:
            goto bad;

        case UW_RV_EVENT_MESSAGE:
            if(!strcmp(ev.side,h->side)) return UW_HS_RESULT_OK; /* own echo */
            if(!h->peer_side[0]) strcpy(h->peer_side,ev.side);
            else if(strcmp(h->peer_side,ev.side)) goto bad;
            if(!emit_release(h,tx,tx_cap,emit,ctx)) goto bad;

            if(uw_streq_pgm(ev.phase,UW_PSTR("pake"))){
                uint8_t nonce[UW_SECRETBOX_NONCE_BYTES];
                uint8_t vp[UW_WORMHOLE_VERSION_PACKET_BYTES];
                char phase[8],appid_ram[64];
                const char *appid=h->appid;
                size_t vn=0,an;
                if(h->crypto.state!=UW_WORMHOLE_PAKE_SENT) return UW_HS_RESULT_OK;
                if(h->appid_pgm){
                    an=uw_pgm_strlen(h->appid);
                    if(an>=sizeof(appid_ram)) goto bad;
                    uw_pgm_copy((uint8_t*)appid_ram,h->appid,an+1u);
                    appid=appid_ram;
                }
                uw_pgm_copy((uint8_t*)phase,UW_PSTR("version"),sizeof(phase));
                if(!rnd(h,nonce,sizeof(nonce))||
                   !uw_wormhole_accept_pake(&h->crypto,(const uint8_t*)h->code,
                                            strlen(h->code),(const uint8_t*)appid,
                                            strlen(appid),body,ev.body_len,nonce,
                                            vp,sizeof(vp),&vn)||
                   !emit_add(h,phase,vp,vn,tx,tx_cap,emit,ctx)){
                    memset(nonce,0,sizeof(nonce));
                    memset(vp,0,sizeof(vp));
                    goto bad;
                }
                memset(nonce,0,sizeof(nonce));
                memset(vp,0,sizeof(vp));
                h->version_sent=1;
                h->state=UW_HS_KEY_READY;
                return UW_HS_RESULT_OK;
            }

            if(uw_streq_pgm(ev.phase,UW_PSTR("version"))){
                if(h->crypto.state<UW_WORMHOLE_KEY_READY) return UW_HS_RESULT_OK;
                if(!uw_wormhole_open_phase(&h->crypto,ev.side,ev.phase,body,
                                            ev.body_len,body,body_cap,&plain_len)){
                    memset(body,0,plain_len);
                    goto bad;
                }
                memset(body,0,plain_len);
                h->state=UW_HS_VERIFIED;
                return UW_HS_RESULT_VERIFIED;
            }

            if(phase_numeric(ev.phase,&ph)){
                uint32_t bit=0u;
                /* The server is explicitly unordered. Decrypt any numeric
                 * application phase as it arrives and expose its phase number
                 * through last_app_phase. The Stage-5 file session stores only
                 * parsed transit/offer state, so no large reorder payload queue
                 * is required. */
                if((h->state!=UW_HS_VERIFIED&&h->state!=UW_HS_KEY_READY)||!app) return UW_HS_RESULT_OK;
                if(ph<32u){
                    bit=(uint32_t)1u<<ph;
                    if(h->app_phase_seen&bit) return UW_HS_RESULT_OK;
                }
                if(!uw_wormhole_open_phase(&h->crypto,ev.side,ev.phase,body,
                                            ev.body_len,app,app_cap,&plain_len)) goto bad;
                h->state=UW_HS_VERIFIED;
                if(bit) h->app_phase_seen|=bit;
                h->last_app_phase=ph;
                if(ph==h->next_in_phase) h->next_in_phase++;
                if(app_len) *app_len=plain_len;
                return UW_HS_RESULT_APP;
            }
            return UW_HS_RESULT_OK;

        default:
            return UW_HS_RESULT_OK;
    }

bad:
    if(h){
        h->state=UW_HS_ERROR;
        uw_wormhole_crypto_wipe(&h->crypto);
    }
    return UW_HS_RESULT_ERROR;
}

int uw_hs_send_app(uw_mailbox_handshake *h,const uint8_t *plain,size_t plain_len,
                   uint8_t *tx,size_t cap,uw_json_emit_fn emit,void *ctx)
{
    char phase[6];
    uint8_t nonce[UW_SECRETBOX_NONCE_BYTES];
    uint8_t packet[UW_RV_MAX_BODY_BYTES];
    size_t pn=0;
    uint16_t x;
    uint8_t digits=0,i;
    if(!h||h->state!=UW_HS_VERIFIED||(!plain&&plain_len)||!tx||!emit) return 0;
    x=h->next_out_phase;
    do{
        phase[digits++]=(char)('0'+x%10u);
        x/=10u;
    }while(x&&digits<5u);
    for(i=0;i<digits/2u;i++){
        char t=phase[i];
        phase[i]=phase[digits-1u-i];
        phase[digits-1u-i]=t;
    }
    phase[digits]=0;
    if(!rnd(h,nonce,sizeof(nonce))||
       !uw_wormhole_seal_phase(&h->crypto,phase,nonce,plain,plain_len,packet,
                               sizeof(packet),&pn)||
       !emit_add(h,phase,packet,pn,tx,cap,emit,ctx)){
        memset(nonce,0,sizeof(nonce));
        memset(packet,0,sizeof(packet));
        return 0;
    }
    memset(nonce,0,sizeof(nonce));
    memset(packet,0,sizeof(packet));
    h->next_out_phase++;
    return 1;
}

int uw_hs_close(uw_mailbox_handshake *h,const char *mood,uint8_t *tx,size_t cap,
                uw_json_emit_fn emit,void *ctx)
{
    uint8_t id[2];
    size_t n;
    if(!h||!mood||!tx||!emit) return 0;
    if(h->state==UW_HS_CLOSED) return 1;
    if(h->nameplate[0]&&!h->release_sent&&!emit_release(h,tx,cap,emit,ctx)) return 0;
    if(h->mailbox[0]){
        if(!new_id(h,id)||!uw_rv_build_close(id,h->mailbox,mood,tx,cap,&n)||
           !emit(ctx,tx,n)) return 0;
        h->state=UW_HS_CLOSING;
    }else{
        h->state=UW_HS_CLOSED;
    }
    return 1;
}
