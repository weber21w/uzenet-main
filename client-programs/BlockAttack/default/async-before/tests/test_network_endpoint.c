/* Game client + actual UART-v4 ESP endpoint, with timed UART and a peer.
 * No sockets or accounts are needed; the reliable radio layer is exercised. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_endpoint.h"
#include "../ba_network.c"
static UnEndpoint endpoint;
static UrClient client;
static UrGame game;
static UnRx command;
static BA_Netplay local,peer;
static unsigned millis,rx_head,rx_tail,tx_head,tx_tail,requests,dropped;
static u8 rx_wire[64],tx_wire[8],discard,drop_done,entered_sent,mute_entry;
static u8 peer_tx[BA_NET_PACKET],peer_length,peer_sending;
static u32 peer_id;
static unsigned compared,batches;
u16 GetVsyncCounter(void) { return (u16)(millis/17u); }
void um_drive(u8 low) { (void)low; }
u8 um_pin(void) { return net.serial.phase!=UM_LOW_ACK; }
u8 UartUnreadCount(void) { return (u8)((rx_head-rx_tail)&63u); }
u8 IsUartRxBufferEmpty(void) { return rx_head==rx_tail; }
s16 UartReadChar(void) {
    if(rx_head==rx_tail) return -1;
    u8 v=rx_wire[rx_tail];rx_tail=(rx_tail+1u)&63u;return v;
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
    (void)time;assert(!memcmp(config,"BLKATK01",8));assert(config[18]==1);
    u32 compat;memcpy(&compat,config+8,4);assert(compat==BA_NET_COMPAT);
    uc_reset(&client);assert(ur_history_init(&client.history,3,1,1));
    client.state=UC_READY;client.peer=0;client.services.active=client.services.ready=1;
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
            discard=(u8)(!drop_done && command.data[2]==UM_CHAT_WRITE);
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
static void radio_tick(void) {
    if(client.oob.pending && client.oob.uploaded==client.oob.total) {
        const u8 *v=client.oob.data;
        u8 count=v[2]&127u; assert(count<=8 && client.oob.total==7u+2u*count);
        for(u8 i=0;i<count;i++) {
            u16 frame=(u16)(get16(v)+i);
            assert(BA_NetplayInjectRemoteInput(&peer,frame,get16(v+7+2*i)));
        }
        if(count>1) batches++;
        UoPeer *p=&client.oob.peer[1];p->tx_sent=client.oob.total;
        u8 ack[8]={BA_NET_CHANNEL,client.oob.total,client.oob.total,0,2,0,0,0};
        assert(uo_receive(&client,1,2,1,p->tx_id,ack,millis));
    }
    UoPeer *p=&client.oob.peer[1];
    if(peer_sending && !p->rx_used && p->consumed==peer_id) { peer_length=0;peer_sending=0; }
    if(!peer_length) {
        u16 frame,buttons,first=0;u8 count=0;
        while(count<8 && BA_NetplayGetNextLocalInput(&peer,&frame,&buttons)) {
            if(!count) first=frame;
            assert(frame==(u16)(first+count)); put16(peer_tx+7+2*count,buttons);
            BA_NetplayMarkLocalInputSent(&peer,frame);count++;
        }
        if(count) { put16(peer_tx,first);peer_tx[2]=count;peer_length=(u8)(7+2*count); }
    }
    if(peer_length && !peer_sending && !p->rx_used) {
        ++peer_id;peer_sending=1;
        u8 packet[32]={BA_NET_CHANNEL,peer_length,0,peer_length,1,0,0,0};
        memcpy(packet+8,peer_tx,peer_length);
        assert(uo_receive(&client,1,2,0,peer_id,packet,millis));
    }
}
static u16 pattern(u16 frame,u8 seat) { return (u16)(frame*13u+seat*7u); }
static void advance(BA_Netplay *play,u8 seat) {
    u16 p1,p2,f=play->simulation_frame;
    BA_NetplayCaptureLocalInput(play,pattern((u16)(f+play->input_delay),seat));
    if(BA_NetplayTakeFrame(play,&p1,&p2)) {
        if(f>=BA_NETPLAY_INPUT_DELAY) { assert(p1==pattern(f,0)); assert(p2==pattern(f,1));compared++; }
    }
    BA_NetplayDisplayTick(play);
}
int main(void) {
    u8 started=0;
    BA_NetworkBegin();
    for(millis=0;millis<30000;millis++) {
        BA_NetworkPoll(&local);uart_tick();BA_NetworkPoll(&local);
        if(BA_NetworkPhase()==BA_NET_ROOM && !started) {
            assert(BA_NetworkSeed()==0x12345678UL && local.role==1);
            BA_NetplayInit(&peer,2);peer.input_delay=local.input_delay=BA_NETPLAY_INPUT_DELAY;
            BA_NetplayBeginMatch(&local);BA_NetplayBeginMatch(&peer);
            BA_NetworkLoaded();started=1;
        }
        if(BA_NetworkPhase()==BA_NET_PLAY && millis%17u==0) { advance(&local,0);advance(&peer,1); }
        /* Periodic asymmetric transport congestion forces real batching. */
        if(started && millis%20u==0 && millis%400u<300u) radio_tick();
        assert(BA_NetworkPhase()!=BA_NET_ERROR);
    }
    assert(started && compared>1000 && dropped==1 && batches>10);
    printf("UART-v4 endpoint: %u requests, %u verified input pairs, %u batches; lost reply recovered\n",requests,compared,batches);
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
    /* Invalid batch length, future input, conflicts and state hash mismatch. */
    BA_NetplayInit(&local,1);local.input_delay=8;BA_NetplayBeginMatch(&local);
    memset(net.rx,0,sizeof(net.rx));net.rx[2]=9;net.read_total=7;assert(!receive(&local));
    net.rx[2]=1;net.read_total=9;put16(net.rx,25);assert(!receive(&local));
    put16(net.rx,8);put16(net.rx+7,1);assert(receive(&local));
    put16(net.rx+7,2);assert(!receive(&local));
    BA_NetplayInit(&local,1);BA_NetplayBeginMatch(&local);
    BA_NetplayRecordStateHash(&local,3,123);
    net.rx[2]=0x80;net.read_total=7;put16(net.rx+3,3);put16(net.rx+5,456);
    assert(!receive(&local));
    /* Never clear an input before it is safely buffered for the peer. */
    BA_NetplayInit(&local,1);local.input_delay=1;BA_NetplayBeginMatch(&local);
    BA_NetplayCaptureLocalInput(&local,123);BA_NetplayInjectRemoteInput(&local,1,321);
    u16 a,b;assert(BA_NetplayTakeFrame(&local,&a,&b));assert(!BA_NetplayTakeFrame(&local,&a,&b));
    BA_NetplayMarkLocalInputSent(&local,1);assert(BA_NetplayTakeFrame(&local,&a,&b));
    puts("Entry/barrier/peer timeouts, malformed batches, desync and unsent-input protection: OK");
    return 0;
}
