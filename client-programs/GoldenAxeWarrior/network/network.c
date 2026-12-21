/* UzeNet UART v4, persistent owner-state Room profile 11.
 * Existing provisioned Wi-Fi/Room service only; no credentials are changed.
 * Reliable OOB carries atomic battle snapshots and trusted requests. LIVE
 * carries replaceable presence, pose and monotonic quest facts. */
#include <uzebox.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "network.h"
#include "game/coop.h"
#ifdef GAW_DUNGEON_COMBAT
#include "game/dungeon_combat.h"
#endif
#include "storage/music.h"
typedef char packet_slots_fit[(COOP_PACKET<=BUNDLE_NET_SLOT_BYTES&&BUNDLE_NET_RX_AT+BUNDLE_NET_SLOT_BYTES<=131068UL)?1:-1];
#include "un_minimal.h"
#include "default/.build/network_id.h"
static uint8_t pending_sounds;
uint8_t network_sounds(void){uint8_t s=pending_sounds;pending_sounds=0;return s;}
UnMinimal net_serial __attribute__((used,externally_visible));
volatile uint8_t net_error;
volatile uint8_t net_flow __attribute__((used,externally_visible)),net_phase;
volatile uint8_t link_rx[32] __attribute__((used,externally_visible)),link_tx[8] __attribute__((used,externally_visible)),link_rx_head __attribute__((used,externally_visible)),link_rx_tail __attribute__((used,externally_visible)),link_tx_tail __attribute__((used,externally_visible)),link_tx_count __attribute__((used,externally_visible)),link_overflow __attribute__((used,externally_visible));
volatile uint8_t net_tx_head __attribute__((used,externally_visible)),link_role __attribute__((used,externally_visible))=3;
static struct {
    uint8_t request[25],packet[COOP_PACKET];
    uint16_t since,last_frame,roster;
    uint8_t boot,offset,ok,op,mask,peer,turn,key,upload,tx_n,tx_at,read_next,rx_at,rx_discard;
} net;
uint8_t um_write(uint8_t b){
    uint8_t head=net_tx_head,next=(head+1)&7;
    if(next==link_tx_tail)return 0;
    link_tx[head]=b;net_tx_head=next;link_tx_count=1;return 1;
}
static uint16_t now(void){return GetVsyncCounter()*17U;}
static uint8_t idle(void){return !link_tx_count && (UCSR0A&(1<<TXC0));}
static void baud(uint16_t d){
    UCSR0B=0;UCSR0A=(1<<U2X0);UBRR0H=d>>8;UBRR0L=d;
    UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    link_rx_head=link_rx_tail=link_tx_tail=link_tx_count=net_tx_head=link_overflow=0;
}
static void stop(Game *g,uint8_t error){
    net_error=error;
    um_abort(&net_serial);net_flow=0;net_phase=0;coop.ready=0;
    g->net_mode=0;g->peer_room=255;
    /* Release GPIO0, then reset only the ESP into its saved boot baud.
     * No foreground wait and no interrupted serial buffer reuse. */
    PORTD&=~(1<<PD3);DDRD|=1<<PD3;net.boot=0;net.since=now();net_phase=8;
}
void network_toggle(Game *g){
    if(net_phase){stop(g,1);return;}
    net_error=pending_sounds=0;memset(&net,0,sizeof net);memset(&net_serial,0,sizeof net_serial);
    net.peer=255;net_phase=1;net.boot=1;net.since=now();net_flow=0;
    DDRA&=~(1<<PA7);PORTA&=~(1<<PA7);baud(372);
}
static uint8_t request(uint8_t op,const uint8_t *v,uint8_t n){
    if(net_serial.pending||net_serial.length)return 0;
    net.request[2]=op;if(n)memmove(net.request+3,v,n);
    if(!um_request(&net_serial,net.request,n))return 0;
    net.op=op;net.since=net_serial.since=now();return 1;
}
static void bootstrap(Game *g){
    uint16_t age=now()-net.since;const char *text=0;
    if(age>5000){stop(g,2);return;}
    while(link_rx_tail!=link_rx_head){
        uint8_t b=link_rx[link_rx_tail];link_rx_tail=(link_rx_tail+1)&31;
        if(net.boot==8 && b=='>')net.ok=1;
        if(net.boot==4||net.boot==7){
            uint8_t expected=pgm_read_byte(PSTR("\r\nOK\r\n")+net.offset);
            net.offset=b==expected?net.offset+1:b=='\r'?1:0;
            if(net.offset==6){net.ok=1;net.offset=0;}
        }
    }
    if(net.boot==1){if(age<51)return;text=PSTR("+++");}
    else if(net.boot==2){if(!idle())return;net.boot=3;net.since=now();return;}
    else if(net.boot==3){if(age<1105)return;text=PSTR("AT\r\n");}
    else if(net.boot==4){if(!net.ok)return;text=PSTR("AT+UART_CUR=57600,8,1,0,0\r\n");}
    else if(net.boot==5){if(!idle()||age<102)return;baud(61);net.boot=6;net.ok=0;net.since=now();return;}
    else if(net.boot==6)text=PSTR("AT\r\n");
    else if(net.boot==7){if(!net.ok)return;text=PSTR("AT+CIPSEND\r\n");}
    else if(net.boot==8){
        if(!net.ok||!idle())return;
        link_rx_tail=link_rx_head;net_phase=2;net.op=0;um_start(&net_serial,now(),13,2);return;
    }
    if(!text)return;
    uint8_t b;while((b=pgm_read_byte(text+net.offset))!=0){if(!um_write(b))return;++net.offset;}
    net.offset=net.ok=0;++net.boot;net.since=now();
}
static void accept(Game *g,uint8_t n){
    uint8_t *v=net_serial.rx.data,status=v[2],op=net.op;net.op=0;
    if(n<3||v[0]!=UM_REPLY){stop(g,3);return;}
    if((status&UM_ERROR)&&op>=UM_CHAT_BEGIN&&op<=UM_CHAT_STATUS){
        /* A roster change can abort a partial OOB operation before its next
         * LIVE reply reaches us. API 6 resets the ESP lane; refresh presence
         * and rebuild the application message in the new session. */
        net.upload=net.read_next=net.rx_at=0;net.rx_discard=1;net.turn=3;return;
    }
    if(status&(UM_ERROR|UM_REPAIR)){stop(g,3);return;}
    if(op==UM_LIVE){
        if(n!=9&&n!=15){stop(g,4);return;}
        uint16_t epoch=v[7]|(uint16_t)v[8]<<8;uint8_t others=v[4]&~v[3],peer=0;
        while(peer<4&&!(others&(1<<peer)))++peer;if(peer==4)peer=255;
        if(epoch!=net.roster||peer!=net.peer){
            net.roster=epoch;net.peer=peer;net.rx_at=0;net.rx_discard=1;
            uint16_t residency=coop.ready&&coop.room==g->room?coop.age:0;
            uint8_t seat=v[3]==1?0:1;coop_reset(&coop,g,seat);coop.age=residency;
            /* Different roster generations cannot reuse old battle IDs. */
            coop.session=epoch;coop.epoch=2+seat;
        }
        net.mask=v[3];if(!v[6])net_phase=5;
        if(n==15 && v[9]==net.peer){
            if(v[10]==0)coop_presence(&coop,g,v+11);
            else if(v[10]==1)coop_pose(&coop,g,v+11);
            else if(v[10]==2){
#ifdef GAW_DUNGEON_COMBAT
                dungeon_merge_quests(g,v[11]|(uint16_t)v[12]<<8);
#else
                g->quests|=v[11]|(uint16_t)v[12]<<8;
#endif
                g->visited|=(v[13]|(uint16_t)v[14]<<8)&(uint16_t)GAME_VISITED_MASK;}
            else if(v[10]==3){
                uint8_t *visited=(uint8_t *)&g->visited;
                visited[2]|=v[11]&((GAME_VISITED_MASK>>16)&255);visited[3]|=v[12]&((GAME_VISITED_MASK>>24)&255);
                visited[4]|=v[13]&((GAME_VISITED_MASK>>32)&255);visited[5]|=v[14]&((GAME_VISITED_MASK>>40)&255);
            }
        }
        return;
    }
    if(!(status&UM_OK))return;
    if(op==UM_SERVICE_INFO){if(n!=8||v[3]<6){stop(g,5);return;}net_phase=3;}
    else if(op==UM_START||op==UM_POLL){
        if(n!=10||!v[3]||v[5]!=2){stop(g,6);return;}net.mask=v[3];net_phase=6;
    }else if(op==UM_LOBBY)net_phase=6;
    else if(op==UM_CHAT_BEGIN){
        net.upload=2;net.tx_at=0;
        if(music_read(BUNDLE_NET_TX_AT+2)==COOP_ACK){
            bundle_read_ram(BUNDLE_NET_TX_AT+COOP_SNAPSHOT,net.packet,2);
            if((net.packet[0]|(uint16_t)net.packet[1]<<8)==coop.accepted)coop.ack_pending=0;
        }
    }
    else if(op==UM_CHAT_WRITE){
        net.tx_at+=net.offset;
        net.upload=net.tx_at>=net.tx_n?3:2;
    }else if(op==UM_CHAT_STATUS){if(n!=4){stop(g,7);return;}if(!v[3])net.upload=0;}
    else if(op==UM_CHAT_READ||op==UM_CHAT_NEXT){
        if(n==3){net.read_next=0;return;}
        if(net.peer==255||v[3]!=(1<<net.peer)||!(v[4]&net.mask)){net.read_next=1;net.rx_at=0;net.rx_discard=1;return;}
        /* source mask, destination mask, channel, total, offset, data */
        /* A complete message may end with one payload byte (e.g. the
         * 113-byte battle snapshot after seven 16-byte fragments). */
        if(n<9 || v[3]!=(1<<net.peer) || !(v[4]&net.mask) || v[5]!=0xa7 || v[6]>COOP_PACKET || v[7]>v[6] || n-8>v[6]-v[7]){
            stop(g,8);return;
        }
        if(!v[7]){net.rx_at=0;net.rx_discard=0;}
        if(net.rx_discard){net.read_next=1;return;}
        if(v[7]!=net.rx_at){stop(g,9);return;}
        bundle_write_ram(BUNDLE_NET_RX_AT+net.rx_at,v+8,n-8);net.rx_at+=n-8;net.read_next=1;
        if(net.rx_at==v[6]){
            uint8_t previous=g->sounds;g->sounds=0;
            bundle_read_ram(BUNDLE_NET_RX_AT,net.packet,net.rx_at);
            coop_receive(&coop,g,net.packet,net.rx_at);pending_sounds|=g->sounds;g->sounds=previous;
        }
    }
}
static void flow(void){
    uint8_t free=(link_rx_tail-link_rx_head-1)&31;
    if(net_serial.ready||net_serial.phase<UM_ENTRY||net_serial.phase>UM_READY||free<=16)return;
    /* Same bounded commit window used by LinksAwakening. */
    uint16_t t;do{t=TCNT1;}while(t<240||t>600);
    uint8_t saved=SREG;cli();um_flow(&net_serial,free);SREG=saved;
}
void network_poll(Game *g){
    if(!net_phase)return;
    if(net_phase==8){if((uint16_t)(now()-net.since)>=34){DDRD&=~(1<<PD3);baud(372);net_phase=0;}return;}
    if(net_phase==1){bootstrap(g);return;}
    uint16_t frame=GetVsyncCounter(),time=now();
    if(frame!=net.last_frame){net.last_frame=frame;coop_tick(&coop,g);}
    else if(coop.ready&&(coop.room!=g->room||!g->net_mode))coop_tick(&coop,g);
    if(link_overflow){stop(g,10);return;}
    net_flow=net_serial.phase>=UM_LOW_ACK&&net_serial.phase<=UM_READY;
    flow();um_poll(&net_serial,time,8);
    for(uint8_t b=0;b<16&&link_rx_tail!=link_rx_head;b++){
        uint8_t c=link_rx[link_rx_tail];link_rx_tail=(link_rx_tail+1)&31;
        uint8_t n=um_byte(&net_serial,c);if(n){accept(g,n);break;}
    }
    if(net_phase==8)return;
    flow();if(net_serial.phase==UM_FAULT){stop(g,11);return;}
    if(net_serial.pending){
        if((uint16_t)(time-net.since)>5000){stop(g,12);return;}
        if((uint16_t)(time-net_serial.since)>=250&&um_retry(&net_serial))net_serial.since=time;
        return;
    }
    if(net_serial.length||net_serial.phase!=UM_READY)return;
    if(net_phase==2){request(UM_SERVICE_INFO,0,0);return;}
    if(net_phase==3){
        uint8_t *p=net.request;p[2]=UM_START;memcpy_P(p+3,PSTR("GAWCO001"),8);
        memset(p+11,0,13);uint32_t compat=GAW_NETWORK_COMPAT;memcpy(p+11,&compat,4);p[15]=1;p[19]=1;p[20]=4;p[21]=0x22;
        if(um_request(&net_serial,p,21)){net.op=UM_START;net.since=net_serial.since=time;net_phase=4;}return;
    }
    if(net_phase==4){request(UM_POLL,0,0);return;}
    if(net_phase==5){uint8_t a[3]={1,0,0};request(UM_LOBBY,a,3);return;}
    if(net_phase!=6)return;
    /* LIVE always gets a turn, even when a reliable upload waits for a peer. */
    if((++net.turn&3)==0 || net.peer==255){
        uint8_t a[5];a[0]=net.key;
        if(!net.key)coop_announce(&coop,g,a+1);
        else if(net.key==1){a[1]=g->x;a[2]=g->y;a[3]=g->direction|(g->walk<<2)|(!g->health?128:0)|(g->death_timer?64:0);a[4]=g->attack;}
        else if(net.key==2){a[1]=g->quests;a[2]=g->quests>>8;a[3]=g->visited;a[4]=g->visited>>8;}
        else {memcpy(a+1,((uint8_t *)&g->visited)+2,4);}
        if(++net.key==4)net.key=0;
        request(UM_LIVE,a,5);return;
    }
    /* Alternate reading with writing: neither peer can fill both OOB lanes
     * and wait forever for the other to acknowledge its incoming snapshot. */
    if(net.turn&1){request(net.read_next?UM_CHAT_NEXT:UM_CHAT_READ,0,0);return;}
    if(net.upload==1){uint8_t a[3]={1<<net.peer,0xa7,net.tx_n};request(UM_CHAT_BEGIN,a,3);return;}
    if(net.upload==2){
        uint8_t n=net.tx_n-net.tx_at;if(n>18)n=18;
        bundle_read_ram(BUNDLE_NET_TX_AT+net.tx_at,net.packet,n);
        if(request(UM_CHAT_WRITE,net.packet,n))net.offset=n;return;
    }
    if(net.upload==3){request(UM_CHAT_STATUS,0,0);return;}
    net.tx_n=coop_packet(&coop,g,net.packet);
    if(net.tx_n){
        bundle_write_ram(BUNDLE_NET_TX_AT,net.packet,net.tx_n);
        uint8_t a[3]={1<<net.peer,0xa7,net.tx_n};
        if(request(UM_CHAT_BEGIN,a,3)){net.upload=1;}
    }else request(net.read_next?UM_CHAT_NEXT:UM_CHAT_READ,0,0);
}
