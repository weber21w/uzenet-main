/* Native translation of source $930C..$959A (one NMI video request).
 * r25:r24 points to the loaded source zero page. Commit source buffers in
 * canonical SPI RAM before calling; this routine changes zero-page bytes only.
 * Return r24 = selected request bit, or 0. Exactly one request per call, in
 * source priority $40,$80,$02,$04,$08,$10,$20,$01. $84 decrements even if idle.
 *
 * Output is native nametable/palette cache in external work RAM. The current
 * PPU data address and effective PPUMASK are recorded there too. This module
 * does not execute a 6502, drive NES hardware, or run audio. Source OAM DMA,
 * NMI $0C increment, audio $CD06 and the final NMI mask restore are separate
 * responsibilities of the still-unfinished scheduler.
 *
 * r2-r17/Y preserved, r1 remains zero. r18-r27/Z/flags clobbered.
 */
#include <avr/io.h>
#include "ppu_config.h"
.macro GET reg,offset
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    ld \reg,X
.endm
.macro SET offset,reg
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    st X,\reg
.endm
.macro META_ADDRESS offset
    ldi r22,lo8(SPY_PPU_REGISTERS+\offset)
    ldi r23,hi8(SPY_PPU_REGISTERS+\offset)
    ldi r24,hh8(SPY_PPU_REGISTERS+\offset)
.endm
.macro SELECT value,target
    ldi r24,\value
    mov r11,r24
    rjmp \target
.endm
.section .progmem.spy_nmi_outline,"a",@progbits
spy_nmi_outline:
    .incbin "../data/nmi-outline.bin"

.section .text.spy_ppu_tick_930c,"ax",@progbits
.global spy_ppu_tick_930c
spy_ppu_tick_930c:
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
    META_ADDRESS PPU_ADDRESS_LO
    call SpiRamReadU8
    mov r12,r24
    META_ADDRESS PPU_ADDRESS_HI
    call SpiRamReadU8
    andi r24,63
    mov r13,r24
    GET r18,0
    ldi r19,1
    sbrc r18,2
    ldi r19,32
    mov r10,r19                  /* PPUDATA increment, from source PPUCTRL */
    GET r18,0x84
    dec r18
    SET 0x84,r18
    clr r11
    GET r18,7
    sbrc r18,6
    rjmp .Ldisable
    sbrc r18,7
    rjmp .Lenable
    sbrc r18,1
    rjmp .Lbackground_palette
    sbrc r18,2
    rjmp .Lsprite_palette
    sbrc r18,3
    rjmp .Lattributes
    sbrc r18,4
    rjmp .Ltile_queue
    sbrc r18,5
    rjmp .Lclear_outline
    sbrc r18,0
    rjmp .Ldraw_outline
    rjmp .Lfinished

/* $9357/$937D: change the source mask shadow, clearing only this request. */
.Ldisable:
    ldi r24,0x40
    mov r11,r24
    GET r18,0x62
    ldi r19,0xe7
    tst r18
    brne .Ldisable_not_sprites
    ldi r19,0xef
    rjmp .Ldisable_mask
.Ldisable_not_sprites:
    cpi r18,1
    brne .Ldisable_mask
    ldi r19,0xf7
.Ldisable_mask:
    GET r20,1
    and r20,r19
    SET 1,r20
    rcall .Lwrite_mask
    ldi r19,0xbf
    rjmp .Lclear_request
.Lenable:
    ldi r24,0x80
    mov r11,r24
    GET r18,0x62
    ldi r19,0x18
    tst r18
    brne .Lenable_not_sprites
    ldi r19,0x10
    rjmp .Lenable_mask
.Lenable_not_sprites:
    cpi r18,1
    brne .Lenable_mask
    ldi r19,8
.Lenable_mask:
    GET r20,1
    or r20,r19
    SET 1,r20
    rcall .Lwrite_mask
    ldi r19,0x7f
    rjmp .Lclear_request

/* $93A3/$93E5: source palette buffers $0110/$0100, 16 bytes each. */
.Lbackground_palette:
    ldi r24,2
    mov r11,r24
    ldi r28,0x10
    clr r12
    rjmp .Lpalette_common
.Lsprite_palette:
    ldi r24,4
    mov r11,r24
    clr r28
    ldi r24,0x10
    mov r12,r24
.Lpalette_common:
    rcall .Lblank_for_update
    ldi r18,1
    SET 0x83,r18
    SET 0x82,r28
    ldi r24,0x3f
    mov r13,r24
    clr r16
.Lpalette_byte:
    mov r22,r16
    add r22,r28
    ldi r23,1
    ldi r24,1
    call SpiRamReadU8
    mov r20,r24
    rcall .Ldata_write
    inc r16
    cpi r16,16
    brne .Lpalette_byte
    clr r12                     /* $93D4 resets the PPU data address to 0 */
    clr r13
    ldi r19,0xfd
    mov r18,r11
    cpi r18,2
    breq .Lpalette_request
    ldi r19,0xfb
.Lpalette_request:
    rjmp .Lclear_request

/* $9416: publish source $0120..$015F to the first nametable attributes. */
.Lattributes:
    SELECT 8,.Lattributes_selected
.Lattributes_selected:
    rcall .Lblank_for_update
    ldi r24,0xc0
    mov r12,r24
    ldi r24,0x23
    mov r13,r24
#ifdef SPY_RAM13
    /* $9416 publishes a contiguous 64-byte block when increment=1.
     * Source frame semantics do not require byte-at-a-time PPU transfers.
     * Keep the general mirrored/strided path for increment=32. */
    mov r18,r10
    cpi r18,1
    brne .Lattributes_scalar
    rcall .Lattributes_bulk
    ldi r19,0xf7
    rjmp .Lclear_request
.Lattributes_scalar:
#endif
    clr r16
.Lattribute_byte:
    mov r22,r16
    subi r22,lo8(-0x20)
    ldi r23,1
    ldi r24,1
    call SpiRamReadU8
    mov r20,r24
    rcall .Ldata_write
    inc r16
    cpi r16,64
    brne .Lattribute_byte
    ldi r19,0xf7
    rjmp .Lclear_request

#ifdef SPY_RAM13
.Lattributes_bulk:
#ifdef SPY_R13_JOBS
    lds r18,spy_frame_attributes_valid
    tst r18
    breq .Lattributes_copy
    rjmp .Lattributes_cursor
.Lattributes_copy:
#endif
    ldi r18,64
.Lattributes_allocate:
    push r1
    dec r18
    brne .Lattributes_allocate
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    adiw r28,1
    clr r16
.Lattributes_chunk:
    ldi r24,1
    ldi r22,0x20
    add r22,r16
    ldi r23,1
    movw r20,r28
    ldi r18,32
    clr r19
    call SpiRamReadInto
    ldi r24,hh8(SPY_PPU_NAMETABLES+0x3c0)
    ldi r22,lo8(SPY_PPU_NAMETABLES+0x3c0)
    add r22,r16
    ldi r23,hi8(SPY_PPU_NAMETABLES+0x3c0)
    movw r20,r28
    subi r20,lo8(-32)
    sbci r21,hi8(-32)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    movw r26,r28
    movw r30,r28
    adiw r30,32
    ldi r17,32
.Lattributes_compare:
    ld r18,X+
    ld r19,Z+
    cp r18,r19
    brne .Lattributes_changed
    dec r17
    brne .Lattributes_compare
    rjmp .Lattributes_next
.Lattributes_changed:
    ldi r24,hh8(SPY_PPU_NAMETABLES+0x3c0)
    ldi r22,lo8(SPY_PPU_NAMETABLES+0x3c0)
    add r22,r16
    ldi r23,hi8(SPY_PPU_NAMETABLES+0x3c0)
    movw r20,r28
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
.Lattributes_next:
    subi r16,lo8(-32)
    cpi r16,64
    brlo .Lattributes_chunk
    ldi r18,64
.Lattributes_release:
    pop r0
    dec r18
    brne .Lattributes_release
#ifdef SPY_R13_JOBS
    ldi r18,1
    sts spy_frame_attributes_valid,r18
.Lattributes_cursor:
#endif
    clr r12
    ldi r18,0x24
    mov r13,r18
    ret
#endif

/* $943D: source queue records (lo,hi,tile) at $0453+X. Original X wraps
 * at 8 bits; consecutive addresses skip redundant PPUADDR writes. Preserve
 * that distinction when PPUCTRL's increment is 32 or the raw address wraps. */
.Ltile_queue:
    SELECT 0x10,.Lqueue_selected
.Lqueue_selected:
    rcall .Lblank_for_update
    SET 0x85,r1
    SET 0x86,r1
    clr r16
.Lqueue_record:
    GET r18,0x81
    cp r16,r18
    brne .Lqueue_nonempty
    ldi r19,0xef
    GET r18,7
    and r18,r19
    SET 7,r18
    SET 0x81,r1
    rjmp .Lfinished
.Lqueue_nonempty:
    rcall .Lqueue_address_high
    mov r28,r24
    GET r18,0x86
    cp r28,r18
    brne .Lqueue_set_address
    rcall .Lqueue_address_low
    mov r29,r24
    GET r18,0x85
    cp r29,r18
    breq .Lqueue_write
.Lqueue_set_address:
    rcall .Lqueue_address_high
    andi r24,63
    mov r13,r24
    rcall .Lqueue_address_low
    mov r12,r24
.Lqueue_write:
    ldi r22,0x55
    ldi r23,4
    add r22,r16
    adc r23,r1
    ldi r24,1
    call SpiRamReadU8
    mov r20,r24
    rcall .Ldata_write
    rcall .Lqueue_address_low
    subi r24,255
    SET 0x85,r24                /* SET does not preserve the source carry */
    /* Recompute the carry explicitly rather than relying on AVR pointer ops. */
    clr r17
    tst r24
    brne .Lqueue_no_carry
    ldi r17,1
.Lqueue_no_carry:
    rcall .Lqueue_address_high
    add r24,r17
    SET 0x86,r24
    subi r16,lo8(-3)
    rjmp .Lqueue_record
.Lqueue_address_low:
    ldi r22,0x53
    rjmp .Lqueue_address
.Lqueue_address_high:
    ldi r22,0x54
.Lqueue_address:
    ldi r23,4
    add r22,r16
    adc r23,r1
    ldi r24,1
    jmp SpiRamReadU8

/* $948D/$9513: 14 cells in the cap row, then eleven rows of 22 cells.
 * Both retain the source $6C/$6D cursor effects; the draw also retains the
 * last original-ROM outline row pointer in $6E/$6F. */
.Lclear_outline:
    SELECT 0x20,.Lclear_selected
.Lclear_selected:
    rcall .Lblank_for_update
    GET r18,0x0d
    rjmp .Loutline_origin
.Ldraw_outline:
    SELECT 1,.Ldraw_selected
.Ldraw_selected:
    rcall .Lblank_for_update
    GET r18,0xbb
.Loutline_origin:
    ldi r28,0x46
    ldi r29,0x20
    tst r18
    breq .Loutline_origin_ready
    ldi r28,0xe6
    ldi r29,0x21
.Loutline_origin_ready:
    SET 0x6c,r29
    SET 0x6d,r28
    clr r16
.Loutline_row:
    mov r12,r28
    mov r13,r29
    mov r18,r11
    cpi r18,1
    brne .Loutline_row_data_ready
    ldi r30,lo8(spy_nmi_outline)
    ldi r31,hi8(spy_nmi_outline)
    mov r18,r16
    lsl r18
    add r30,r18
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    SET 0x6e,r22
    SET 0x6f,r23
    /* Retain original pointer values in state; use a resident data pointer. */
    subi r22,lo8(0x959b)
    sbci r23,hi8(0x959b)
    ldi r30,lo8(spy_nmi_outline)
    ldi r31,hi8(spy_nmi_outline)
    add r30,r22
    adc r31,r23
.Loutline_row_data_ready:
    clr r17
.Loutline_byte:
    ldi r20,255
    mov r18,r11
    cpi r18,1
    brne .Loutline_store
    lpm r20,Z+
.Loutline_store:
    rcall .Ldata_write
    inc r17
    ldi r18,22
    tst r16
    brne .Loutline_width_ready
    ldi r18,14
.Loutline_width_ready:
    cp r17,r18
    brne .Loutline_byte
    tst r16
    brne .Loutline_increment
    adiw r28,28
    rjmp .Loutline_cursor_ready
.Loutline_increment:
    adiw r28,32
.Loutline_cursor_ready:
    SET 0x6c,r29
    SET 0x6d,r28
    inc r16
    cpi r16,12
    brne .Loutline_row
    mov r18,r11
    cpi r18,1
    brne .Lclear_outline_done
    ldi r18,255
    SET 0x87,r18
    ldi r19,0xfe
    rjmp .Lclear_request
.Lclear_outline_done:
    ldi r19,0xdf
.Lclear_request:
    GET r18,7
    and r18,r19
    SET 7,r18
.Lfinished:
    mov r20,r12
    META_ADDRESS PPU_ADDRESS_LO
    call SpiRamWriteU8
    mov r20,r13
    META_ADDRESS PPU_ADDRESS_HI
    call SpiRamWriteU8
    mov r20,r11
    META_ADDRESS PPU_LAST_REQUEST
    call SpiRamWriteU8
    mov r24,r11
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    ret
.Lblank_for_update:
    GET r20,1
    andi r20,0xe3
.Lwrite_mask:
    META_ADDRESS PPU_EFFECTIVE_MASK
    jmp SpiRamWriteU8

/* Write PPUDATA value r20 into native rendering input. r12:r13 is the
 * 14-bit PPU address, r10 is the source 1/32 increment. Pattern ROM writes
 * have no effect. Nametables use vertical mirroring and $3000 mirroring.
 * Preserves loop/cursor/Z registers and r20, except palette masks r20 to 6 bits. */
.Ldata_write:
    mov r18,r13
    cpi r18,0x20
    brlo .Ldata_increment
    cpi r18,0x3f
    breq .Ldata_palette
    movw r22,r12
    andi r23,7
    subi r22,lo8(-(SPY_PPU_NAMETABLES & 65535))
    sbci r23,hi8(-(SPY_PPU_NAMETABLES & 65535))
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    call SpiRamWriteU8
    rjmp .Ldata_increment
.Ldata_palette:
    andi r20,63
    mov r22,r12
    andi r22,31
    mov r18,r22
    andi r18,0x13
    cpi r18,0x10
    brne .Ldata_palette_address
    andi r22,15
.Ldata_palette_address:
    ldi r23,hi8(SPY_PPU_PALETTE)
    ldi r24,hh8(SPY_PPU_PALETTE)
    call SpiRamWriteU8
    mov r18,r22
    andi r18,3
    brne .Ldata_increment
    ldi r18,16
    eor r22,r18
    ldi r24,hh8(SPY_PPU_PALETTE)
    call SpiRamWriteU8
.Ldata_increment:
    add r12,r10
    adc r13,r1
    mov r18,r13
    andi r18,63
    mov r13,r18
    ret

/* Explicit direct-PPUDATA fill used by original full-screen clear $8FBC.
 * r25:r24=14-bit address, r23:r22=byte count, r20=value, r18=increment 1/32.
 * Return r25:r24=next address; also publish that data cursor in video state.
 * Preserve r2-r17/Y; r1=0. Uses the same mirror/palette/CHR behavior as NMI.
 * This API does not change mask, source CPU RAM or the last NMI request.
 */
.section .text.spy_ppu_fill_2007,"ax",@progbits
.global spy_ppu_fill_2007
spy_ppu_fill_2007:
    push r10
    push r12
    push r13
    push r16
    push r28
    push r29
    movw r12,r24
    andi r25,63
    mov r13,r25
    mov r10,r18
    mov r16,r20
    movw r28,r22
    mov r18,r28
    or r18,r29
    breq .Lfill_done
.Lfill_byte:
    mov r20,r16
    call .Ldata_write
    sbiw r28,1
    brne .Lfill_byte
.Lfill_done:
    mov r20,r12
    META_ADDRESS PPU_ADDRESS_LO
    call SpiRamWriteU8
    mov r20,r13
    META_ADDRESS PPU_ADDRESS_HI
    call SpiRamWriteU8
    movw r24,r12
    pop r29
    pop r28
    pop r16
    pop r13
    pop r12
    pop r10
    ret
