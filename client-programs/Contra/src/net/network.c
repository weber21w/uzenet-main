#include <uzebox.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <stddef.h>
#include <string.h>
#include "network.h"
#include "gameplay.h"
#include "un_uart_avr.h"
#include "uzenet_boot_client.h"
#include "uzenet_rom_identity.h"
#include "network_identity.h"
UZENET_ROM_IDENTITY_DEFINE(contra_identity,"CONTRA01",6);
volatile uint8_t network_phase,network_input_ready,network_step_done,network_pause_rx;
volatile uint8_t network_poll_due;
uint8_t network_seat,network_error;
static uint8_t setup[25],pads[2],check_due;
static uint32_t completed,check_frame,check_hash;
extern volatile uint8_t jungle_loading;
extern void NetworkIdle(void);
typedef char uart_offsets[(offsetof(UnUart,rx_head)==42 && offsetof(UnUart,rx_tail)==43 &&
    offsetof(UnUart,tx_head)==44 && offsetof(UnUart,tx_tail)==45 && offsetof(UnUart,rx)==46 &&
    offsetof(UnUart,tx)==78)?1:-1];
static uint16_t now(void){return GetVsyncCounter()*17;}
uint8_t GamePad(uint8_t seat){
    uint16_t p=ReadJoypad(seat);
    return ((p&BTN_RIGHT)?1:0)|((p&BTN_LEFT)?2:0)|((p&BTN_DOWN)?4:0)|((p&BTN_UP)?8:0)
        |((p&BTN_START)?16:0)|((p&BTN_SELECT)?32:0)|((p&BTN_B)?64:0)|((p&BTN_A)?128:0);
}
int16_t UzenetPlatformUartGet(void){
    uint8_t t=un_uart.rx_tail;if(t==un_uart.rx_head)return -1;
    uint8_t b=un_uart.rx[t];un_uart.rx_tail=(t+1)&31;return b;
}
void UzenetPlatformUartPut(uint8_t b){while(!um_write(b))NetworkIdle();}
void UzenetPlatformUartReopen(uint32_t baud){
    UCSR0B=0;un_uart.tx_head=un_uart.tx_tail=un_uart.rx_head=un_uart.rx_tail=0;
    uint16_t divisor=(F_CPU+baud*4)/(baud*8)-1;
    UCSR0A=(1<<U2X0);UBRR0H=divisor>>8;UBRR0L=divisor;
    UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);UCSR0B=(1<<RXEN0)|(1<<TXEN0);
}
void UzenetPlatformUartFlushRx(void){un_uart.rx_tail=un_uart.rx_head;}
void UzenetPlatformWaitFrame(void){WaitVsync(1);NetworkIdle();}
uint8_t UzenetPlatformCancelled(void){return ReadJoypad(0)&BTN_SELECT?1:0;}
static void fail(uint8_t error){network_error=error;network_phase=NET_FAILED;network_pause_rx=1;network_input_ready=0;}
void NetworkJoin(void){
    UZENET_ROM_IDENTITY_KEEP(contra_identity);
    network_phase=NET_BOOT;network_error=network_step_done=network_input_ready=network_pause_rx=0;
    UCSR0B=0;memset(&un_uart,0,sizeof un_uart);
    PORTA&=~(1<<7);DDRA&=~(1<<7);
    /* Reset only the ESP. Its saved TLS/Wi-Fi configuration remains owned by UNTool. */
    PORTD&=~(1<<3);DDRD|=1<<3;
    UzenetPlatformWaitFrame();UzenetPlatformWaitFrame();DDRD&=~(1<<3);
    UzenetBootOpenDefault();
    uint8_t error=UzenetBootWaitForLink(900);
    if(error){fail(error);return;}
    /* Enter binary PA7 session at 9600, switch live baud via UN_SET_BAUD (0x09)
     * to 115200, and keep the PA7 session open for UM_START. */
    un_uart.rx_tail=un_uart.rx_head;
    uint16_t start=GetVsyncCounter(),sent=0;
    uint8_t step=0,ok=0;
    um_start(&un_uart.serial,now(),13,2);
    while((uint16_t)(GetVsyncCounter()-start)<240u){
        if(UzenetPlatformCancelled()){fail(UZENET_BOOT_CANCELLED);return;}
        uint16_t t=now();
        um_flow(&un_uart.serial,(uint8_t)((un_uart.rx_tail-un_uart.rx_head-1u)&31u));
        um_poll(&un_uart.serial,t,7);
        if(un_uart.serial.phase==UM_FAULT)break;
        while(un_uart.rx_tail!=un_uart.rx_head){
            uint8_t n=um_uart_read();
            if(n && step==1u){
                if(n==6u && un_uart.serial.rx.data[0]==UN_SET_BAUD_REPLY){
                    um_flow(&un_uart.serial,0);
                    UzenetPlatformWaitFrame();UzenetPlatformWaitFrame();
                    UzenetPlatformUartReopen(115200UL);
                    ok=1;
                }
                step=2u;break;
            }
        }
        if(step==2u)break;
        um_flow(&un_uart.serial,(uint8_t)((un_uart.rx_tail-un_uart.rx_head-1u)&31u));
        if(step==0u && un_uart.serial.phase==UM_READY && !un_uart.serial.length){
            if(um_set_baud(&un_uart.serial,un_uart.request,115200UL)){step=1u;sent=t;}
        }else if(step==1u && un_uart.serial.pending && (uint16_t)(t-sent)>=250u){
            if(um_retry(&un_uart.serial))sent=t;
        }
        UzenetPlatformWaitFrame();
    }
    if(!ok){fail(UZENET_BOOT_BAUD_FAILED);return;}
    memset(setup,0,sizeof setup);memcpy_P(setup+3,contra_identity.room_rom_id,8);
    memcpy_P(setup+11,network_compat,4);
    /* Room zero selects public matchmaking; the ROOM reply supplies RNG seed. */
    setup[19]=1;setup[20]=2;setup[21]=UM_DEFER|0x80|1;setup[22]=UM_AUTO_DELAY|4;
    setup[2]=UM_START;un_uart.serial.tx=setup;
    completed=0;check_due=0;network_phase=NET_ENTER;
}
uint8_t NetworkTick(void){
    if(!network_input_ready || jungle_loading || (network_phase!=NET_RUN && network_phase!=NET_CHECK))return 0;
    JungleGameTickPair(pads[0],pads[1]);
    completed++;
    network_input_ready=0;network_step_done=1;
    asm volatile(".global NetworkStepDone\nNetworkStepDone:" ::: "memory");
    return 1;
}
static uint8_t request(uint8_t phase,uint8_t n){
    if(!um_request(&un_uart.serial,un_uart.request,n))return 0;
    network_phase=phase;un_uart.serial.since=now();return 1;
}
static void exchange(void){
    un_uart.request[2]=UM_EXCHANGE;un_uart.request[3]=GamePad(0);request(NET_WAIT,1);
}
static void __attribute__((noinline)) network_pump(void){
    uint16_t t=now();um_poll(&un_uart.serial,t,7);
    if(un_uart.serial.phase==UM_FAULT){fail(16);return;}
    if(un_uart.serial.phase>=UM_ENTRY && un_uart.serial.phase<=UM_READY)UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    if(un_uart.serial.phase==UM_READY){
        if(network_phase==NET_ENTER){
            if(um_request(&un_uart.serial,setup,21))network_phase=NET_CONNECT;
        }
        if(un_uart.serial.pending && (uint16_t)(t-un_uart.serial.since)>=250){
            if(um_retry(&un_uart.serial))un_uart.serial.since=t;
        }
    }
    uint8_t budget=32;
    while(budget-- && (un_uart.serial.pending || network_phase==NET_ENTER) && un_uart.rx_tail!=un_uart.rx_head){
        uint8_t n=um_uart_read();if(!n)continue;
        uint8_t *v=un_uart.serial.rx.data;
        if(v[0]!=UM_REPLY)continue;
        if(!v[2] && network_phase==NET_CHECK)continue;
        if((v[2]&(UM_OK|UM_REPAIR|UM_ERROR))!=UM_OK){fail(17);return;}
        if(network_phase==NET_CONNECT){
            if(n!=10 || (v[3]!=1 && v[3]!=2) || v[4]!=3 || v[5]!=1){fail(18);return;}
            network_seat=v[3];
            jungle_loading=1;JungleGameStart(2);jungle_game.rng=v[6]|(uint16_t)v[7]<<8;
            network_phase=NET_ROOM;
        }else if(network_phase==NET_WAIT){
            if(n!=5){fail(19);return;}
            pads[0]=v[3];pads[1]=v[4];network_phase=NET_RUN;
            asm volatile("" ::: "memory");network_input_ready=1;
            /* Submit the previous completed state's explicit frame/hash
             * while this new grant waits for its 60 Hz simulation slot. */
            if(check_due && !un_uart.serial.length){
                un_uart.request[2]=UM_CHECK;
                memcpy(un_uart.request+3,&check_frame,4);memcpy(un_uart.request+7,&check_hash,4);
                if(request(NET_CHECK,8))check_due=0;
            }
        }else if(network_phase==NET_CHECK){
            if(n!=3){fail(20);return;}network_phase=NET_RUN;
        }else{fail(21);return;}
    }
    if(!un_uart.serial.pending && !un_uart.serial.length){
        if(network_phase==NET_CHECK){if((uint16_t)(t-un_uart.serial.since)>=17)request(NET_CHECK,8);}
        else if(network_phase==NET_ROOM){if(!jungle_loading)exchange();}
        else if(network_step_done){
            network_step_done=0;
            if(!(completed&63)){
                /* Two wrapping 16-bit sums avoid a 32-bit multiplication for
                 * every state byte in the short video blanking interval. */
                uint16_t a=1,b=0;const uint8_t *p=(const uint8_t *)&jungle_game;
                for(uint16_t i=0;i<sizeof jungle_game;i++){a+=p[i];b+=a;}
                check_hash=((uint32_t)b<<16)|a;check_frame=completed-1;check_due=1;
            }
            exchange();
        }
    }
}
/* Dirty-row composition calls this frequently. A quiet UART needs no parser,
 * encoder or timer work until the next field; keep that path stack-free. */
void NetworkPoll(void){
    if(network_phase<NET_ENTER || network_phase>=NET_FAILED)return;
    if(!network_step_done && !network_poll_due && un_uart.rx_head==un_uart.rx_tail && !un_uart.serial.length)return;
    network_poll_due=0;network_pump();
}
void NetworkClose(void){
    network_input_ready=0;network_phase=NET_BOOT;network_pause_rx=0;
    /* Acknowledge protocol cancellation before disabling UART/flow. */
    uint8_t result=0;
    for(uint8_t f=0;f<210 && un_uart.serial.phase==UM_READY;f++){
        um_poll(&un_uart.serial,0,32);
        while(un_uart.rx_tail!=un_uart.rx_head)if(um_uart_read()==2)result=un_uart.serial.rx.data[1];
        if(result==2 || (result==1 && !un_uart.serial.length))break;
        if(result!=1 && !un_uart.serial.length && !(f&7))um_cancel(&un_uart.serial,un_uart.request);
        UzenetPlatformWaitFrame();
    }
    UCSR0B=0;um_abort(&un_uart.serial);network_phase=NET_OFF;network_pause_rx=1;
}
