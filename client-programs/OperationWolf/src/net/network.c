/* Uzenet custom firmware UART-v4. The ESP owns authentication and rooms.
 * Four protocol slots are grouped as two shooters, allowing lossless four-byte
 * source-coordinate input for each shooter with the standard two-byte width.
 */
#include <string.h>
#include "network.h"
#include "un_pad.h"
#include "un_cancel.h"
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
extern void WolfAudioPump(void);
#endif

UnMinimal wolf_serial;
static UnPad pad;
static uint8_t request[25];
static uint16_t since,requested;
/* 0: warm 9600 entry, 1: baud reply, 2: switch settle, 3: lockstep. */
static struct {uint8_t consumed:1,entry:2,attempt:2;} connection;
#define consumed connection.consumed
#define entry connection.entry
#define attempt connection.attempt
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
static void configure(uint16_t divisor){
    serial_enable(0);InitUartRxBuffer();InitUartTxBuffer();
    UCSR0A=_BV(U2X0);UBRR0H=divisor>>8;UBRR0L=divisor;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    DDRA|=_BV(PA6);PORTA|=_BV(PA6);
}
#else
/* Host tests supply the same bounded platform hooks. */
extern int16_t WolfTestReceive(void);
extern uint8_t WolfTestFree(void),WolfTestFaults(void);
extern void WolfTestEnable(uint8_t),WolfTestReset(uint8_t),WolfTestConfigure(uint16_t);
extern uint16_t WolfTestMillis(void);
extern void WolfTestWait(void);
#define receive WolfTestReceive
#define free_rx WolfTestFree
#define faults WolfTestFaults
#define serial_enable WolfTestEnable
#define reset_esp WolfTestReset
#define configure WolfTestConfigure
#endif

static void flow(void){
#ifdef __AVR__
    /* Both 910- and 1820-cycle timer periods have ample time left in this
     * low-byte window. Never mask a near-due sync interrupt for the shared
     * atomic free-space/READY decision. Polling retries outside this window. */
    if((TCNT1L&0xe0)!=0x20)return;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){um_flow(&wolf_serial,free_rx());}
#else
    um_flow(&wolf_serial,free_rx());
#endif
}

static void fail(uint8_t error){
    wolf_net_flow_pause=0;
    wolf_net_error=error;wolf_net_state=WNET_FAILED;
    um_session_reusable=0;
    um_abort(&wolf_serial);serial_enable(0);reset_esp(1);
}
void WolfNetStop(void){
    if(wolf_net_state!=WNET_OFF){
        uint8_t reusable;
#ifdef __AVR__
        reusable=UM_CANCEL_WAIT(&wolf_serial,free_rx(),receive(),
            (uint16_t)(GetVsyncCounter()*17u),(WolfAudioPump(),WaitVsync(1)));
#else
        reusable=UM_CANCEL_WAIT(&wolf_serial,free_rx(),receive(),WolfTestMillis(),WolfTestWait());
#endif
        if(!reusable)reset_esp(1);
    }
    wolf_net_flow_pause=0;serial_enable(0);um_abort(&wolf_serial);
    wolf_net_state=WNET_OFF;wolf_net_error=0;
}
static void setup(void){
    memset(request,0,sizeof request);
    request[2]=UM_START;
    memcpy(request+3,"OWSTAGE1",8);
    /* Gameplay has its own compatibility namespace. */
    request[11]=OW_COMPAT_0;request[12]=OW_COMPAT_1;request[13]=OW_COMPAT_2;request[14]=OW_COMPAT_3;
    request[19]=2;request[20]=4;request[21]=0xc2;
    request[22]=UM_AUTO_DELAY|4;
}
static void begin(uint16_t now){
    uint8_t reuse=um_session_reusable;
    setup();ump_begin(&wolf_serial,&pad,request,now,13,2);
    if(reuse){um_reconnect(&wolf_serial,now,13,2);wolf_serial.tx=request;}
    entry=(reuse||attempt==1)?3:0;
    wolf_net_state=WNET_CONNECT;since=requested=now;
}
void WolfNetStart(uint16_t now){
    if(wolf_net_state!=WNET_OFF)WolfNetStop();
    configure(um_session_reusable?UM_UBRR_115200:372);
    attempt=0;wolf_net_error=0;
    consumed=0;wolf_net_frame=0;wolf_net_local=0;
    begin(now);
}
static void retry_entry(uint16_t now){
    if(attempt>=2){fail(2);return;}
    attempt++;um_abort(&wolf_serial);serial_enable(0);reset_esp(1);
    wolf_net_flow_pause=0;wolf_net_state=WNET_RESET;since=now;
}
void WolfNetPoll(uint16_t now){
#ifdef __AVR__
    /* Empty established waits need READY servicing but no producer work
     * until RX arrives or the first retry becomes due. Thereafter keep
     * the full path, including its independent pending-request timeout. */
    if(wolf_net_state==WNET_PLAY&&!wolf_serial.length&&!faults()){
        if(pad.phase==UMP_RUN){wolf_serial.since=now;flow();return;}
        if(pad.phase==UMP_WAIT&&!UartUnreadCount()&&
           (uint16_t)(now-requested)<250){flow();return;}
    }
#endif

    if(wolf_net_state==WNET_OFF||wolf_net_state==WNET_FAILED)return;
    if(wolf_net_state==WNET_RESET){
        if((uint16_t)(now-since)<34)return;
        reset_esp(0);since=now;wolf_net_state=WNET_BOOT;
    }
    if(wolf_net_state==WNET_BOOT){
        if((uint16_t)(now-since)<1000)return;
        configure(attempt==1?UM_UBRR_115200:372);begin(now);
    }
    if(faults()){
        if(wolf_net_state==WNET_CONNECT&&pad.phase==UMP_ENTER)retry_entry(now);else fail(1);
        return;
    }
    if(entry==2){
        um_flow(&wolf_serial,0);
        um_poll(&wolf_serial,now,32);
        if(wolf_serial.length||(uint16_t)(now-since)<34)return;
        configure(UM_UBRR_115200);serial_enable(1);setup();wolf_serial.tx=request;entry=3;
    }
    flow();
    if(entry==3&&!(pad.phase==UMP_ENTER&&
       ((uint16_t)(now-requested)<250||wolf_serial.length)))ump_poll(&wolf_serial,&pad,now,32);
    else um_poll(&wolf_serial,now,32);
    if(wolf_serial.phase==UM_FAULT||pad.phase==UMP_FAILED){
        if(wolf_net_state==WNET_CONNECT)retry_entry(now);else fail(2);
        return;
    }
    if(wolf_serial.phase>=UM_ENTRY){wolf_net_flow_pause=1;serial_enable(1);}
    for(uint8_t budget=32;budget--;){
        if(pad.phase==UMP_ROOM||pad.phase==UMP_RUN)break;
        int16_t b=receive();if(b<0)break;
        uint8_t n=um_byte(&wolf_serial,b);
        if(wolf_serial.phase==UM_FAULT){fail(3);return;}
        if(n){
            if(entry==1){
                const uint8_t *v=wolf_serial.rx.data;
                if(n!=6||v[0]!=UN_SET_BAUD_REPLY||v[1]!=0||v[2]!=0xc2||v[3]!=1||v[4]!=0||v[5]>12){
                    retry_entry(now);return;
                }
                entry=2;since=now;um_flow(&wolf_serial,0);return;
            }
            /* TLS may still be warming when the endpoint first accepts
             * UART commands. NOT_READY needs a fresh START transaction;
             * retrying the same tag would replay the cached error forever. */
            if(pad.phase==UMP_CONNECT&&n==4&&wolf_serial.rx.data[0]==UM_REPLY&&wolf_serial.rx.data[2]==UM_ERROR&&wolf_serial.rx.data[3]==3){
                pad.phase=UMP_ENTER;requested=now;continue;
            }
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
    flow();
    if(!entry&&wolf_serial.phase==UM_READY){
        /* Borrow START's workspace only while the policy is still held in
         * ENTER. Restore it after the old-baud reply and 34 ms settle. */
        if(um_set_baud_warm(&wolf_serial,request,UM_BAUD_115200,12,UN_SET_BAUD_FLAG_LINK_START)){
            entry=1;requested=now;
        }
    }
    if(entry==1&&(uint16_t)(now-requested)>=2000){retry_entry(now);return;}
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
