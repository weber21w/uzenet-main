/* Experimental direct 4bpp tile upload into the existing striped RAM cache.
 * Source bytes are already pair-encoded by the asset exporter. No palette
 * lookup, temporary image buffer, static SRAM, or saved-register frame.
 * C ABI: bank r24, address r23:r22, cache slot r20 (0..39 in current
 * layout, 0..63 when linked against the experimental page-aligned cache).
 * Requires foreground ownership of SPI and the RAM cache, as current Stamp.
 * The loop clocks one extra, discarded byte after the final tile byte.
 */
#include <avr/io.h>
#include "cache-layout.h"
#include "spi-wait.h"
.section .text,"ax",@progbits
.global FullColorTileLoad
.type FullColorTileLoad,@function
FullColorTileLoad:
    ldi r18,4
    mul r20,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(s240_cache))
    sbci r27,hi8(-(s240_cache))
#ifdef FC_SHARED_STREAM_BEGIN
    /* Same address/ownership ABI. Begin leaves the first byte ready and
     * preserves X; the row cadence below remains unchanged. */
    call FullColorStreamBegin
    ldi r18,8
#else
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r25,3
    out _SFR_IO_ADDR(SPDR),r25
    fc_spi_wait 16
    out _SFR_IO_ADDR(SPDR),r24
    fc_spi_wait 16
    out _SFR_IO_ADDR(SPDR),r23
    fc_spi_wait 16
    out _SFR_IO_ADDR(SPDR),r22
    fc_spi_wait 15
    ldi r18,8
    out _SFR_IO_ADDR(SPDR),r1
    .rept 3
    rjmp .
    .endr
    nop
#endif
.Lcolor_row:
    .rept 4
    rjmp .
    .endr
    nop
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X+,r24
    .rept 2
        fc_spi_wait 14
        in r24,_SFR_IO_ADDR(SPDR)
        out _SFR_IO_ADDR(SPDR),r1
        st X+,r24
    .endr
    fc_spi_wait 14
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X,r24
    subi r26,3
    inc r27
    dec r18
    brne .Lcolor_row
    fc_spi_wait 10
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.size FullColorTileLoad,.-FullColorTileLoad

/* Shared with sequential overlay streams. r25 is caller-scratch; SRAM
 * buffers, source address, destination X and row count r18 stay intact. */
.global FullColorSpiWait
.type FullColorSpiWait,@function
FullColorSpiWait:
1:  dec r25
    brne 1b
    ret
.size FullColorSpiWait,.-FullColorSpiWait
