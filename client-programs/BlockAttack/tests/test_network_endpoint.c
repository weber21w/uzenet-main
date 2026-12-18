/* Game client + actual UART-v4 ESP endpoint, with timed UART and a peer.
 * No sockets or accounts are needed; the reliable radio layer is exercised. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "un_endpoint.h"
#include "../ba_network.c"
static UnEndpoint endpoint;
static UrClient client,remote_client;
static UrHistory relay;
static UrReplay relay_replay[2];
static u32 relay_seq[2],released[2];
static UrGame game;
static UnRx command;
static BA_Async local,peer;
static unsigned millis,rx_head,rx_tail,tx_head,tx_tail,requests,dropped;
static u8 rx_wire[64],tx_wire[8],discard,drop_done,entered_sent,mute_entry;
static u8 peer_tx[BA_NET_PACKET],peer_length;
static unsigned compared,records,delay_ms,jitter_ms,loss_every,wire_count,wire_lost,drop_reply=1;
static unsigned captured_at[2][4096],latency[4096],latency_count,max_backlog,max_submit;
static u32 remote_read;
static unsigned clock_boundary,inject_clock_boundary;
typedef struct { u8 data[UR_PACKET_MAX],source,target,used;unsigned due; } Flight;
static Flight flights[2048];
static BA_Game dummy;
u16 GetVsyncCounter(void) { return (u16)(millis/17u); }
void um_drive(u8 low) { (void)low; }
u8 um_pin(void) { return net.serial.phase!=UM_LOW_ACK; }
u8 UartUnreadCount(void) { return (u8)((rx_head-rx_tail)&63u); }
u8 IsUartRxBufferEmpty(void) { return rx_head==rx_tail; }
s16 UartReadChar(void) {
    if(rx_head==rx_tail) return -1;
    u8 v=rx_wire[rx_tail];rx_tail=(rx_tail+1u)&63u;
    if(inject_clock_boundary && !clock_boundary && net.phase==BA_NET_PLAY && net.op==UM_INPUT_READ &&
       v==UN_DELIM && net.serial.rx.count==11u && (net.serial.rx.data[2]&UM_OK)) {
        millis=(millis/17u+1u)*17u;clock_boundary=1;
    }
    return v;
}
s8 UartSendChar(u8 byte) {
    unsigned next=(tx_head+1u)&7u;if(next==tx_tail)return -1;
    tx_wire[tx_head]=byte;tx_head=next;return 0;
}
void un_put(u8 byte) {
    if(discard) return;
    unsigned next=(rx_head+1u)&63u;assert(next!=rx_tail);
    rx_wire[rx_head]=byte;rx_head=next;
}
u8 ue_start(const u8 config[19],u32 time) {
    (void)time;assert(!memcmp(config,"BLKATK01",8));assert(config[18]==3);
    u32 compat;memcpy(&compat,config+8,4);assert(compat==BA_NET_COMPAT);
    uc_reset(&client);assert(ur_history_init(&client.history,3,1,3));
    client.state=UC_READY;client.peer=0;client.protocol=UR_PROFILE;client.lease_ms=3600000;
    memset(client.key,17,32);client.match[0]=42;
    uc_reset(&remote_client);assert(ur_history_init(&remote_client.history,3,2,3));
    remote_client.state=UC_READY;remote_client.peer=1;remote_client.protocol=UR_PROFILE;remote_client.lease_ms=3600000;
    memset(remote_client.key,18,32);remote_client.match[0]=42;
    assert(ur_history_init(&relay,3,0,3));client.services.active=client.services.ready=1;
    client.peers[1].known=1;client.peers[1].mask=2;
    u32 seed=0x12345678UL;memcpy(client.seed,&seed,4);return 0;
}
static void uart_tick(void) {
    for(unsigned i=0;i<11u && tx_head!=tx_tail;i++) {
        u8 byte=tx_wire[tx_tail];tx_tail=(tx_tail+1u)&7u;
        unsigned n=un_receive(&command,byte);
        if(n) {
            assert(command.data[0]==UM_REQUEST);requests++;
            assert(command.data[2]!=UM_EXCHANGE && command.data[2]!=UM_REPLAY_READ);
            discard=(u8)(drop_reply && !drop_done && command.data[2]==UM_INPUT_SEND);
            if(discard) { drop_done=1;dropped++; }
            ue_command(&endpoint,&game,&client,command.data+1,(u8)(n-1u),millis);
            discard=0;
        }
    }
    if(net.serial.phase==UM_ENTRY && !entered_sent && !mute_entry) {
        const u8 entered[10]={'U','N',4,2,0xe5,1,0,7,6,40};
        un_send(0x80,entered,10);entered_sent=1;
    }
    if(client.services.barrier_wait) {
        client.services.barrier[1]=client.services.barrier[0];
        client.services.barrier[1].mask=2;client.services.barrier_send=0;
    }
}
static void schedule(const u8 *p,u8 source,u8 target) {
    wire_count++;
    if(loss_every && wire_count%loss_every==0) { wire_lost++;return; }
    for(unsigned i=0;i<2048;i++) if(!flights[i].used) {
        Flight *f=flights+i;memcpy(f->data,p,UR_SIZE(p));f->source=source;f->target=target;f->used=1;
        f->due=millis+delay_ms+(jitter_ms?(wire_count*13u)%(jitter_ms+1u):0);return;
    }
    assert(0);
}
static void relay_reply(u8 target,u8 kind,u32 frame,u8 mask,const u8 *pads) {
    UrClient *c=target?&remote_client:&client;u8 p[UR_PACKET_MAX];
    assert(ur_seal(p,c->key,1,c->match,target,kind,++relay_seq[target],frame,mask,3,pads));
    schedule(p,2,target);
}
static void relay_receive(u8 source,const u8 *p) {
    UrClient *c=source?&remote_client:&client;u32 frame=ur_get32(p+18);
    assert(ur_open(p,UR_SIZE(p),c->key,0,c->match,relay_replay+source));
    if(p[4]==UR_INPUT) {
        if(frame<relay.floor || frame-relay.floor>=UR_WINDOW)return;
        assert(ur_merge_packet(&relay,p));UrFrame *f=ur_frame(&relay,frame,0);
        for(u8 i=0;i<2;i++)relay_reply(i,UR_FRAME,frame,f->mask,f->pads);
        if(!source && !c->history.frames[frame&(UR_WINDOW-1)].transmitted)assert(0);
    }else if(p[4]==UR_FETCH) {
        UrFrame *f=ur_frame(&relay,frame,0);if(f)relay_reply(source,UR_FRAME,frame,f->mask,f->pads);
    }else if(p[4]==UR_RELEASE) {
        if(frame>released[source])released[source]=frame;
        u32 floor=released[0]<released[1]?released[0]:released[1];
        if(floor>relay.floor)relay.floor=floor;
        relay_reply(source,UR_RELEASED,frame,0,0);
    }else if(p[4]==UR_PING)relay_reply(source,UR_READY,0,0,0);
    else assert(0);
}
static void radio_tick(void) {
    if(!peer_length)peer_length=BA_AsyncFlush(&peer,peer_tx);
    if(peer_length && remote_client.next-remote_client.history.floor<UR_WINDOW) {
        u8 pads[UR_PAD_MAX]={0};memcpy(pads+4,peer_tx+2,3);
        assert(uc_submit(&remote_client,remote_client.next,pads));peer_length=0;
    }
    for(u8 i=0;i<2;i++) {
        UrClient *c=i?&remote_client:&client;u8 p[UR_PACKET_MAX];
        if(uc_next(c,millis,p)) {
            if(!i && p[4]==UR_INPUT && c->history.frames[ur_get32(p+18)&(UR_WINDOW-1)].transmitted==1) {
                unsigned age=millis-captured_at[0][ur_get32(p+18)];
                if(age>max_submit)max_submit=age;
            }
            schedule(p,i,2);
        }
        assert(c->state==UC_READY);
    }
    for(unsigned i=0;i<2048;i++)if(flights[i].used && flights[i].due<=millis) {
        Flight f=flights[i];flights[i].used=0;
        if(f.target==2)relay_receive(f.source,f.data);
        else (void)uc_receive(f.target?&remote_client:&client,f.data,UR_SIZE(f.data),millis);
    }
    UrFrame *f=uc_fetch(&remote_client,remote_read);
    if(f && f->mask==3) {
        u8 p[BA_NET_PACKET]={(u8)remote_read,(u8)(remote_read>>8)};memcpy(p+2,f->pads,3);
        assert(BA_AsyncReceive(&peer,p,sizeof p));records++;
        assert(uc_release(&remote_client,++remote_read));
    }
}
static u16 pattern(u16 frame,u8 seat) { return (u16)((frame*13u+seat*7u)&63u); }
static void advance(BA_Async *play,u8 seat) {
    captured_at[seat][play->captured]=millis;
    assert(BA_AsyncCapture(play,pattern(play->captured,seat),&dummy));
    unsigned backlog=(u16)(play->captured-play->sent);if(backlog>max_backlog)max_backlog=backlog;
    u16 record;
    while(BA_AsyncRemote(play,&record)) {
        assert(record==pattern((u16)(play->played-1u),seat^1u));compared++;
        assert(BA_AsyncCheck(play,&dummy));
        if(!seat && latency_count<4096)latency[latency_count++]=millis-captured_at[1][(u16)(play->played-1u)];
    }
}
static int compare(const void *a,const void *b) { unsigned x=*(const unsigned *)a,y=*(const unsigned *)b;return (x>y)-(x<y); }
int main(int argc,char **argv) {
    delay_ms=argc>1?atoi(argv[1]):30;jitter_ms=argc>2?atoi(argv[2]):5;loss_every=argc>3?atoi(argv[3]):0;
    if(argc>4)drop_reply=!!atoi(argv[4]);
    if(argc>5)inject_clock_boundary=!!atoi(argv[5]);
    u8 started=0;
    BA_NetworkBegin();
    for(millis=0;millis<30000;millis++) {
        BA_NetworkPoll(&local);uart_tick();BA_NetworkPoll(&local);
        if(BA_NetworkPhase()==BA_NET_ROOM && !started) {
            assert(BA_NetworkSeed()==0x12345678UL && local.role==1);
            BA_AsyncInit(&peer,2);
            BA_NetworkLoaded();started=1;
        }
        if(BA_NetworkPhase()==BA_NET_PLAY && millis%17u==0) { advance(&local,0);advance(&peer,1); }
        if(started) radio_tick();
        assert(BA_NetworkPhase()!=BA_NET_ERROR);
    }
    assert(started && compared>1000 && dropped==drop_reply && records>10);
    assert(!inject_clock_boundary || clock_boundary);
    if(!drop_reply)assert(max_submit<=5 && max_backlog==1);
    qsort(latency,latency_count,sizeof *latency,compare);
    printf("TIMING leg=%u jitter=%u loss_every=%u: capture-to-remote p50=%u p95=%u max=%u ms, max_submit=%u ms, backlog=%u, dropped_udp=%u\n",delay_ms,jitter_ms,loss_every,latency[latency_count/2],latency[latency_count*95/100],latency[latency_count-1],max_submit,max_backlog,wire_lost);
    printf("UART-v4 endpoint: %u requests, %u verified input pairs, %u records; %u lost UART replies recovered\n",requests,compared,records,dropped);
    unsigned deadline=millis+6000;
    for(;millis<deadline && BA_NetworkPhase()!=BA_NET_ERROR;millis++) { BA_NetworkPoll(&local);uart_tick(); }
    assert(BA_NetworkPhase()==BA_NET_ERROR);
    net.phase=BA_NET_ROOM;BA_NetworkLoaded();millis+=301u*17u;
    BA_NetworkPoll(&local);assert(BA_NetworkPhase()==BA_NET_ERROR);
    BA_NetworkClose();assert(BA_NetworkPhase()==BA_NET_OFF);
    rx_head=rx_tail=tx_head=tx_tail=0;mute_entry=1;BA_NetworkBegin();
    deadline=millis+3000;
    for(;millis<deadline && BA_NetworkPhase()!=BA_NET_ERROR;millis++) { BA_NetworkPoll(&local);uart_tick(); }
    assert(BA_NetworkPhase()==BA_NET_ERROR);
    puts("Entry/barrier/peer timeouts and independent input delivery: OK");
    return 0;
}
