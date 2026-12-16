#include <assert.h>
#include <stdio.h>
#define AG_NET_HOST_TEST
#include "../network/ArduGolfNet.c"
#include "../data/ArduGolfMatch.h"
uint8_t PORTA,DDRA,PINA,PORTD,DDRD,SREG,UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L;
volatile uint8_t uart_rx_faults;
static uint16_t clock_frame;
uint16_t GetVsyncCounter(void){return clock_frame;}
void WaitVsync(uint8_t n){clock_frame+=n;}
int8_t UartSendChar(uint8_t b){(void)b;return 0;}
int16_t UartReadChar(void){return -1;}
uint8_t UartUnreadCount(void){return 0;}
bool IsUartRxBufferEmpty(void){return true;}
void InitUartRxBuffer(void){uart_rx_faults=0;}
void InitUartTxBuffer(void){}
static UnMinimal *wire_target;
static uint8_t wire_result;
void un_put(uint8_t b){ if(wire_target) { uint8_t n=um_byte(wire_target,b); if(n)wire_result=n; } }
static void response(uint8_t op,const uint8_t *p,uint8_t n){
    net.op=op;memcpy(net.serial.rx.data,p,n);accept(n);
}
static void playable(uint8_t seat){
    ag_net_begin(0x12345678);net.serial.phase=UM_READY;net.phase=AG_NET_PLAY;net.seat=seat;
}
static void deliver(ag_match *from,ag_match *to,uint8_t kind,uint8_t seat){
    uint8_t p[AG_MATCH_SIZE];ag_match_message(from,p,kind,seat);assert(ag_match_accept(to,p,seat^1u));
}
int main(void){
    uint8_t packet[17]={1,2,2,0,4};
    const uint8_t ok[]={UM_REPLY,1,UM_OK};
    for(uint8_t seat=0;seat<2;++seat){
        playable(seat);assert(ag_net_send(packet));assert(!ag_net_send(packet));
        response(UM_CHAT_BEGIN,ok,3);assert(net.tx_stage==1);
        response(UM_CHAT_WRITE,ok,3);assert(net.tx_stage==2);
        const uint8_t pending[]={UM_REPLY,1,UM_OK,2};response(UM_CHAT_STATUS,pending,4);assert(net.tx_length);
        const uint8_t delivered[]={UM_REPLY,1,UM_OK,0};response(UM_CHAT_STATUS,delivered,4);assert(!net.tx_length);
        uint8_t first[]={UM_REPLY,1,UM_OK,1u<<(seat^1u),1u<<seat,0x47,17,0,1,2,2};
        response(UM_CHAT_READ,first,sizeof first);assert(net.reading && net.rx_offset==3);
        uint8_t last[22]={UM_REPLY,1,UM_OK,1u<<(seat^1u),1u<<seat,0x47,17,3,0,4};
        response(UM_CHAT_NEXT,last,sizeof last);assert(net.rx_offset==17 && !net.rx_ready);
        response(UM_CHAT_NEXT,ok,3);uint8_t out[17];assert(ag_net_receive(out) && !memcmp(out,packet,17));
        assert(!ag_net_receive(out));
        for(uint8_t field=3;field<8;++field){
            playable(seat);uint8_t bad[sizeof first];memcpy(bad,first,sizeof first);bad[field]^=32;
            response(UM_CHAT_READ,bad,sizeof bad);assert(ag_net_phase()==AG_NET_ERROR);
        }
    }
    playable(0);uint8_t wait[]={UM_REPLY,1,0};response(UM_CHAT_BEGIN,wait,3);assert(!net.tx_stage);
    /* UART retries preserve request bytes and tag, including escaped bytes. */
    assert(request(UM_CHAT_STATUS,0,0));
    uint8_t tag=net.serial.tag,original[4];memcpy(original,net.request,4);
    um_poll(&net.serial,now(),64);assert(!net.serial.length && net.serial.pending);
    clock_frame+=16;ag_net_poll();assert(net.serial.tag==tag && net.serial.length && !memcmp(net.request,original,4));
    /* Wrong-tag and corrupt framed responses cannot complete a request. */
    wire_target=&net.serial;wire_result=0;
    uint8_t payload[]={tag+1u,UM_OK,0};un_send(UM_REPLY,payload,3);assert(!wire_result && net.serial.pending);
    payload[0]=tag;un_send(UM_REPLY,payload,3);assert(wire_result==4 && !net.serial.pending);
    wire_target=0;
    playable(0);assert(request(UM_CHAT_STATUS,0,0));clock_frame+=300;ag_net_poll();assert(ag_net_phase()==AG_NET_ERROR && !(DDRA&_BV(PA7)));
    playable(0);uart_rx_faults=4;ag_net_poll();assert(ag_net_phase()==AG_NET_ERROR);
    playable(0);net.serial.phase=UM_FAULT;ag_net_poll();assert(ag_net_phase()==AG_NET_ERROR);
    /* Two alternating players on both short and full courses. The shooting
     * console owns settlement; spectator divergence is replaced only at ACK. */
    for(uint8_t course=0;course<3;++course){
        ag_match players[2];
        for(uint8_t i=0;i<2;++i)ag_match_init(&players[i],course,course==1?2:18);
        deliver(&players[0],&players[1],AG_MATCH_READY,0);players[0].local_ready=1;
        assert(!ag_match_can_advance(&players[0]));
        deliver(&players[1],&players[0],AG_MATCH_READY,1);players[1].local_ready=1;
        for(uint8_t i=0;i<2;++i)ag_match_next(&players[i]);
        for(uint8_t h=0;h<players[0].holes;++h){
            assert(players[0].hole==h && players[0].owner==(h&1));
            for(uint8_t turn=0;turn<4;++turn){
                uint8_t owner=players[0].owner,other=owner^1;
                ag_match *shooter=&players[owner],*watcher=&players[other];
                uint8_t p[AG_MATCH_SIZE];ag_match_message(shooter,p,AG_MATCH_SHOT,owner);
                ag_match_put16(p+7,12345);p[9]=32;
                uint8_t malformed[AG_MATCH_SIZE];memcpy(malformed,p,sizeof p);malformed[6]^=1;
                assert(!ag_match_accept(watcher,malformed,other));
                malformed[6]=owner;malformed[9]=129;assert(!ag_match_accept(watcher,malformed,other));
                p[2]=AG_MATCH_PREVIEW;
                assert(ag_match_accept(watcher,p,other) && watcher->phase==AG_TURN_AIM);
                p[2]=AG_MATCH_SHOT;
                assert(ag_match_accept(watcher,p,other));shooter->phase=AG_TURN_ROLL;
                assert(!ag_match_accept(watcher,p,other)); /* duplicate cannot replay a shot */
                ag_match_message(shooter,p,AG_MATCH_SETTLE,owner);
                ag_match_put16(p+7,0xff11);ag_match_put16(p+9,128);ag_match_put16(p+11,1234);
                p[13]=shooter->strokes[owner]+1;p[14]=turn>=2;
                assert(ag_match_accept(watcher,p,other));assert(watcher->phase==AG_TURN_APPLY);
                assert(watcher->positions[owner][0]==-239);
                shooter->strokes[owner]=p[13];if(p[14])shooter->finished|=1u<<owner;
                memcpy(shooter->positions[owner],watcher->positions[owner],6);shooter->phase=AG_TURN_WAIT_ACK;
                deliver(watcher,shooter,AG_MATCH_ACK,other);ag_match_advance_turn(watcher);
                assert(shooter->owner==watcher->owner && shooter->turn==watcher->turn);
            }
            assert(players[0].finished==3 && players[1].finished==3);
            deliver(&players[0],&players[1],AG_MATCH_READY,0);players[0].local_ready=1;
            deliver(&players[1],&players[0],AG_MATCH_READY,1);players[1].local_ready=1;
            assert(ag_match_can_advance(&players[0]) && ag_match_can_advance(&players[1]));
            for(uint8_t i=0;i<2;++i)ag_match_next(&players[i]);
        }
    }
    puts("PASS Uzenet transport: both seats, delivery ACK, chunk bounds, wrong tags, retry ownership, timeout and UART faults");
    puts("PASS alternating shots on 18/2/18 holes, canonical settlement, ACK turn handoff, rotated starters and result fences");
}
