/* Actual controlled UART client + actual v4 ESP endpoint. Peer radio delivery
 * and PA7 entry are modeled; no socket, account or hardware is touched. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_endpoint.h"
#include "../amoebax_network.c"
static UnEndpoint endpoint;
static UrClient client;
static UrGame game;
static UnRx command;
static AX_Netplay peer;
static AX_Match local_match,peer_match;
static u8 clock_crossed;
static unsigned millis,rx_head,rx_tail,tx_head,tx_tail,requests,dropped,exchange;
static u8 rx_wire[64],tx_wire[8],discard,drop_done;
static unsigned baud=9600,at_step,entered_sent,baud_changes;
static char at_line[40];
static unsigned at_used;
static unsigned mute_at;
u16 GetVsyncCounter(void) { return (u16)(millis/17u); }
void AX_UartSet57600(void) {
    assert(at_step==3 && tx_head==tx_tail);baud=57600;++baud_changes;
    rx_head=rx_tail=tx_head=tx_tail=0;
}
void AX_UartSet9600(void) { baud=9600; }
void AX_UartFlush(void) { rx_head=rx_tail=tx_head=tx_tail=0; }
u8 AX_UartTxIdle(void) { return tx_head==tx_tail; }
void um_drive(u8 low) { (void)low; }
u8 um_pin(void) { return net.serial.phase!=UM_LOW_ACK; }
u8 UartUnreadCount(void) { return (u8)((rx_head-rx_tail)&63u); }
u8 IsUartRxBufferEmpty(void) { return rx_head==rx_tail; }
s16 UartReadChar(void) {
    if(rx_head==rx_tail) return -1;
    u8 v=rx_wire[rx_tail];rx_tail=(rx_tail+1u)&63u;
    /* Finish an input reply on the next VSync, after Poll sampled time. */
    if(!clock_crossed && v==UN_DELIM && net.serial.rx.count==12u &&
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
    (void)time;assert(!memcmp(config,"AMOENET1",8));assert(config[18]==4);
    stream_init(4);
    client.state=UC_READY;client.peer=0;client.services.active=client.services.ready=1;
    client.peers[1].known=1;client.peers[1].mask=2;
    client.services.known=3;
    client.services.length[0]=5;memcpy(client.services.names[0],"Alice",5);
    client.services.length[1]=16;memcpy(client.services.names[1],"LongOpponentName",16);
    u32 seed=0x12345678UL;memcpy(client.seed,&seed,4);return 0;
}
static void uart_tick(void) {
    /* Six UART bytes/ms at 57,600; seven-byte AVR TX ring is real. */
    for(unsigned i=0;i<(baud==9600?1u:6u) && tx_head!=tx_tail;i++) {
        u8 byte=tx_wire[tx_tail];tx_tail=(tx_tail+1u)&7u;
        if(at_step<5) {
            static const char *const expected[]={"+++","AT\r\n","AT+UART_CUR=57600,8,1,0,0\r\n","AT\r\n","AT+CIPSEND\r\n"};
            assert(baud==(at_step<3?9600u:57600u));
            assert(at_used<sizeof(at_line)-1);at_line[at_used++]=(char)byte;
            if(at_used==strlen(expected[at_step])) {
                assert(!memcmp(at_line,expected[at_step],at_used));
                const char *reply=at_step==4?"\r\nOK\r\n>":"\r\nOK\r\n";
                if((at_step==1 || at_step==3 || at_step==4) && mute_at!=at_step)
                    while(*reply) un_put((u8)*reply++);
                ++at_step;at_used=0;
            }
            continue;
        }
        unsigned n=un_receive(&command,byte);
        if(n) {
            assert(command.data[0]==UM_REQUEST);requests++;
            if(command.data[2]==UM_EXCHANGE) ++exchange;
            discard=(u8)(!drop_done && command.data[2]==UM_INPUT_SEND);
            if(discard) { drop_done=1;dropped++; }
            ue_command(&endpoint,&game,&client,command.data+1,(u8)(n-1u),millis);
            discard=0;
        }
    }
    if(net.serial.phase==UM_ENTRY && !entered_sent) {
        const u8 entered[10]={'U','N',4,2,0xe5,1,0,7,6,40};
        assert(at_step==5 && baud==57600);un_send(0x80,entered,10);entered_sent=1;
    }
    /* Model the other ESP reaching the same load barrier. */
    if(client.services.barrier_wait) {
        client.services.barrier[1]=client.services.barrier[0];
        client.services.barrier[1].mask=2;client.services.barrier_send=0;
    }
}
static void radio_tick(void) {
    AX_NetplayFlush(&peer,&peer_match);
    if(peer.tx_length && stream_submit(peer.tx))AX_NetplaySent(&peer);
    stream_tick();
    u8 packet[AX_NET_PACKET];
    if(!peer.rx_count && stream_read(packet))assert(AX_NetplayReceive(&peer,packet,sizeof packet));
}
int main(void) {
    unsigned frames=0;u8 started=0;
    AX_NetworkBegin();assert(baud==9600);
    for(millis=0;millis<20000;millis++) {
        AX_NetworkPoll();uart_tick();AX_NetworkPoll();
        if(AX_NetworkPhase()==AX_NETWORK_ROOM && !started) {
            assert(AX_NetworkSeed()==0x12345678UL);
            assert(!strcmp(AX_NetworkName(0),"Alice"));
            assert(!strcmp(AX_NetworkName(1),"LongOpponent"));
            AX_MatchInit(&local_match,AX_NetworkSeed(),AX_MODE_NETWORK,3);peer_match=local_match;
            AX_NetplayInit(&peer,1,1);AX_NetworkLoaded();started=1;
        }
        if(AX_NetworkPhase()==AX_NETWORK_PLAY && millis%17u==0) {
            AX_NetworkStep(&local_match,frames%90u<45u?BTN_LEFT:BTN_RIGHT);
            AX_NetplayRemote(&peer,&peer_match);AX_NetplayRemote(&peer,&peer_match);
            AX_NetplayLocal(&peer,&peer_match,frames%100u<50u?BTN_RIGHT:BTN_LEFT);
            AX_NetplayFlush(&peer,&peer_match);frames++;
        }
        if(started) radio_tick();
        if(AX_NetworkPhase()==AX_NETWORK_ERROR || peer.failed) {
            fprintf(stderr,"failure ms=%u phase=%u op=%u core=%u peer=%u ticks=%u/%u remote=%u/%u\n",
                millis,net.phase,net.op,net.play.failed,peer.failed,net.play.local_tick,peer.local_tick,
                net.play.remote_tick,peer.remote_tick);
            assert(0);
        }
    }
    assert(started && frames>900 && net.play.remote_tick>500 && peer.remote_tick>500);
    assert(dropped==1 && !exchange && !net.play.failed && !peer.failed);
    assert(baud_changes==1 && at_step==5);
    assert(clock_crossed);
    printf("actual v4 endpoint: %u UART requests, lost reply retry, load barrier, %u/%u ticks; no EXCHANGE/rollback\n",
        requests,net.play.local_tick,peer.local_tick);
    AX_NetworkClose();assert(AX_NetworkPhase()==AX_NETWORK_OFF);
    assert(baud==9600);
    /* Missing old-baud or new-baud confirmation must never enter binary mode. */
    for(unsigned missing=1;missing<=3;missing+=2) {
        at_step=at_used=entered_sent=baud_changes=0;mute_at=missing;
        rx_head=rx_tail=tx_head=tx_tail=0;AX_NetworkBegin();
        unsigned deadline=millis+8000;
        for(;millis<deadline && AX_NetworkPhase()!=AX_NETWORK_ERROR;millis++) {
            AX_NetworkPoll();uart_tick();
        }
        assert(AX_NetworkPhase()==AX_NETWORK_ERROR && !entered_sent);
        assert(baud_changes==(missing==3?1u:0u));AX_NetworkClose();
    }
    puts("9600 boot, temporary 57600 switch, AT verification, reset, and timeout failures: OK");
    return 0;
}
