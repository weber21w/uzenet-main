/* Expand one sequential SPI sparse row into exactly 128 pair indexes.
 * r25:r24=128-byte destination; return r24=0, r22=raw bytes consumed (68..132).
 * Preserves r1-r17/X/Y; clobbers r0/r18/r19/r22/r24/Z/flags. r1 must be zero.
 * Caller starts a pending sequential read and owns SPI. Every SPDR read is
 * eighteen clocks after the previous read, including mask/cell boundaries.
 * Accepts all 32-bit masks; native field production separately limits FG to16.
 * Both BG and composite cells produce four indexes. No LUT, source state,
 * external memory or program-flash writes. Not an overlapping raster itself.
 */
#include <avr/io.h>
.macro PAIR_SHIFT_MASK
    lsr r7
    ror r6
    ror r5
    ror r4
.endm
.macro PAIR_FG_BYTE
    in r18,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st Z+,r18
    inc r22
.endm
.macro PAIR_BG_BYTE
    in r18,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    mov r19,r18
    andi r19,15
    st Z+,r19
    swap r18
    andi r18,15
    st Z+,r18
    inc r22
.endm
.section .text.spy_sparse_pairs_read,"ax",@progbits
.global spy_sparse_pairs_read
spy_sparse_pairs_read:
    .irp n,4,5,6,7,16
    push r\n
    .endr
    movw r30,r24
    ldi r16,32
    ldi r22,4
    .rept 5
    nop
    .endr
    .irp n,4,5,6
    in r\n,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    .rept 16
    nop
    .endr
    .endr
    in r7,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    PAIR_SHIFT_MASK
    .rept 9
    nop
    .endr
.Lpair_select:
    brcs .Lpair_fg
    rjmp .Lpair_bg
.Lpair_fg:
    nop
    PAIR_FG_BYTE
    /* ANDI, SWAP, INC, DEC, loads and stores preserve carry. Prepare the
     * next cell's carry here, then retain it until the next selector. */
    PAIR_SHIFT_MASK
    .rept 9
    nop
    .endr
    .rept 2
    PAIR_FG_BYTE
    .rept 13
    nop
    .endr
    .endr
    PAIR_FG_BYTE
    .rept 6
    nop
    .endr
    dec r16
    breq .Lpair_fg_done
    rjmp .Lpair_select
.Lpair_fg_done:
    rjmp .Lpair_done
.Lpair_bg:
    PAIR_BG_BYTE
    PAIR_SHIFT_MASK
    .rept 3
    nop
    .endr
    PAIR_BG_BYTE
    dec r16
    breq .Lpair_bg_done
    rjmp .Lpair_select
.Lpair_bg_done:
    rjmp .Lpair_done
.Lpair_done:
    .irp n,16,7,6,5,4
    pop r\n
    .endr
    clr r24
    ret
