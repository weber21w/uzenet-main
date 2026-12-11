/* Headless TLS startup survey. No persistent storage writes.
 * Default: read-only. TEST_BAUD: temporary echo-off / UART_CUR settings.
 * PB0 marks request through terminal response. PB7 emits result pulses:
 * 1=OK, 2=ERROR, 3=timeout, 4=AVR UART receive fault (overrides other result).
 * Both SPI slaves remain deselected; PB7 is only a diagnostic output here.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <stdint.h>

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#if defined(TEST_BAUD) && TEST_BAUD != 9600 && TEST_BAUD != 115200 && TEST_BAUD != 223722
#error Unsupported test baud
#endif

void early_watchdog_off(void) __attribute__((naked, section(".init3")));
void early_watchdog_off(void) { MCUSR = 0; wdt_disable(); }

static uint16_t previous_clock;
static uint32_t ticks;
static uint8_t line_length, terminal, rx_faults;
static char line[8];

static uint32_t now(void) {
    uint16_t clock = TCNT1;
    ticks += (uint16_t)(clock - previous_clock);
    previous_clock = clock;
    return ticks;
}
static void receive(void) {
    uint8_t status = UCSR0A;
    if (!(status & _BV(RXC0))) return;
    uint8_t byte = UDR0;
    rx_faults |= status & (_BV(FE0) | _BV(DOR0) | _BV(UPE0));
    if (byte == '\r') return;
    if (byte == '\n') {
        if (line_length == 2 && line[0]=='O' && line[1]=='K') terminal=1;
        if (line_length == 5 && line[0]=='E' && line[1]=='R' && line[2]=='R'
                && line[3]=='O' && line[4]=='R') terminal=2;
        line_length=0;
    } else if (line_length < sizeof(line)) {
        line[line_length++] = byte;
    } else line_length = 255;
}
static void idle_ms(uint16_t ms) {
    uint32_t end = now() + ((uint32_t)ms * (F_CPU / 1024UL)) / 1000UL;
    while (now() < end) receive();
}
static void send(uint8_t byte) {
    while (!(UCSR0A & _BV(UDRE0))) { receive(); now(); }
    UDR0 = byte;
    receive();
}
static void send_text(const char *text) {
    uint8_t byte;
    UCSR0A = _BV(U2X0) | _BV(TXC0);
    while ((byte=pgm_read_byte(text++))) send(byte);
    while (!(UCSR0A & _BV(TXC0))) { receive(); now(); }
}
static void uart(uint32_t baud) {
    UCSR0B = 0;
    uint16_t divider = (F_CPU + 4UL*baud) / (8UL*baud) - 1;
    UCSR0A = _BV(U2X0) | _BV(TXC0);
    UBRR0H = divider >> 8; UBRR0L = divider;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(TXEN0) | _BV(RXEN0);
    line_length = terminal = rx_faults = 0;
}
static uint8_t command(const char *text) {
    idle_ms(50);
    line_length = terminal = rx_faults = 0;
    PORTB |= _BV(PB0);
    send_text(text);
    uint32_t end = now() + (F_CPU / 1024UL) * 15UL;
    while (!terminal && now() < end) receive();
    PORTB &= ~_BV(PB0);
    uint8_t result = rx_faults ? 4 : (terminal ? terminal : 3);
    for (uint8_t i=0; i<result; ++i) {
        PORTB |= _BV(PB7); idle_ms(1);
        PORTB &= ~_BV(PB7); idle_ms(1);
    }
    idle_ms(100);
    return result == 1;
}


#define CYCLES 6u
static void marker(uint8_t cycle) {
    PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
    UCSR0A = _BV(U2X0) | _BV(TXC0);
    for(uint8_t i=0;i<8;i++)send(0xff);
    send(0xe7);send('T');send('S');send(cycle);send(0xa5^cycle);
    idle_ms(500); DDRD &= (uint8_t)~_BV(PD3);
}
int main(void) {
    cli(); TIMSK0=TIMSK1=TIMSK2=0; TCCR0B=TCCR1B=TCCR2B=0;
    TCCR0A=TCCR1A=TCCR2A=0; UCSR0B=0; SPCR=0;
    PORTA=_BV(PA4); DDRA=_BV(PA4);
    PORTB=_BV(PB4); DDRB=_BV(PB0)|_BV(PB4)|_BV(PB5)|_BV(PB7);
    PORTC=0; DDRC=0xff;
    PORTD=_BV(PD1)|_BV(PD6); DDRD=_BV(PD1)|_BV(PD6)|_BV(PD7);
    TCCR1B=_BV(CS12)|_BV(CS10); TCNT1=0;
    uart(9600);idle_ms(2000);
    for(uint8_t cycle=1;cycle<=CYCLES;++cycle){
        uart(9600);marker(cycle);
        /* Observe untouched saved autoconnect before any AT traffic. */
        idle_ms(20000);
        idle_ms(1100);send_text(PSTR("+++"));idle_ms(1100);
        if(command(PSTR("AT\r\n"))){
            command(PSTR("AT+UNSSL?\r\n"));
            command(PSTR("AT+SYSRAM?\r\n"));
            command(PSTR("AT+UNDIAG?\r\n"));
        }
    }
    PORTD &= (uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
    for(uint8_t i=0;i<8;i++)send(0xff);
    send(0xe7);send('T');send('S');send('D');send('O');send('N');send('E');send(CYCLES);send(0xa5^CYCLES);
    idle_ms(500);DDRD&=(uint8_t)~_BV(PD3);
    for(;;)receive();
}
