/* Native producer-side interleaving for the fixed 84-byte raster body.
 * r25:r24=278-byte workspace; r22=refill length. Inputs: BG64 at192,
 * original FG mask4 at128, refill20..35 at132. Output: stream84 at0.
 * BG underneath an FG cell is ignored; that cell lives in the compact cache.
 * Return r24=status0, r22=84; invalid mask/count returns1/0 with workspace
 * unchanged. The <=16 mask bound follows first-eight source sprite admission,
 * not a field-wide RAM tile quota. Preserve r2-r17/Y/r1=0; clobber other regs.
 * No SPI, I/O, static state, palette conversion or source-game side effects.
 */
#include "sparse_config.h"
.section .text.spy_mux_interleave,"ax",@progbits
.global spy_mux_interleave
spy_mux_interleave:
    SPARSE_ENTER
    mov r6,r22
    SPARSE_PTR r30,r31,128
    ld r2,Z+
    ld r3,Z+
    ld r4,Z+
    ld r5,Z
    movw r18,r2
    movw r20,r4
    ldi r16,32
    clr r17
    clr r25
.Lmux_interleave_count:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Lmux_interleave_count_next
    inc r17
    sbrc r16,0
    rjmp .Lmux_interleave_count_next
    cpi r16,32
    breq .Lmux_interleave_count_next
    inc r25
.Lmux_interleave_count_next:
    dec r16
    brne .Lmux_interleave_count
    cpi r17,17
    brlo .Lmux_interleave_mask_ok
    rjmp .Lmux_interleave_bad
.Lmux_interleave_mask_ok:
    subi r25,lo8(-20)
    cp r25,r6
    breq .Lmux_interleave_length_ok
    rjmp .Lmux_interleave_bad
.Lmux_interleave_length_ok:
    SPARSE_PTR r26,r27,192
    SPARSE_PTR r28,r29,132
    movw r30,r14
    ldi r16,32
.Lmux_interleave_cell:
    lsr r5
    ror r4
    ror r3
    ror r2
    brcs .Lmux_interleave_fg
    ld r18,X+
    st Z+,r18
    ld r18,X+
    st Z+,r18
    sbrc r16,0
    rjmp .Lmux_interleave_refill
    rjmp .Lmux_interleave_next
.Lmux_interleave_fg:
    adiw r26,2
    cpi r16,32
    breq .Lmux_interleave_first_fg
    sbrc r16,0
    rjmp .Lmux_interleave_odd_fg
    ld r18,Y+
    st Z+,r18
    st Z+,r1
    rjmp .Lmux_interleave_next
.Lmux_interleave_odd_fg:
    st Z+,r1
    st Z+,r1
    rjmp .Lmux_interleave_refill
.Lmux_interleave_first_fg:
    st Z+,r1
    st Z+,r1
    rjmp .Lmux_interleave_next
.Lmux_interleave_refill:
    ld r18,Y+
    st Z+,r18
.Lmux_interleave_next:
    dec r16
    brne .Lmux_interleave_cell
    .rept 4
    ld r18,Y+
    st Z+,r18
    .endr
    clr r24
    ldi r22,84
    SPARSE_LEAVE
.Lmux_interleave_bad:
    ldi r24,1
    clr r22
    SPARSE_LEAVE
