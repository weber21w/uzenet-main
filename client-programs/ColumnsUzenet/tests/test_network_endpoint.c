/* Actual controlled UART client + actual v4 ESP endpoint. Peer radio delivery
 * and PA7 entry are modeled; no socket, account or hardware is touched. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_endpoint.h"
#include "../columns_network.c"
static UnEndpoint endpoint;
static UrClient client;
static UrGame game;
static UnRx command;
static ColumnsNetplay peer;
static u16 local_record, peer_record;
static u8 clock_crossed;
static unsigned millis,rx_head,rx_tail,tx_head,tx_tail,requests,dropped,exchange,max_burst;
static u8 rx_wire[64],tx_wire[8],discard,drop_done;
static unsigned baud;
static u8 entered_sent, mute_entry;
u16 GetVsyncCounter(void) { return (u16)(millis/17u); }
void ColumnsUartSet115200(void) { baud=115200; }
void um_drive(u8 low) { (void)low; }
u8 um_pin(void) { return net.serial.phase!=UM_LOW_ACK; }
u8 UartUnreadCount(void) { return (u8)((rx_head-rx_tail)&63u); }
u8 IsUartRxBufferEmpty(void) { return rx_head==rx_tail; }
s16 UartReadChar(void) {
    if(rx_head==rx_tail) return -1;
    u8 v=rx_wire[rx_tail];rx_tail=(rx_tail+1u)&63u;
    /* Finish an input reply on the next VSync, after Poll sampled time. */
    if(!clock_crossed && v==UN_DELIM && net.serial.rx.count>=11u &&
       (net.op==UM_INPUT_SEND || net.op==UM_INPUT_READ)) {
        millis+=17u;clock_crossed=1;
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
#include "../../../custom-firmware/tests/input_stream_radio.h"
u8 ue_start(const u8 config[19],u32 time) {
    (void)time;assert(!memcmp(config,"COLUNET1",8));assert(config[18]==2);
    stream_init(2);
    client.state=UC_READY;client.peer=0;client.services.active=client.services.ready=1;
    client.peers[1].known=1;client.peers[1].mask=2;
    u32 seed=0x12345678UL;memcpy(client.seed,&seed,4);return 0;
}
static void uart_tick(void) {
    /* Six UART bytes/ms at 57,600; seven-byte AVR TX ring is real. */
    for(unsigned i=0;i<11u && tx_head!=tx_tail;i++) {
        u8 byte=tx_wire[tx_tail];tx_tail=(tx_tail+1u)&7u;
        unsigned n=un_receive(&command,byte);
        if(n) {
            assert(command.data[0]==UM_REQUEST);requests++;
            if(command.data[2]==UM_EXCHANGE) ++exchange;
            discard=(u8)(!drop_done && command.data[2]==UM_BURST && command.data[3]==UM_BURST_INPUT && n>6);
            if(discard) { drop_done=1;dropped++; }
            ue_command(&endpoint,&game,&client,command.data+1,(u8)(n-1u),millis);
            if(command.data[2]==UM_BURST && endpoint.reply_n>=7 && endpoint.reply[6]>max_burst)
                max_burst=endpoint.reply[6];
            discard=0;
        }
    }
    if(net.serial.phase==UM_ENTRY && !entered_sent && !mute_entry) {
        const u8 entered[10]={'U','N',4,2,0xe5,1,0,7,6,40};
        assert(baud==115200);un_send(0x80,entered,10);entered_sent=1;
    }
    /* Model the other ESP reaching the same load barrier. */
    if(client.services.barrier_wait) {
        client.services.barrier[1]=client.services.barrier[0];
        client.services.barrier[1].mask=2;client.services.barrier_send=0;
    }
}
static void radio_tick(void) {
    CN_Flush(&peer);
    if(peer.tx_length && stream_submit(peer.tx))peer.tx_length=0;
    stream_tick();
    u8 packet[CN_PACKET];
    if((u16)(peer.received-peer.tick)<CN_QUEUE && stream_read(packet))
        assert(CN_Receive(&peer,packet,sizeof packet));
}
int main(void) {
    unsigned frames=0;u8 started=0;
    ColumnsNetworkBegin();assert(baud==115200);
    for(millis=0;millis<20000;millis++) {
        ColumnsNetworkPoll();uart_tick();ColumnsNetworkPoll();
        if(ColumnsNetworkPhase()==CN_ROOM && !started) {
            assert(ColumnsNetworkSeed()==0x12345678UL);
            CN_Init(&peer,1);ColumnsNetworkLoaded();started=1;
        }
        if(ColumnsNetworkPhase()==CN_PLAY && millis%34u==0) {
            ColumnsNetworkLocal(frames%2u?1:2,&local_record);
            ColumnsNetworkRemote(&local_record);
            CN_Capture(&peer,frames%2u?2:1);
            CN_Flush(&peer);CN_Remote(&peer,&peer_record);frames++;
        }
        if(started) radio_tick();
        assert(ColumnsNetworkPhase()!=CN_ERROR && !peer.failed);
    }
    assert(started && frames>500 && net.play.tick>500 && peer.tick>500);
    assert(dropped==1 && !exchange && !net.play.failed && !peer.failed);
    assert(max_burst>1 && max_burst<=8);
    assert(clock_crossed);
    printf("Actual v4 endpoint: %u requests; lost UART reply recovered; %u/%u ticks; largest burst %u\n",requests,net.play.tick,peer.tick,max_burst);
    /* A dead peer fails closed instead of continuing with invented inputs. */
    unsigned deadline=millis+6000;
    for(;millis<deadline && ColumnsNetworkPhase()!=CN_ERROR;millis++) {
        ColumnsNetworkPoll();uart_tick();
    }
    assert(ColumnsNetworkPhase()==CN_ERROR);
    ColumnsNetworkClose();assert(ColumnsNetworkPhase()==CN_OFF);
    rx_head=rx_tail=tx_head=tx_tail=0;mute_entry=1;ColumnsNetworkBegin();
    deadline=millis+3000;
    for(;millis<deadline && ColumnsNetworkPhase()!=CN_ERROR;millis++) {
        ColumnsNetworkPoll();uart_tick();
    }
    assert(ColumnsNetworkPhase()==CN_ERROR);
    puts("Direct PA7 entry at 115200, missing-entry and disconnected-peer timeouts: OK");
    return 0;
}
