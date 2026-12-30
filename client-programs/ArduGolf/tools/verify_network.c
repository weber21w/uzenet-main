#include <assert.h>
#include <stdio.h>
#define AG_NET_HOST_TEST
#include "../network/ArduGolfNet.c"
#include "../data/ArduGolfMatch.h"
uint8_t PORTA,DDRA,PINA,PORTD,DDRD,SREG,UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,UDR0;
volatile uint8_t uart_rx_faults;
static uint16_t clock_frame;
static uint8_t rx_q[128], rx_h, rx_t, auto_cancel_reply;
static void rx_reset(void){ rx_h=rx_t=0; }
static void rx_push(uint8_t b){ rx_q[rx_h++ & 127u]=b; }
static UnMinimal *wire_target;
static uint8_t wire_result;
static uint8_t wire_to_rx;
uint16_t GetVsyncCounter(void){return clock_frame;}
void WaitVsync(uint8_t n){
    clock_frame+=n;
    if(auto_cancel_reply && net.serial.pending==2 && !net.serial.length){
        auto_cancel_reply=0;
        wire_to_rx=1;
        uint8_t cancel_ok[1]={1};
        un_send(UN_CANCEL_REPLY,cancel_ok,1);
        wire_to_rx=0;
    }
}
int8_t UartSendChar(uint8_t b){(void)b;return 0;}
int16_t UartReadChar(void){
    if(rx_h==rx_t) return -1;
    return rx_q[rx_t++ & 127u];
}
uint8_t UartUnreadCount(void){return (uint8_t)(rx_h-rx_t);}
bool IsUartRxBufferEmpty(void){return rx_h==rx_t;}
void InitUartRxBuffer(void){uart_rx_faults=0;rx_reset();}
void InitUartTxBuffer(void){}
void un_put(uint8_t b){
    if(wire_to_rx){ rx_push(b); return; }
    if(wire_target) { uint8_t n=um_byte(wire_target,b); if(n)wire_result=n; }
}
static void response(uint8_t op,const uint8_t *p,uint8_t n){
    net.op=op;memcpy(net.serial.rx.data,p,n);accept(n);
}
static void playable(uint8_t seat){
    um_session_reusable=0; net_saved_ubrr=0;
    ag_net_begin(0x12345678);
    net.serial.phase=UM_READY; net.phase=AG_NET_PLAY; net.seat=seat;
    net.ubrr=AG_UBRR_149148; net.flags=AG_F_BAUD_DONE|AG_F_UART_ON;
}
static void deliver(ag_match *from,ag_match *to,uint8_t kind,uint8_t seat){
    uint8_t p[AG_MATCH_SIZE];ag_match_message(from,p,kind,seat);assert(ag_match_accept(to,p,seat^1u));
}
static void test_v4_baud_status_and_reuse(void){
    /* 1. Cold entry starts at 9600 bps with PD1 held idle-high and RX/TX off. */
    um_session_reusable=0; net_saved_ubrr=0; rx_reset();
    ag_net_begin(0xabcdef01);
    assert(UBRR0H==1 && UBRR0L==116 && UCSR0B==0);
    assert((PORTD&_BV(PD1)) && (DDRD&_BV(PD1)));
    assert(ag_net_phase()==AG_NET_ENTER && !(net.flags&AG_F_BAUD_DONE));

    /* 2. Once UM_READY, client requests UN_SET_BAUD(149148, max_batch=12). */
    net.serial.phase=UM_READY;
    ag_net_poll();
    assert(net.sub==AG_SUB_BAUD_FAST && net.serial.pending==3);
    assert(net.request[0]==UN_SET_BAUD && net.request[5]==12);
    uint32_t req_baud=(uint32_t)net.request[1]|((uint32_t)net.request[2]<<8)|
                      ((uint32_t)net.request[3]<<16)|((uint32_t)net.request[4]<<24);
    assert(req_baud==149148UL);
    /* Complete TX and receive UN_SET_BAUD_REPLY -> settle -> UBRR=23. */
    um_poll(&net.serial,now(),64);
    assert(!net.serial.length && net.serial.pending==3);
    wire_to_rx=1;
    uint8_t baud_ok[5]={(uint8_t)149148UL,(uint8_t)(149148UL>>8),(uint8_t)(149148UL>>16),0,12};
    un_send(UN_SET_BAUD_REPLY,baud_ok,5);
    wire_to_rx=0;
    ag_net_poll();
    assert(net.sub==AG_SUB_BAUD_SETTLE && net.ubrr==AG_UBRR_149148);
    assert(uart_rx_pause_level==0 && !(DDRA&_BV(PA7)));
    clock_frame+=2; ag_net_poll();
    assert(net.sub==AG_SUB_NONE && (net.flags&AG_F_BAUD_DONE));
    assert(UBRR0H==0 && UBRR0L==AG_UBRR_149148 && UCSR0B==(_BV(RXEN0)|_BV(TXEN0)));

    /* 3. UM_START sent -> UE_NOT_READY (code 3) retries + UM_STATUS_TEXT v2. */
    ag_net_poll();
    assert(ag_net_phase()==AG_NET_MATCH && net.op==UM_START && net.serial.pending==1);
    um_poll(&net.serial,now(),64);
    uint8_t not_ready[4]={UM_REPLY,net.serial.tag,UM_ERROR,3};
    net.serial.pending=0; response(UM_START,not_ready,4);
    assert(ag_net_phase()==AG_NET_MATCH && net.sub==AG_SUB_START_RETRY);
    assert(net.flags & AG_F_WANT_STATUS);
    ag_net_poll();
    assert(net.op==UM_STATUS_TEXT);
    /* Verify UM_STATUS_TEXT v2 argument order: [cols, rows, flags, offset]. */
    assert(net.request[3]==AG_STATUS_COLS && net.request[4]==AG_STATUS_ROWS);
    assert(net.request[5]==(UM_TXT_WAIT_OPPONENT|UM_TXT_PREFER_NAME|UM_TXT_SHOW_CODE));
    assert(net.request[6]==0);
    /* Multi-chunk status response with lowercase -> uppercase normalization. */
    const char *part1="Waiting for\n";
    const char *part2="opponent";
    uint8_t st1[7+12]={UM_REPLY,net.serial.tag,UM_OK,1,1,20,0};
    memcpy(st1+7,part1,12);
    net.serial.pending=net.serial.length=0;
    response(UM_STATUS_TEXT,st1,sizeof st1);
    assert(net.st_off==12 && (net.flags&AG_F_WANT_STATUS));
    ag_net_poll();
    assert(net.op==UM_STATUS_TEXT && net.request[6]==12);
    uint8_t st2[7+8]={UM_REPLY,net.serial.tag,UM_OK,1,1,20,12};
    memcpy(st2+7,part2,8);
    net.serial.pending=net.serial.length=0;
    response(UM_STATUS_TEXT,st2,sizeof st2);
    assert(!(net.flags&AG_F_WANT_STATUS) && ag_net_status_text()!=0);
    assert(strcmp(ag_net_status_text(),"WAITING FOR\nOPPONENT")==0);

    /* 4. After 350ms backoff, UM_START is retried automatically. */
    clock_frame+=25; ag_net_poll();
    assert(net.sub==AG_SUB_NONE && net.op==UM_START);

    /* 5. Warm session reuse via UM_CANCEL preserves negotiated UBRR=23. */
    net.serial.pending=net.serial.length=0;
    auto_cancel_reply=1;
    ag_net_close();
    assert(!auto_cancel_reply);
    assert(ag_net_phase()==AG_NET_OFF && um_session_reusable==1 && net_saved_ubrr==AG_UBRR_149148);
    ag_net_begin(0xabcdef01);
    assert(UBRR0H==0 && UBRR0L==AG_UBRR_149148 && (net.flags&AG_F_BAUD_DONE));
    assert(net.serial.phase==UM_READY);
    ag_net_poll();
    assert(ag_net_phase()==AG_NET_MATCH && net.op==UM_START);

    /* 6. UN_SET_BAUD(149148, 12) UN_ERROR falls back to 5-byte 115200 bps. */
    um_session_reusable=0; net_saved_ubrr=0; rx_reset();
    ag_net_begin(0xabcdef01);
    net.serial.phase=UM_READY;
    ag_net_poll();
    assert(net.sub==AG_SUB_BAUD_FAST);
    um_poll(&net.serial,now(),64);
    wire_to_rx=1;
    uint8_t baud_err[2]={UN_SET_BAUD,1};
    un_send(UN_ERROR,baud_err,2);
    wire_to_rx=0;
    ag_net_poll();
    assert(net.sub==AG_SUB_BAUD_FALL && net.serial.pending==3);
    uint32_t fb_baud=(uint32_t)net.request[1]|((uint32_t)net.request[2]<<8)|
                     ((uint32_t)net.request[3]<<16)|((uint32_t)net.request[4]<<24);
    assert(fb_baud==115200UL && net.serial.length==6);
    um_poll(&net.serial,now(),64);
    wire_to_rx=1;
    uint8_t baud115[5]={(uint8_t)115200UL,(uint8_t)(115200UL>>8),(uint8_t)(115200UL>>16),0,12};
    un_send(UN_SET_BAUD_REPLY,baud115,5);
    wire_to_rx=0;
    ag_net_poll();
    assert(net.sub==AG_SUB_BAUD_SETTLE && net.ubrr==AG_UBRR_115200);
    clock_frame+=2; ag_net_poll();
    assert(UBRR0H==0 && UBRR0L==AG_UBRR_115200 && (net.flags&AG_F_BAUD_DONE));

    /* 7. UN_SET_BAUD(149148) timeout (>=750ms) also falls back to 115200 bps. */
    um_session_reusable=0; net_saved_ubrr=0; rx_reset();
    ag_net_begin(0xabcdef01);
    net.serial.phase=UM_READY;
    ag_net_poll();
    assert(net.sub==AG_SUB_BAUD_FAST);
    um_poll(&net.serial,now(),64);
    clock_frame+=46; ag_net_poll();
    assert(net.sub==AG_SUB_BAUD_FALL);

    /* 8. Gameplay UM_ERROR fetches UM_STATUS_TEXT ("PEER LEFT") before AG_NET_ERROR. */
    playable(0);
    uint8_t ended[4]={UM_REPLY,1,UM_ERROR,9};
    response(UM_CHAT_STATUS,ended,4);
    assert(net.sub==AG_SUB_FAIL_STATUS && ag_net_error()==9);
    ag_net_poll();
    assert(net.op==UM_STATUS_TEXT);
    const char *left="PEER LEFT";
    uint8_t st_left[7+9]={UM_REPLY,net.serial.tag,UM_OK,6,4,9,0};
    memcpy(st_left+7,left,9);
    net.serial.pending=net.serial.length=0;
    response(UM_STATUS_TEXT,st_left,sizeof st_left);
    assert(ag_net_phase()==AG_NET_ERROR && ag_net_error()==9);
    assert(ag_net_status_text()!=0 && strcmp(ag_net_status_text(),"PEER LEFT")==0);
    um_session_reusable=0; net_saved_ubrr=0; rx_reset();
}
/* Every cold entry attempt uses 9600, whatever made the last one fail. */
static void test_entry_only_9600(void){
    for(uint8_t cause=0;cause<3;++cause){
        um_session_reusable=0; net_saved_ubrr=0; rx_reset(); uart_rx_faults=0;
        ag_net_begin(0xabcdef01);
        for(uint8_t tries=0;tries<=5;++tries){
            assert(ag_net_phase()==AG_NET_ENTER && net.entry_tries==tries);
            assert(net.ubrr==AG_UBRR_9600 && UBRR0H==1 && UBRR0L==116 && UCSR0B==0);
            net.serial.phase=UM_LOW_ACK; net.serial.since=now(); ag_net_poll();
            assert(UBRR0H==1 && UBRR0L==116);
            if(cause==0) uart_rx_faults=1;
            else { net.last_sphase=cause==1?UM_ENTRY:UM_LOW_ACK; net.serial.phase=UM_FAULT; }
            ag_net_poll();
        }
        assert(ag_net_phase()==AG_NET_ERROR && ag_net_error()==21);
        uart_rx_faults=0;
    }
    um_session_reusable=0; net_saved_ubrr=0; rx_reset();
}
int main(void){
    test_v4_baud_status_and_reuse();
    test_entry_only_9600();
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
    puts("PASS Uzenet v4: 9600-only entry and retries, 9600->149148 baud with 115200 step-down, PD1 guard, UM_STATUS_TEXT v2, UE_NOT_READY retry, warm UM_CANCEL reuse");
    puts("PASS Uzenet transport: both seats, delivery ACK, chunk bounds, wrong tags, retry ownership, timeout and UART faults");
    puts("PASS alternating shots on 18/2/18 holes, canonical settlement, ACK turn handoff, rotated starters and result fences");
}
