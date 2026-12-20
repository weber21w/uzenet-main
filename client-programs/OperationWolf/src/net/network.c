/* Uzenet custom firmware UART-v4. The ESP owns authentication and rooms.
 * Four protocol slots are grouped as two shooters, allowing lossless four-byte
 * source-coordinate input for each shooter with the standard two-byte width.
 */
#include <string.h>
#include "network.h"
#include "un_pad.h"
#ifdef __AVR__
#include "game_compat.h"
#else
#define OW_COMPAT_0 1
#define OW_COMPAT_1 0
#define OW_COMPAT_2 0
#define OW_COMPAT_3 0
#endif
#ifdef __AVR__
#include <uzebox.h>
#include <util/atomic.h>
#endif

UnMinimal wolf_serial;
static UnPad pad;
static uint8_t request[25],consumed;
static uint16_t since,requested;
volatile uint8_t wolf_net_state;
volatile uint8_t wolf_net_error,wolf_net_local;
volatile uint8_t wolf_net_flow_pause;
uint16_t wolf_net_frame;

#ifdef __AVR__
uint8_t um_write(uint8_t b){return UartSendChar(b)==0;}
void um_drive(uint8_t low){
    /* Never actively drive a high level into the ESP's 3.3 V GPIO. */
    PORTA&=(uint8_t)~_BV(PA7);
    if(low)DDRA|=_BV(PA7);else DDRA&=(uint8_t)~_BV(PA7);
}
uint8_t um_pin(void){return (PINA&_BV(PA7))!=0;}
static int16_t receive(void){return UartReadChar();}
static uint8_t free_rx(void){return UART_RX_BUFFER_SIZE-1-UartUnreadCount();}
static uint8_t faults(void){extern volatile uint8_t uart_rx_faults;return uart_rx_faults;}
static void serial_enable(uint8_t enabled){UCSR0B=enabled?(_BV(RXEN0)|_BV(TXEN0)):0;}
static void reset_esp(uint8_t held){
    um_drive(0);PORTD&=(uint8_t)~_BV(PD3);
    if(held)DDRD|=_BV(PD3);else DDRD&=(uint8_t)~_BV(PD3);
}
static void configure(void){
    serial_enable(0);InitUartRxBuffer();InitUartTxBuffer();
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    DDRA|=_BV(PA6);PORTA|=_BV(PA6);
}
#else
/* Host tests supply the same bounded platform hooks. */
extern int16_t WolfTestReceive(void);
extern uint8_t WolfTestFree(void),WolfTestFaults(void);
extern void WolfTestEnable(uint8_t),WolfTestReset(uint8_t),WolfTestConfigure(void);
#define receive WolfTestReceive
#define free_rx WolfTestFree
#define faults WolfTestFaults
#define serial_enable WolfTestEnable
#define reset_esp WolfTestReset
#define configure WolfTestConfigure
#endif

static void fail(uint8_t error){
    wolf_net_flow_pause=0;
    wolf_net_error=error;wolf_net_state=WNET_FAILED;
    um_abort(&wolf_serial);serial_enable(0);reset_esp(1);
}
void WolfNetStop(void){
    wolf_net_flow_pause=0;
    /* Hard reset cancels any borrowed request and stale room grant. */
    serial_enable(0);um_abort(&wolf_serial);reset_esp(1);
    wolf_net_state=WNET_OFF;wolf_net_error=0;
}
void WolfNetStart(uint16_t now){
    WolfNetStop();configure();memset(request,0,sizeof request);
    memcpy(request+3,"OWSTAGE1",8);
    /* Gameplay has its own compatibility namespace. */
    request[11]=OW_COMPAT_0;request[12]=OW_COMPAT_1;request[13]=OW_COMPAT_2;request[14]=OW_COMPAT_3;
    request[19]=2;request[20]=4;request[21]=0xc2;
    request[22]=UM_AUTO_DELAY|4;
    consumed=0;wolf_net_frame=0;wolf_net_local=0;
    wolf_net_state=WNET_RESET;since=now;
}
void WolfNetPoll(uint16_t now){
    if(wolf_net_state==WNET_OFF||wolf_net_state==WNET_FAILED)return;
    if(wolf_net_state==WNET_RESET){
        if((uint16_t)(now-since)<34)return;
        reset_esp(0);since=now;wolf_net_state=WNET_BOOT;
    }
    if(wolf_net_state==WNET_BOOT){
        if((uint16_t)(now-since)<1000)return;
        ump_begin(&wolf_serial,&pad,request,now,13,2);
        wolf_net_state=WNET_CONNECT;since=requested=now;
    }
    if(faults()){fail(1);return;}
    um_flow(&wolf_serial,free_rx());
    ump_poll(&wolf_serial,&pad,now,32);
    if(wolf_serial.phase==UM_FAULT||pad.phase==UMP_FAILED){fail(2);return;}
    if(wolf_serial.phase>=UM_ENTRY){wolf_net_flow_pause=1;serial_enable(1);}
    for(uint8_t budget=32;budget--;){
        if(pad.phase==UMP_ROOM||pad.phase==UMP_RUN)break;
        int16_t b=receive();if(b<0)break;
        uint8_t n=um_byte(&wolf_serial,b);
        if(wolf_serial.phase==UM_FAULT){fail(3);return;}
        if(n){
            uint8_t previous=pad.phase;
            ump_accept(&wolf_serial,&pad,n);
            if(pad.phase==UMP_FAILED){fail(4);return;}
            if(previous==UMP_CONNECT&&pad.phase==UMP_ROOM){
                const uint8_t *v=wolf_serial.rx.data;
                if(v[4]!=15||v[5]!=2||(v[3]!=3&&v[3]!=12)){fail(5);return;}
                wolf_net_local=v[3]==3?0:1;wolf_net_state=WNET_ROOM;
            }
        }
    }
    um_flow(&wolf_serial,free_rx());
    if(wolf_net_state==WNET_CONNECT){
        if((uint16_t)(now-since)>=30000)fail(6);
    }else if(wolf_serial.pending&&(uint16_t)(now-requested)>=5000)fail(7);
}
uint8_t WolfNetStep(const WolfInput *local,WolfInput pair[2],uint16_t now){
    WolfNetPoll(now);
    if(wolf_net_state!=WNET_ROOM&&wolf_net_state!=WNET_PLAY)return 0;
    if(pad.phase==UMP_ROOM||(pad.phase==UMP_RUN&&consumed)){
        if(ump_exchange(&wolf_serial,&pad,request,(const uint8_t*)local)){
            consumed=0;requested=now;wolf_net_state=WNET_PLAY;
            um_poll(&wolf_serial,now,32);
        }
        return 0;
    }
    if(pad.phase!=UMP_RUN||wolf_serial.length)return 0;
    WolfInput accepted[2];
    for(uint8_t i=0;i<2;i++){
        WolfInput value;memcpy(&value,wolf_serial.rx.data+3+i*4,4);
        /* Uzenet primes its delay queue with neutral zero input. Both peers
         * resolve those bootstrap frames to the same initial reticles. */
        if(!value.x&&!value.y&&!value.buttons&&!value.reserved)
            value=(WolfInput){i?160:120,72,0,0};
        if(value.x<8||value.x>240||value.y>128||
           (value.buttons&0x80)||value.reserved>6){fail(8);return 0;}
        accepted[i]=value;
    }
    memcpy(pair,accepted,sizeof accepted);
    consumed=1;wolf_net_frame++;
    return 1;
}
