/* Reload the preplanned initial cache between rendered fields. Interrupts
 * remain enabled: the blank-line kernel/mixer does not use SPI and preserves
 * the foreground transfer registers. Caller gates rendering until complete.
 * Neither source input nor executable flash is modified.
 */
.section .text.spy_mux_cache_reset,"ax",@progbits
.global spy_mux_cache_reset
spy_mux_cache_reset:
    ldi r24,1
    ldi r22,0x7c
    ldi r23,0x80
    ldi r20,lo8(mux_fg_cache)
    ldi r21,hi8(mux_fg_cache)
    ldi r18,lo8(1571)
    ldi r19,hi8(1571)
    call SpiRamReadInto
    lds r24,mux_reset_calls
    inc r24
    sts mux_reset_calls,r24
    ret
