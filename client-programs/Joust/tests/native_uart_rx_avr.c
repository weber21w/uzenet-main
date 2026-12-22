#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <string.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
typedef char native_map[(JO_RAM_BYTES==1037)?1:-1];
/* Buffer starts at page offset F0, so valid reads exercise pointer carry. */
struct {u8 prefix[238];volatile u8 head,tail,buf[32];u8 after[4];} rx __attribute__((aligned(256),nocommon));
__asm__(".global uart_rx_head\n.set uart_rx_head,rx+238\n.global uart_rx_tail\n.set uart_rx_tail,rx+239\n.global uart_rx_buf\n.set uart_rx_buf,rx+240");
u8 game[JO_RAM_BYTES+2] __attribute__((nocommon));
static u8 expected[sizeof rx];
volatile u8 rx_result,rx_error,rx_marker,rx_zero,rx_irq_done,rx_irq_byte;
volatile u16 rx_raw;
volatile u32 rx_case;
extern s16 UartReadChar(void),RefRead(void);
extern void RxInvoke(s16 (*)(void),u8,u8);
ISR(TIMER1_COMPA_vect){
 u8 head=rx.head;rx.buf[head]=rx_irq_byte;rx.head=(head+1)&31;
 TIMSK1=0;rx_irq_done=1;
}
static u8 setup(void){
 u16 c=rx_case;
 for(u16 i=0;i<sizeof rx;i++)((u8*)&rx)[i]=c*137+i*73;
 rx_irq_done=0;rx_irq_byte=c*109+(c>>10)*31;
#if RX_BATCH==0
 rx.tail=c&31;rx.head=c>>5;return 0;
#elif RX_BATCH==1
 rx.tail=c&31;rx.head=(rx.tail+1)&31;rx.buf[rx.tail]=c>>5;return 0;
#elif RX_BATCH==2
 rx.head=c&31;rx.tail=(c>>5)&31;return 0;
#else
 rx.head=c&31;rx.tail=(c>>5)&31;return 1+(c>>10);
#endif
}
static void fail(u8 code){rx_error=code;rx_result=0x5a;for(;;){}}
static void check(void){
 u8 delay=setup();u16 results[2];
 RxInvoke(UartReadChar,1,delay);results[0]=rx_raw;
 if(rx_zero || (delay && !rx_irq_done))fail(1);
 memcpy(expected,&rx,sizeof rx);
 setup();RxInvoke(RefRead,3,delay);
 if(rx_zero || results[0]!=rx_raw || memcmp(expected,&rx,sizeof rx) || (delay && !rx_irq_done))fail(2);
#if RX_BATCH==2
 /* A second call must observe the first call's cursor publication. */
 RxInvoke(UartReadChar,1,0);results[1]=rx_raw;if(rx_zero)fail(1);
 memcpy(expected,&rx,sizeof rx);
 setup();if((u16)RefRead()!=results[0])fail(4);
 RxInvoke(RefRead,3,0);
 if(rx_zero || results[1]!=rx_raw || memcmp(expected,&rx,sizeof rx))fail(2);
#endif
 for(u16 i=0;i<sizeof game;i++)if(game[i]!=105)fail(3);
}
int main(void){
 memset(game,105,sizeof game);
 for(rx_case=RX_FIRST;rx_case<RX_FIRST+8192UL;rx_case++)check();
 rx_result=0xa5;for(;;){}
}
