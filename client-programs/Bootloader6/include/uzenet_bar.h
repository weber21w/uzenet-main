/* Experimental BL6 progress mailbox helper. GPL-3.0-or-later.
 * Requires the TEXTURED_BAR candidate, NOT the current production BL6.
 * Caller must have detected >=128 KiB SPI RAM and initialized the SPI bus
 * (including the SD card). Interrupt handlers must not access SPI.
 * Publish immediately before an ordinary SD Bootld_Request.
 */
#ifndef UZENET_BAR_H
#define UZENET_BAR_H
#include <avr/io.h>
#include <stdint.h>

#define UZENET_BAR_ADDRESS 0x1FF00UL
#define UZENET_BAR_SIZE 29

static inline uint8_t uzenet_bar_spi(uint8_t value) {
    SPDR=value;
    while (!(SPSR & _BV(SPIF))) {}
    return SPDR;
}
static inline void uzenet_bar_write(uint8_t offset) {
    PORTA &= ~_BV(PA4);
    uzenet_bar_spi(2);
    uzenet_bar_spi(1);
    uzenet_bar_spi(0xFF);
    uzenet_bar_spi(offset);
}
/* row: 0..23 (8-pixel positions), height: 1..8. Pattern bytes use bits
 * 7..2 from left to right, repeated across the 228-pixel display width.
 * RGB332 colors are R in bits 2..0, G in 5..3, B in 7..6. */
static inline uint8_t UzenetPrepareLoadingBar(uint8_t row, uint8_t height,
        uint8_t foreground, uint8_t background,
        const uint8_t filled[8], const uint8_t empty[8]) {
    if (row>=24 || !height || height>8) return 0;
    PORTD |= _BV(PD6);             /* SD deselected */
    PORTA |= _BV(PA4);
    DDRA |= _BV(PA4);
    SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0);
    SPSR=_BV(SPI2X);              /* SD-compatible fCPU/8 */
    (void)SPSR; (void)SPDR;
    PORTA &= ~_BV(PA4);
    uzenet_bar_spi(1); uzenet_bar_spi(0x40); /* sequential mode */
    PORTA |= _BV(PA4);
    uzenet_bar_write(0);
    uzenet_bar_spi(0); uzenet_bar_spi(0); /* invalidate before changing data */
    uzenet_bar_spi(row);
    uzenet_bar_spi(foreground); uzenet_bar_spi(background);
    for (uint8_t i=0;i<8;i++) uzenet_bar_spi(i<height?filled[i]&0xFC:0);
    for (uint8_t i=0;i<8;i++) uzenet_bar_spi(i<height?empty[i]&0xFC:0);
    for (uint8_t i=0;i<8;i++) uzenet_bar_spi(i<height?0xFF:0);
    PORTA |= _BV(PA4);
    uzenet_bar_write(0);
    uzenet_bar_spi('B'); uzenet_bar_spi('R'); /* publish only complete data */
    PORTA |= _BV(PA4);
    return 1;
}
#endif
