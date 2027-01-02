#pragma once
/* The live music stream, handled entirely by the line interrupt.
 *
 * At 298,295 baud (UBRR 11) at most 1.9 bytes arrive per scanline and the mixer
 * has two UART slots in every one, so nothing is lost and the foreground never
 * waits for the UART. A slot with nothing to receive or send asks for more
 * samples when the ring has room, so a late game frame cannot starve the sound
 * and the ring stays nearly full for the effects mixed into it.
 *
 * These functions are the portable reference for the AVR code in
 * scanlineMixer/jnbStream.inc, which tests/run_stream_asm.py checks against
 * them. The state is in GPIOR2: the word offset of its handler in the ROM. */
#include <stdint.h>
#include "JnbAudio.h"
#define JNB_CP_UBRR 11u
#define JNB_CP_BAUD 298295UL
#define JNB_ASK_MIN 32u       /* free samples worth a request */
#define JNB_ASK_MAX 247u      /* plus the reply's four header bytes: 251 */
#define JNB_ASK_AHEAD 48u     /* wait while this many asked for have not come */

extern volatile uint8_t jnb_audio_wraps; /* high byte of the write position: a
    field brings 262 samples, more than the ring position alone can tell */
#define JNB_ASK_BYTES 6u      /* of a request after its A6 */
/* No request may start: bit 0, a command or network frame is partly queued;
 * bit 7, the UART is not carrying a music stream. */
extern volatile uint8_t jnb_tx_busy;
uint8_t jnb_tx_put(uint8_t b);          /* um_write without the frame tracking */

/* jnb_audio_due: ring position once everything asked for has arrived.
 * jnb_ask_step: 0-5, the next byte of a request; else idle slots counted since. */
#ifdef JNB_STREAM_REFERENCE
static volatile uint8_t jnb_audio_due,jnb_ask_step;
enum{JNB_RX_FIRST=JNB_RX_NET+1,JNB_RX_FRAME,JNB_RX_TYPE,JNB_RX_LEN,
     JNB_RX_H1,JNB_RX_H2,JNB_RX_H3,JNB_RX_H4,JNB_RX_PCM,JNB_RX_SKIP};
static uint8_t jnb_rx_left;
/* When the buffer is full the frame is skipped to its end: updates repeat and
 * requests are retried, but PA7 would hold the music back too. */
static void jnb_rx_store(uint8_t b){
    uint8_t h=uart_rx_head,next=(uint8_t)((h+1u)&63u);
    uart_rx_buf[h]=b;
    if(next!=uart_rx_tail)uart_rx_head=next;
    else if(GPIOR2==JNB_RX_FIRST || GPIOR2==JNB_RX_FRAME)GPIOR2=JNB_RX_SKIP;
}
/* One received byte. */
static void jnb_stream_rx(uint8_t b){
    switch(GPIOR2){
    case JNB_RX_NET:case JNB_RX_FIRST:
        /* No network frame starts with A6: seeing one there means a lost
         * delimiter turned the framing inside out, and this puts it right. */
        if(b==0xA6u){GPIOR2=JNB_RX_TYPE;return;}
        GPIOR2=b==0x7Eu?JNB_RX_FIRST:GPIOR2==JNB_RX_NET?JNB_RX_NET:JNB_RX_FRAME;
        jnb_rx_store(b);return;
    case JNB_RX_FRAME:if(b==0x7Eu)GPIOR2=JNB_RX_NET; /* fall through */
    case JNB_RX_RAW:jnb_rx_store(b);return;
    case JNB_RX_SKIP:if(b==0x7Eu)GPIOR2=JNB_RX_NET;return;
    case JNB_RX_TYPE:GPIOR2=b==0xF0u?JNB_RX_LEN:JNB_RX_NET;return;
    case JNB_RX_LEN:jnb_rx_left=(uint8_t)(b-4u);GPIOR2=JNB_RX_H1;return;
    case JNB_RX_H1:case JNB_RX_H2:case JNB_RX_H3:case JNB_RX_H4:GPIOR2++;return;
    case JNB_RX_PCM:{
        uint8_t w=jnb_audio_write;jnb_audio_ring[w++]=b;
        if(!w)jnb_audio_wraps++;
        if(w!=GPIOR0)jnb_audio_write=w; /* never overtake the player */
        if(!--jnb_rx_left)GPIOR2=JNB_RX_NET;
        }
    }
}
/* A slot with no byte to take and room to send. Returns the byte or -1. */
static int jnb_stream_tx(void){
    static const uint8_t ask[JNB_ASK_BYTES]={0x7Au,4u,0u,0u,0xFFu,0u};
    uint8_t step=jnb_ask_step,due=jnb_audio_due;
    if(step<JNB_ASK_BYTES){ /* a request goes out in one piece */
        uint8_t b=ask[step];
        if(step==2u){
            b=(uint8_t)(GPIOR0-due-1u);
            if(b>JNB_ASK_MAX)b=JNB_ASK_MAX;
            jnb_audio_due=(uint8_t)(due+b);
        }
        jnb_ask_step=(uint8_t)(step+1u);
        return b;
    }
    if(uart_tx_head!=uart_tx_tail){
        uint8_t b=uart_tx_buf[uart_tx_tail];
        uart_tx_tail=(uint8_t)((uart_tx_tail+1u)&63u);
        return b;
    }
    if(jnb_tx_busy || (uint8_t)(GPIOR0-due-1u)<JNB_ASK_MIN)return -1;
    if((uint8_t)(due-jnb_audio_write)>=JNB_ASK_AHEAD){
        /* Some 125 lines without an answer: a byte was lost. Start again, even
         * inside a frame, since stray music can look like the start of one. */
        if(++step)jnb_ask_step=step;
        else{jnb_audio_due=jnb_audio_write;GPIOR2=JNB_RX_NET;}
        return -1;
    }
    jnb_ask_step=0u;
    return 0xA6;
}
#else
#define jnb_audio_due EEARL /* the EEPROM and TWI are otherwise unused */
#define jnb_ask_step TWBR
#endif
