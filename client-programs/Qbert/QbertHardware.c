/* UzeSonic16 scanout scheduling, with two SNES pads and silent PWM. */
#include "QbertCoproc.h"
#include <avr/io.h>
#include <avr/interrupt.h>

extern volatile u8 g_cp_receiving;
extern u8 g_row_io[128];
static void WaitLine(u16 target) {
    u16 poll=target>24?target-24:0;
    while(TCNT1<poll) {
        if(UCSR0A&_BV(RXC0)) {
            u8 h=g_uart_rx_head;
            g_uart_rx_buf[h]=UDR0;g_uart_rx_head=h+1;
        }
    }
    while(TCNT1<target){}
}
void isr_blank_line_c(void) {
    u16 line=g_scanline;
    if(g_cp_receiving) {
        if(line>=16 && line<250 && (u8)(g_uart_rx_tail-g_uart_rx_head-1)>48)
            DDRA|=_BV(PA7);
        else DDRA&=~_BV(PA7);
    }
    if(line<9) {
        if(line<3||line>=6) {
            WaitLine(167);PORTB|=_BV(PB0);
            WaitLine(1009);PORTB&=~_BV(PB0);
            WaitLine(1077);PORTB|=_BV(PB0);
        } else {
            WaitLine(882);PORTB|=_BV(PB0);
            WaitLine(1018);PORTB&=~_BV(PB0);
            WaitLine(1782);PORTB|=_BV(PB0);
        }
    }
    if(line==250)g_vb_start_cnt++;
    if(++line>=262){line=0;g_vblank_flag=1;g_frame_counter++;}
    g_scanline=line;
}
void WaitVsync(u8 n) {
    while(n--){u16 start=GetVsyncCounter();while(GetVsyncCounter()==start){}}
}
u16 GetVsyncCounter(void) {
    u8 s=SREG;cli();u16 n=g_frame_counter;SREG=s;return n;
}
static u8 PadClock(u16 *line,u16 *timer) {
    u8 saved=SREG;cli();
    u16 t=TCNT1,l=g_scanline;
    u8 pending=TIFR1&_BV(OCF1A);
    SREG=saved;
    /* A wrapped timer whose scanline interrupt has not run has no matching
     * software line count yet. The atomic snapshot takes only 11 clocks;
     * output stores stay outside it, so no end-of-line exclusion is needed. */
    if(pending)return 0;
    *line=l;*timer=t;return 1;
}
static void PadWait(u16 minimum_cycles) {
    u16 start,line;
    while(!PadClock(&line,&start)){}
    for(;;){
        QbertUartPoll();
        QbertCoprocIdleWork();
        u16 now,current;
        if(!PadClock(&current,&now))continue;
        u16 elapsed=now-start;
        if(current!=line){
            u16 lines=current>=line?current-line:current+262-line;
            if(lines>1 || now>=start)return;
            elapsed=now+1820-start;
        }
        if(elapsed>=minimum_cycles)return;
    }
}
u16 ReadJoypad(u8 player) {
    static u16 pads[2],sample_field;
    static u8 valid;
    u16 field=GetVsyncCounter();
    if(valid&&field==sample_field)return pads[player!=0];
    u16 a=0,b=0;
    /* SNES idles CLK high. Raising LATCH with CLK low is an UzeBus
     * START and can switch the second port into keyboard mode. */
    PORTA|=_BV(PA3);
    PORTA|=_BV(PA2);
    PadWait(344);
    PORTA&=~_BV(PA2);PadWait(172);
    for(u8 i=0;i<12;i++) {
        PORTA&=~_BV(PA3);PadWait(172);
        u8 pins=PINA;
        if(!(pins&_BV(PA0)))a|=(u16)1<<i;
        if(!(pins&_BV(PA1)))b|=(u16)1<<i;
        PORTA|=_BV(PA3);PadWait(172);
    }
    pads[0]=a;pads[1]=b;sample_field=field;valid=1;
    return pads[player!=0];
}
void QbertUartQueue(u8 byte) {
    u8 head=g_uart_tx_head,next=(head+1)&(UART_TX_BUFFER_SIZE-1);
    while(next==g_uart_tx_tail)QbertUartPoll();
    g_row_io[head*2+1]=byte;
    __asm__ __volatile__("" ::: "memory");
    g_uart_tx_head=next;
    if(!(next&3))QbertUartPoll();
}
void QbertUartSettle(void) {
    /* PA7 has just stopped the peer. Drain its <=12 bytes already on the
     * wire before controller/game work or a VSync wait can leave UDR idle. */
    QbertUartPoll();
    u16 line,start;
    while(!PadClock(&line,&start))QbertUartPoll();
    for(;;){
        QbertUartPoll();
        QbertCoprocIdleWork();
        u16 current,now;
        if(!PadClock(&current,&now))continue;
        u16 lines=current>=line?current-line:current+262-line;
        if(lines>=3 || (u16)(now-start+lines*1820)>=2750)break;
    }
    QbertUartPoll();
}
void InitUartRxBuffer(void) {g_uart_rx_head=g_uart_rx_tail=0;while(UCSR0A&_BV(RXC0))(void)UDR0;}
void InitUartTxBuffer(void) {g_uart_tx_head=g_uart_tx_tail=0;}
u8 UartSendChar(u8 b) {
    QbertUartPoll();
    if(g_uart_tx_head!=g_uart_tx_tail)return 1;
    if(!(UCSR0A&_BV(UDRE0)))return 1;
    UCSR0A|=_BV(TXC0);UDR0=b;return 0;
}
s16 UartReadChar(void) {
    if(g_uart_rx_head==g_uart_rx_tail)return -1;
    u8 v=g_uart_rx_buf[g_uart_rx_tail];g_uart_rx_tail++;return v;
}
void QbertHardwareInit(void) {
    cli();DDRC=255;PORTC=0;
    DDRB|=_BV(PB0);PORTB|=_BV(PB0);
    DDRA|=_BV(PA2)|_BV(PA3);
    DDRA&=~(_BV(PA0)|_BV(PA1)|_BV(PA7));
    PORTA= (PORTA&~(_BV(PA2)|_BV(PA3)|_BV(PA7)))|_BV(PA0)|_BV(PA1);
    DDRD&=~_BV(PD3);PORTD&=~_BV(PD3);
    DDRD|=_BV(PD7);TCCR2A=_BV(COM2A1)|_BV(WGM21)|_BV(WGM20);
    TCCR2B=_BV(CS20);OCR2A=128;
    spiram_hw_init();g_video_enable=1;
    TCCR1A=0;TCCR1B=_BV(WGM12)|_BV(CS10);OCR1A=1819;TCNT1=0;
    TIMSK1=_BV(OCIE1A);sei();
}
