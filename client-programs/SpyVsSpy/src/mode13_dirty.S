/* Raster uses no SPI. Foreground transactions may remain selected across a
 * physical field. Only changed source NT writes invalidate the tile scene. */
#include "mode13_config.h"
.section .text.__wrap_SpiRamWriteU8,"ax",@progbits
.global __wrap_SpiRamWriteU8
__wrap_SpiRamWriteU8:
    cpi r24,1
    brne .Lm13_write
    cpi r23,0x50
    brlo .Lm13_write
    cpi r23,0x58
    brsh .Lm13_write
    push r24
    call __real_SpiRamReadU8
    cp r24,r20
    pop r24
    breq .Lm13_write
    ldi r25,1
    sts spy_m13_bg_dirty,r25
.Lm13_write:
    jmp __real_SpiRamWriteU8
.section .text.__wrap_SpiRamWriteFrom,"ax",@progbits
.global __wrap_SpiRamWriteFrom
__wrap_SpiRamWriteFrom:
    cpi r24,1
    brne .Lm13_bulk
    cpi r23,0x50
    brlo .Lm13_bulk
    cpi r23,0x58
    brsh .Lm13_bulk
    ldi r25,1
    sts spy_m13_bg_dirty,r25
.Lm13_bulk:
    jmp __real_SpiRamWriteFrom
