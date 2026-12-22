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
static unsigned baud=9600,entered_sent,baud_changes;
static u8 reject_cap_baud,drop_ack_count,hold_wait_polls,saw_status_text;
static u8 last_req_batch;
u16 GetVsyncCounter(void) { return (u16)(millis/17u); }
void AX_UartSet149148(void) {
    assert(tx_head==tx_tail);baud=149148;++baud_changes;
    rx_head=rx_tail=tx_head=tx_tail=0;
}
void AX_UartSet115200(void) {
    assert(tx_head==tx_tail);baud=115200;++baud_changes;
    rx_head=rx_tail=tx_head=tx_tail=0;
}
void AX_UartSet9600(void) { baud=9600;rx_head=rx_tail=tx_head=tx_tail=0; }
void AX_UartSet9600Idle(void) { baud=9600;rx_head=rx_tail=tx_head=tx_tail=0; }
void AX_UartSet57600(void) { baud=57600;rx_head=rx_tail=tx_head=tx_tail=0; }
void AX_UartFlush(void) { rx_head=rx_tail=tx_head=tx_tail=0; }
u8 AX_UartTxIdle(void) { return tx_head==tx_tail; }
void um_drive(u8 low) { (void)low; }
u8 um_pin(void) {
    if(net.serial.phase==UM_LOW_ACK && drop_ack_count) return 1u;
    return net.serial.phase!=UM_LOW_ACK;
}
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
    client.state=hold_wait_polls ? UC_WAITING : UC_READY;
    client.peer=0;client.services.active=client.services.ready=1;
    client.peers[1].known=1;client.peers[1].mask=2;
    client.services.known=3;
    client.services.length[0]=5;memcpy(client.services.names[0],"Alice",5);
    client.services.length[1]=16;memcpy(client.services.names[1],"LongOpponentName",16);
    u32 seed=0x12345678UL;memcpy(client.seed,&seed,4);return 0;
}
static void uart_tick(void) {
    /* 15 UART bytes/ms at 149,148; 11 at 115,200; 1 at 9,600. */
    unsigned rate=baud>=149148u?15u:(baud>=115200u?11u:1u);
    for(unsigned i=0;i<rate && tx_head!=tx_tail;i++) {
        u8 byte=tx_wire[tx_tail];tx_tail=(tx_tail+1u)&7u;
        unsigned n=un_receive(&command,byte);
        if(n) {
            if(command.data[0]==UN_SET_BAUD) {
                assert(n==5u || n==6u);
                u32 target=(u32)command.data[1]|((u32)command.data[2]<<8)|
                           ((u32)command.data[3]<<16)|((u32)command.data[4]<<24);
                last_req_batch=(n==6u)?command.data[5]:0u;
                if(n==6u && reject_cap_baud) {
                    u8 err[2]={UN_SET_BAUD,1u};
                    un_send(UN_ERROR,err,2);
                } else {
                    u8 batch=last_req_batch ? last_req_batch : 12u;
                    u8 rep[5]={(u8)target,(u8)(target>>8),(u8)(target>>16),(u8)(target>>24),batch};
                    un_send(UN_SET_BAUD_REPLY,rep,5);
                }
                continue;
            }
            assert(command.data[0]==UM_REQUEST);requests++;
            if(command.data[2]==UM_EXCHANGE) ++exchange;
            if(command.data[2]==UM_POLL && hold_wait_polls) {
                if(--hold_wait_polls==0u) client.state=UC_READY;
            }
            discard=(u8)(!drop_done && command.data[2]==UM_INPUT_SEND);
            if(discard) { drop_done=1;dropped++; }
            ue_command(&endpoint,&game,&client,command.data+1,(u8)(n-1u),millis);
            discard=0;
        }
    }
    if(net.serial.phase==UM_LOW_ACK && drop_ack_count &&
       (u16)(millis-net.serial.started)>=40u) {
        /* Force one UM_LOW_ACK fault so the retry loop is exercised. */
    }
    if(net.serial.phase==UM_ENTRY && !entered_sent) {
        const u8 entered[10]={'U','N',4,2,0xe5,1,0,7,6,40};
        assert(baud==9600);un_send(0x80,entered,10);entered_sent=1;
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
static void reset_sim(void) {
    memset(&endpoint,0,sizeof endpoint);
    memset(&client,0,sizeof client);
    memset(&game,0,sizeof game);
    memset(&command,0,sizeof command);
    rx_head=rx_tail=tx_head=tx_tail=0;
    entered_sent=baud_changes=0;
    baud=9600;
}
int main(void) {
    unsigned frames=0;u8 started=0;
    /* Exercise 2 UM_LOW_ACK retries, 149148 bps + max_batch=12, live UM_STATUS_TEXT v2,
     * load barrier, lost reply retry, and full gameplay. */
    reset_sim();
    drop_ack_count=2;hold_wait_polls=2;
    AX_NetworkBegin();assert(baud==9600);
    for(millis=0;millis<25000;millis++) {
        if(drop_ack_count && net.retries>=2u) drop_ack_count=0;
        AX_NetworkPoll();uart_tick();AX_NetworkPoll();
        if(AX_NetworkStatusText()) saw_status_text=1;
        if(AX_NetworkPhase()==AX_NETWORK_ROOM && !started) {
            assert(baud==149148 && last_req_batch==12u);
            assert(saw_status_text);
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
            fprintf(stderr,"failure ms=%u phase=%u op=%u err=%u baud=%u retries=%u st=%u (%s) core=%u peer=%u\n",
                millis,net.phase,net.op,net.error,baud,net.retries,saw_status_text,
                net.status_text,net.play.failed,peer.failed);
            assert(0);
        }
    }
    assert(started && frames>900 && net.play.remote_tick>500 && peer.remote_tick>500);
    assert(dropped==1 && !exchange && !net.play.failed && !peer.failed);
    assert(baud_changes==1 && baud==149148 && clock_crossed);
    printf("actual v4 endpoint: %u UART requests, 149148 bps (batch=12), UM_STATUS_TEXT v2, %u/%u ticks\n",
        requests,net.play.local_tick,peer.local_tick);
    AX_NetworkClose();assert(AX_NetworkPhase()==AX_NETWORK_OFF && baud==9600);

    /* Verify automatic 5-byte 115200 fallback when 6-byte capped UN_SET_BAUD is rejected. */
    reset_sim();
    reject_cap_baud=1;hold_wait_polls=0;
    AX_NetworkBegin();assert(baud==9600);
    for(unsigned end=millis+4000;millis<end && AX_NetworkPhase()!=AX_NETWORK_ROOM;millis++) {
        AX_NetworkPoll();uart_tick();AX_NetworkPoll();
    }
    assert(AX_NetworkPhase()==AX_NETWORK_ROOM && baud==115200 && last_req_batch==0u);
    AX_NetworkClose();assert(AX_NetworkPhase()==AX_NETWORK_OFF && baud==9600);
    puts("9600 PA7 binary boot, UM_LOW_ACK retries, 149148/115200 negotiation, UM_STATUS_TEXT v2: OK");
    return 0;
}
