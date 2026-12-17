/* Four-console fixed-seat lockstep using the shared Uzenet UART v4 protocol. */
#include "SoccerNet.h"
#include "SoccerNetCompat.h"
#include "NetworkWorkspace.h"
#include "vendor/uzenet/un_minimal.h"
#include "vendor/uzenet/un_cancel.h"
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include "vendor/uzenet/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(soccer_net_identity,"ARDUBAS1",SOCCER_ROM_BUILD);
#endif

#ifdef __AVR__
#define NET_MARK(s) asm volatile(s)
#else
#define NET_MARK(s) ((void)0)
#endif
#ifndef SOCCER_UART_BAUD
#define SOCCER_UART_BAUD 57600
#endif
#if SOCCER_UART_BAUD != 57600 && SOCCER_UART_BAUD != 115200
#error Supported Uzenet baud rates are 57600 and 115200
#endif
#define SOCCER_UART_TAIL (SOCCER_UART_BAUD == 115200 ? 13 : 7)
#define SOCCER_UART_DIVIDER (28636360UL/(8UL*SOCCER_UART_BAUD)-1)
#if SOCCER_UART_BAUD == 115200
#define SOCCER_UART_AT "AT+UART_CUR=115200,8,1,0,0\r\n"
#else
#define SOCCER_UART_AT "AT+UART_CUR=57600,8,1,0,0\r\n"
#endif
/* Kernel hooks also supplied by the host test's simulated UART/video clock. */
extern uint16_t GetVsyncCounter(void);
extern void WaitVsync(int count);
extern void InitUartRxBuffer(void);
extern void InitUartTxBuffer(void);
extern uint8_t UartUnreadCount(void);
extern int8_t UartSendChar(uint8_t byte);
extern int16_t UartReadChar(void);
#ifndef UART_RX_BUFFER_SIZE
#define UART_RX_BUFFER_SIZE 64
#endif

typedef struct __attribute__((__may_alias__)) {
    UnMinimal serial;
    uint8_t request[25];
    uint32_t produced,accepted,consumed,remote_until;
    uint16_t local_input[4];
    uint8_t remote_input[4][6];
    uint16_t sent_at,waiting_since,capture_field,upload_at;
    uint8_t stream,dirty;
    uint8_t status,local,mask,op,error;
    uint8_t boot_phase,boot_tried,boot_position,boot_matched,boot_ready;
    uint16_t boot_since,boot_sent;
} SoccerPeer;
typedef char soccer_peer_fits_workspace[sizeof(SoccerPeer)<=NETWORK_WORKSPACE_SIZE?1:-1];
#define net (*(SoccerPeer *)(void *)Network_workspace.bytes)

static uint16_t fields(void){
    /* A 16-bit AVR read can straddle VSYNC. Re-read instead of masking
     * interrupts: Mode 22's sync pulse compensation has a narrow jitter budget. */
    uint16_t fields,check=GetVsyncCounter();
    do {fields=check;check=GetVsyncCounter();} while(fields!=check);
    return fields;
}
static uint16_t now(void){return (uint16_t)(fields()*17u);}
static uint8_t free_bytes(void){return UART_RX_BUFFER_SIZE-1u-UartUnreadCount();}
uint8_t um_write(uint8_t byte){return UartSendChar(byte)==0;}

static void uart_stop(void){
#ifdef __AVR__
    uint8_t saved=SREG;cli();UCSR0B=0;
    InitUartRxBuffer();InitUartTxBuffer();
    while(UCSR0A&_BV(RXC0))(void)UDR0;
    SREG=saved;
#else
    InitUartRxBuffer();InitUartTxBuffer();
#endif
}
static void fail(uint8_t reason){
    net.error=reason;
    NET_MARK(".global SoccerNetFault\nSoccerNetFault:");
    net.status=SOCCER_NET_ERROR;um_abort(&net.serial);
}
static bool request(uint8_t op,uint8_t count){
    if(net.serial.pending || net.serial.length)return false;
    net.request[2]=op;
    if(!um_request(&net.serial,net.request,count))return false;
    net.op=op;net.sent_at=net.serial.started=now();
    um_poll(&net.serial,net.sent_at,16);
    return true;
}

void SoccerNet_Start(void){
#ifdef __AVR__
    /* Direct LINK GAME holds PD3 low. Its reset invalidates an earlier
     * acknowledged online cancel even though the local reuse flag survived. */
    if((DDRD&_BV(PD3)) && !(PORTD&_BV(PD3)))um_session_reusable=0;
#endif
    uart_stop();memset(&net,0,sizeof net);
#ifdef __AVR__
    UZENET_ROM_IDENTITY_KEEP(soccer_net_identity);
    /* Match RCF1: 57600 8N1, installed ESP released from reset. PA7/GPIO0
     * handshaking is handled by the open-drain minimal AVR transport. */
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=SOCCER_UART_DIVIDER;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    PORTD|=_BV(PD3);DDRD&=(uint8_t)~_BV(PD3);
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
    net.status=SOCCER_NET_CONNECTING;
    um_reconnect(&net.serial,now(),SOCCER_UART_TAIL,2);
    memcpy(net.request+3,"ARDUBAS1",8);
    uint32_t compat=SOCCER_NET_COMPAT;memcpy(net.request+11,&compat,4);
    memcpy(net.request+15,"FOUR",4);net.request[19]=1;net.request[20]=4;
    /* Four required humans, two bytes per seat, confirmed input only. */
    net.request[21]=2u|UM_DEFER;
    /* Streaming owns explicit frame numbers and a two-tick local capture
     * horizon. The endpoint must have neither EXCHANGE delay nor prediction. */
    net.request[22]=net.request[23]=0;
}

void SoccerNet_Stop(void){
    if(net.status==SOCCER_NET_OFF)return;
    uint8_t reused=UM_CANCEL_WAIT(&net.serial,free_bytes(),UartReadChar(),now(),WaitVsync(1));
    uart_stop();
#ifdef __AVR__
    if(!reused){
        /* Failed cancellation needs a real module reset before a fresh join. */
        PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);
        PORTD|=_BV(PD3);DDRD&=(uint8_t)~_BV(PD3);
    }
#else
    (void)reused;
#endif
    net.status=SOCCER_NET_OFF;
}

/* A provisioned module may boot at its saved 9600 baud. First try the
 * already-running UART-v4 session (also used by emulators), then perform the
 * COTD temporary-baud bootstrap once. Never rewrite saved Wi-Fi/TLS settings. */
#ifdef __AVR__
enum { BOOT_NONE, BOOT_RESET, BOOT_WAIT, BOOT_ESCAPE, BOOT_ESCAPE_DRAIN,
    BOOT_ESCAPE_WAIT, BOOT_AT, BOOT_AT_OK, BOOT_BAUD, BOOT_BAUD_DRAIN,
    BOOT_FAST_AT, BOOT_FAST_OK, BOOT_RESUME, BOOT_PROMPT };
extern bool IsUartTxBufferEmpty(void);
static void boot_uart(uint16_t divider){
    uart_stop();UCSR0A=_BV(U2X0)|_BV(TXC0);
    UBRR0H=divider>>8;UBRR0L=divider;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
static bool boot_idle(void){return IsUartTxBufferEmpty() && (UCSR0A&_BV(TXC0));}
static void boot_state(uint8_t state){
    net.boot_phase=state;net.boot_since=now();
    net.boot_position=net.boot_matched=net.boot_ready=0;
}
static void boot_begin(void){
    net.boot_tried=1;
    DDRA&=(uint8_t)~_BV(PA7);PORTA&=(uint8_t)~_BV(PA7);
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
    PORTA&=(uint8_t)~_BV(PA6);DDRA|=_BV(PA6);
    boot_uart(372);boot_state(BOOT_RESET);
}
static void bootstrap(uint16_t time){
    const char* text=0;uint16_t age=time-net.boot_since;
    if(age>5000u){fail(SOCCER_NET_ERR_MODULE);return;}
    for(uint8_t budget=32;budget-- && UartUnreadCount();){
        int16_t b=UartReadChar();if(b<0)break;
        if(net.boot_phase==BOOT_PROMPT && b=='>')net.boot_ready=1;
        if(net.boot_phase==BOOT_AT_OK || net.boot_phase==BOOT_FAST_OK){
            uint8_t expected=pgm_read_byte(PSTR("\r\nOK\r\n")+net.boot_matched);
            net.boot_matched=b==expected?net.boot_matched+1:(b=='\r'?1:0);
            if(net.boot_matched==6){net.boot_ready=1;net.boot_matched=0;}
        }
    }
    switch(net.boot_phase){
    case BOOT_RESET:
        if(age<34)return;
        PORTA|=_BV(PA6);DDRD&=(uint8_t)~_BV(PD3);boot_state(BOOT_WAIT);return;
    case BOOT_WAIT:if(age>=2000)boot_state(BOOT_ESCAPE);return;
    case BOOT_ESCAPE:text=PSTR("+++");break;
    case BOOT_ESCAPE_DRAIN:if(boot_idle())boot_state(BOOT_ESCAPE_WAIT);return;
    case BOOT_ESCAPE_WAIT:if(age>=1105)boot_state(BOOT_AT);return;
    case BOOT_AT:case BOOT_FAST_AT:text=PSTR("AT\r\n");break;
    case BOOT_AT_OK:if(net.boot_ready)boot_state(BOOT_BAUD);return;
    case BOOT_BAUD:text=PSTR(SOCCER_UART_AT);break;
    case BOOT_BAUD_DRAIN:
        if(!boot_idle())return;
        if(!net.boot_ready){net.boot_ready=1;net.boot_sent=time;}
        if((uint16_t)(time-net.boot_sent)<102)return;
        boot_uart(SOCCER_UART_DIVIDER);boot_state(BOOT_FAST_AT);return;
    case BOOT_FAST_OK:if(net.boot_ready)boot_state(BOOT_RESUME);return;
    case BOOT_RESUME:text=PSTR("AT+CIPSEND\r\n");break;
    case BOOT_PROMPT:
        if(!net.boot_ready || !boot_idle())return;
        InitUartRxBuffer();um_start(&net.serial,time,SOCCER_UART_TAIL,2);net.boot_phase=0;return;
    default:return;
    }
    uint8_t byte;
    while((byte=pgm_read_byte(text+net.boot_position))!=0){
        if(!um_write(byte))return;net.boot_position++;
    }
    boot_state(net.boot_phase+1);
}
#endif

static uint32_t get32(const uint8_t*p){uint32_t v;memcpy(&v,p,4);return v;}
static void put32(uint8_t*p,uint32_t v){memcpy(p,&v,4);}
static void accept(uint8_t n){
    const uint8_t *v=net.serial.rx.data;
    if(v[0]==UN_INPUT_FRAME){
        if(!net.stream || n<11 || (v[1]&UM_ERROR) || (v[1]&~(UM_OK|1)) || !(v[1]&UM_OK)){
            fail(n>=3 && (v[1]&UM_ERROR)?SOCCER_NET_ERR_BACKEND:SOCCER_NET_ERR_PROTOCOL);return;
        }
        uint32_t accepted=get32(v+2),first=get32(v+6);
        uint8_t count=v[10];
        if(count>2 || n!=11+count*6 || accepted>net.produced || first>net.remote_until){fail(SOCCER_NET_ERR_PROTOCOL);return;}
        uint8_t progressed=accepted>net.accepted;
        if(progressed)net.accepted=accepted;
        for(uint8_t i=0;i<count;i++){
            uint32_t frame=first+i;
            if(frame<net.consumed || frame-net.consumed>=4)continue;
            memcpy(net.remote_input[frame&3],v+11+i*6,6);
            if(frame==net.remote_until){net.remote_until++;progressed=1;}
        }
        NET_MARK(".global SoccerInputConfirmed\nSoccerInputConfirmed:");
        if(progressed)net.waiting_since=now();
        return;
    }
    if(v[0]!=UM_REPLY)return;
    if(n<3 || (v[2]&(UM_ERROR|UM_REPAIR))){fail(net.op==UM_INPUT_STREAM?SOCCER_NET_ERR_MODULE:SOCCER_NET_ERR_PROTOCOL);return;}
    if(!(v[2]&UM_OK))return;
    if(net.op==UM_START || net.op==UM_POLL){
        if(n!=10 || v[4]!=15 || v[5]!=2 || !v[3] || (v[3]&(v[3]-1)) || !(v[3]&15)){fail(SOCCER_NET_ERR_PROTOCOL);return;}
        net.mask=15;net.local=0;while((1u<<net.local)!=v[3])net.local++;
        net.op=UM_INPUT_STREAM; /* capability query, followed by opt-in */
    }else if(net.op==UM_INPUT_STREAM && !net.stream){
        if(n!=6 || v[3]!=1 || v[4]<3 || v[5]<22){fail(SOCCER_NET_ERR_MODULE);return;}
        net.stream=1;
    }else if(net.op==UM_INPUT_STREAM && net.stream==1){
        if(n!=3){fail(SOCCER_NET_ERR_PROTOCOL);return;}
        net.stream=2;net.status=SOCCER_NET_MATCHED;
        net.capture_field=fields()-2;net.waiting_since=now();
    }else fail(SOCCER_NET_ERR_PROTOCOL);
}

static void service(uint8_t slice){
    if(net.status==SOCCER_NET_OFF || net.status==SOCCER_NET_ERROR)return;
    uint16_t time=now();
#ifdef __AVR__
    if(net.boot_phase){bootstrap(time);return;}
    if(net.serial.phase==UM_FAULT && !net.boot_tried){boot_begin();return;}
#endif
    um_flow(&net.serial,free_bytes());um_poll(&net.serial,time,slice?1:16);
    if(net.serial.phase==UM_FAULT){
#ifdef __AVR__
        if(!net.boot_tried){boot_begin();return;}
#endif
        fail(SOCCER_NET_ERR_MODULE);return;
    }
    /* Preserve a granted reply until the simulation consumes it. A late retry
     * can still be encoding; finish TX without overwriting its request buffer. */
    for(uint8_t budget=slice?1:32;budget--;){
        int16_t byte=UartReadChar();if(byte<0)break;
        uint8_t n=um_byte(&net.serial,(uint8_t)byte);
        if(net.serial.phase==UM_FAULT){
#ifdef __AVR__
        if(!net.boot_tried){boot_begin();return;}
#endif
        fail(SOCCER_NET_ERR_MODULE);return;
    }
        if(n)accept(n);
        if(net.status==SOCCER_NET_ERROR)break;
    }
    um_flow(&net.serial,free_bytes());
    if(net.status==SOCCER_NET_ERROR)return;
    if(net.stream==2 && (uint16_t)(now()-net.waiting_since)>=6000u){fail(SOCCER_NET_ERR_TIMEOUT);return;}
    if(net.serial.pending){
        /* Deferred matching can wait for players indefinitely; gameplay has
         * the same bounded failure behavior as the direct cable transport. */
        if((uint16_t)(time-net.serial.started)>=250u && um_retry(&net.serial))net.serial.started=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY)return;
    if(net.status==SOCCER_NET_CONNECTING){
        if(net.op==UM_INPUT_STREAM){
            net.request[3]=1;request(UM_INPUT_STREAM,net.stream==1?1:0);
        }else if(!net.op)request(UM_START,21);else request(UM_POLL,0);
    }else if(net.stream==2 && !slice && (net.dirty || (net.accepted<net.produced && (uint16_t)(time-net.upload_at)>=34u))){
        // Input uploads have priority over diagnostics. Never wait to batch.
        uint8_t count=net.produced-net.accepted;
        if(count>4){fail(SOCCER_NET_ERR_PROTOCOL);return;}
        net.request[0]=UN_INPUT_WRITE;
        put32(net.request+1,net.consumed);put32(net.request+5,net.accepted);net.request[9]=count;
        for(uint8_t i=0;i<count;i++)memcpy(net.request+10+i*2,net.local_input+((net.accepted+i)&3),2);
        if(um_datagram(&net.serial,net.request,9+count*2)){
            NET_MARK(".global SoccerInputQueued\nSoccerInputQueued:");
            net.dirty=0;net.upload_at=time;um_poll(&net.serial,time,16);
        }
    }
}

void SoccerNet_Service(void){service(0);}
void SoccerNet_ServiceSlice(void){service(1);}

bool SoccerNet_Exchange(uint16_t value,uint16_t out[4]){
    SoccerNet_Queue(value);
    if(net.status!=SOCCER_NET_MATCHED || net.consumed>=net.accepted || net.consumed>=net.remote_until)return false;
    uint8_t slot=net.consumed&3,remote=0;
    for(uint8_t i=0;i<4;i++){
        if(i==net.local)out[i]=net.local_input[slot];
        else{memcpy(out+i,net.remote_input[slot]+remote,2);remote+=2;}
    }
    NET_MARK(".global SoccerInputApplied\nSoccerInputApplied:");
    net.consumed++;net.dirty=1;
    return true;
}
void SoccerNet_Queue(uint16_t value){
    if(net.status==SOCCER_NET_MATCHED && net.produced-net.consumed<2 && net.produced-net.accepted<4){
        uint16_t field=fields();
        if(net.produced<2 || (uint16_t)(field-net.capture_field)>=2){
            net.local_input[net.produced&3]=net.produced<2?0:value;
            NET_MARK(".global SoccerInputCaptured\nSoccerInputCaptured:");
            if(net.produced>=2)net.capture_field=field;
            net.produced++;net.dirty=1;
        }
    }
    SoccerNet_Service();
}
uint8_t SoccerNet_Status(void){return net.status;}
uint8_t SoccerNet_LocalPlayer(void){return net.local;}
uint8_t SoccerNet_HumanMask(void){return net.mask;}
uint8_t SoccerNet_Error(void){return net.error;}
