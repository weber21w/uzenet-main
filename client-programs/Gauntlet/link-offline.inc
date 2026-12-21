/* Local/TAS build with neither transport. Keep the cycle-counted mixer's
 * shared UART symbols, but leave the UART disabled and never discover peers.
 * These buffers are not cable protocol state; Uzenet uses the same porch.
 */
#include "link.h"
#include <avr/io.h>
volatile u8 link_rx[32],link_rx_head,link_rx_large;
volatile u8 link_tx[1],link_tx_left;
volatile u8 link_state,link_error;
volatile u16 link_frame,link_retries;
u16 local_input;
u8 input_latched;

void LinkInit(void){
    UCSR0B=0;
    link_state=link_error=link_rx_head=link_rx_large=link_tx_left=input_latched=0;
    link_frame=link_retries=local_input=0;
}
void LinkResume(void){}
void LinkService(void){}
u8 LinkMenuTick(void){return 0;}
u8 LinkTick(u16 *p1,u16 *p2){(void)p1;(void)p2;return 1;}
