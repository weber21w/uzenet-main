/* UzeNet UART v4, persistent owner-state Room profile 11. No input timeline.
 * Two active game clients; movement and combat never wait on a network grant.
 * Uses the provisioned ESP Wi-Fi/Room connection; never writes credentials. */
#include "un_minimal.h"
#include "un_cancel.h"
#include <avr/interrupt.h>
#include "default/combat/network-id.h"
UnMinimal net_serial;
volatile u8 net_flow,net_phase;
volatile u8 net_tx_head;
static struct {
    u8 request[25];
    u16 sent,last_frame,epoch;
    u8 boot,offset,ok,op,mask,peer,turn,key,name_parts;
    u8 upload,read_next,attack_nonce,attacking,sent_attack,attack_ttl;
} net;

u8 um_write(u8 b){
    u8 head=net_tx_head,next=(head+1)&7;
    if(next==link_tx_tail)return 0;
    link_tx[head]=b;net_tx_head=next;link_tx_count=1;return 1;
}
static u16 NetNow(void){return GetVsyncCounter()*17U;}
static u8 NetIdle(void){return !link_tx_count && (UCSR0A&(1<<TXC0));}
static void NetBaud(u16 divider){
    UCSR0B=0;UCSR0A=(1<<U2X0);UBRR0H=divider>>8;UBRR0L=divider;
    UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    link_rx_head=link_rx_tail=link_tx_tail=link_tx_count=0;
    net_tx_head=0;
}
static int16_t NetCancelRead(void){
    if(link_rx_tail==link_rx_head)return -1;
    u8 b=link_rx[link_rx_tail];link_rx_tail=(link_rx_tail+1)&31;return b;
}
static void NetClose(void){
    net_flow=net_serial.phase==UM_READY;
    if(UM_CANCEL_WAIT(&net_serial,(link_rx_tail-link_rx_head-1)&31,NetCancelRead(),NetNow(),(Music(),MusicService(0),WaitVsync(1)))){net_flow=0;net_phase=0;NetBaud(61);return;}
    um_abort(&net_serial);net_flow=0;net_phase=0;
    /* Reset with PA7 released; module returns to its saved 9600 boot baud. */
    PORTD&=~(1<<PD3);DDRD|=1<<PD3;WaitVsync(2);DDRD&=~(1<<PD3);
    NetBaud(372);
}
static void NetBegin(void){
    memset(&net,0,sizeof(net));memset(&net_serial,0,sizeof(net_serial));
    net.peer=255;net_phase=1;net.boot=1;net.sent=NetNow();
    net_flow=0;assist_nonce=assist_pending=0;
    DDRA&=~(1<<PA7);PORTA&=~(1<<PA7);
    if(um_session_reusable){NetBaud(61);um_reconnect(&net_serial,NetNow(),13,2);net_phase=2;net.boot=0;}
    else NetBaud(372);
}
static void NetFail(void){
    um_flow(&net_serial,0);net_flow=0;net_phase=7;
    link_ready=link_named=0;link_peer[1]=255;ChatReset();
}
static u8 NetRequest(u8 op,const u8 *args,u8 n){
    if(net_serial.pending || net_serial.length)return 0;
    net.request[2]=op;if(n)memcpy(net.request+3,args,n);
    if(!um_request(&net_serial,net.request,n))return 0;
    net.op=op;net.sent=net_serial.since=NetNow();return 1;
}
static void NetBootstrap(u16 time){
    u16 age=time-net.sent;const char *text=0;
    if(age>5000){NetFail();return;}
    while(link_rx_tail!=link_rx_head){
        u8 b=link_rx[link_rx_tail];link_rx_tail=(link_rx_tail+1)&31;
        if(net.boot==8 && b=='>')net.ok=1;
        if(net.boot==4 || net.boot==7){
            u8 expected=pgm_read_byte(PSTR("\r\nOK\r\n")+net.offset);
            net.offset=b==expected?net.offset+1:b=='\r'?1:0;
            if(net.offset==6){net.ok=1;net.offset=0;}
        }
    }
    if(net.boot==1){if(age<51)return;text=PSTR("+++");}
    else if(net.boot==2){if(!NetIdle())return;net.boot=3;net.sent=time;return;}
    else if(net.boot==3){if(age<1105)return;text=PSTR("AT\r\n");}
    else if(net.boot==4){if(!net.ok)return;text=PSTR("AT+UART_CUR=57600,8,1,0,0\r\n");}
    else if(net.boot==5){
        if(!NetIdle() || age<102)return;
        NetBaud(61);net.boot=6;net.ok=0;net.sent=time;return;
    }else if(net.boot==6)text=PSTR("AT\r\n");
    else if(net.boot==7){if(!net.ok)return;text=PSTR("AT+CIPSEND\r\n");}
    else if(net.boot==8){
        if(!net.ok || !NetIdle())return;
        link_rx_tail=link_rx_head;net_phase=2;net.op=0;
        /* Keep the proven 115200-baud tail reserve even at 57600. */
        um_start(&net_serial,time,13,2);return;
    }
    if(!text)return;
    u8 b;
    while((b=pgm_read_byte(text+net.offset))!=0){
        if(!um_write(b))return;
        ++net.offset;
    }
    net.offset=net.ok=0;++net.boot;net.sent=time;
}
static u8 PeerHere(void){
    return link_ready && link_peer_age<90 && screen==4 && !scroll_state &&
        opening_phase==3 && !dialogue && !(link_peer[4]&128) &&
        link_peer[0]==(opening_room?world_room:0xa2) &&
        link_peer[1]==(opening_room?interior:254);
}
static void NetRecord(u8 key,u8 *v){
    if(key==0){
        if(v[1]!=255 && ((v[1]>ENTRANCE_COUNT && v[1]!=254 && !(v[1]>=240 && v[1]<250))||v[2]>144||v[3]>112))return;
        memcpy((void*)link_peer,v,4);link_peer_age=0;
    }else if(key==1){
        if((v[0]&31)>28)return;
        link_peer[4]=v[0];link_events|=(v[1]|(u16)v[2]<<8)&0x7fff;
    }else if(key==2){
        u8 room=interior?interior:opening_room?world_room:254;
        if(v[0]!=assist_nonce){
            assist_nonce=v[0];
            if(PeerHere() && v[3]==room && v[1]<=159 && v[2]<=127){
                assist_x=v[1];assist_y=v[2];assist_pending=2;
            }
        }
    }else if(key==3 || key==4){
        u8 n=key==3?4:1;
        for(u8 i=0;i<n;++i)if(v[i]!=32 && !(v[i]>='A' && v[i]<='Z') && !(v[i]>='a' && v[i]<='z'))return;
        SpiRamWriteFrom(1,0xf000+(key==3?0:4),v,n);
        net.name_parts|=key==3?1:2;
        if(net.name_parts==3 && !link_named){
            u8 zero=0;SpiRamWriteFrom(1,0xf005,&zero,1);link_named=1;BannerJoined();
        }
    }
}
static void NetAccept(u8 length){
    u8 *v=net_serial.rx.data,status=v[2];
    if(length<3 || v[0]!=UM_REPLY || (status&(UM_ERROR|UM_REPAIR))){NetFail();return;}
    u8 op=net.op;net.op=0;
    if(op==UM_LIVE){
        if(length!=9 && length!=15){NetFail();return;}
        u16 epoch=v[7]|(u16)v[8]<<8;u8 others=v[4]&~v[3],peer=0;
        while(peer<4 && !(others&(1<<peer)))++peer;
        if(peer==4)peer=255;
        if(epoch!=net.epoch || peer!=net.peer){
            net.epoch=link_token=epoch;net.peer=peer;net.name_parts=0;
            link_named=0;link_peer[1]=255;link_peer_age=255;
            assist_nonce=assist_pending=0;ChatReset();
        }
        net.mask=v[3];link_ready=peer!=255;
        if((status&UM_OK) && net.offset==2)net.sent_attack=net.request[4];
        if(!v[6])net_phase=5;
        if(length==15 && v[9]==net.peer)NetRecord(v[10],v+11);
        return;
    }
    if(!(status&UM_OK))return;
    if(op==UM_SERVICE_INFO){
        if(length!=8 || v[3]<5){NetFail();return;}net_phase=3;
    }else if(op==UM_START || op==UM_POLL){
        if(length!=10 || !v[3] || v[5]!=2){NetFail();return;}
        net.mask=v[3];net_phase=6;
    }else if(op==UM_LOBBY){net_phase=6;}
    else if(op==UM_CHAT_BEGIN)net.upload=1;
    else if(op==UM_CHAT_WRITE)net.upload=2;
    else if(op==UM_CHAT_STATUS){if(length!=4){NetFail();return;}if(!v[3])net.upload=0;}
    else if(op==UM_CHAT_READ || op==UM_CHAT_NEXT){
        if(length==3){net.read_next=0;return;}
        if(length!=16 || !(v[4]&net.mask) || v[5]!=0xad || v[6]!=8 || v[7]){NetFail();return;}
        if(net.peer==255 || v[3]!=(1<<net.peer)){net.read_next=1;return;}
        u8 crc=0;for(u8 i=9;i<15;++i)crc=LinkCrc(crc,v[i]);
        if(v[8]==0xa5 && crc==v[15] && (v[9]==6 || v[9]==7))ChatPacket(v[9],v+10);
        net.read_next=1;
    }
}
static void NetFlow(void){
    /* The sync producer already pauses at the reserve boundary. Foreground
       only resumes after consuming bytes; a ready ring needs no sync wait. */
    if(net_serial.ready || net_serial.phase<UM_ENTRY || net_serial.phase>UM_READY ||
       ((link_rx_tail-link_rx_head-1)&31)<=16)return;
    /* Match the mixer's short commit window; never mask a sync edge. */
    u16 t;do{t=TCNT1;}while(t<240 || t>600);
    u8 saved=SREG;cli();
    um_flow(&net_serial,(link_rx_tail-link_rx_head-1)&31);SREG=saved;
}
static void NetPoll(void){
    if(!net_phase || net_phase==7)return;
    u16 time=NetNow(),frame=GetVsyncCounter();
    if(frame!=net.last_frame){
        net.last_frame=frame;if(link_peer_age<255)++link_peer_age;
        if(assist_pending)--assist_pending;
        if(chat_delay)--chat_delay;
        if(net.attack_ttl)--net.attack_ttl;
        if(attack && !net.attacking){
            u8 intent[4]={++net.attack_nonce,0,0,interior?interior:opening_room?world_room:254};
            Sword(intent+1,intent+2);SpiRamWriteFrom(1,0x77e0,intent,4);net.attack_ttl=60;
        }
        net.attacking=!!attack;
    }
    if(link_overflow){NetFail();return;}
    if(net_phase==1){NetBootstrap(time);return;}
    net_flow=net_serial.phase>=UM_LOW_ACK && net_serial.phase<=UM_READY;
    NetFlow();um_poll(&net_serial,time,8);
    for(u8 n=0;n<16 && link_rx_tail!=link_rx_head;++n){
        u8 b=link_rx[link_rx_tail];link_rx_tail=(link_rx_tail+1)&31;
        u8 length=um_byte(&net_serial,b);if(length){NetAccept(length);break;}
    }
    NetFlow();
    if(net_serial.phase==UM_FAULT){NetFail();return;}
    if(net_serial.pending){
        if((u16)(time-net.sent)>5000){NetFail();return;}
        if((u16)(time-net_serial.since)>=250 && um_retry(&net_serial))net_serial.since=time;
        return;
    }
    if(net_serial.length || net_serial.phase!=UM_READY)return;
    if(net_phase==2){NetRequest(UM_SERVICE_INFO,0,0);return;}
    if(net_phase==3){
        u8 *p=net.request;p[2]=UM_START;memcpy_P(p+3,PSTR("LADXCO01"),8);
        /* Protocol/asset family v1, fixed private game room 1. */
        memset(p+11,0,13);u32 compat=NETWORK_COMPAT;memcpy(p+11,&compat,4);
        p[15]=1;p[19]=1;p[20]=4;p[21]=0x22;
        if(um_request(&net_serial,p,21)){net.op=UM_START;net.sent=net_serial.since=time;net_phase=4;}
        return;
    }
    if(net_phase==4){NetRequest(UM_POLL,0,0);return;}
    if(net_phase==5){u8 args[3]={1,0,0};NetRequest(UM_LOBBY,args,3);return;}
    if(net_phase!=6)return;
    /* Alternate reliable chat and latest-state records without a game barrier. */
    ++net.turn;
    if(link_ready && ((net.turn&7)==1 || ((net.upload || net.read_next || chat_ack || chat_send) && (net.turn&1)))){
        if(net.read_next){NetRequest(UM_CHAT_NEXT,0,0);return;}
        /* App-level ACKs travel in the opposite chat direction. Always read
           between uploads, even when retransmission keeps a sender busy. */
        if((net.turn&3)==1){NetRequest(UM_CHAT_READ,0,0);return;}
        if(net.upload==1){NetRequest(UM_CHAT_WRITE,link_packet,8);return;}
        if(net.upload==2){NetRequest(UM_CHAT_STATUS,0,0);return;}
        if(ChatTransmit(link_packet+2,link_packet+1)){
            link_packet[0]=0xa5;u8 crc=0;
            for(u8 i=1;i<7;++i)crc=LinkCrc(crc,link_packet[i]);link_packet[7]=crc;
            u8 args[3]={1<<net.peer,0xad,8};NetRequest(UM_CHAT_BEGIN,args,3);return;
        }
        NetRequest(UM_CHAT_READ,0,0);return;
    }
    u8 args[5]={0,0,0,0,0};u8 tick=net.key;
    if(++net.key==16)net.key=0;
    u8 key=(tick&1)?(tick==3?3:tick==7?4:tick==11 && net.attack_ttl?2:1):0;
    if(net.attack_ttl && net.sent_attack!=net.attack_nonce)key=2;
    net.offset=key;
    args[0]=key;
    if(key==0){
        args[1]=opening_room?world_room:0xa2;
        args[2]=screen!=4 || scroll_state || opening_phase!=3?255:opening_room?interior:254;
        args[3]=actors[0].x;args[4]=actors[0].y;
    }else if(key==1){
        args[1]=(opening_graphic&31)|(dialogue?32:0)|(attack?64:0)|(!actors[0].hp?128:0);
        u16 events=CoopEvents();args[2]=events;args[3]=events>>8;args[4]=net.attack_nonce;
    }else if(key==2){
        SpiRamReadInto(1,0x77e0,args+1,4);
    }else{
        for(u8 i=0;i<(key==3?4:1);++i){u8 c=names[link_slot][(key==3?0:4)+i];args[i+1]=c<26?'A'+c:c<52?'a'+c-26:32;}
    }
    NetRequest(UM_LIVE,args,5);
}
static void NetFrame(void){
    u8 busy=live_busy;live_busy=1;NetPoll();live_busy=busy;
}
