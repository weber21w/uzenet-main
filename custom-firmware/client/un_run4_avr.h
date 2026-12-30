#ifndef UN_RUN4_AVR_H
#define UN_RUN4_AVR_H
/* COPROC_FB_PACK_RUN4 lines straight into SPI RAM (ATmega644, SPI at F_CPU/2).
 *
 * The packed reply is already in SRAM; the picture never is. Rows that follow each
 * other in SPI RAM share one sequential write:
 *
 *   chip select low; send the write command and every address byte except the last;
 *   ucp_run4_spi_begin(last_address_byte);
 *   for each line: src = ucp_run4_spi_line(src, raw_stride);
 *   ucp_run4_spi_end();                   (then chip select high)
 *
 * A byte is left shifting between calls, so decoding overlaps the transfer: 18 cycles per
 * byte inside a run. raw_stride is 1..127. The decoder writes exactly raw_stride bytes per
 * line for any input, but reads up to 2 * raw_stride + 2 source bytes on a damaged packet;
 * check the CRC or compare the returned pointer with the end of the reply. */
#include <avr/io.h>
#include <stdint.h>

static inline void ucp_run4_spi_begin(uint8_t last_address_byte) {
    SPDR = last_address_byte;
}

static inline void ucp_run4_spi_end(void) {
    while (!(SPSR & _BV(SPIF))) {}
    (void)SPDR;
}

#define UCP_RUN4_POLL \
    "in   __tmp_reg__, %[spsr]\n\t" \
    "sbrs __tmp_reg__, %[spif]\n\t" \
    "rjmp .-6\n\t"

static __attribute__((noinline, unused))
const uint8_t *ucp_run4_spi_line(const uint8_t *src, uint8_t raw_stride) {
    uint8_t left = (uint8_t)(raw_stride << 1), odd = 0, half = 0, n, v, b;
    __asm__ __volatile__ (
        "rjmp 8f\n"
        /* next run: n = pixels, v = color in both nibbles */
        "1:\n\t"
        "ld   %[b], %a[p]+\n\t"
        "mov  %[n], %[b]\n\t"
        "andi %[n], 0x0F\n\t"
        "eor  %[b], %[n]\n\t"
        "mov  %[v], %[b]\n\t"
        "swap %[v]\n\t"
        "or   %[v], %[b]\n\t"
        "cpi  %[n], 0x0F\n\t"
        "brne 2f\n\t"
        "ld   %[n], %a[p]+\n\t"
        "tst  %[n]\n\t"
        "breq 7f\n"
        "2:\n\t"
        "subi %[n], 1\n\t"               /* 0 (rest of line) wraps to 255 */
        "cp   %[n], %[left]\n\t"
        "brlo 3f\n\t"
        "mov  %[n], %[left]\n\t"
        "dec  %[n]\n"
        "3:\n\t"
        "inc  %[n]\n\t"
        "sub  %[left], %[n]\n\t"
        "sbrs %[odd], 0\n\t"
        "rjmp 4f\n\t"
        /* finish the byte whose left pixel is waiting */
        "mov  %[b], %[v]\n\t"
        "andi %[b], 0x0F\n\t"
        "or   %[b], %[half]\n\t"
        UCP_RUN4_POLL
        "out  %[spdr], %[b]\n\t"
        "clr  %[odd]\n\t"
        "dec  %[n]\n\t"
        "breq 8f\n"
        "4:\n\t"
        "lsr  %[n]\n\t"
        "brcc 5f\n\t"
        "inc  %[odd]\n\t"
        "mov  %[half], %[v]\n\t"
        "andi %[half], 0xF0\n"
        "5:\n\t"
        "tst  %[n]\n\t"
        "breq 8f\n\t"
        UCP_RUN4_POLL
        "out  %[spdr], %[v]\n\t"
        "dec  %[n]\n\t"
        "breq 8f\n"
        "6:\n\t"                         /* 18 cycles per byte */
        "rjmp .+0\n\t" "rjmp .+0\n\t" "rjmp .+0\n\t"
        "rjmp .+0\n\t" "rjmp .+0\n\t" "rjmp .+0\n\t"
        "nop\n\t"
        "dec  %[n]\n\t"
        "breq 9f\n\t"
        "out  %[spdr], %[v]\n\t"
        "rjmp 6b\n"
        "9:\n\t"                         /* re-arm SPIF: read it well after it was set */
        "in   __tmp_reg__, %[spsr]\n\t"
        "out  %[spdr], %[v]\n"
        "8:\n\t"
        "tst  %[left]\n\t"
        "brne 1b\n\t"
        "rjmp 12f\n"
        /* length byte 0: the whole line is unpacked */
        "7:\n\t"
        "cp   %[left], %[total]\n\t"
        "brne 2b\n\t"
        "lsr  %[left]\n"
        "10:\n\t"
        "ld   %[b], %a[p]+\n\t"
        UCP_RUN4_POLL
        "out  %[spdr], %[b]\n\t"
        "dec  %[left]\n\t"
        "brne 10b\n"
        "12:\n\t"
        : [p] "+&e" (src), [left] "+&d" (left), [odd] "+&r" (odd), [half] "+&d" (half),
          [n] "=&d" (n), [v] "=&r" (v), [b] "=&d" (b)
        : [total] "r" ((uint8_t)(raw_stride << 1)),
          [spdr] "I" (_SFR_IO_ADDR(SPDR)), [spsr] "I" (_SFR_IO_ADDR(SPSR)), [spif] "I" (SPIF)
        : "cc"
    );
    return src;
}
#undef UCP_RUN4_POLL

#endif
