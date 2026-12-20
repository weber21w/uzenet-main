/* Native original CHR/OAM composition into independent immutable SPI fields.
 * No scene captures, native-state aliases, RAM-tile quota or global color pool.
 * Source columns48..207, rows8..231; preserve all source palette identities.
 */
#include <avr/io.h>
#include <defines.h>
#include "source_abi.h"
#include "ppu_config.h"
#include "source_devices.h"
#include "sparse_config.h"
#include "owned_config.h"
#define WORK spy_owned_workspace
#define DIRTY spy_owned_dirty
#define STALE spy_owned_stale
#define H_OAM SPY_OWNED_OAM_HISTORY
#define H_LUT SPY_OWNED_PALETTE_STAGE
#define ADMIT_ROWS SPY_OWNED_ADMIT_BASE
#define ADMIT_COUNTS SPY_OWNED_ADMIT_COUNTS
#define FRONT0 SPY_OWNED_FRONT0
#define FRONT1 SPY_OWNED_FRONT1
.section .bss
.global spy_owned_workspace,spy_owned_oam,spy_owned_admitted,spy_owned_dirty,spy_owned_stale
spy_owned_workspace: .skip SPY_OWNED_WORK_BYTES
spy_owned_oam: .skip 32
spy_owned_admitted: .skip 1
spy_owned_dirty: .skip 28
spy_owned_stale: .skip 28
.global spy_owned_bg_rows,spy_owned_bg_rebuild
spy_owned_bg_rows: .skip 28
spy_owned_bg_rebuild: .skip 1
spy_owned_valid: .skip 1
.global spy_owned_control
spy_owned_control: .skip 1
spy_owned_mask: .skip 1
spy_owned_back: .skip 2
.section .progmem.spy_owned_encoding,"a",@progbits
.global spy_owned_pair_encode
spy_owned_pair_encode:
.Lowned_pairs: .incbin "../data/sparse/pair-encode.bin"
.section .text.spy_owned_render,"ax",@progbits
.global spy_owned_render
spy_owned_render:
    SPARSE_ENTER
    clr r6
    lds r3,spy_device_context
    ldi r24,1
    ldi r22,0x20
    ldi r23,0x58
    call SpiRamReadU8
    mov r4,r24
    lds r18,spy_owned_valid
    tst r18
    breq .Lowned_cold
    lds r18,spy_owned_control
    cp r18,r3
    brne .Lowned_all_dirty
    lds r18,spy_owned_mask
    cp r18,r4
    brne .Lowned_all_dirty
    ldi r26,lo8(DIRTY)
    ldi r27,hi8(DIRTY)
    ldi r18,28
.Lowned_clear_dirty:
    ldi r30,lo8(spy_owned_bg_rows)
    ldi r31,hi8(spy_owned_bg_rows)
.Lowned_copy_bg_dirty:
    ld r19,Z+
    st X+,r19
    dec r18
    brne .Lowned_copy_bg_dirty
    lds r18,spy_owned_oam_dirty
    tst r18
    breq .Lowned_dirty_ready
    rcall .Lowned_oam_changes
    rjmp .Lowned_dirty_ready
.Lowned_cold:
    ldi r18,lo8(FRONT0)
    sts spy_owned_front,r18
    ldi r18,hi8(FRONT0)
    sts spy_owned_front+1,r18
    ldi r18,1
    sts spy_owned_palette_dirty,r18
.Lowned_all_dirty:
    ldi r18,1
    sts spy_owned_bg_dirty,r18
    ldi r30,lo8(spy_owned_bg_rows)
    ldi r31,hi8(spy_owned_bg_rows)
    ldi r26,lo8(DIRTY)
    ldi r27,hi8(DIRTY)
    ldi r18,28
    ldi r19,255
.Lowned_fill_dirty:
    st X+,r19
    st Z+,r19
    dec r18
    brne .Lowned_fill_dirty
.Lowned_dirty_ready:
    clr r5
    ldi r26,lo8(DIRTY)
    ldi r27,hi8(DIRTY)
    ldi r18,28
.Lowned_any_dirty:
    ld r19,X+
    or r5,r19
    dec r18
    brne .Lowned_any_dirty
    tst r5
    SPARSE_FAR_EQ .Lowned_publish
    rcall .Lowned_plan_admission
    lds r16,spy_owned_front
    lds r17,spy_owned_front+1
    ldi r18,lo8(FRONT0)
    cp r16,r18
    ldi r18,hi8(FRONT0)
    cpc r17,r18
    brne .Lowned_back0
    ldi r16,lo8(FRONT1)
    ldi r17,hi8(FRONT1)
    rjmp .Lowned_back_ready
.Lowned_back0:
    ldi r16,lo8(FRONT0)
    ldi r17,hi8(FRONT0)
.Lowned_back_ready:
    sts spy_owned_back,r16
    sts spy_owned_back+1,r17
    clr r2
.Lowned_update_row:
    ldi r22,lo8(DIRTY)
    ldi r23,hi8(DIRTY)
    rcall .Lowned_test_bit
    tst r24
    breq .Lowned_mirror_row
    rcall .Lowned_select_oam
    ldi r22,lo8(spy_owned_bg_rows)
    ldi r23,hi8(spy_owned_bg_rows)
    rcall .Lowned_test_bit
    sts spy_owned_bg_rebuild,r24
    ldi r24,lo8(WORK)
    ldi r25,hi8(WORK)
    mov r22,r3
    mov r20,r4
    mov r18,r2
    subi r18,lo8(-8)
    call spy_owned_line_compose
    tst r24
    breq .Lowned_store_row
    rjmp .Lowned_render_return
.Lowned_mirror_row:
    ldi r22,lo8(STALE)
    ldi r23,hi8(STALE)
    rcall .Lowned_test_bit
    tst r24
    breq .Lowned_next_row
    lds r16,spy_owned_front
    lds r17,spy_owned_front+1
    rcall .Lowned_row_address
    ldi r20,lo8(WORK)
    ldi r21,hi8(WORK)
    ldi r18,90
    clr r19
    call SpiRamReadInto
.Lowned_store_row:
    lds r16,spy_owned_back
    lds r17,spy_owned_back+1
    rcall .Lowned_write_row
    lds r18,spy_owned_valid
    tst r18
    brne .Lowned_next_row
    /* Cold construction establishes identical front/back rows once. */
    lds r16,spy_owned_front
    lds r17,spy_owned_front+1
    rcall .Lowned_write_row
.Lowned_next_row:
    inc r2
    ldi r18,224
    cp r2,r18
    brsh .Lowned_publish
    rjmp .Lowned_update_row
.Lowned_publish:
    lds r18,spy_owned_control
    cp r18,r3
    brne .Lowned_need_palette
    lds r18,spy_owned_mask
    cp r18,r4
    brne .Lowned_need_palette
    lds r18,spy_owned_palette_dirty
    tst r18
    breq .Lowned_swap
.Lowned_need_palette:
    ldi r24,lo8(WORK)
    ldi r25,hi8(WORK)
    mov r22,r4
    call spy_owned_stage_palette
    tst r24
    breq .Lowned_palette_commit_wait
    rjmp .Lowned_render_return
.Lowned_palette_commit_wait:
    /* The full1025-byte load needs a complete post-display blank interval.
     * It leaves the existing front image untouched until both LUT and pointer
     * are ready; no timer or SPI ownership is held while waiting. */
    rcall .Lowned_wait_publish
.Lowned_palette_load:
    ldi r24,1
    ldi r22,lo8(H_LUT)
    ldi r23,hi8(H_LUT)
    ldi r20,lo8(spy_owned_lut)
    ldi r21,hi8(spy_owned_lut)
    ldi r18,lo8(1025)
    ldi r19,hi8(1025)
    call __real_SpiRamReadInto
    ldi r18,1
    mov r6,r18
.Lowned_swap:
    tst r5
    SPARSE_FAR_EQ .Lowned_history
    tst r6
    brne .Lowned_first_ready_window
    rcall .Lowned_wait_publish
.Lowned_first_ready_window:
    ldi r24,1
    lds r22,spy_owned_back
    lds r23,spy_owned_back+1
    ldi r20,lo8(WORK)
    ldi r21,hi8(WORK)
    ldi r18,17
    clr r19
    call __real_SpiRamReadInto
    ldi r26,lo8(WORK)
    ldi r27,hi8(WORK)
    ldi r30,lo8(spy_owned_first)
    ldi r31,hi8(spy_owned_first)
    .rept 17
    ld r18,X+
    st Z+,r18
    .endr
    lds r18,spy_owned_back
    lds r19,spy_owned_back+1
    in r0,_SFR_IO_ADDR(SREG)
    cli
    sts spy_owned_front,r18
    sts spy_owned_front+1,r19
    out _SFR_IO_ADDR(SREG),r0
    call spy_owned_prime
    ldi r26,lo8(DIRTY)
    ldi r27,hi8(DIRTY)
    ldi r30,lo8(STALE)
    ldi r31,hi8(STALE)
    ldi r18,28
    lds r19,spy_owned_valid
.Lowned_stale_map:
    ld r20,X+
    tst r19
    brne .Lowned_stale_store
    clr r20
.Lowned_stale_store:
    st Z+,r20
    dec r18
    brne .Lowned_stale_map
.Lowned_history:
    sts spy_owned_control,r3
    sts spy_owned_mask,r4
    lds r18,spy_owned_oam_dirty
    lds r19,spy_owned_valid
    tst r19
    breq .Lowned_history_oam
    tst r18
    breq .Lowned_history_done
.Lowned_history_oam:
    clr r16
.Lowned_save_oam_block:
    ldi r24,1
    mov r22,r16
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-(SPY_DEVICE_OAM))
    sbci r23,hi8(-(SPY_DEVICE_OAM))
    ldi r20,lo8(WORK)
    ldi r21,hi8(WORK)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    ldi r24,1
    mov r22,r16
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-H_OAM)
    sbci r23,hi8(-H_OAM)
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    inc r16
    cpi r16,8
    brlo .Lowned_save_oam_block
.Lowned_history_done:
    ldi r26,lo8(spy_owned_bg_rows)
    ldi r27,hi8(spy_owned_bg_rows)
    ldi r18,28
.Lowned_clear_bg_rows:
    st X+,r1
    dec r18
    brne .Lowned_clear_bg_rows
    sts spy_owned_bg_dirty,r1
    sts spy_owned_oam_dirty,r1
    sts spy_owned_palette_dirty,r1
    ldi r18,1
    sts spy_owned_valid,r18
    clr r24
.Lowned_render_return:
    SPARSE_LEAVE
.Lowned_write_row:
    rcall .Lowned_row_address
    ldi r20,lo8(WORK)
    ldi r21,hi8(WORK)
    ldi r18,90
    clr r19
    jmp SpiRamWriteFrom
.Lowned_row_address:
    ldi r18,90
    mul r2,r18
    movw r22,r0
    clr r1
    add r22,r16
    adc r23,r17
    ldi r24,1
    ret
.Lowned_test_bit:
    mov r24,r2
    lsr r24
    lsr r24
    lsr r24
    movw r26,r22
    add r26,r24
    adc r27,r1
    mov r19,r2
    andi r19,7
    ldi r18,1
.Lowned_bit_shift:
    tst r19
    breq .Lowned_bit_ready
    lsl r18
    dec r19
    rjmp .Lowned_bit_shift
.Lowned_bit_ready:
    ld r24,X
    and r24,r18
    ret
/* Mark every row affected by old/new sprite Y. Global admission can change
 * distant sprites, so horizontal crop is deliberately not an admission filter. */
.Lowned_mark_y:
    cpi r24,239
    brsh .Lowned_mark_y_done
    inc r24
    mov r8,r24
    ldi r18,8
    sbrc r3,5
    ldi r18,16
    mov r9,r18
.Lowned_mark_y_row:
    mov r18,r8
    subi r18,8
    cpi r18,224
    brsh .Lowned_mark_y_next
    push r2
    mov r2,r18
    ldi r22,lo8(DIRTY)
    ldi r23,hi8(DIRTY)
    rcall .Lowned_test_bit
    ld r19,X
    or r19,r18
    st X,r19
    pop r2
.Lowned_mark_y_next:
    inc r8
    dec r9
    brne .Lowned_mark_y_row
.Lowned_mark_y_done:
    ret
.Lowned_oam_changes:
    sts spy_owned_oam_dirty,r1
    clr r16
.Lowned_compare_block:
    ldi r24,1
    mov r22,r16
    clr r23
    mov r22,r16
    subi r22,lo8(-H_OAM)
    sbci r23,hi8(-H_OAM)
    ldi r20,lo8(WORK)
    ldi r21,hi8(WORK)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    ldi r24,1
    mov r22,r16
    clr r23
    subi r22,lo8(-SPY_DEVICE_OAM)
    sbci r23,hi8(-SPY_DEVICE_OAM)
    ldi r20,lo8(WORK+32)
    ldi r21,hi8(WORK+32)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    clr r17
.Lowned_compare_record:
    ldi r26,lo8(WORK)
    ldi r27,hi8(WORK)
    add r26,r17
    adc r27,r1
    movw r30,r26
    adiw r30,32
    ld r10,X
    ld r11,Z
    clr r24
    .rept 4
    ld r18,X+
    ld r19,Z+
    eor r18,r19
    or r24,r18
    .endr
    tst r24
    breq .Lowned_same_record
    ldi r18,1
    sts spy_owned_oam_dirty,r18
    mov r24,r10
    rcall .Lowned_mark_y
    mov r24,r11
    rcall .Lowned_mark_y
.Lowned_same_record:
    subi r17,lo8(-4)
    cpi r17,32
    brlo .Lowned_compare_record
    subi r16,lo8(-32)
    brne .Lowned_compare_block
    ret
/* Admit all dirty rows while the complete PPU OAM fits in disposable WORK.
 * Retain at most eight records per row in private SPI; no raster tiles or
 * source RAM are borrowed. The cache is derived from actual published OAM. */
.Lowned_plan_admission:
    ldi r24,1
    ldi r22,lo8(SPY_DEVICE_OAM)
    ldi r23,hi8(SPY_DEVICE_OAM)
    ldi r20,lo8(WORK)
    ldi r21,hi8(WORK)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    clr r2
.Lowned_plan_row:
    ldi r22,lo8(DIRTY)
    ldi r23,hi8(DIRTY)
    rcall .Lowned_test_bit
    tst r24
    breq .Lowned_plan_next
    sts spy_owned_admitted,r1
    ldi r26,lo8(WORK)
    ldi r27,hi8(WORK)
    ldi r17,64
.Lowned_plan_record:
    ld r18,X
    cpi r18,255
    breq .Lowned_plan_record_next
    inc r18
    mov r19,r2
    subi r19,lo8(-8)
    sub r19,r18
    ldi r18,8
    sbrc r3,5
    ldi r18,16
    cp r19,r18
    brsh .Lowned_plan_record_next
    lds r18,spy_owned_admitted
    mov r19,r18
    inc r19
    sts spy_owned_admitted,r19
    lsl r18
    lsl r18
    ldi r30,lo8(spy_owned_oam)
    ldi r31,hi8(spy_owned_oam)
    add r30,r18
    adc r31,r1
    .rept 4
    ld r18,X+
    st Z+,r18
    .endr
    cpi r19,8
    breq .Lowned_plan_store
    sbiw r26,4
.Lowned_plan_record_next:
    adiw r26,4
    dec r17
    brne .Lowned_plan_record
.Lowned_plan_store:
    rcall .Lowned_admit_address
    ldi r20,lo8(spy_owned_oam)
    ldi r21,hi8(spy_owned_oam)
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    rcall .Lowned_count_address
    lds r20,spy_owned_admitted
    call SpiRamWriteU8
.Lowned_plan_next:
    inc r2
    ldi r18,224
    cp r2,r18
    brsh .Lowned_plan_done
    rjmp .Lowned_plan_row
.Lowned_plan_done:
    ret
.Lowned_select_oam:
    rcall .Lowned_admit_address
    ldi r20,lo8(spy_owned_oam)
    ldi r21,hi8(spy_owned_oam)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    rcall .Lowned_count_address
    call SpiRamReadU8
    sts spy_owned_admitted,r24
    ret
.Lowned_admit_address:
    mov r22,r2
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-ADMIT_ROWS)
    sbci r23,hi8(-ADMIT_ROWS)
    ldi r24,1
    ret
.Lowned_count_address:
    mov r22,r2
    clr r23
    subi r22,lo8(-ADMIT_COUNTS)
    sbci r23,hi8(-ADMIT_COUNTS)
    ldi r24,1
    ret

.Lowned_wait_publish:
    lds r18,render_lines_count
    tst r18
    breq .Lowned_publish_allowed
.Lowned_wait_field:
    lds r18,sync_phase
    tst r18
    breq .Lowned_wait_field
    ldi r19,SYNC_HSYNC_PULSES
    lds r18,first_render_line
    sub r19,r18
    lds r18,sync_pulse
    cp r18,r19
    brsh .Lowned_wait_field
    cpi r18,2
    brlo .Lowned_wait_field
.Lowned_publish_allowed:
    ret
