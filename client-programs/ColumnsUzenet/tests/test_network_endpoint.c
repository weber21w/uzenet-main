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
static unsigned millis,rx_head,rx_tail,tx_head,tx_tail,requests,dropped,exchange,max_burst,slim_writes,lost_writes;
static u8 rx_wire[64],tx_wire[8],drop_done;
static unsigned baud;
static u8 uart_enabled, entered_sent, mute_entry, reject_fast_baud, baud_replies, status_replies;
u16 GetVsyncCounter(void) { return (u16)(millis/17u); }
void ColumnsUartConfigure(u8 ubrr, u8 enable_rxtx) {
    baud = ubrr == COLUMNS_UART_UBRR_149148 ? 149148u
         : ubrr == COLUMNS_UART_UBRR_115200 ? 115200u : 9600u;
    uart_enabled = enable_rxtx;
}
void ColumnsUartSet115200(void) { ColumnsUartConfigure(COLUMNS_UART_UBRR_115200, 1u); }
void um_drive(u8 low) { (void)low; }
u8 um_pin(void) { return net.serial.phase!=UM_LOW_ACK; }
u8 UartUnreadCount(void) { return (u8)((rx_head-rx_tail)&63u); }
u8 IsUartRxBufferEmpty(void) { return rx_head==rx_tail; }
s16 UartReadChar(void) {
    if(rx_head==rx_tail) return -1;
    u8 v=rx_wire[rx_tail];rx_tail=(rx_tail+1u)&63u;
    /* Finish an input reply on the next VSync, after Poll sampled time. */
    if(!clock_crossed && v==UN_DELIM && net.serial.rx.count>=6u &&
       net.serial.rx.data[0]==UN_INPUT_SLIM_FRAME) {
        millis+=17u;clock_crossed=1;
    }
    return v;
}
s8 UartSendChar(u8 byte) {
    unsigned next=(tx_head+1u)&7u;if(next==tx_tail)return -1;
    tx_wire[tx_head]=byte;tx_head=next;return 0;
}
/* ESP -> console wire. Whole frames are delivered or lost, as on a noisy line:
 * the first pushed input frame carrying samples is lost once. */
void un_put(u8 byte) {
    static UnRx pushed;static u8 bytes[UN_ENCODED_MAX],used;
    assert(used<sizeof bytes);bytes[used++]=byte;
    unsigned n=un_receive(&pushed,byte);if(!n)return;
    if(pushed.data[0]==UN_INPUT_SLIM_FRAME && n>4u) {
        unsigned samples=(n-4u)/2u;if(samples>max_burst)max_burst=samples;
        if(!drop_done) { drop_done=1;dropped++;used=0;return; }
    }
    for(unsigned i=0;i<used;i++) {
        unsigned next=(rx_head+1u)&63u;assert(next!=rx_tail);
        rx_wire[rx_head]=bytes[i];rx_head=next;
    }
    used=0;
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
    for(unsigned i=0;i<11u && tx_head!=tx_tail;i++) {
        u8 byte=tx_wire[tx_tail];tx_tail=(tx_tail+1u)&7u;
        unsigned n=un_receive(&command,byte);
        if(n) {
            if(command.data[0]==UN_SET_BAUD) {
                assert(baud==9600u);
                assert(n==5u || n==6u);
                if(n==6u && reject_fast_baud) {
                    u8 err[2]={UN_SET_BAUD,4u};
                    un_send(UN_ERROR,err,2u);
                } else {
                    u8 rep[5]={command.data[1],command.data[2],command.data[3],command.data[4],n==6u?command.data[5]:6u};
                    un_send(UN_SET_BAUD_REPLY,rep,5u);
                    baud_replies++;
                }
                continue;
            }
            if(command.data[0]==UN_INPUT_SLIM_WRITE) {
                assert(n==3u || n==5u);slim_writes++;
                if(n>3u && slim_writes>20u && !lost_writes) { lost_writes++;continue; } /* lost upload */
                ue_input_slim_write(&endpoint,&client,command.data+1,(u8)(n-1u),millis);
                assert(!endpoint.input_error);
                continue;
            }
            assert(command.data[0]==UM_REQUEST && command.data[2]!=UM_BURST);requests++;
            if(command.data[2]==UM_EXCHANGE) ++exchange;
            if(command.data[2]==UM_STATUS_TEXT) {
                const char *msg="Peer disconnected";
                u8 rep[32];u8 len=(u8)strlen(msg);
                rep[0]=command.data[1];rep[1]=UM_OK;rep[2]=1u;rep[3]=0u;rep[4]=len;rep[5]=0u;
                memcpy(rep+6,msg,len);
                un_send(UM_REPLY,rep,(u8)(6u+len));
                status_replies++;
                continue;
            }
            ue_command(&endpoint,&game,&client,command.data+1,(u8)(n-1u),millis);
        }
    }
    if(net.serial.phase==UM_ENTRY && !entered_sent && !mute_entry) {
        const u8 entered[10]={'U','N',4,2,0xe5,1,0,7,6,40};
        assert(baud==9600u);un_send(0x80,entered,10);entered_sent=1;
    }
    /* Model the other ESP reaching the same load barrier. */
    if(client.services.barrier_wait) {
        client.services.barrier[1]=client.services.barrier[0];
        client.services.barrier[1].mask=2;client.services.barrier_send=0;
    }
    /* The network worker runs every tick; it alone re-requests missing input. */
    if(endpoint.running)ue_tick(&endpoint,&client,millis);
    /* The ESP pushes on its own once the console has drained the last frame. */
    if(net.serial.phase==UM_READY && rx_head==rx_tail)(void)ue_service(&endpoint,&game,&client,millis);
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
    ColumnsNetworkBegin();assert(baud==9600u && !uart_enabled);
    for(millis=0;millis<20000;millis++) {
        ColumnsNetworkPoll();uart_tick();ColumnsNetworkPoll();
        if(ColumnsNetworkPhase()==CN_ROOM && !started) {
            assert(baud==149148u && baud_replies==1u);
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
    assert(dropped==1 && lost_writes==1 && slim_writes>500 && !exchange && !net.play.failed && !peer.failed);
    assert(max_burst>1 && max_burst<=8);
    assert(clock_crossed);
    printf("Actual v4 endpoint: %u requests, %u slim uploads; baud 149148; lost upload and lost push recovered; %u/%u ticks; largest burst %u\n",requests,slim_writes,net.play.tick,peer.tick,max_burst);
    /* A dead peer fails closed and fetches UM_STATUS_TEXT v2 before CN_ERROR. */
    unsigned deadline=millis+7000;
    for(;millis<deadline && ColumnsNetworkPhase()!=CN_ERROR;millis++) {
        ColumnsNetworkPoll();uart_tick();
    }
    assert(ColumnsNetworkPhase()==CN_ERROR);
    assert(status_replies>=1u && ColumnsNetworkStatusText() && !strcmp(ColumnsNetworkStatusText(),"PEER DISCONNECTED"));
    ColumnsNetworkClose();assert(ColumnsNetworkPhase()==CN_OFF);
    /* Fallback to 5-byte 115200 bps when UN_SET_BAUD(149148, 12) returns UN_ERROR. */
    memset(&endpoint,0,sizeof(endpoint));
    rx_head=rx_tail=tx_head=tx_tail=0;entered_sent=0;reject_fast_baud=1;
    ColumnsNetworkBegin();assert(baud==9600u);
    deadline=millis+4000;
    for(;millis<deadline && ColumnsNetworkPhase()!=CN_ROOM;millis++) {
        ColumnsNetworkPoll();uart_tick();
    }
    assert(ColumnsNetworkPhase()==CN_ROOM && baud==115200u);
    ColumnsNetworkClose();assert(ColumnsNetworkPhase()==CN_OFF);
    /* Missing PA7 entry fails cleanly after cold-boot retries. */
    rx_head=rx_tail=tx_head=tx_tail=0;entered_sent=0;reject_fast_baud=0;mute_entry=1;
    ColumnsNetworkBegin();
    deadline=millis+4000;
    for(;millis<deadline && ColumnsNetworkPhase()!=CN_ERROR;millis++) {
        ColumnsNetworkPoll();uart_tick();
    }
    assert(ColumnsNetworkPhase()==CN_ERROR);
    puts("Cold-boot 9600->149148 + 115200 fallback, UM_STATUS_TEXT v2, missing-entry and dead-peer: OK");
    return 0;
}
