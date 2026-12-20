/* Native renderer masks in the132 bytes freed by the192-line map.
 * $0D18..$0D87:896 per-cell damage bits; $0D88..$0D8B: current-row coverage.
 * First-eight source visibility remains in the interval/admission builder.
 * No SPI traffic, displayed pixels or game working-set bytes are borrowed.
 * Private ABI preserves r2..r17/Y. Row r2=1..28, column r3=0..31.
 */
#include "mode13_config.h"
#if SPY_FRAME_HEIGHT == 192
#define DAMAGE 0xd18
#define COVER 0xd88
.section .progmem.spy_frame_bits,"a",@progbits
.Lbits: .byte 1,2,4,8,16,32,64,128
.section .text.spy_frame_flags,"ax",@progbits
.global spy_frame_flags_begin,spy_frame_flags_flush
.global spy_frame_flags_read,spy_frame_flags_write
.global spy_frame_flags_select,spy_frame_flags_cell
spy_frame_flags_begin:
    ldi r26,lo8(DAMAGE)
    ldi r27,hi8(DAMAGE)
    ldi r18,112
.Lclear:
    st X+,r1
    dec r18
    brne .Lclear
spy_frame_flags_flush:
    ret
/* Return the current damage bit in the established renderer flag position. */
spy_frame_flags_read:
    rcall .Ldamage_address
    ld r24,X
    and r24,r19
    breq .Lread_done
    ldi r24,4
.Lread_done:
    ret
spy_frame_flags_write:
    rcall .Ldamage_address
    ld r18,X
    or r18,r19
    st X,r18
    ret
/* Synthesized flags: bit1=current coverage, bit2=changed cell. Old sprite
 * coverage need not be stored: changed old boxes are already damage-marked. */
spy_frame_flags_cell:
    rcall spy_frame_flags_read
    mov r18,r3
    rcall .Lcoverage_address
    ld r18,X
    and r18,r19
    breq .Lcell_done
    ori r24,2
.Lcell_done:
    ret
.Lbit:
    mov r21,r18
    andi r21,7
    ldi r30,lo8(.Lbits)
    ldi r31,hi8(.Lbits)
    add r30,r21
    adc r31,r1
    lpm r19,Z
    lsr r18
    lsr r18
    lsr r18
    ret
.Ldamage_address:
    mov r18,r3
    rcall .Lbit
    mov r21,r2
    dec r21
    lsl r21
    lsl r21
    add r18,r21
    ldi r26,lo8(DAMAGE)
    ldi r27,hi8(DAMAGE)
    add r26,r18
    adc r27,r1
    ret
.Lcoverage_address:
    rcall .Lbit
    ldi r26,lo8(COVER)
    ldi r27,hi8(COVER)
    add r26,r18
    adc r27,r1
    ret
.Lcover_column:
    rcall .Lcoverage_address
    ld r18,X
    or r18,r19
    st X,r18
    ret
/* Build the current row's32 coverage bits once from sprite intervals.
 * This is a conservative candidate mask; admission/transparent pixels/priority
 * are checked by the actual blitter. The32-column mask is held only for this
 * row, rather than transferring full per-cell flags through SPI RAM. */
spy_frame_flags_select:
    ldi r26,lo8(COVER)
    ldi r27,hi8(COVER)
    .rept 4
    st X+,r1
    .endr
    sbrs r5,4
    ret
    push r12
    push r13
    push r16
    mov r12,r2
    lsl r12
    lsl r12
    lsl r12
    mov r13,r12
    ldi r18,7
    add r13,r18
    ldi r24,8
    sbrc r4,5
    ldi r24,16
    clr r16
.Lsprite:
    ldi r26,lo8(SPY_M13_ZP)
    ldi r27,hi8(SPY_M13_ZP)
    add r26,r16
    adc r27,r1
    ld r18,X
    cp r18,r13
    brsh .Lnext_sprite
    add r18,r24
    cp r18,r12
    brlo .Lnext_sprite
    adiw r26,3
    ld r20,X
    mov r18,r20
    lsr r18
    lsr r18
    lsr r18
    rcall .Lcover_column
    mov r18,r20
    andi r18,7
    breq .Lnext_sprite
    mov r18,r20
    lsr r18
    lsr r18
    lsr r18
    inc r18
    cpi r18,32
    brsh .Lnext_sprite
    rcall .Lcover_column
.Lnext_sprite:
    subi r16,lo8(-4)
    brne .Lsprite
    pop r16
    pop r13
    pop r12
    ret
#endif
