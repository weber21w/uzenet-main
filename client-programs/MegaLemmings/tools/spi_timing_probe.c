/* Link with bootstream.s exported mlboot_spi_sd/mlboot_rx symbols in a test
 * copy. Run on strict CUzeboxEX; spi_probe_result == 0xa5 means success.
 * No kernel/interrupts: Timer1 measures the actual polled SPI transfer. */
#include <avr/io.h>
#include <util/delay_basic.h>

volatile unsigned char spi_probe_result;
volatile unsigned int spi_probe_elapsed;
__attribute__((noinline, noreturn)) void spi_probe_done(void) {
    for (;;) __asm__ volatile("nop");
}
#define CHECK(c, n) do { if (!(c)) { spi_probe_result=(n); spi_probe_done(); } } while (0)

int main(void) {
    PORTA |= _BV(PA4); DDRA |= _BV(PA4);
    PORTD |= _BV(PD6); DDRD |= _BV(PD6);
    DDRB |= _BV(PB4) | _BV(PB5) | _BV(PB7);
    SPCR = _BV(SPE) | _BV(MSTR); SPSR = _BV(SPI2X);
    TCCR1B = _BV(CS10);

    /* Leave SPIF set, exactly as the timed RAM renderer does. */
    SPDR=0xff; _delay_loop_1(30);
    __asm__ volatile("call mlboot_spi_sd" ::: "r0", "r30");
    CHECK(!(SPSR & (_BV(SPIF) | _BV(WCOL))), 1);

    /* Also exercise rx independently with an unobserved old completion.
     * The SD byte takes 64 clocks; a stale-flag return takes far less. */
    SPDR=0xff; _delay_loop_1(30);
    unsigned int start=TCNT1;
    __asm__ volatile("ldi r26,0xff\n\tcall mlboot_rx" ::: "r0", "r24", "r26");
    spi_probe_elapsed=TCNT1-start;
    CHECK(spi_probe_elapsed>=64, 2);
    CHECK(!(SPSR & (_BV(SPIF) | _BV(WCOL))), 3);
    spi_probe_result=0xa5;
    spi_probe_done();
}
