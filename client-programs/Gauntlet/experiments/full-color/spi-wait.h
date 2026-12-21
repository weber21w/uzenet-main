/* Foreground-only exact delays. Clobbers r25/flags and temporarily pushes
 * one return PC. The normal HSYNC mixer preserves an active foreground SPI
 * transaction. Do not use from cycle-critical scanout or with live r25.
 * LDI + RCALL + (DEC/BRNE) + RET costs 3*N+7 cycles. */
#ifndef FC_SPI_WAIT_H
#define FC_SPI_WAIT_H
.macro fc_spi_wait cycles
    .if \cycles < 10 || \cycles > 772
    .error "SPI wait requires 10..772 cycles"
    .endif
    ldi r25,(\cycles-7)/3
    rcall FullColorSpiWait
    .rept ((\cycles-7)%3)/2
    rjmp .
    .endr
    .rept ((\cycles-7)%3)%2
    nop
    .endr
.endm
#endif
