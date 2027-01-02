/* audio/jnb_stream.h built for the host as a shared object, driven by
 * run_stream_asm.py. One call is one UART slot. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
#define _BV(b) (1u<<(b))
enum{PA7=7};
uint8_t DDRA,GPIOR0,GPIOR2;
volatile u8 uart_rx_buf[64],uart_rx_head,uart_rx_tail,uart_tx_buf[64],uart_tx_head,uart_tx_tail;
#define JNB_STREAM_REFERENCE 1
#include "../audio/jnb_stream.h"
volatile uint8_t jnb_audio_ring[256],jnb_audio_write,jnb_audio_wraps,jnb_tx_busy;
/* The order in which the state arrives and leaves; see run_stream_asm.py. */
#define EACH(X) X(DDRA)X(GPIOR0)X(GPIOR2)X(uart_rx_head)X(uart_rx_tail)X(uart_tx_head)X(uart_tx_tail)\
    X(jnb_audio_write)X(jnb_tx_busy)X(jnb_audio_due)X(jnb_rx_left)X(jnb_audio_wraps)X(jnb_ask_step)
void set_state(const uint8_t *s,const uint8_t *rx,const uint8_t *tx,const uint8_t *ring){
#define IN(v) v=*s++;
    EACH(IN)
    memcpy((void *)uart_rx_buf,rx,64);memcpy((void *)uart_tx_buf,tx,64);memcpy((void *)jnb_audio_ring,ring,256);
}
void get_state(uint8_t *s,uint8_t *rx,uint8_t *tx,uint8_t *ring){
#define OUT(v) *s++=v;
    EACH(OUT)
    memcpy(rx,(void *)uart_rx_buf,64);memcpy(tx,(void *)uart_tx_buf,64);memcpy(ring,(void *)jnb_audio_ring,256);
}
/* One slot: take a byte if there is one, else send one. Returns it or -1. */
int slot(int byte,int ready){
    if(byte>=0){jnb_stream_rx((uint8_t)byte);return -1;}
    return ready?jnb_stream_tx():-1;
}
