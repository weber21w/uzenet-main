#include "rcp_link.h"
#include <string.h>
#include "assets/track_catalog.h"

#define MAGIC 0xa7u
#define HELLO 0x3bu /* version 5 seeds matching upgrade wallets */
#define READY 0x3cu
#define INPUT 0x33u
#define REQUEST 0x34u
#define MASK (RCP_LINK_SLOTS-1u)
#define EVENTS 0xf8u

static uint8_t crc(const uint8_t *p){
    uint8_t c=0;
    for(uint8_t i=0;i<7u;i++){
        c^=p[i];
        for(uint8_t b=0;b<8u;b++) c=(uint8_t)((c<<1)^((c&0x80u)?0x07u:0u));
    }
    return c;
}

static uint8_t local_stored(const RcpLink *s,uint16_t frame){
    /* Local inputs are captured in order, including the neutral prefix.
     * An interval replaces per-slot frame tags and saves 32 bytes on AVR. */
    return (uint16_t)(s->local_until-frame)<RCP_LINK_SLOTS;
}

static uint8_t remote_stored(const RcpLink *s,uint16_t frame){
    return s->remote_valid&(1u<<((uint8_t)frame&MASK));
}

static void packet(RcpLink *s,uint8_t type,uint16_t frame,uint8_t input){
    s->tx[0]=MAGIC; s->tx[1]=type;
    s->tx[2]=(uint8_t)s->session; s->tx[3]=(uint8_t)(s->session>>8);
    s->tx[4]=(uint8_t)frame; s->tx[5]=(uint8_t)(frame>>8);
    s->tx[6]=input; s->tx[7]=crc(s->tx);
    s->tx_pos=0; s->tx_len=8;
}

static void start(RcpLink *s){
    s->running=1; s->started=1; s->frame=0;
    s->local_until=RCP_LINK_DELAY-1u; s->remote_valid=0;
    for(uint16_t f=0;f<RCP_LINK_DELAY;f++){
        s->local[f]=0; s->remote[f]=0;
        s->remote_valid|=(uint8_t)(1u<<f);
    }
}

void RcpLinkBegin(RcpLink *s,uint8_t role,uint16_t session,uint8_t difficulty){
    memset(s,0,sizeof(*s)); s->role=role;
    s->session=role==RCP_LINK_HOST?(session?session:1u):0;
    s->difficulty=difficulty;
}

static void accept(RcpLink *s){
    uint8_t type=s->rx[1], input=s->rx[6];
    uint16_t session=(uint16_t)s->rx[2]|((uint16_t)s->rx[3]<<8);
    uint16_t frame=(uint16_t)s->rx[4]|((uint16_t)s->rx[5]<<8);
    if(!session || s->role==RCP_LINK_SOLO) return;
    if(type==HELLO && s->role==RCP_LINK_JOIN && !s->running && input<3u && frame<256u && RCP_SELECTION_VALID(frame)){
        s->session=session; s->difficulty=input; s->track=(uint8_t)frame; s->ticks=3;
        return;
    }
    if(session!=s->session) return;
    if(type==READY && s->role==RCP_LINK_HOST && input==s->difficulty && frame==s->track){
        if(!s->running) start(s);
        else if(local_stored(s,RCP_LINK_DELAY)){
            /* Repair a lost gameplay acknowledgement while JOIN is still
             * advertising READY rather than requesting missing inputs. */
            s->reply_frame=RCP_LINK_DELAY; s->reply=1;
        }
        return;
    }
    if(type==INPUT){
        /* The first gameplay packet acknowledges the joiner's READY.
         * Only the initial pipeline window may open a new race. */
        if(!s->running && s->role==RCP_LINK_JOIN && frame<RCP_LINK_SLOTS) start(s);
        if(!s->running || (uint16_t)(frame-s->frame)>=RCP_LINK_SLOTS) return;
        if(!remote_stored(s,frame)){
            s->remote[(uint8_t)frame&MASK]=input;
            s->remote_valid|=(uint8_t)(1u<<((uint8_t)frame&MASK));
        }
    }else if(type==REQUEST && s->running && local_stored(s,frame)){
        s->reply_frame=frame; s->reply=1;
    }
}

void RcpLinkFeed(RcpLink *s,uint8_t byte){
    if(!s->rx_len && byte!=MAGIC) return;
    s->rx[s->rx_len++]=byte;
    if(s->rx_len<8u) return;
    if(s->rx[7]==crc(s->rx)){
        accept(s); s->rx_len=0;
    }else{
        /* Sliding resynchronization also handles MAGIC in the payload. */
        memmove(s->rx,s->rx+1,7); s->rx_len=7;
        while(s->rx_len && s->rx[0]!=MAGIC){
            s->rx_len--; memmove(s->rx,s->rx+1,s->rx_len);
        }
    }
}

uint8_t RcpLinkTxByte(RcpLink *s,uint8_t *byte){
    if(!s->tx_len) return 0;
    *byte=s->tx[s->tx_pos++];
    if(s->tx_pos==s->tx_len) s->tx_len=0;
    return 1;
}

uint8_t RcpLinkTick(RcpLink *s,uint8_t input,uint8_t inputs[2]){
    s->ticks++;
    if(s->role==RCP_LINK_SOLO) return RCP_LINK_WAIT;
    if(!s->running){
        if(!s->tx_len && !(s->ticks&3u)){
            if(s->role==RCP_LINK_HOST) packet(s,HELLO,s->track,s->difficulty);
            else if(s->session) packet(s,READY,s->track,s->difficulty);
        }
        return RCP_LINK_WAIT;
    }
    if(s->started){ s->started=0; return RCP_LINK_START; }
    s->pending_events|=input&EVENTS;
    uint16_t future=(uint16_t)(s->frame+RCP_LINK_DELAY);
    if(!s->tx_len){
        if(s->reply){
            /* History is retained after consumption so a faster peer can
             * repair the frame on which its partner is still waiting. */
            if(local_stored(s,s->reply_frame))
                packet(s,INPUT,s->reply_frame,s->local[(uint8_t)s->reply_frame&MASK]);
            s->reply=0;
        }else if(!local_stored(s,future)){
            uint8_t v=(input&7u)|s->pending_events;
            s->local[(uint8_t)future&MASK]=v; s->local_until=future; s->pending_events=0;
            packet(s,INPUT,future,v);
        }else if(!remote_stored(s,s->frame) && !(s->ticks&3u)){
            packet(s,REQUEST,s->frame,0);
        }
    }
    /* Never advance without first capturing our corresponding future input. */
    if(!local_stored(s,future) || !remote_stored(s,s->frame)) return RCP_LINK_WAIT;
    uint8_t i=(uint8_t)s->frame&MASK, player=s->role==RCP_LINK_JOIN?1u:0u;
    inputs[player]=s->local[i]; inputs[player^1u]=s->remote[i];
    s->remote_valid&=(uint8_t)~(1u<<i); s->frame++;
    return RCP_LINK_FRAME;
}
