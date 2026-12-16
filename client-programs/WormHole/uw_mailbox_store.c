#include "uw_mailbox_handshake.h"
#include "uw_store_json.h"
#include "uw_progmem.h"
#include <string.h>

/* SPI RAM holds the complete wire message and decoded ciphertext separately.
 * The existing bounded handshake handles normal PAKE and short control frames. */
int uw_hs_receive_store(uw_mailbox_handshake *h,size_t json_len,uint8_t *body,size_t body_cap,
    uint8_t *tx,size_t tx_cap,uw_json_emit_fn emit,void *ctx,
    uint8_t *app,size_t app_cap,size_t *app_len)
{
    uw_json_span root={0,json_len},v,encoded;
    char side[UW_RV_SIDE_MAX+1u],phase[UW_RV_PHASE_MAX+1u];
    uint32_t pos,packet_len,ph=0,bit=0;size_t n;uint8_t key[32];int version;
    uw_json_bank=1;
    if(app_len)*app_len=0;
    if(!h||h->state==UW_HS_ERROR||h->state==UW_HS_CLOSED||
       !uw_json_member(root,UW_PSTR("type"),&v))goto bad;
    if(!uw_json_equal(v,UW_PSTR("message"))){
        if(json_len>tx_cap)return UW_HS_RESULT_OK;
        goto small;
    }
    if(!uw_json_member(root,UW_PSTR("side"),&v)||!uw_json_string(v,side,sizeof(side))||!uw_rv_side_valid(side))goto bad;
    if(!strcmp(side,h->side))return UW_HS_RESULT_OK;
    if(!uw_json_member(root,UW_PSTR("phase"),&v)||!uw_json_string(v,phase,sizeof(phase))||
       !uw_json_member(root,UW_PSTR("body"),&encoded)||uw_store_byte(UW_STORE_MAILBOX+encoded.begin)!='"')goto bad;
    packet_len=(encoded.end-encoded.begin-2u)/2u;
    if((encoded.end-encoded.begin-2u)&1u)goto bad;
    if((phase[0]<'0'||phase[0]>'9')&&packet_len<=body_cap&&json_len<=tx_cap)goto small;
    if(packet_len<40u||packet_len>UW_STORE_PACKET_MAX)goto bad;
    version=uw_streq_pgm(phase,UW_PSTR("version"));
    if(!version){
        const char *p=phase;if(!*p)goto bad;
        while(*p){if(*p<'0'||*p>'9'||ph>6553u)goto bad;ph=ph*10u+(uint8_t)(*p++-'0');}
        if(ph>65535u)goto bad;
        if(ph<32u){bit=(uint32_t)1u<<ph;if(h->app_phase_seen&bit)return UW_HS_RESULT_OK;}
    }
    if(h->crypto.state<UW_WORMHOLE_KEY_READY||h->crypto.state==UW_WORMHOLE_SCARED)return UW_HS_RESULT_OK;
    if(!h->peer_side[0])strcpy(h->peer_side,side);
    else if(strcmp(h->peer_side,side))goto bad;
    for(pos=0;pos<packet_len;pos++){
        uint8_t byte=0,j;
        for(j=0;j<2;j++){
            uint8_t c=uw_store_byte(UW_STORE_MAILBOX+encoded.begin+1u+pos*2u+j),x;
            if(c>='0'&&c<='9')x=c-'0';else if(c>='a'&&c<='f')x=c-'a'+10;else if(c>='A'&&c<='F')x=c-'A'+10;else goto bad;
            byte=(uint8_t)((byte<<4)|x);
        }
        uw_store_write(UW_STORE_RECORD+pos,&byte,1);
    }
    if(!uw_wormhole_derive_phase_key(h->crypto.master_key,side,phase,key))goto bad;
    n=uw_secretbox_open_store(key,UW_STORE_RECORD,(size_t)packet_len);
    memset(key,0,sizeof(key));if(!n)goto bad;
    h->crypto.state=UW_WORMHOLE_VERIFIED;h->state=UW_HS_VERIFIED;
    if(version)return UW_HS_RESULT_VERIFIED;
    if(!app||!uw_filexfer_compact_store((size_t)packet_len-40u,app,app_cap,&n))goto bad;
    h->app_phase_seen|=bit;h->last_app_phase=(uint16_t)ph;
    if(ph==h->next_in_phase)h->next_in_phase++;
    if(app_len)*app_len=n;
    return UW_HS_RESULT_APP;
small:
    uw_store_read(UW_STORE_MAILBOX,tx,json_len);
    return uw_hs_receive_json(h,tx,json_len,body,body_cap,tx,tx_cap,emit,ctx,app,app_cap,app_len);
bad:
    if(h){h->state=UW_HS_ERROR;uw_wormhole_crypto_wipe(&h->crypto);}return UW_HS_RESULT_ERROR;
}
