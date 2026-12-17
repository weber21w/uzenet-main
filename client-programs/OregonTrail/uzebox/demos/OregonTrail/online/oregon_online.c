#include "oregon_online.h"
#include <string.h>
#ifdef __AVR__
#include <util/atomic.h>
#endif

/* Wire namespace is deliberately distinct from other gameplay-tunnel users.
 * See docs/UZENET.md. No party inventory, RNG or simulation clocks are changed. */
volatile OregonOnlineView oregon_online;
volatile OregonExchangeReply oregon_exchange_reply;
volatile uint8_t oregon_exchange_ready;
static struct {
    uint8_t tx[32],rx[32],tx_pos,tx_len,rx_pos,rx_left,kind,control;
    uint16_t frame, since, heard;
} net;
static void forget(void){
    oregon_online.peer=0;oregon_online.name[0]=0;oregon_online.received=0;
    oregon_online.changed=1;
}
static uint8_t queue(uint8_t op,uint8_t size){
    if(net.tx_len)return 0;
    net.tx[0]=0xf2;net.tx[1]=size+4;
    net.tx[2]='O';net.tx[3]='T';net.tx[4]=1;net.tx[5]=op;
    net.tx_pos=0;net.tx_len=size+6;return 1;
}
void OregonOnlineEnable(uint8_t enabled){
    memset(&net,0,sizeof net);forget();
    oregon_online.status=enabled?OREGON_NET_PROBE:OREGON_NET_OFF;
    /* First probe on the first tick; later retries are five seconds apart. */
    net.since=(uint16_t)-300;OregonOnlinePort(enabled);
}
void OregonOnlineInit(uint8_t enabled){OregonOnlineEnable(enabled);}
static void probe(void){
    forget();oregon_online.status=OREGON_NET_PROBE;
    net.kind=net.rx_left=net.rx_pos=net.tx_len=0;net.since=net.frame;
}
static void identify(void){
    static const uint8_t command[]={0x20,'O','R','E','G','O','N','8','5',0x26,0,0,0x35,0x20};
    memcpy(net.tx,command,sizeof command);net.tx_pos=0;net.tx_len=sizeof command;
    oregon_online.status=OREGON_NET_IDENTIFY;net.since=net.frame;
}
static void accept(void){
    uint8_t *p=net.rx;
    if(net.kind!=0xf2 || net.rx_pos<4 || p[0]!='O' || p[1]!='T')return;
    if(p[2]==2 && p[3]==0x83 && net.rx_pos==18 && oregon_online.status==OREGON_NET_CONNECTED){
        memcpy((void*)&oregon_exchange_reply,p+4,sizeof(OregonExchangeReply));
        oregon_exchange_ready=1;net.heard=net.frame;return;
    }
    if(p[2]!=1)return;
    if(oregon_online.status==OREGON_NET_SERVICE && p[3]==0x80 && net.rx_pos==4){
        oregon_online.status=OREGON_NET_CONNECTED;net.heard=net.frame;
        net.since=(uint16_t)(net.frame-300);return;
    }
    if(oregon_online.status!=OREGON_NET_CONNECTED)return;
    if(p[3]==0x80 && net.rx_pos==4){net.heard=net.frame;return;}
    if(p[3]==0x81 && net.rx_pos==16){
        uint16_t peer=(uint16_t)p[4]|((uint16_t)p[5]<<8);
        /* UID 0 and 65535 are reserved; names are bounded printable ASCII. */
        if(peer==65535u)return;
        for(uint8_t i=6;i<16;i++)if(p[i] && (p[i]<32 || p[i]>126))return;
        if(p[15])return;
        if(peer!=oregon_online.peer){oregon_online.received=0;oregon_online.changed=1;}
        oregon_online.peer=peer;
        memcpy((void*)oregon_online.name,p+6,10);
        net.heard=net.frame;
    }else if(p[3]==0x82 && net.rx_pos==7 && p[6]<OREGON_NET_PHRASES &&
             oregon_online.peer==((uint16_t)p[4]|((uint16_t)p[5]<<8))){
        oregon_online.phrase=p[6];oregon_online.received=oregon_online.changed=1;
    }
}
static void byte(uint8_t b){
    if(net.rx_left){
        if(net.kind==0xff){net.rx_left=b;net.kind=net.control;net.rx_pos=0;return;}
        if(net.rx_pos<sizeof net.rx)net.rx[net.rx_pos++]=b;
        if(!--net.rx_left){
            if(net.kind==0x36 && oregon_online.status==OREGON_NET_IDENTIFY){
                /* TCP-only RSVP has an RSVP id and local slot, no room join. */
                oregon_online.status=OREGON_NET_SERVICE;net.since=net.frame;
                queue(0,0);
            }else accept();
        }
        return;
    }
    if(b==0x38 && oregon_online.status==OREGON_NET_PROBE && !net.tx_len){identify();return;}
    if(b==0x36){net.kind=b;net.rx_left=2;net.rx_pos=0;return;}
    if(b>=0xf0){net.control=b;net.kind=0xff;net.rx_left=1;return;}
    if(b=='!'){net.kind=0xfe;net.rx_left=1;net.rx_pos=0;return;}
    /* The only unsolicited record with this ROM's TCP-only/no-room profile is
     * !M + two masks. Other bytes (including ESP boot text) cannot connect us. */
}
static void presence(const OregonPartyState *p){
    if(!p->occupation || !p->alive || !p->names[0][0] ||
       (p->phase!=OREGON_PHASE_TRAIL && p->phase!=OREGON_PHASE_RAFT))return;
    if(!queue(1,18))return;
    net.tx[6]=p->route;net.tx[7]=p->landmark;net.tx[8]=p->next_landmark;
    net.tx[9]=(uint8_t)p->miles;net.tx[10]=p->miles>>8;
    uint16_t remaining=p->leg_remaining;
    if(p->leg_frac || (!remaining && (p->simulation_flags&OREGON_SIM_READY) &&
                       p->simulation[OREGON_FLOAT_REMAINING][0]))++remaining;
    net.tx[11]=(uint8_t)remaining;net.tx[12]=remaining>>8;
    net.tx[13]=p->phase;memcpy(net.tx+14,p->names[0],10);
}
void OregonOnlineTick(const OregonPartyState *party){
    if(!oregon_online.status)return;
    ++net.frame;
    if(OregonOnlineFault()){probe();return;}
    for(uint8_t budget=32;budget;--budget){
        int16_t b=OregonOnlineRead();if(b<0)break;
        /* Finish consuming passive !M masks, never scan their bytes as opcodes. */
        if(net.kind==0xfe && net.rx_left){
            net.kind=(uint8_t)b;net.rx_left=(b=='M')?2:0;net.rx_pos=0;
        }else byte((uint8_t)b);
    }
    uint8_t status=oregon_online.status;
    uint16_t elapsed=(uint16_t)(net.frame-net.since);
    if(status==OREGON_NET_PROBE && elapsed>=300 && !net.tx_len){
        net.tx[0]=0x37;net.tx_pos=0;net.tx_len=1;net.since=net.frame;
    }else if(status==OREGON_NET_IDENTIFY && elapsed>=300 && !net.tx_len){
        /* ESP keeps TLS alive across a chapter load or AVR reset. Room has
         * already identified that connection and will not repeat its RSVP.
         * The versioned service ACK is still required before publishing data. */
        oregon_online.status=OREGON_NET_SERVICE;net.since=net.frame;queue(0,0);
    }else if(status==OREGON_NET_SERVICE && elapsed>=300){
        probe();
    }else if(status==OREGON_NET_CONNECTED){
        if((uint16_t)(net.frame-net.heard)>=1200){probe();return;}
        if(elapsed>=300 && !net.tx_len){
            /* Heartbeat also expires encounters while at title/name entry. */
            if(!party->occupation || (party->phase!=OREGON_PHASE_TRAIL && party->phase!=OREGON_PHASE_RAFT)){queue(0,0);}
            else presence(party);
            net.since=net.frame;
        }
    }
    if(net.tx_len && OregonOnlineWrite(net.tx[net.tx_pos])){
        if(++net.tx_pos==net.tx_len)net.tx_len=0;
    }
}
static uint8_t say(uint8_t phrase){
    if(oregon_online.status!=OREGON_NET_CONNECTED || !oregon_online.peer ||
       phrase>=OREGON_NET_PHRASES || !queue(2,3))return 0;
    net.tx[6]=(uint8_t)oregon_online.peer;net.tx[7]=oregon_online.peer>>8;net.tx[8]=phrase;
    return 1;
}

uint8_t OregonOnlineSay(uint8_t phrase){
    uint8_t accepted;
#ifdef __AVR__
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){accepted=say(phrase);}
#else
    accepted=say(phrase);
#endif
    return accepted;
}

uint8_t OregonOnlineExchangeSend(uint8_t op,const uint8_t *body,uint8_t length){
    uint8_t result=0;
#ifdef __AVR__
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
#endif
    if(oregon_online.status==OREGON_NET_CONNECTED && length<=26 && queue(op,length)){
        net.tx[4]=2;if(length)memcpy(net.tx+6,body,length);result=1;
    }
#ifdef __AVR__
    }
#endif
    return result;
}
uint8_t OregonOnlineExchangeReceive(OregonExchangeReply *out){
    uint8_t ready;
#ifdef __AVR__
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
#endif
    ready=oregon_exchange_ready;
    if(ready){memcpy(out,(const void*)&oregon_exchange_reply,sizeof(*out));oregon_exchange_ready=0;}
#ifdef __AVR__
    }
#endif
    return ready;
}
