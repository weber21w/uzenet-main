/* Foreground SPI ownership for immutable pixel scanout. Burst at most32
 * bytes, beginning at least two HSYNC periods before the raster can enter.
 * Sync interrupts remain enabled. No chip selection survives a raster entry.
 * Only the explicit resident-source adapter maps canonical CPU reads/writes.
 */
#include <avr/io.h>
#include <defines.h>
#include "resident_state.h"
.section .bss
.global spy_owned_resident_valid,spy_owned_bg_dirty,spy_owned_oam_dirty,spy_owned_palette_dirty
spy_owned_resident_valid: .skip 1
spy_owned_bg_dirty: .skip 1
spy_owned_oam_dirty: .skip 1
spy_owned_palette_dirty: .skip 1
.section .text.spy_owned_spi_wait,"ax",@progbits
.global spy_owned_spi_wait
spy_owned_spi_wait:
    push r18
    push r19
    push r25
.Lowned_gate:
    lds r18,render_lines_count
    tst r18
    breq .Lowned_allowed
    lds r18,sync_phase
    tst r18
    breq .Lowned_allowed
    ldi r25,SYNC_HSYNC_PULSES
    lds r19,first_render_line
    sub r25,r19
    lds r18,sync_pulse
    cp r18,r25
    brlo .Lowned_allowed
    subi r25,lo8(-2)
    cp r18,r25
    brlo .Lowned_gate
.Lowned_allowed:
    pop r25
    pop r19
    pop r18
    ret
/* Return carry clear for mapped canonical source RAM. Preserve r18/X. */
.Lowned_resident:
    push r18
    lds r18,spy_owned_resident_valid
    tst r18
    breq .Lowned_not_resident
    cpi r24,1
    brne .Lowned_not_resident
    cpi r23,8
    brsh .Lowned_not_resident
    pop r18
    clc
    ret
.Lowned_not_resident:
    pop r18
    sec
    ret
.section .text.__wrap_SpiRamReadU8,"ax",@progbits
.global __wrap_SpiRamReadU8
__wrap_SpiRamReadU8:
    rcall .Lowned_resident
    brcs .Lowned_external_read
    push r26
    push r27
    movw r26,r22
    subi r26,lo8(-SPY_RESIDENT_STATE_BASE)
    sbci r27,hi8(-SPY_RESIDENT_STATE_BASE)
    ld r24,X
    pop r27
    pop r26
    clr r25
    ret
.Lowned_external_read:
    call spy_owned_spi_wait
    jmp __real_SpiRamReadU8
.section .text.__wrap_SpiRamWriteU8,"ax",@progbits
.global __wrap_SpiRamWriteU8
__wrap_SpiRamWriteU8:
    rcall .Lowned_resident
    brcs .Lowned_external_write
    push r26
    push r27
    movw r26,r22
    subi r26,lo8(-SPY_RESIDENT_STATE_BASE)
    sbci r27,hi8(-SPY_RESIDENT_STATE_BASE)
    st X,r20
    pop r27
    pop r26
    ret
.Lowned_external_write:
    /* PPU writes of an unchanged byte retain source bus order, but do not
     * invalidate an immutable presentation. Compare only actual NT/palette. */
    cpi r24,1
    brne .Lowned_changed_byte
    cpi r23,0x50
    brlo .Lowned_changed_byte
    cpi r23,0x58
    brlo .Lowned_compare_byte
    brne .Lowned_changed_byte
    cpi r22,0x20
    brsh .Lowned_changed_byte
.Lowned_compare_byte:
    push r24
    call spy_owned_spi_wait
    call __real_SpiRamReadU8
    cp r24,r20
    pop r24
    breq .Lowned_unchanged_byte
.Lowned_changed_byte:
    rcall .Lowned_mark_write
.Lowned_unchanged_byte:
    call spy_owned_spi_wait
    jmp __real_SpiRamWriteU8
/* Classification is only presentation invalidation, not source timing. */
.Lowned_mark_write:
    push r18
    cpi r24,1
    brne .Lowned_mark_done
    ldi r18,1
    cpi r23,0x50
    brlo .Lowned_mark_done
    cpi r23,0x58
    brlo .Lowned_mark_bg
    breq .Lowned_mark_page58
    cpi r23,0x59
    brne .Lowned_mark_done
    cpi r22,0x24
    brlo .Lowned_mark_oam
    rjmp .Lowned_mark_done
.Lowned_mark_page58:
    cpi r22,0x20
    brlo .Lowned_mark_palette
    breq .Lowned_mark_done
    cpi r22,0x24
    brlo .Lowned_mark_done
.Lowned_mark_oam:
    sts spy_owned_oam_dirty,r18
    rjmp .Lowned_mark_done
.Lowned_mark_palette:
    sts spy_owned_palette_dirty,r18
    rjmp .Lowned_mark_done
.Lowned_mark_bg:
    call spy_owned_mark_nt
.Lowned_mark_done:
    pop r18
    ret
.macro OWNED_BULK name,kind
.section .text.\name,"ax",@progbits
.global \name
\name:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r20
    push r21
    push r22
    push r23
    push r24
    push r28
    push r29
    movw r12,r20
    movw r14,r22
    movw r16,r18
    mov r28,r24
    ldi r29,\kind
    rjmp .Lowned_bulk_loop
.endm
OWNED_BULK __wrap_SpiRamReadInto,0
OWNED_BULK __wrap_SpiRamWriteFrom,1
.section .text.spy_owned_bulk,"ax",@progbits
.Lowned_bulk_loop:
    mov r18,r16
    or r18,r17
    breq .Lowned_bulk_done
    ldi r18,32
    tst r17
    brne .Lowned_bulk_count
    cp r16,r18
    brsh .Lowned_bulk_count
    mov r18,r16
.Lowned_bulk_count:
    push r18
    clr r19
    movw r20,r12
    movw r22,r14
    mov r24,r28
    tst r29
    breq .Lowned_bulk_read
    rcall .Lowned_mark_write
    cpi r24,1
    brne .Lowned_bulk_not_nt
    cpi r23,0x50
    brlo .Lowned_bulk_not_nt
    cpi r23,0x58
    brsh .Lowned_bulk_not_nt
    call spy_owned_mark_all_bg
.Lowned_bulk_not_nt:
    call spy_owned_spi_wait
    call __real_SpiRamWriteFrom
    rjmp .Lowned_bulk_advance
.Lowned_bulk_read:
    call spy_owned_spi_wait
    call __real_SpiRamReadInto
.Lowned_bulk_advance:
    pop r18
    add r12,r18
    adc r13,r1
    add r14,r18
    adc r15,r1
    adc r28,r1
    sub r16,r18
    sbc r17,r1
    rjmp .Lowned_bulk_loop
.Lowned_bulk_done:
    pop r29
    pop r28
    pop r24
    pop r23
    pop r22
    pop r21
    pop r20
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    clr r18
    clr r19
    ret

/* Actual source NT byte -> affected cropped pixel rows. Preserve the kernel
 * SPI ABI, including X/Z and every original source operand register. */
.section .text.spy_owned_mark_nt,"ax",@progbits
.global spy_owned_mark_nt,spy_owned_mark_all_bg
spy_owned_mark_nt:
    push r18
    push r19
    push r26
    push r27
    push r30
    push r31
    mov r18,r23
    andi r18,4
    lds r19,spy_owned_control
    andi r19,1
    lsl r19
    lsl r19
    cp r18,r19
    brne .Lowned_nt_done
    mov r18,r23
    andi r18,3
    cpi r18,3
    brne .Lowned_nt_tile
    cpi r22,0xc0
    brlo .Lowned_nt_tile
    mov r18,r22
    andi r18,0x38
    lsl r18
    lsl r18
    ldi r19,32
    rjmp .Lowned_nt_span
.Lowned_nt_tile:
    .rept 6
    lsl r18
    .endr
    mov r19,r22
    andi r19,0xe0
    lsr r19
    lsr r19
    or r18,r19
    ldi r19,8
.Lowned_nt_span:
    ldi r25,1
    sts spy_owned_bg_dirty,r25
.Lowned_nt_row:
    mov r25,r18
    subi r25,8
    cpi r25,224
    brsh .Lowned_nt_next
    mov r30,r25
    lsr r30
    lsr r30
    lsr r30
    ldi r26,lo8(spy_owned_bg_rows)
    ldi r27,hi8(spy_owned_bg_rows)
    add r26,r30
    adc r27,r1
    mov r30,r25
    andi r30,7
    ldi r31,1
.Lowned_nt_mask:
    tst r30
    breq .Lowned_nt_mask_ready
    lsl r31
    dec r30
    rjmp .Lowned_nt_mask
.Lowned_nt_mask_ready:
    ld r25,X
    or r25,r31
    st X,r25
.Lowned_nt_next:
    inc r18
    dec r19
    brne .Lowned_nt_row
.Lowned_nt_done:
    pop r31
    pop r30
    pop r27
    pop r26
    pop r19
    pop r18
    ret
spy_owned_mark_all_bg:
    push r18
    push r19
    push r26
    push r27
    ldi r18,1
    sts spy_owned_bg_dirty,r18
    ldi r26,lo8(spy_owned_bg_rows)
    ldi r27,hi8(spy_owned_bg_rows)
    ldi r18,28
    ldi r19,255
.Lowned_all_bg_row:
    st X+,r19
    dec r18
    brne .Lowned_all_bg_row
    pop r27
    pop r26
    pop r19
    pop r18
    ret
