/* Four-seat drop-in lockstep. Bots occupy vacant seats; frozen host-state
 * transfers admit humans without resetting positions, weapons or race clocks. */
#include "BoneNet.h"
#include "BoneNetCompat.h"
#include "NetworkWorkspace.h"
#include "vendor/uzenet/un_minimal.h"
#include "vendor/uzenet/un_cancel.h"
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include "vendor/uzenet/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(bone_net_identity,"BONESHK1",BONE_NET_COMPAT);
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
    uint16_t sent_at,waiting_since,join_offset;
    uint8_t status,local,host,mask,op,sampled,ready,error,running,joining;
} BonePeer;
typedef char bone_peer_fits_workspace[sizeof(BonePeer)<=NETWORK_WORKSPACE_SIZE?1:-1];
#define net (*(BonePeer *)(void *)Network_workspace.bytes)

static uint16_t now(void){
    /* A 16-bit AVR read can straddle VSYNC. Re-read instead of masking
     * interrupts: Mode 22's sync pulse compensation has a narrow jitter budget. */
    uint16_t fields,check=GetVsyncCounter();
    do {fields=check;check=GetVsyncCounter();} while(fields!=check);
    return (uint16_t)(fields*17u);
}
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
    net.error=reason;net.status=BONE_NET_ERROR;um_abort(&net.serial);
}
static bool request(uint8_t op,uint8_t count){
    if(net.serial.pending || net.serial.length)return false;
    net.request[2]=op;
    if(!um_request(&net.serial,net.request,count))return false;
    net.op=op;net.sent_at=net.serial.started=now();
    um_poll(&net.serial,net.sent_at,16);
    return true;
}

void BoneNet_Start(void){
#ifdef __AVR__
    /* Direct LINK GAME holds PD3 low. Its reset invalidates an earlier
     * acknowledged online cancel even though the local reuse flag survived. */
    if((DDRD&_BV(PD3)) && !(PORTD&_BV(PD3)))um_session_reusable=0;
#endif
    uart_stop();memset(&net,0,sizeof net);
#ifdef __AVR__
    UZENET_ROM_IDENTITY_KEEP(bone_net_identity);
    /* Match RCF1: 57600 8N1, installed ESP released from reset. PA7/GPIO0
     * handshaking is handled by the open-drain minimal AVR transport. */
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=61;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    PORTD|=_BV(PD3);DDRD&=(uint8_t)~_BV(PD3);
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
    net.status=BONE_NET_CONNECTING;
    um_reconnect(&net.serial,now(),7,2);
    memcpy(net.request+3,"BONESHK1",8);
    uint32_t compat=BONE_NET_COMPAT;memcpy(net.request+11,&compat,4);
    memcpy(net.request+15,"RJ01",4);net.request[19]=1;net.request[20]=4;
    /* Four-seat drop-in, two-byte input, deferred replies, no prediction.
     * Start alone; absent seats are controlled by the local deterministic AI. */
    net.request[21]=0x12u|UM_DEFER;net.request[22]=net.request[23]=0;
}

void BoneNet_Stop(void){
    if(net.status==BONE_NET_OFF)return;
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
    net.status=BONE_NET_OFF;
}

static void accept(uint8_t n){
    const uint8_t *v=net.serial.rx.data;
    if(v[0]!=UM_REPLY)return; /* No push credit is ever granted. */
    if(n<3 || (v[2]&(UM_ERROR|UM_REPAIR))){
        fail((n>3 && (v[2]&UM_ERROR))?BONE_NET_ERR_BACKEND:BONE_NET_ERR_PROTOCOL);return;
    }
    if(v[2]==UM_JOINING && (net.op==UM_EXCHANGE || net.op==UM_JOIN)){
        uint8_t host=n==6?v[5]:0;
        if(n!=6 || (v[3]!=1 && v[3]!=2) || !host || (host&(host-1u)) ||
           (v[4]&0xf0u) || !(v[4]&(1u<<net.local)) || !(host&v[4]) ||
           ((v[3]==1)!=(host==(1u<<net.local)))){
            fail(BONE_NET_ERR_PROTOCOL);return;
        }
        net.host=0;while((1u<<net.host)!=host)net.host++;
        net.joining=v[3];net.mask=v[4];net.join_offset=0;
        net.sampled=net.ready=0;net.waiting_since=now();return;
    }
    if((v[2]&(uint8_t)~(UM_OK|UM_OOB)) || (!(v[2]&UM_OK) && n!=3)){
        fail(BONE_NET_ERR_PROTOCOL);return;
    }
    if(!(v[2]&UM_OK))return; /* New tag, same latched sample on WAIT. */
    if(net.op==UM_START || net.op==UM_POLL){
        if(n!=11){fail(BONE_NET_ERR_PROTOCOL);return;}
        uint8_t all=v[4],local=v[3],host=v[10];
        if(!local || (local&(local-1u)) || !(local&all) || !host ||
           (host&(host-1u)) || !(host&all) || all>15 || v[5]!=2){
            fail(BONE_NET_ERR_PROTOCOL);return;
        }
        net.mask=all;net.local=0;
        while((uint8_t)(1u<<net.local)!=local)net.local++;
        net.host=0;while((uint8_t)(1u<<net.host)!=host)net.host++;
        net.status=BONE_NET_MATCHED;
    }else if(net.op==UM_EXCHANGE){
        if(n!=11u){fail(BONE_NET_ERR_PROTOCOL);return;}
        net.ready=1;
    }else if(net.op==UM_JOIN && net.joining){
        uint16_t total=BoneNet_StateSize();
        if(n!=((net.joining==2 && net.join_offset<total)?19:3)){
            fail(BONE_NET_ERR_PROTOCOL);return;
        }
        if(net.join_offset==total){
            net.joining=0;net.running=1;net.sampled=net.ready=0;
            BoneNet_StateRestored();return;
        }
        if(net.joining==2){
            if(n!=19){fail(BONE_NET_ERR_PROTOCOL);return;}
            for(uint8_t i=0;i<16;i++)BoneNet_StateByte(net.join_offset+i,true,v[3+i]);
        }
        net.join_offset+=16;net.waiting_since=now();
    }else fail(BONE_NET_ERR_PROTOCOL);
}

void BoneNet_Service(void){
    if(net.status==BONE_NET_OFF || net.status==BONE_NET_ERROR)return;
    uint16_t time=now();
    um_flow(&net.serial,net.ready?0:free_bytes());um_poll(&net.serial,time,16);
    if(net.serial.phase==UM_FAULT){fail(BONE_NET_ERR_MODULE);return;}
    /* Preserve a granted reply until the simulation consumes it. A late retry
     * can still be encoding; finish TX without overwriting its request buffer. */
    if(!net.ready)for(uint8_t budget=32;budget--;){
        int16_t byte=UartReadChar();if(byte<0)break;
        uint8_t n=um_byte(&net.serial,(uint8_t)byte);
        if(net.serial.phase==UM_FAULT){fail(BONE_NET_ERR_MODULE);return;}
        if(n)accept(n);
        if(net.status==BONE_NET_ERROR || net.ready)break;
    }
    um_flow(&net.serial,net.ready?0:free_bytes());
    if(net.status==BONE_NET_ERROR || net.ready)return;
    if(((net.sampled && net.running) || net.joining) && (uint16_t)(time-net.waiting_since)>=(net.joining?15000u:6000u)){fail(BONE_NET_ERR_TIMEOUT);return;}
    if(net.serial.pending){
        /* Deferred matching can wait for players indefinitely; gameplay has
         * the same bounded failure behavior as the direct cable transport. */
        if((uint16_t)(time-net.serial.started)>=250u && um_retry(&net.serial))net.serial.started=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY)return;
    if(net.status==BONE_NET_CONNECTING){
        if(!net.op)request(UM_START,21);else request(UM_POLL,0);
    }else if(net.joining){
        uint16_t total=BoneNet_StateSize();
        if(!total || total>1536 || (total&15)){fail(BONE_NET_ERR_PROTOCOL);return;}
        uint16_t offset=net.join_offset;
        net.request[3]=offset;net.request[4]=offset>>8;
        uint8_t count=2;
        if(offset==total){
            net.request[3]=net.request[4]=255;net.request[5]=total;net.request[6]=total>>8;count=4;
        }else if(net.joining==1){
            for(uint8_t i=0;i<16;i++)net.request[5+i]=BoneNet_StateByte(offset+i,false,0);
            count=18;
        }
        request(UM_JOIN,count);
    }else if(net.sampled)request(UM_EXCHANGE,2);
}

bool BoneNet_Exchange(uint16_t value,uint16_t out[4]){
    BoneNet_Service();
    if(net.status!=BONE_NET_MATCHED || net.joining)return false;
    if(net.ready){
        if(net.serial.length)return false;
        const uint8_t *v=net.serial.rx.data+3;
        for(uint8_t i=0;i<4;i++){
            out[i]=(uint16_t)v[i*2]|((uint16_t)v[i*2+1]<<8);
        }
        net.ready=net.sampled=0;net.op=0;net.running=1;
        return true;
    }
    BoneNet_Queue(value);return false;
}
void BoneNet_Queue(uint16_t value){
    if(net.status!=BONE_NET_MATCHED || net.joining || net.ready)return;
    if(!net.sampled && !net.serial.length && !net.serial.pending){
        net.request[3]=(uint8_t)value;net.request[4]=(uint8_t)(value>>8);
        net.sampled=1;net.waiting_since=now();
    }
    BoneNet_Service();
}
bool BoneNet_Joining(void){return net.joining!=0;}
uint8_t BoneNet_Status(void){return net.status;}
uint8_t BoneNet_LocalPlayer(void){return net.local;}
uint8_t BoneNet_HostPlayer(void){return net.host;}
uint8_t BoneNet_HumanMask(void){return net.mask;}
uint8_t BoneNet_Error(void){return net.error;}
