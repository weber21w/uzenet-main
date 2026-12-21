/* Exact-cycle raster padding. X and r24 are scratch at these call sites;
 * keep r25 intact because gameplay stores fine Y there. Long waits use a
 * single 16-bit loop rather than repeated 8-bit loops. */
#ifndef FC_RASTER_WAIT_H
#define FC_RASTER_WAIT_H
#ifndef FC_DISPATCH_CYCLES
#define FC_DISPATCH_CYCLES 0
#endif
.macro fc_wait cycles
    .if (\cycles) < 0
    .error "Raster setup exceeds its first-HSYNC cycle allowance"
    .endif
    .if (\cycles) >= 768
    ldi r26,lo8(((\cycles)-1)/4)
    ldi r27,hi8(((\cycles)-1)/4)
1:  sbiw r26,1
    brne 1b
    .rept ((\cycles)-1)%4/2
    rjmp .
    .endr
    .rept ((\cycles)-1)%2
    nop
    .endr
    .else
    .if (\cycles)/3
    ldi r24,(\cycles)/3
2:  dec r24
    brne 2b
    .endif
    .rept ((\cycles)%3)/2
    rjmp .
    .endr
    .rept ((\cycles)%3)%2
    nop
    .endr
    .endif
.endm
#endif
