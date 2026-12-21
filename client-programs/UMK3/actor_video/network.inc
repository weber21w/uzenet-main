/* GPL-3.0-or-later. Uzenet UART v4 delay lockstep for the network ROM.
 * Adapted from MortalKombat/actor_video/network.inc and SFA2's simple
 * policy (fifo_display/network.c): rollback window zero, automatic input
 * delay capped at four fields, and a compact state-sum CHECK every 64 steps.
 * The ESP handles matchmaking, routing and pacing; each grant carries both
 * seats' pads for exactly one simulation step. */
#include "un_minimal.h"
#include "un_uart_avr.h"
#include "network_compat.h"
enum {NET_OFF,NET_ENTER,NET_CONNECT,NET_WAIT,NET_ROOM,NET_RUN,NET_FAILED,NET_CHECK,NET_RECHECK};
/* Foreground writes this byte. Only video service updates READY and PA7. */
volatile u8 mk_uart_pause;
/* The rest are foreground state: no interrupt reads or writes them. */
u8 mk_net_failed,mk_net_hold;
u8 mk_net_phase;
/* Agreed steps since the match started: the shared input clock. */
u16 mk_net_step;
static u16 mk_net_keys[2];
typedef char network_layout[(offsetof(UnUart,serial.phase)==34 && offsetof(UnUart,serial.ready)==35 && offsetof(UnUart,serial.reserve)==37 &&
    offsetof(UnUart,rx_head)==42 && offsetof(UnUart,rx_tail)==43 && offsetof(UnUart,tx_head)==44 && offsetof(UnUart,tx_tail)==45 &&
    offsetof(UnUart,rx)==46 && offsetof(UnUart,tx)==78 && sizeof(UnUart)==98 && NET_FAILED==6)?1:-1];
/* Room zero is server matchmaking. One local seat of two, two bytes each,
 * deferred replies; automatic delay up to four fields; no rollback. */
static const u8 network_config[25] PROGMEM={
    0,0,UM_START,'U','M','K','3','N','E','T','1',
    MK_NET_COMPAT_BYTES,0,0,0,0,1,2,0xc2,UM_AUTO_DELAY|4,0,0};
/* The scanout and blank-time services move bytes between the UART and these
 * rings; the transport only needs the nonblocking writer and the reader. */
uint8_t um_write(uint8_t byte){
    uint8_t head=un_uart.tx_head,next=(head+1)&(UM_UART_TX_SIZE-1);
    if(next==un_uart.tx_tail)return 0;
    un_uart.tx[head]=byte;un_uart.tx_head=next;return 1;
}
static u8 NetworkRead(void){
    u8 tail=un_uart.rx_tail,b=un_uart.rx[tail];un_uart.rx_tail=(tail+1)&(UM_UART_RX_SIZE-1);
    return um_byte(&un_uart.serial,b);
}
static u8 NetworkRequest(u8 phase,u8 bytes){
    if(!um_request(&un_uart.serial,un_uart.request,bytes))return 0;
    mk_net_phase=phase;return 1;
}
static void NetworkPoll(void){
    u16 now=ClockField()*17;
    um_poll(&un_uart.serial,now,7);
    if(un_uart.serial.phase==UM_FAULT)mk_net_phase=NET_FAILED;
    if(un_uart.serial.phase==UM_READY){
        if(mk_net_phase==NET_ENTER){um_request(&un_uart.serial,un_uart.serial.tx,21);mk_net_phase=NET_CONNECT;}
        else if(mk_net_phase==NET_RECHECK)NetworkRequest(NET_CHECK,4);
        if(!un_uart.serial.pending)un_uart.serial.since=now;
        else if((u16)(now-un_uart.serial.since)>=250){um_retry(&un_uart.serial);un_uart.serial.since=now;}
    }
    if(un_uart.serial.phase>=UM_HIGH_ACK&&un_uart.serial.phase<=UM_READY)UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    /* One outstanding request owns the decoded record: ROOM and RUN keep it
       until the caller has read it and sends the next request. */
    u8 budget=32;
    while((mk_net_phase==NET_ENTER||mk_net_phase==NET_CONNECT||mk_net_phase==NET_WAIT||mk_net_phase==NET_CHECK)&&budget--&&un_uart.rx_tail!=un_uart.rx_head){
        u8 n=NetworkRead();if(!n)continue;
        u8 *v=un_uart.serial.rx.data;if(v[0]!=UM_REPLY)continue;
        if((v[2]&(UM_OK|UM_ERROR|UM_REPAIR))!=UM_OK){
            if(!v[2]&&mk_net_phase==NET_CHECK){mk_net_phase=NET_RECHECK;continue;}
            mk_net_phase=NET_FAILED;break;
        }
        if(mk_net_phase==NET_CONNECT&&n==10&&(v[3]==1||v[3]==2)&&v[4]==3&&v[5]==2)mk_net_phase=NET_ROOM; /* Seat 1 or 2: grants carry both pads. */
        else if(mk_net_phase==NET_WAIT&&n==7)mk_net_phase=NET_RUN;
        else if(mk_net_phase==NET_CHECK&&n==3)mk_net_phase=NET_RUN;
        else mk_net_phase=NET_FAILED;
    }
    /* B leaves the wait for a peer; Start+Select leaves a match. */
    if(mk_net_phase==NET_FAILED||((mk_net_phase==NET_ENTER||mk_net_phase==NET_CONNECT)&&(ReadJoypad(0)&BTN_B))||
       (ReadJoypad(0)&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT))mk_uart_pause=mk_net_failed=1;
    AudioService();
}
static void NetworkIdle(void){while(un_uart.serial.length&&!mk_net_failed)NetworkPoll();}
/* Send this console's pad and wait for the grant of one step for both seats. */
static u8 NetworkExchange(u16 buttons){
    NetworkIdle();
    for(;;){
        if(mk_net_failed)return 0;
        un_uart.request[2]=UM_EXCHANGE;memcpy(un_uart.request+3,&buttons,2);
        if(NetworkRequest(NET_WAIT,2))break;
        NetworkPoll();
    }
    while(mk_net_phase==NET_WAIT&&!mk_net_failed)NetworkPoll();
    if(mk_net_phase!=NET_RUN)mk_net_failed=1;
    if(mk_net_failed)return 0;
    memcpy(mk_net_keys,un_uart.serial.rx.data+3,4);
    /* Bit 15: that console's announcer clip is still playing. */
    mk_net_hold=(mk_net_keys[0]|mk_net_keys[1])>>15;mk_net_keys[0]&=4095;mk_net_keys[1]&=4095;
    __asm__ __volatile__(".global mk_network_grant\nmk_network_grant:" ::: "memory");
    return 1;
}
/* State compared every 64 agreed steps: positions, health, actions and the
   round/match clocks. A difference fails both consoles' CHECK. */
#define NET_STATE(v) {(void *)&(v),sizeof(v)}
static const struct {void *p;u8 n;} network_state[] PROGMEM={
    NET_STATE(mk_x),NET_STATE(position_fraction),NET_STATE(mk_damage),NET_STATE(mk_action),NET_STATE(mk_reaction),
    NET_STATE(mk_action_tick),NET_STATE(mk_stance),NET_STATE(mk_native_jump),NET_STATE(mk_native_y),NET_STATE(mk_fighter),
    NET_STATE(mk_round_state),NET_STATE(mk_round_tick),NET_STATE(mk_round_wins),NET_STATE(mk_timer),NET_STATE(mk_game_ticks),
    NET_STATE(mk_camera),NET_STATE(mk_stage),NET_STATE(mk_projectile),NET_STATE(mk_projectile_x),NET_STATE(mk_clone),
    NET_STATE(mk_stamina),NET_STATE(mk_combo_node),NET_STATE(dispatch_first)};
/* Two running 16-bit sums (Fletcher's): a changed byte changes the first,
   and where it sits the second. Both consoles run this same ROM. */
static u32 GameNetworkState(void){
    u16 a=0,b=0;
    for(u8 k=0;k<sizeof network_state/sizeof network_state[0];k++){
        const u8 *p=pgm_read_ptr(&network_state[k].p);
        for(u8 n=pgm_read_byte(&network_state[k].n);n;n--){a+=*p++;b+=a;}
    }
    return (u32)b<<16|a;
}
static void NetworkCheck(void){
    __asm__ __volatile__(".global mk_network_hash\nmk_network_hash:" ::: "memory");
    u32 hash=GameNetworkState();
    NetworkIdle();if(mk_net_failed)return;
    un_uart.request[2]=UM_CHECK;memcpy(un_uart.request+3,&hash,4);
    if(!NetworkRequest(NET_CHECK,4)){mk_net_failed=1;return;}
    while(mk_net_phase!=NET_RUN&&!mk_net_failed)NetworkPoll();
    __asm__ __volatile__(".global mk_network_checked\nmk_network_checked:" ::: "memory");
}
static void NetworkClose(void){
    /* Release the receive pause while waiting for the peer's cancel reply. */
    mk_uart_pause=0;
    for(u8 frames=0;frames<30&&un_uart.serial.phase==UM_READY;frames++){
        if(!(frames&7))um_cancel(&un_uart.serial,un_uart.request);
        um_poll(&un_uart.serial,0,7);
        u8 reply=0;
        while(un_uart.rx_tail!=un_uart.rx_head)if(NetworkRead()==2){reply=un_uart.serial.rx.data[1];break;}
        if(reply)break;
        AudioService();WaitVsync(1);
    }
    UCSR0B=0;um_abort(&un_uart.serial);
    /* GPIO0 must be released before resetting the ESP into saved AT/TCP mode. */
    PORTD&=~(1<<PD3);DDRD|=(1<<PD3);WaitVsync(2);DDRD&=~(1<<PD3);
    mk_net_phase=NET_OFF;mk_net_failed=0;
}
/* Wait for a peer. Returns 1 in a room; 0 if B was pressed or the link failed. */
static u8 NetworkMatch(void){
    __asm__ __volatile__(".global mk_network_begin\nmk_network_begin:" ::: "memory");
    UCSR0B=0;mk_uart_pause=mk_net_failed=0;memset(&un_uart,0,sizeof un_uart);
    memcpy_P(row,network_config,sizeof network_config);
    UCSR0A=(1<<U2X0);UBRR0H=0;UBRR0L=30;UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);
    um_start(&un_uart.serial,(u16)(ClockField()*17),13,2);
    un_uart.serial.tx=row;mk_net_phase=NET_ENTER;
    while(!mk_net_failed&&(mk_net_phase!=NET_ROOM||un_uart.serial.length))NetworkPoll();
    if(mk_net_failed){NetworkClose();return 0;}
    /* Both consoles start selection from the same state. */
    mk_fighter[0]=1;mk_fighter[1]=2;mk_stage=1;mk_game_ticks=0;mk_net_step=0;
    __asm__ __volatile__(".global mk_network_ready\nmk_network_ready:" ::: "memory");
    return 1;
}
