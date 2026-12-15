/* Exercise the real JnbUzeNet AVR branch against fake stock Uzebox UART rings
 * and a deterministic tiny Room transcript. No host-only protocol shortcut. */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define JNB_UZENET 1
#ifndef F_CPU
#define F_CPU 28636360UL
#endif
#include "stubs/uzebox.h"

#define _BV(x) ((u8)(1u << (x)))
#define PD3 3
#define RXEN0 4
#define TXEN0 3
#define UCSZ01 2
#define UCSZ00 1
u8 PORTD, DDRD, UBRR0H, UBRR0L, UCSR0A, UCSR0B, UCSR0C;

#include "../JnbUzeNet.c"

#define RX_CAP 128u
#define TX_CAP 512u
static u8 rxq[RX_CAP], txlog[TX_CAP];
static unsigned rx_head, rx_tail, tx_count;
static u8 rx_init_count, tx_init_count;
static u8 injected_idle, injected_mask, injected_state;

static void rx_push(u8 v){ if(rx_head < RX_CAP) rxq[rx_head++]=v; }
static void rx_push4(u8 a,u8 b,u8 c,u8 d){ rx_push(a);rx_push(b);rx_push(c);rx_push(d); }
static int tx_has(u8 v){ for(unsigned i=0;i<tx_count;i++) if(txlog[i]==v) return 1; return 0; }
static int tx_has_seq(const u8 *p,unsigned n){
    if(n>tx_count) return 0;
    for(unsigned i=0;i+n<=tx_count;i++) if(!memcmp(&txlog[i],p,n)) return 1;
    return 0;
}

void InitUartRxBuffer(void){ ++rx_init_count; rx_head=rx_tail=0; }
void InitUartTxBuffer(void){ ++tx_init_count; }
s8 UartSendChar(u8 data){ if(tx_count<TX_CAP) txlog[tx_count++]=data; return 0; }
s16 UartReadChar(void){ return rx_tail<rx_head ? (s16)rxq[rx_tail++] : -1; }
void WaitVsync(u8 frames){
    (void)frames;
    if(!injected_idle && tx_count==0u){
        rx_push4('!', 'M', 0u, 0u);
        injected_idle=1u;
        return;
    }
    if(!injected_mask && tx_has(UN_CMD_CHECK_RSVP)){
        rx_push4('!', 'M', 0x01u, 0x01u);
        injected_mask=1u;
        return;
    }
    if(!injected_state && tx_has(UN_CMD_MATCH_READY_EX)){
        /* STATE event + 10-byte payload: epoch, network mask, input bytes,
           max players, seed, five generic setup bytes. */
        const u8 state[] = { UN_EVT_STATE, 3u, 1u, 1u, 4u, 7u, 0u,0u,0u,1u,0u };
        for(unsigned i=0;i<sizeof(state);i++) rx_push(state[i]);
        injected_state=1u;
    }
}

static int fail(int n,const char *s){ fprintf(stderr,"FAIL %d: %s\n",n,s); return n; }

int main(void){
    u8 pads[4]={0};
    const u8 identify[] = { UN_CMD_ROM_IDENTIFY,'J','U','M','P','N','B','M','P' };
    const u8 ack[] = { UN_CMD_STATE_ACK,3u };
    const u8 loaded[] = { UN_CMD_GAME_LOADED,3u };

    JnbUzeNet_Init();
    if(rx_init_count!=1u || tx_init_count!=1u) return fail(1,"kernel UART rings not initialized");
    if(!(PORTD&_BV(PD3)) || !(DDRD&_BV(PD3))) return fail(2,"ESP reset not released");

    if(!JnbUzeNet_Connect()) return fail(3,"Room mask/bootstrap transcript failed");
    if(!jnb_un_active || jnb_un_network_mask!=1u || jnb_un_local_mask!=1u) return fail(4,"ownership masks");
    if(!tx_has_seq(identify,sizeof(identify))) return fail(5,"JUMPNBMP ROM identify missing");
    if(!tx_has(UN_CMD_SET_INPUT_FORMAT)) return fail(6,"fixed-slot format missing");

    if(!JnbUzeNet_Ready()) return fail(7,"STATE/READY transaction failed");
    if(jnb_un_seed!=7u || jnb_un_network_mask!=1u) return fail(8,"authoritative Room state not installed");
    if(!tx_has_seq(ack,sizeof(ack))) return fail(9,"STATE_ACK missing");
    if(!JnbUzeNet_GameLoaded() || !tx_has_seq(loaded,sizeof(loaded))) return fail(10,"GAME_LOADED missing");

    tx_count=0u;
    if(JnbUzeNet_Field(BTN_LEFT,pads)) return fail(11,"game advanced before FRAME_DATA");
    if(tx_count!=5u || txlog[0]!=UN_CMD_PAD_DATA || txlog[1]!=1u || txlog[2]||txlog[3]||txlog[4])
        return fail(12,"fixed four-slot upstream record");
    if(JnbUzeNet_LagFields()!=0u) return fail(13,"normal one-field lead reported as added lag");

    /* Internet jitter may need more than the direct cable's four-field cap.
       Six delayed samples must continue to capture without extra AVR history. */
    for(u8 i=0u;i<5u;i++)
        if(JnbUzeNet_Field(BTN_LEFT,pads)) return fail(14,"advanced during delayed UzeNet window");
    if(JnbUzeNet_LagFields()!=5u) return fail(15,"UzeNet adaptive lead did not grow past cable cap");

    /* Eight already-waiting frames claw one field back, never by double stepping. */
    for(u8 i=0u;i<8u;i++){
        rx_push(UN_EVT_FRAME_DATA); rx_push(1u); rx_push(2u); rx_push(4u); rx_push(0u);
        if(!JnbUzeNet_Field(BTN_RIGHT,pads)) return fail(16,"FRAME_DATA did not release simulation");
        if(pads[0]!=BTN_LEFT || pads[1]!=BTN_RIGHT || pads[2]!=BTN_UP || pads[3]!=0u)
            return fail(17,"compact input unpack");
    }
    if(JnbUzeNet_LagFields()!=4u) return fail(18,"stable UzeNet traffic did not claw back one field");

    rx_push(UN_EVT_ROOM_LEFT);
    if(JnbUzeNet_Field(0u,pads) || jnb_un_active) return fail(19,"ROOM_LEFT not handled");

    puts("JumpnBump preliminary UzeNet buffered-UART client: PASS");
    return 0;
}
