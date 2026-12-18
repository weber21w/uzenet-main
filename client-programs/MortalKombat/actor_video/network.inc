/* GPL-3.0-or-later. Prediction/replay adapted from SFA2/fifo_display/network.c.
 * The ESP owns prediction and history; AVR snapshots and replays pure logic. */
#include "network_compat.h"
/* Foreground writes this byte. Only video service updates READY and PA7. */
volatile u8 mk_uart_pause;
enum {NET_CHECK=9,NET_RECHECK,NET_SETTLE=14,NET_SETTLED,NET_REPAIR,NET_REPLAY,NET_REPLAY_DONE,NET_REPLAY_RUN};
volatile u16 mk_net_repairs,mk_net_replayed;
typedef char network_layout[(offsetof(UnUart,serial.phase)==34 && offsetof(UnUart,serial.ready)==35 && offsetof(UnUart,serial.reserve)==37 &&
    offsetof(UnUart,rx_head)==42 && offsetof(UnUart,rx)==46 && offsetof(UnUart,tx)==78)?1:-1];
static const u8 network_config[25] PROGMEM={
    0,0,UM_START,'M','K','S','C','A','L','E','1',
    MK_NET_COMPAT_BYTES,0,0,0,0,1,2,0xc2,0,4,0};
static u8 NetworkRequest(u8 phase,u8 bytes){
    if(!um_request(&un_uart.serial,un_uart.request,bytes))return 0;
    network.phase=phase;return 1;
}
static void NetworkPoll(void){
    u16 now=ClockField()*17;
    um_poll(&un_uart.serial,now,7);
    if(un_uart.serial.phase==UM_FAULT)network.phase=UMP_FAILED;
    if(un_uart.serial.phase==UM_READY){
        if(network.phase==UMP_ENTER){um_request(&un_uart.serial,un_uart.serial.tx,21);network.phase=UMP_CONNECT;}
        else if(network.phase==NET_RECHECK)NetworkRequest(NET_CHECK,4);
        if(!un_uart.serial.pending)un_uart.serial.since=now;
        else if((u16)(now-un_uart.serial.since)>=250){um_retry(&un_uart.serial);un_uart.serial.since=now;}
    }
    if(un_uart.serial.phase>=UM_HIGH_ACK&&un_uart.serial.phase<=UM_READY)UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    u8 budget=32;
    while((network.phase==UMP_ENTER||network.phase==UMP_CONNECT||network.phase==UMP_WAIT||network.phase==NET_CHECK||network.phase==NET_SETTLE||network.phase==NET_REPLAY)&&budget--&&un_uart.rx_tail!=un_uart.rx_head){
        u8 n=um_uart_read();if(!n)continue;
        u8 *v=un_uart.serial.rx.data;if(v[0]!=UM_REPLY)continue;
        if((network.phase==UMP_WAIT||network.phase==NET_SETTLE)&&v[2]==UM_REPAIR&&n==5&&v[4]&&v[4]<=4&&(u8)(network.frame-v[3])==v[4]){
            network.resume=network.phase;network.phase=NET_REPAIR;break;
        }
        if((v[2]&(UM_OK|UM_ERROR|UM_REPAIR))!=UM_OK){
            if(!v[2]&&network.phase==NET_CHECK){network.phase=NET_RECHECK;continue;}
            network.phase=UMP_FAILED;break;
        }
        if(network.phase==UMP_CONNECT&&n==10&&(v[3]==1||v[3]==2)&&v[4]==3&&v[5]==2){network.player=v[3]-1;network.phase=UMP_ROOM;}
        else if(network.phase==UMP_WAIT&&n==7)network.phase=UMP_RUN;
        else if(network.phase==NET_REPLAY&&n==8&&v[3]==network.frame)network.phase=NET_REPLAY_RUN;
        else if(n==3&&network.phase==NET_CHECK)network.phase=UMP_RUN;
        else if(n==3&&(network.phase==NET_SETTLE||network.phase==NET_REPLAY))network.phase++;
        else network.phase=UMP_FAILED;
    }
    if(network.phase==UMP_FAILED||((network.phase==UMP_ENTER||network.phase==UMP_CONNECT)&&(ReadJoypad(0)&BTN_B))||(ReadJoypad(0)&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){
        mk_uart_pause=mk_net_failed=1;
    }
    AudioService();
}
static void NetworkClose(void){
    /* Release the receive pause while waiting for the peer's cancel reply. */
    mk_uart_pause=0;
    for(u8 frames=0;frames<30&&un_uart.serial.phase==UM_READY;frames++){
        if(!(frames&7))um_cancel(&un_uart.serial,un_uart.request);
        um_poll(&un_uart.serial,0,7);
        u8 reply=0;
        while(un_uart.rx_tail!=un_uart.rx_head){
            if(um_uart_read()==2){reply=un_uart.serial.rx.data[1];break;}
        }
        if(reply)break;
        AudioService();WaitVsync(1);
    }
    UCSR0B=0;um_abort(&un_uart.serial);
    PORTD&=~(1<<PD3);DDRD|=(1<<PD3);WaitVsync(2);DDRD&=~(1<<PD3);
    mk_net_active=mk_net_requested=mk_net_failed=mk_net_hold=mk_net_simulating=0;
}
static void NetworkStep(const u8 *pads){
    memcpy(mk_net_keys,pads,4);
    mk_net_hold=!!((mk_net_keys[0]|mk_net_keys[1])&0x8000);
    mk_net_keys[0]&=0x0fff;mk_net_keys[1]&=0x0fff;
    mk_net_sound[0]=mk_net_sound[1]=255;
    if(mk_net_active){
        GameRollbackState(network.frame,0);
        /* A UART grant or rollback may return at any raster position.
           Simulation reads resident SPI tables directly; reserve blanking
           again after the snapshot, rather than using the pre-network window. */
        AudioBusWait(1024);
        mk_net_simulating=1;Simulation();mk_net_simulating=0;
    }
    network.frame++;
}
static void NetworkTransaction(u8 phase,u8 op){
    while(un_uart.serial.length&&!mk_net_failed)NetworkPoll();
    if(mk_net_failed)return;
    un_uart.request[2]=op;
    if(!NetworkRequest(phase,0)){mk_net_failed=1;return;}
    do{NetworkPoll();}while(network.phase==phase&&!mk_net_failed);
}
static void NetworkRepair(void){
    u8 end=network.frame;
    network.frame=un_uart.serial.rx.data[3];
    if(mk_net_active)GameRollbackState(network.frame,1);
    mk_net_repairs++;
    NetworkTransaction(NET_REPLAY,UM_REPLAY_READ);
    while(network.phase==NET_REPLAY_RUN&&!mk_net_failed){
        if(network.frame==end){mk_net_failed=1;return;}
        NetworkStep(un_uart.serial.rx.data+4);mk_net_replayed++;
        NetworkTransaction(NET_REPLAY,UM_REPLAY_NEXT);
    }
    if(network.phase!=NET_REPLAY_DONE||network.frame!=end){mk_net_failed=1;return;}
    network.phase=UMP_RUN;
    /* Display caches describe what was actually drawn, never speculative logic.
       Force both destinations to be fully recomposed after a correction. */
    memset(buffer_stage,255,sizeof buffer_stage);
    __asm__ __volatile__(".global mk_network_repaired\nmk_network_repaired:" ::: "memory");
}
static void NetworkSettle(void){
    do{
        NetworkTransaction(NET_SETTLE,UM_SETTLE);
        if(network.phase==NET_REPAIR)NetworkRepair();
    }while(network.phase==UMP_RUN&&!mk_net_failed);
    if(network.phase==NET_SETTLED)network.phase=UMP_RUN;
}
static u8 NetworkExchange(u16 buttons){
    for(;;){
        while(un_uart.serial.length&&!mk_net_failed)NetworkPoll();
        if(mk_net_failed)return 0;
        un_uart.request[2]=UM_EXCHANGE;memcpy(un_uart.request+3,&buttons,2);
        if(!NetworkRequest(UMP_WAIT,2)){NetworkPoll();continue;}
        while(network.phase==UMP_WAIT&&!mk_net_failed)NetworkPoll();
        if(mk_net_failed)return 0;
        if(network.phase==NET_REPAIR){NetworkRepair();continue;}
        if(network.phase!=UMP_RUN){mk_net_failed=1;return 0;}
        NetworkStep(un_uart.serial.rx.data+3);
        __asm__ __volatile__(".global mk_network_grant\nmk_network_grant:" ::: "memory");
        return 1;
    }
}
static u8 NetworkAdvance(void){
    if(!NetworkExchange((ReadJoypad(0)&0x0fff)|(mk_sfx!=255?0x8000:0)))return 0;
    /* Commit before changing round, loading fatality scripts or restarting.
       Periodic confirmed CRCs include the whole canonical simulation state. */
    if(mk_round_state||!(network.frame&63))NetworkSettle();
    if(mk_net_failed)return 0;
    if(!(network.frame&63)){
        u32 hash=GameNetworkState(0);
        while(un_uart.serial.length&&!mk_net_failed)NetworkPoll();
        un_uart.request[2]=UM_CHECK;memcpy(un_uart.request+3,&hash,4);
        if(!NetworkRequest(NET_CHECK,4)){mk_net_failed=1;return 0;}
        while(network.phase!=UMP_RUN&&!mk_net_failed)NetworkPoll();
        __asm__ __volatile__(".global mk_network_checked\nmk_network_checked:" ::: "memory");
    }
    /* A repaired history never drives the mixer. Only the new live frame does. */
    for(u8 i=0;i<2;i++)if(mk_net_sound[i]!=255){
        if(mk_net_sound[i]&128)AudioHit(mk_net_sound[i]&127,i);
        else AudioEffect(mk_net_sound[i]);
    }
    return !mk_net_failed;
}
static u8 NetworkMatch(void){
    __asm__ __volatile__(".global mk_network_begin\nmk_network_begin:" ::: "memory");
    UCSR0B=0;mk_uart_pause=0;memset(&un_uart,0,sizeof un_uart);memset(&network,0,sizeof network);
    mk_net_repairs=mk_net_replayed=0;
    memcpy_P(row,network_config,sizeof network_config);
    UCSR0A=(1<<U2X0);UBRR0H=0;UBRR0L=30;UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);
    um_start(&un_uart.serial,(u16)(ClockField()*17),13,2);
    un_uart.serial.tx=row;network.phase=UMP_ENTER;
    while(!mk_net_failed&&(network.phase!=UMP_ROOM||un_uart.serial.length))NetworkPoll();
    if(mk_net_failed)return 0;
    /* Both consoles now select together using confirmed pad exchanges. */
    GameNetworkState(1);
    boss_random=73;mk_stage=1;mk_game_mode=1;
    __asm__ __volatile__(".global mk_network_ready\nmk_network_ready:" ::: "memory");
    return 1;
}
