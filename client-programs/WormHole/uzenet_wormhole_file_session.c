#include "uzenet_wormhole_file_session.h"
#include <string.h>

static int send_transit(UzeWormholeFileSession *s,uint8_t *json,size_t cap)
{
    size_t n;
    if(s->sent_transit) return 1;
    if(!uw_filexfer_build_transit_relay_only(UZE_WORM_DEFAULT_TRANSIT_HOST,
                                              UZE_WORM_DEFAULT_TRANSIT_PORT,
                                              json,cap,&n) ||
       !UzeWormholeClientSend(&s->link.mailbox,json,n,json,cap)) return 0;
    s->sent_transit=1u;
    return 1;
}

void UzeWormholeFileSessionInitSend(UzeWormholeFileSession *s,const char *filename,uint32_t filesize)
{
    if(!s) return;
    memset(s,0,sizeof(*s));
    s->filename=s->control.offer.filename;
    uw_filexfer_session_init(&s->control,UW_FX_ROLE_SEND);
    if(filename&&*filename&&strlen(filename)<=UW_FILEXFER_FILENAME_MAX){
        strcpy(s->filename,filename);
        s->filesize=filesize;
    }
}

void UzeWormholeFileSessionInitReceive(UzeWormholeFileSession *s)
{
    if(!s) return;
    memset(s,0,sizeof(*s));
    s->filename=s->control.offer.filename;
    uw_filexfer_session_init(&s->control,UW_FX_ROLE_RECEIVE);
}

int UzeWormholeFileSessionVerified(UzeWormholeFileSession *s,uint8_t *json,size_t cap)
{
    size_t n;
    if(!s||!json||s->link.mailbox.hs.state!=UW_HS_VERIFIED) return 0;
    if(s->control.role==UW_FX_ROLE_SEND){
        if(!s->filename[0]||!send_transit(s,json,cap)) return 0;
        if(!s->sent_offer_or_ack){
            if(!uw_filexfer_build_offer_file(s->filename,s->filesize,json,cap,&n)||
               !UzeWormholeClientSend(&s->link.mailbox,json,n,json,cap)) return 0;
            s->sent_offer_or_ack=1u;
        }
    }
    return 1;
}

int UzeWormholeFileSessionApp(UzeWormholeFileSession *s,const uint8_t *app,size_t app_len,
                              uint8_t *json,size_t cap)
{
    size_t n;
    uint8_t had_transit,had_offer;
    if(!s||!app||!json) return 0;
    had_transit=s->control.have_peer_transit;
    had_offer=s->control.have_offer;
    if(!uw_filexfer_session_accept(&s->control,app,app_len)) return 0;
    if(s->control.role==UW_FX_ROLE_RECEIVE){
        if(!had_transit&&s->control.have_peer_transit&&!send_transit(s,json,cap)) return 0;
        if(!had_offer&&s->control.have_offer&&!s->sent_offer_or_ack){
            if(!uw_filexfer_build_file_ack(json,cap,&n)||
               !UzeWormholeClientSend(&s->link.mailbox,json,n,json,cap)) return 0;
            s->sent_offer_or_ack=1u;
            s->filesize=s->control.offer.filesize;
        }
    }
    return 1;
}

int UzeWormholeFileSessionReady(const UzeWormholeFileSession *s)
{
    if(!s) return 0;
    if(s->control.role==UW_FX_ROLE_SEND) return uw_filexfer_session_ready_to_send(&s->control);
    if(s->control.role==UW_FX_ROLE_RECEIVE)
        return uw_filexfer_session_ready_to_receive(&s->control)&&s->sent_transit&&s->sent_offer_or_ack;
    return 0;
}

UzeWormholeTransitResult __attribute__((noinline)) UzeWormholeFileSessionOpenTransit(UzeWormholeFileSession *s,
    uint8_t *json,size_t json_cap,uint8_t *body,size_t body_cap,
    uint16_t mailbox_close_frames,uint16_t cmd_frames,uint16_t connect_frames,
    uint16_t transit_frames)
{
    uint8_t tk[32],side[8];
    uw_transit_role role;
    UzeWormholeTransitResult r;
    if(!s||!json||!body||!UzeWormholeFileSessionReady(s)||!s->link.mailbox.random)
        return UZE_WORM_TRANSIT_BAD_ARG;
    if(!uw_transit_derive_key(s->link.mailbox.hs.crypto.master_key,tk)||
       !s->link.mailbox.random(s->link.mailbox.random_ctx,side,sizeof(side))){
        memset(tk,0,sizeof(tk)); memset(side,0,sizeof(side));
        return UZE_WORM_TRANSIT_CRYPTO_FAILED;
    }
    /* The file-transfer protocol explicitly permits closing the Wormhole after
     * enough information to begin Transit. This frees ESP CIPMUX=0 for TCP. */
    if(UzeWormholeClientClose(&s->link.mailbox,"happy",json,json_cap,body,body_cap,
                              mailbox_close_frames)!=UZE_WORM_CLIENT_OK){
        memset(tk,0,sizeof(tk)); memset(side,0,sizeof(side));
        return UZE_WORM_TRANSIT_CONNECT_FAILED;
    }
    role=s->control.role==UW_FX_ROLE_SEND?UW_TRANSIT_SENDER:UW_TRANSIT_RECEIVER;
    s->transit_attempted=1u;
    r=UzeWormholeTransitOpen(&s->link.transit,role,tk,side,s->control.peer_relay.relay_host,
                             s->control.peer_relay.relay_port,cmd_frames,connect_frames);
    memset(tk,0,sizeof(tk)); memset(side,0,sizeof(side));
    if(r!=UZE_WORM_TRANSIT_OK) return r;
    r=UzeWormholeTransitNegotiate(&s->link.transit,transit_frames);
    if(r==UZE_WORM_TRANSIT_OK) s->transit_open=1u;
    return r;
}

UzeWormholeTransitResult UzeWormholeFileSessionTransfer(UzeWormholeFileSession *s,
    UzeWormholeFileReadFn read_fn,void *read_ctx,UzeWormholeFileWriteFn write_fn,void *write_ctx,
    UzeWormholeFileProgressFn progress,void *progress_ctx,
    uint8_t frame[UW_TRANSIT_FRAME_MAX],uint16_t timeout_frames)
{
    if(!s||!s->transit_open||!frame) return UZE_WORM_TRANSIT_BAD_ARG;
    if(s->control.role==UW_FX_ROLE_SEND)
        return UzeWormholeSendFile(&s->link.transit,s->filesize,read_fn,read_ctx,progress,progress_ctx,frame,timeout_frames);
    if(s->control.role==UW_FX_ROLE_RECEIVE)
        return UzeWormholeReceiveFile(&s->link.transit,s->filesize,write_fn,write_ctx,progress,progress_ctx,frame,timeout_frames);
    return UZE_WORM_TRANSIT_BAD_ARG;
}

UzeWormholeTransitResult UzeWormholeFileSessionCloseTransit(UzeWormholeFileSession *s,
    uint16_t command_frames,uint16_t settle_frames)
{
    UzeWormholeTransitResult r;
    if(!s) return UZE_WORM_TRANSIT_BAD_ARG;
    r=UzeWormholeTransitClose(&s->link.transit,command_frames,settle_frames);
    if(r==UZE_WORM_TRANSIT_OK) s->transit_open=0u;
    return r;
}
