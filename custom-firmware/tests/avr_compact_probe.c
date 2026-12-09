/* Retention/size caller for the real 98-byte UART adapter. Clock, operation,
 * data and setup workspace are supplied by the application, not globals.
 * No real UART initialization/service or gameplay integration is supplied. */
#include "un_uart_avr.h"
#include "un_pa7.h"
uint8_t um_compact_probe(uint16_t now,uint8_t operation,uint8_t value,
                         uint8_t count,uint8_t *setup){
    switch(operation){
    case 0:um_start(&un_uart.serial,now,UN_PA7_RX_TAIL_RESERVE(116000UL),2);break;
    case 1:um_uart_rx(value);break;
    case 2:{uint8_t tail=un_uart.tx_tail;
        if(tail!=un_uart.tx_head){uint8_t b=un_uart.tx[tail];un_uart.tx_tail=(tail+1)&7;return b;}break;}
    case 3:return um_uart_request(value,setup,count);
    case 4:return um_retry(&un_uart.serial);
    case 5:/* Workspace is already prepared by the game's setup phase. */
        return um_request(&un_uart.serial,setup,21);
    default:
        um_poll(&un_uart.serial,now,7);um_uart_flow();return um_uart_read();
    }
    return 0;
}
/* --undefined=um_compact_probe retains every path even without a game. */
int main(void){return 0;}
