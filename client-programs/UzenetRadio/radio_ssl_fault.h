#ifndef RADIO_SSL_FAULT_H
#define RADIO_SSL_FAULT_H
/* Isolated test-ROM hook. Normal builds compile out the call and all state.
 * Simulates an asynchronous ESP restart without telling the connection task.
 * Uses only the established open-drain PD3 reset; no persistent ESP changes. */
#if defined(RADIO_SSL_FAULT_PHASE) && RADIO_SSL_FAULT_PHASE
#ifndef RADIO_SSL_FAULT_HOLD_FRAMES
#define RADIO_SSL_FAULT_HOLD_FRAMES 30u
#endif
static volatile uint8_t radio_ssl_fault_state;
static uint16_t radio_ssl_fault_since;
static uint8_t radio_ssl_fault_marker_pos;
static uint8_t radio_ssl_fault_uart_busy(void)
{
    return radio_ssl_fault_state==1u && radio_ssl_fault_marker_pos<15u;
}
static void radio_ssl_fault_poll(void)
{
    if(!radio_ssl_fault_state && network_state==RADIO_SSL_FAULT_PHASE){
#if RADIO_SSL_FAULT_PHASE == 8
        /* Hit the live baud change after the AVR has actually reopened. */
        const uint16_t expected=(F_CPU+4UL*115200UL)/(8UL*115200UL)-1UL;
        if(UBRR0H!=(expected>>8) || UBRR0L!=(uint8_t)expected)return;
#endif
        radio_ssl_fault_since=client_frame_clock;radio_ssl_fault_state=1u;
        PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
    }
    if(radio_ssl_fault_state==1u){
        if(radio_ssl_fault_marker_pos<15u){
            /* Pad a live baud transition before the exact test marker. Each
             * byte is nonblocking; the main task temporarily yields UART
             * ownership so AT traffic cannot interleave the marker. */
            uint8_t byte=0xffu;
            if(radio_ssl_fault_marker_pos>=8u){
                const uint8_t marker[7]={0xe7u,'R','F',RADIO_SSL_FAULT_PHASE,
                    (uint8_t)RADIO_SSL_FAULT_HOLD_FRAMES,
                    (uint8_t)(RADIO_SSL_FAULT_HOLD_FRAMES>>8),
                    0xa5u^RADIO_SSL_FAULT_PHASE^(uint8_t)RADIO_SSL_FAULT_HOLD_FRAMES^
                        (uint8_t)(RADIO_SSL_FAULT_HOLD_FRAMES>>8)};
                byte=marker[radio_ssl_fault_marker_pos-8u];
            }
            if(UzenetPlatformUartTryPut(byte))++radio_ssl_fault_marker_pos;
        }
        PORTD&=(uint8_t)~_BV(PD3);
        if((uint16_t)(client_frame_clock-radio_ssl_fault_since)<RADIO_SSL_FAULT_HOLD_FRAMES)
            DDRD|=_BV(PD3);
        else{DDRD&=(uint8_t)~_BV(PD3);radio_ssl_fault_state=2u;}
    }
}
#endif
#endif
