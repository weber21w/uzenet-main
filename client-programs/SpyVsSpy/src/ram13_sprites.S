/* Native Mode 13 sprite pipeline: restore -> copy BG once -> direct RAM blit.
 * Source OAM at CPU $0200, PPUCTRL height/bank and PPU first-eight admission.
 * No SPI transactions, dirty-cell passes or external pixel staging here.
 * Original CHR (both banks) is resident in a lossless packed-2bpp layout.
 * Build-time bit interleaving removes per-pair planar reconstruction.
 */
#include <avr/io.h>
#include "ram13_config.h"
#include "sparse_config.h"
#include "mode13_config.h"
#define W SPY_R13_WORK
#define MASK SPY_R13_MASKS
#define S SPY_R13_SCRATCH
/* Native raster codes occupy 0..224. Unused byte values tag partial pairs. */
#define SPY_R13_PAIR_LEFT 226
#define SPY_R13_PAIR_RIGHT 241
.macro R13_DRAW fast=0,partial=0,last=0
    tst r18
    breq .Lpair_next\@
    .if \fast == 0
    mov r19,r25
    cpi r19,224
    brsh .Lpair_next\@
    .endif
    .if \fast == 0
    mov r23,r18
    .endif
    ldi r30,lo8(S+12)
    ldi r31,hi8(S+12)
    add r30,r18
    /* S+12..S+27 stays within the same SRAM page. */
    ld r16,Z
    .if \fast == 1
    tst r27
    brne .Lpair_ready\@
    .elseif \fast == 0
    sbrc r15,0
    rjmp .Lpair_ready\@
    .endif
    rcall .Lresolve_cell
    brcs .Lpair_next\@
.Lpair_ready\@:
    /* Nine opaque front pairs already contain their final raster byte.
     * Avoid the blend call, alpha-table lookup and RET for these pairs. */
    .if \fast == 0
    sbrc r8,5
    rjmp .Lpair_behind\@
    .endif
    .if \partial == 0
    cpi r16,SPY_R13_PAIR_LEFT
    brsh .Lpair_blend\@
    st X,r16
    rjmp .Lpair_next\@
    .endif
.Lpair_blend\@:
    rcall .Lfront_partial
    .if \fast == 0
    rjmp .Lpair_next\@
.Lpair_behind\@:
    rcall .Lblend_pair
    .endif
.Lpair_next\@:
    .if \last == 0
    adiw r26,1
    .if \fast == 0
    adiw r28,1
    .endif
    cp r25,r24
    brne .Lpair_same\@
    .if \fast
    movw r26,r28
    .endif
    ldi r18,2
    mov r15,r18
.Lpair_same\@:
    subi r25,lo8(-2)
    .endif
.endm
.macro R13_FRONT_ROW fast=1
    sbrc r25,0
    rjmp .Lfront_odd\@
    R13_PAIR r12,0,\fast
    R13_PAIR r12,1,\fast
    R13_PAIR r13,0,\fast
    R13_PAIR r13,1,\fast,1
    rjmp .Lnext_sprite_row
.Lfront_odd\@:
    dec r25
    mov r18,r12
    andi r18,3
    lsl r18
    lsl r18
    R13_DRAW \fast,1
    .rept 2
    lsr r13
    ror r12
    .endr
    R13_PAIR r12,0,\fast
    R13_PAIR r12,1,\fast
    R13_PAIR r13,0,\fast
    mov r18,r13
    swap r18
    andi r18,3
    R13_DRAW \fast,1,1
    rjmp .Lnext_sprite_row
.endm
.macro R13_PAIR source,high=0,fast=0,last=0
    mov r18,\source
    .if \high
    swap r18
    .endif
    andi r18,15
    R13_DRAW \fast,0,\last
.endm
.section .spy_m13_low,"a",@progbits
/* Fill the otherwise padded space below the fixed $0900 background atlas. */
.Ladmit8: .incbin "../data/ram13/admit8.bin"
.Lreverse: .incbin "../data/ram13/reverse.bin"
.Lpairmask: .incbin "../data/ram13/pairmask.bin"
.Lhud_match: .incbin "../data/ram13/hud-match.bin"
.section .progmem.spy_r13_bg_alias,"a",@progbits
.Lhud_cells: .incbin "../data/ram13/hud-cells.bin"
.Lsource_color3: .incbin "../data/ram13/source-color3.bin"
.section .progmem.spy_r13_chr,"a",@progbits
.global spy_r13_chr_bank0
spy_r13_chr_bank0:
.Lchr: .incbin "../data/ram13/chr-packed2.bin",0,4096
.Lchr_bank1_low: .incbin "../data/ram13/chr-bank1-low.bin"
.Lchr_bank1_high: .incbin "../data/ram13/chr-bank1-high.bin"
.Lchr_bank1_rows: .incbin "../data/ram13/chr-bank1-rows.bin"
.section .progmem.spy_r13_pairs,"a",@progbits
/* One-byte pixel values directly select the low address byte. */
.balign 256
.global spy_m13_encode
spy_m13_encode: .incbin "../data/mode13/encode.bin"
.global spy_r13_packed
spy_r13_packed:
.Lpacked: .incbin "../data/ram13/packed.bin"
.section .bss
.global spy_r13_restore_count,spy_r13_free,spy_r13_status
spy_r13_restore_count: .skip 1
spy_r13_free: .skip 1
spy_r13_status: .skip 1
.Ladmission_pending: .skip 1
.global spy_r13_keep_hud
spy_r13_keep_hud: .skip 1
.global spy_r13_band_stage,spy_r13_band_live,spy_r13_bg_alias_conflict,spy_r13_hud_color_ready
spy_r13_band_stage: .skip 2
spy_r13_band_live: .skip 2
spy_r13_bg_alias_conflict: .skip 1
spy_r13_hud_color_ready: .skip 1
.Lhud_background: .skip 8
.Lhud_rom_mask: .skip 1
.section .text.spy_r13_band_palette,"ax",@progbits
.global spy_r13_band_upper,spy_r13_band_lower
/* 42/40 clocks including CALL/RET. No palette scratch or guard entry changes. */
spy_r13_band_upper:
    lds r18,spy_r13_band_live
    rjmp .Lband_set
spy_r13_band_lower:
    lds r18,spy_r13_band_live+1
.Lband_set:
    .include "../data/ram13/band-color3.inc"
    ret

.section .text.spy_r13_check_bg_key,"ax",@progbits
.global spy_r13_check_bg_key
/* r8:r9 source key, r2 source tile row, r3 source column. Flag only visible
 * cells where the opposite band's palette would alias source colour three.
 * The check is independent of current palette values and survives palette-only
 * changes. Clobbers caller scratch r18..r21/Z, not the source key or result. */
spy_r13_check_bg_key:
    mov r18,r3
    subi r18,2
    cpi r18,28
    brsh .Lalias_done
    mov r18,r8
    andi r18,3
    cpi r18,2
    brsh .Lalias_done
    clr r19
    mov r20,r2
    cpi r20,15
    brlo .Lalias_band
    inc r19
.Lalias_band:
    cp r18,r19
    breq .Lalias_done
    mov r20,r8
    lsr r20
    lsr r20
    andi r20,7
    ldi r18,1
.Lalias_bit:
    tst r20
    breq .Lalias_index
    lsl r18
    dec r20
    rjmp .Lalias_bit
.Lalias_index:
    movw r30,r8
    .rept 5
    lsr r31
    ror r30
    .endr
    subi r30,lo8(-(.Lsource_color3))
    sbci r31,hi8(-(.Lsource_color3))
    lpm r19,Z
    and r19,r18
    breq .Lalias_done
    ldi r18,1
    sts spy_r13_bg_alias_conflict,r18
.Lalias_done:
    ret
.section .text.spy_r13_install,"ax",@progbits
.global spy_r13_install
/* Called only by the raster. Exactly 1230 clocks including CALL/RET.
 * Like Mode 13's prologue, reattach prepared RAM tiles on every field, even
 * when the game has not produced another frame. Padding is independent of n.
 */
spy_r13_install:
    ldi r28,lo8(SPY_R13_RESTORE)
    ldi r29,hi8(SPY_R13_RESTORE)
    lds r17,spy_r13_restore_count
    lds r18,spy_m13_bg_count
    clr r19
.Linstall:
    cp r19,r17
    brsh .Linstall_pad
    ld r26,Y+
    ld r27,Y+
    sbrc r27,7
    rjmp .Linstall_rom
    adiw r28,1
    st X,r18
    inc r18
    rjmp .Linstall_next
.Linstall_pad:
    adiw r28,3
    .rept 8
    nop
    .endr
    rjmp .Linstall_next
.Linstall_rom:
    ld r16,Y+
    andi r27,15
    st X,r16
    nop
.Linstall_next:
    inc r19
    cpi r19,64
    brne .Linstall
    ret
.section .text.spy_r13_restore_background,"ax",@progbits
.global spy_r13_restore_background
/* Raster-only clobbers r16..r19,X,Y; caller saves these where required. */
spy_r13_restore_background:
    lds r19,spy_r13_restore_count
    tst r19
    breq .Lrestored
    ldi r28,lo8(SPY_R13_RESTORE)
    ldi r29,hi8(SPY_R13_RESTORE)
.Lrestore:
    ld r26,Y+
    ld r27,Y+
    ld r18,Y+
    sbrs r27,7
    rjmp .Lrestore_store
    mov r30,r27
    swap r30
    andi r30,7
    ldi r31,0
    subi r30,lo8(-(.Lhud_background))
    sbci r31,hi8(-(.Lhud_background))
    andi r27,15
    ld r18,Z
.Lrestore_store:
    st X,r18
    dec r19
    brne .Lrestore
.Lrestored:
    ret
.section .text.spy_r13_sprites,"ax",@progbits
.global spy_r13_sprites,spy_r13_blit_begin,spy_r13_blit_done
/* Input: r24 PPUCTRL, r22 PPUMASK. OAM already in W, palette in COLORS.
 * spy_r13_prepare must have run after loading this OAM.
 * Caller must enter during fresh vertical blank. Preserves AVR callee saves.
 */
spy_r13_sprites:
    SPARSE_ENTER
#ifdef SPY_R13_JOBS
    ldi r18,48
.Lstream_allocate:
    push r1
    dec r18
    brne .Lstream_allocate
#endif
    sts .Lhud_rom_mask,r1
    mov r4,r24
    mov r5,r22
    bst r4,5
    sts SPY_R13_CONTROL,r4
    sts spy_r13_status,r1
    sts spy_r13_restore_count,r1
    lds r18,spy_m13_bg_count
    sts spy_r13_free,r18
    sbrs r5,4
    rjmp .Lsprites_done
    lds r18,.Ladmission_pending
    tst r18
    breq spy_r13_blit_begin
    ldi r18,lo8(SPY_R13_RESTORE)
    mov r12,r18
    ldi r18,hi8(SPY_R13_RESTORE)
    mov r13,r18
    rcall spy_r13_admission
spy_r13_blit_begin:
    rcall .Lhud_install_records
    /* Admission is complete. Reuse its control/mask registers as a rolling
     * CHR row pointer; retain control only for the next sprite's setup. */
    ldi r18,255
    sts S+10,r18
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_count
    lsl r18
    lsl r18
    subi r18,4
    mov r2,r18
    rcall .Lstream_group
    rjmp .Lstream_cached
#else
    ldi r18,252
    mov r2,r18
#endif
.Lsprite:
    /* T serves tall admission while loading a record, then its CHR bank
     * while drawing rows. Restore height before any next OAM/mask group. */
    lds r18,SPY_R13_CONTROL
    bst r18,5
#ifdef SPY_R13_JOBS
    mov r18,r2
    andi r18,31
    cpi r18,28
    brne .Lstream_cached
    rcall .Lstream_group
.Lstream_cached:
    in r30,_SFR_IO_ADDR(SPL)
    in r31,_SFR_IO_ADDR(SPH)
    adiw r30,1
    mov r18,r2
    lsr r18
    lsr r18
    andi r18,7
    add r30,r18
    adc r31,r1
    ldd r10,Z+32
    clr r11
    brtc .Lshort_mask
    ldd r11,Z+40
#else
    mov r18,r2
    lsr r18
    lsr r18
    ldi r30,lo8(MASK)
    ldi r31,hi8(MASK)
    add r30,r18
    adc r31,r1
    ld r10,Z
    clr r11
    brtc .Lshort_mask
    adiw r30,63
    ldd r11,Z+1
#endif
.Lshort_mask:
    mov r18,r10
    or r18,r11
    SPARSE_FAR_EQ .Lnext_sprite
#ifdef SPY_R13_JOBS
    in r30,_SFR_IO_ADDR(SPL)
    in r31,_SFR_IO_ADDR(SPH)
    adiw r30,1
    mov r18,r2
    andi r18,31
    add r30,r18
#else
    ldi r30,lo8(W)
    ldi r31,hi8(W)
    add r30,r2
#endif
    adc r31,r1
    ld r6,Z+
    inc r6
    ld r9,Z+
    ld r8,Z+
    ld r7,Z
    /* Skip only individually validated ROM cells of the two fixed overlays. */
    mov r18,r6
    cpi r18,16
    breq .Lhud_row
    cpi r18,120
    brne .Lnot_hud_row
.Lhud_row:
    mov r18,r9
    subi r18,241
    cpi r18,8
    brsh .Lnot_hud_row
    ldi r19,1
.Lhud_sprite_bit:
    tst r18
    breq .Lhud_sprite_test
    lsl r19
    dec r18
    rjmp .Lhud_sprite_bit
.Lhud_sprite_test:
    lds r18,.Lhud_rom_mask
    and r18,r19
    SPARSE_FAR_NE .Lnext_sprite
.Lnot_hud_row:
    mov r18,r7
    cpi r18,9
    brsh .Lsprite_x_zero_test
    rjmp .Lnext_sprite
.Lsprite_x_zero_test:
    cpi r18,240
    SPARSE_FAR_HS .Lnext_sprite
    rcall .Lmake_pairs
    /* Resolve CHR base once per sprite, not once per row. */
    mov r20,r9
    clr r21
    lds r19,SPY_R13_CONTROL
    sbrs r19,5
    rjmp .Lbase_short
    mov r21,r20
    andi r21,1
    andi r20,254
    rjmp .Lbase_address
.Lbase_short:
    sbrc r19,3
    ldi r21,1
.Lbase_address:
    bst r21,0
    .rept 4
    lsl r20
    rol r21
    .endr
    ldi r30,lo8(.Lchr)
    ldi r31,hi8(.Lchr)
    add r20,r30
    adc r21,r31
    movw r4,r20
    sbrs r8,7
    rjmp .Lchr_row_ready
    ldi r18,14
    sbrc r19,5
    ldi r18,30
    add r4,r18
    adc r5,r1
.Lchr_row_ready:
    /* Only one tile boundary can be crossed by an eight-pixel sprite row.
     * Keep its aligned pair coordinate for a single CP in the pair writer. */
    mov r24,r7
    subi r24,SPY_R13_LEFT
    ori r24,7
    andi r24,254
    ldi r18,255
    sts S+11,r18
    mov r18,r7
    subi r18,16
    lsr r18
    lsr r18
    lsr r18
    sts S+9,r18
    clr r3
.Lsprite_row:
    lsr r11
    ror r10
    SPARSE_FAR_HS .Lnext_sprite_row
    mov r17,r6
    add r17,r3
    subi r17,16
    cpi r17,96
    brlo .Lupper
    subi r17,8
.Lupper:
    mov r18,r17
    andi r18,7
    lsl r18
    lsl r18
    sts S+8,r18
    lsr r17
    lsr r17
    lsr r17
    lds r18,S+11
    cp r18,r17
    breq .Lrow_cache_ready
    sts S+11,r17
    sts S+3,r1
    sts S+6,r1
    ldi r18,29
    mul r17,r18
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r0
    adc r31,r1
    clr r1
    sts S+0,r30
    sts S+1,r31
.Lrow_cache_ready:
    /* Packed 8x16 halves are adjacent. Step through both with the same
     * pointer, reversing from the final row for vertical flip. */
    movw r30,r4
    brtc .Ldirect_chr_row
    rcall .Lbank1_row
    rjmp .Lpacked_chr_loaded
.Ldirect_chr_row:
    lpm r12,Z+
    lpm r13,Z
.Lpacked_chr_loaded:
    sbrs r8,6
    rjmp .Lplanes_ready
    ldi r30,lo8(.Lreverse)
    ldi r31,hi8(.Lreverse)
    add r30,r12
    adc r31,r1
    lpm r18,Z
    mov r12,r13
    mov r13,r18
    ldi r30,lo8(.Lreverse)
    ldi r31,hi8(.Lreverse)
    add r30,r12
    adc r31,r1
    lpm r12,Z
.Lplanes_ready:
    mov r18,r12
    or r18,r13
    SPARSE_FAR_EQ .Lnext_sprite_row
    mov r25,r7
    subi r25,SPY_R13_LEFT
    clr r15
    /* Test crop/priority once per row. Interior front sprites need neither
     * check for each of their four/five output pairs. Edge and behind-BG
     * sprites keep the complete original path below. */
    sbrc r8,5
    rjmp .Lgeneral_row
    mov r18,r7
    subi r18,SPY_R13_LEFT
    cpi r18,217
    brsh .Lgeneral_row
    rjmp .Lfront_row
.Lgeneral_row:
    sbrc r25,0
    rjmp .Lodd_row
    R13_PAIR r12
    R13_PAIR r12,1
    R13_PAIR r13
    R13_PAIR r13,1,0,1
    rjmp .Lnext_sprite_row
.Lodd_row:
    dec r25
    /* Leading right pixel, then shift the source stream by one pixel. */
    mov r18,r12
    andi r18,3
    lsl r18
    lsl r18
    R13_DRAW
    .rept 2
    lsr r13
    ror r12
    .endr
    R13_PAIR r12
    R13_PAIR r12,1
    R13_PAIR r13
    /* Trailing left pixel. */
    mov r18,r13
    swap r18
    andi r18,3
    R13_DRAW 0,0,1
    rjmp .Lnext_sprite_row
.Lfront_row:
    /* Front blending needs no original-BG pointer. Resolve cached row
     * destinations once: X starts in the left cell, Y at the right cell.
     * A zero high byte stays an invalid sentinel until an opaque pair needs
     * allocation. The pair loop switches X to Y at the tile boundary. */
    lds r18,S+8
    lds r26,S+2
    lds r27,S+3
    lds r28,S+5
    lds r29,S+6
    tst r27
    breq .Lfront_left_missing
    add r26,r18
    adc r27,r1
    mov r19,r7
    andi r19,7
    lsr r19
    add r26,r19
    adc r27,r1
    rjmp .Lfront_right_base
.Lfront_left_missing:
    clr r26
.Lfront_right_base:
    tst r29
    breq .Lfront_right_missing
    add r28,r18
    adc r29,r1
    rjmp .Lfront_pointers_ready
.Lfront_right_missing:
    clr r28
.Lfront_pointers_ready:
    R13_FRONT_ROW 1
.Lnext_sprite_row:
    inc r3
    mov r18,r10
    or r18,r11
    breq .Lnext_sprite
    ldi r18,2
    sbrc r8,7
    rjmp .Lchr_previous_row
    add r4,r18
    adc r5,r1
    rjmp .Lsprite_row
.Lchr_previous_row:
    sub r4,r18
    sbc r5,r1
    rjmp .Lsprite_row
.Lnext_sprite:
    ldi r18,4
    sub r2,r18
    brcs .Lsprites_done
    rjmp .Lsprite
.Lsprites_done:
spy_r13_blit_done:
    call spy_r13_restore_background
    lds r24,spy_r13_status
#ifdef SPY_R13_JOBS
    ldi r18,48
.Lstream_release:
    pop r0
    dec r18
    brne .Lstream_release
#endif
    SPARSE_LEAVE

/* r16=packed source pair. Cache destination bases across rows
 * within each sprite's two-column tile band. Behind-BG sprites retain the
 * original BG tile ID in r9; front sprites need only the destination pointer.
 * Carry reports allocation failure; never write through an invalid pointer. */
.Lresolve_cell:
    ldi r30,lo8(S+2)
    ldi r31,hi8(S+2)
    tst r15
    breq .Lcolumn_cache
    adiw r30,3
.Lcolumn_cache:
    ld r26,Z+
    ld r27,Z+
    ld r9,Z
    tst r27
    SPARSE_FAR_NE .Lcached_destination
    sbiw r30,2
    push r30
    push r31
    lds r20,S+9
    tst r15
    breq .Lfirst_column
    inc r20
    andi r20,31
.Lfirst_column:
    lds r30,S+0
    lds r31,S+1
    add r30,r20
    adc r31,r1
    ld r17,Z
    lds r20,spy_m13_bg_count
    cp r17,r20
    brlo .Lcopy_cell
    cpi r17,64
    brsh .Lcopy_cell
    /* Already composed: recover the original BG ID for behind-BG priority. */
    sbrs r8,5
    rjmp .Lcell_pointer
    mov r20,r17
    lds r21,spy_m13_bg_count
    sub r20,r21
    lds r21,spy_r13_keep_hud
    add r20,r21
    ldi r21,3
    mul r20,r21
    ldi r30,lo8(SPY_R13_RESTORE+2)
    ldi r31,hi8(SPY_R13_RESTORE+2)
    add r30,r0
    adc r31,r1
    clr r1
    ld r20,Z
    mov r9,r20
    rjmp .Lcell_pointer
.Lcopy_cell:
    mov r9,r17
    lds r20,spy_r13_free
    cpi r20,64
    brsh .Lcapacity_full
    lds r21,spy_r13_restore_count
    cpi r21,64
    brlo .Lallocate
.Lcapacity_full:
    ldi r20,2
    sts spy_r13_status,r20
    pop r31
    pop r30
    sec
    ret
.Lallocate:
    st Z,r20
    mov r19,r30
    mov r18,r31
    ldi r22,3
    mul r21,r22
    ldi r30,lo8(SPY_R13_RESTORE)
    ldi r31,hi8(SPY_R13_RESTORE)
    add r30,r0
    adc r31,r1
    clr r1
    st Z+,r19
    st Z+,r18
    st Z,r17
    inc r21
    sts spy_r13_restore_count,r21
    inc r20
    sts spy_r13_free,r20
    dec r20
    ldi r21,32
    mul r20,r21
    movw r26,r0
    clr r1
    inc r27
    mul r17,r21
    movw r30,r0
    clr r1
    inc r31
    cpi r17,64
    brsh .Lcopy_rom
    rjmp .Lcopy_ram
.Lcopy_rom:
    .include "../data/ram13/solid-prefix.inc"
    cpi r17,SPY_R13_SOLID_END
    brsh .Lcopy_rom_pattern
    lpm r18,Z
    ldi r21,4
.Lcopy_solid:
    .rept 8
    st X+,r18
    .endr
    dec r21
    brne .Lcopy_solid
    rjmp .Lcopied
.Lcopy_rom_pattern:
    ldi r21,4
.Lcopy_rom_byte:
    .rept 8
    lpm r18,Z+
    st X+,r18
    .endr
    dec r21
    brne .Lcopy_rom_byte
    rjmp .Lcopied
.Lcopy_ram:
    ldi r21,4
.Lcopy_ram_byte:
    .rept 8
    ld r18,Z+
    st X+,r18
    .endr
    dec r21
    brne .Lcopy_ram_byte
.Lcopied:
    mov r17,r20
.Lcell_pointer:
    ldi r20,32
    mul r17,r20
    movw r26,r0
    clr r1
    inc r27
    pop r31
    pop r30
    st Z+,r26
    st Z+,r27
    st Z,r9
.Lcached_destination:
    mov r20,r25
    andi r20,7
    lsr r20
    lds r21,S+8
    add r20,r21
    add r26,r20
    adc r27,r1
    /* Keep original BG pair in Y for behind-BG priority. */
    sbrs r8,5
    rjmp .Ldestination_ready
    mov r17,r9
    ldi r21,32
    mul r17,r21
    movw r28,r0
    clr r1
    inc r29
    add r28,r20
    adc r29,r1
.Ldestination_ready:
    ldi r18,1
    mov r15,r18
    clc
    ret

/* Z is the virtual address in the original contiguous packed CHR layout.
 * Decode one exact bank-one row without a cache or borrowed game RAM. T
 * remains the CHR-bank flag; all nine-bit indices are verified by the build. */
.global spy_r13_bank1_row
spy_r13_bank1_row:
.Lbank1_row:
    subi r30,lo8(.Lchr+4096)
    sbci r31,hi8(.Lchr+4096)
    lsr r31
    ror r30
    movw r20,r30
    subi r30,lo8(-(.Lchr_bank1_low))
    sbci r31,hi8(-(.Lchr_bank1_low))
    lpm r12,Z
    movw r30,r20
    .rept 3
    lsr r31
    ror r30
    .endr
    subi r30,lo8(-(.Lchr_bank1_high))
    sbci r31,hi8(-(.Lchr_bank1_high))
    lpm r18,Z
    andi r20,7
.Lbank1_high_bit:
    tst r20
    breq .Lbank1_index
    lsr r18
    dec r20
    rjmp .Lbank1_high_bit
.Lbank1_index:
    andi r18,1
    mov r30,r12
    mov r31,r18
    lsl r30
    rol r31
    subi r30,lo8(-(.Lchr_bank1_rows))
    sbci r31,hi8(-(.Lchr_bank1_rows))
    lpm r12,Z+
    lpm r13,Z
    ret

#ifdef SPY_R13_JOBS
/* Eight immutable OAM records and their masks, fetched once per group. The
 * fixed 48-byte stack cache never overlays the authoritative source cache. */
.Lstream_group:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    adiw r28,3
    mov r22,r2
    andi r22,224
    ldi r23,hi8(SPY_M13_PREV_OAM)
    ldi r24,1
    movw r20,r28
    ldi r18,32
    clr r19
    call SpiRamReadInto
    mov r22,r2
    lsr r22
    lsr r22
    andi r22,248
    ldi r23,hi8(SPY_R13_JOB_WORK+256)
    movw r20,r28
    subi r20,lo8(-32)
    sbci r21,hi8(-32)
    rcall .Lstream_masks
    brtc .Lstream_done
    subi r22,lo8(-64)
    movw r20,r28
    subi r20,lo8(-40)
    sbci r21,hi8(-40)
    rcall .Lstream_masks
.Lstream_done:
    ret
.Lstream_masks:
    ldi r24,1
    ldi r18,8
    clr r19
    jmp SpiRamReadInto
#endif

/* A front pair >=226 tags its replacement side and native colour. These
 * markers never reach tile memory: decode, merge and encode here. */
.global spy_r13_front_partial
spy_r13_front_partial:
.Lfront_partial:
    ld r18,X
    mov r30,r18
    ldi r31,hi8(.Lpacked)
    lpm r18,Z
    cpi r16,SPY_R13_PAIR_RIGHT
    brlo .Lfront_left
    subi r16,SPY_R13_PAIR_RIGHT
    swap r16
    andi r18,15
    rjmp .Lfront_merge
.Lfront_left:
    subi r16,SPY_R13_PAIR_LEFT
    andi r18,240
.Lfront_merge:
    or r16,r18
    rjmp .Lencode_pair
.Lblend_pair:
    ldi r30,lo8(.Lpairmask)
    ldi r31,hi8(.Lpairmask)
    add r30,r23
    adc r31,r1
    lpm r22,Z
.Lbehind_pair:
    mov r17,r9
    movw r30,r28
    cpi r17,64
    brlo .Loriginal_ram
    lpm r18,Z
    rjmp .Loriginal_loaded
.Loriginal_ram:
    ld r18,Z
.Loriginal_loaded:
    mov r30,r18
    ldi r31,hi8(.Lpacked)
    lpm r18,Z
    sbrc r22,0
    rjmp .Lbehind_right
    mov r20,r18
    andi r20,15
    breq .Lbehind_right
    andi r16,240
    or r16,r20
.Lbehind_right:
    sbrc r22,4
    rjmp .Lforeground_pair
    andi r18,240
    breq .Lforeground_pair
    andi r16,15
    or r16,r18
.Lforeground_pair:
    tst r22
    breq .Lencode_pair
    ld r18,X
    mov r30,r18
    ldi r31,hi8(.Lpacked)
    lpm r18,Z
    and r18,r22
    or r16,r18
.Lencode_pair:
    mov r30,r16
    ldi r31,hi8(spy_m13_encode)
    lpm r18,Z
    st X,r18
    ret

/* Sixteen palette-converted source pairs, cached by palette/priority. */
.global spy_r13_make_pairs
spy_r13_make_pairs:
.Lmake_pairs:
    mov r22,r8
    andi r22,35
    lds r18,S+10
    cp r18,r22
    breq .Lpairs_cached
    sts S+10,r22
    andi r22,3
    lsl r22
    lsl r22
    clr r17
    ldi r26,lo8(S+12)
    ldi r27,hi8(S+12)
.Lmake_pair:
    mov r21,r17
    mov r18,r21
    andi r18,3
    rcall .Lpair_color
    mov r16,r18
    mov r18,r21
    lsr r18
    lsr r18
    rcall .Lpair_color
    swap r18
    or r18,r16
    /* One threshold selects the direct raster-byte store. Partial front
     * pairs carry a side/colour marker; behind-BG pairs remain canonical. */
    sbrc r8,5
    rjmp .Lpair_prepared
    tst r21
    breq .Lpair_prepared
    mov r20,r21
    andi r20,3
    breq .Lpair_right_partial
    andi r21,12
    breq .Lpair_left_partial
    mov r30,r18
    ldi r31,hi8(spy_m13_encode)
    lpm r18,Z
    rjmp .Lpair_prepared
.Lpair_right_partial:
    swap r18
    subi r18,lo8(-SPY_R13_PAIR_RIGHT)
    rjmp .Lpair_prepared
.Lpair_left_partial:
    subi r18,lo8(-SPY_R13_PAIR_LEFT)
.Lpair_prepared:
    st X+,r18
    inc r17
    cpi r17,16
    brlo .Lmake_pair
.Lpairs_cached:
    ret
.Lpair_color:
    tst r18
    breq .Lpair_transparent
    or r18,r22
    ldi r30,lo8(SPY_R13_COLORS)
    ldi r31,hi8(SPY_R13_COLORS)
    add r30,r18
    adc r31,r1
    ld r18,Z
.Lpair_transparent:
    ret

.section .text.spy_r13_admission,"ax",@progbits
.global spy_r13_admission
/* First eight sprites per ORIGINAL scanline, independent of X/transparency.
 * r13:r12 =120-byte count scratch, disjoint from any active raster storage.
 * Masks are relative sprite row, allowing reverse OAM drawing afterwards. */
spy_r13_admission:
    movw r26,r12
    ldi r18,120
.Lclear_counts:
    st X+,r1
    dec r18
    brne .Lclear_counts
    ldi r28,lo8(MASK)
    ldi r29,hi8(MASK)
    clr r2
.Ladmit_sprite:
#ifdef SPY_R13_JOBS
    ldi r24,1
    mov r22,r2
    ldi r23,hi8(SPY_M13_PREV_OAM)
    call SpiRamReadU8
    mov r6,r24
#else
    ldi r30,lo8(W)
    ldi r31,hi8(W)
    add r30,r2
    adc r31,r1
    ld r6,Z
#endif
    inc r6
    clr r10
    clr r11
    clr r3
    ldi r18,1
    mov r8,r18
    clr r9
    ldi r18,8
    sbrc r4,5
    ldi r18,16
    mov r7,r18
    /* Y=$ff is hidden, not a wrapping sprite at line zero. */
    tst r6
    breq .Ladmit_done
.Ladmit_row:
    mov r18,r6
    add r18,r3
    brcs .Ladmit_done
    cpi r18,240
    brsh .Ladmit_done
    mov r19,r18
    lsr r19
    movw r26,r12
    add r26,r19
    adc r27,r1
    ld r20,X
    mov r21,r20
    sbrc r18,0
    swap r20
    andi r20,15
    cpi r20,8
    brsh .Ladmit_next
    inc r20
    sbrc r18,0
    rjmp .Ladmit_high
    andi r21,240
    or r20,r21
    rjmp .Ladmit_store
.Ladmit_high:
    swap r20
    andi r21,15
    or r20,r21
.Ladmit_store:
    st X,r20
    /* Only retained image lines need drawing, but all lines count above. */
    subi r18,16
    cpi r18,96
    brlo .Ladmit_visible
    subi r18,104
    cpi r18,96
    brsh .Ladmit_next
.Ladmit_visible:
    or r10,r8
    or r11,r9
.Ladmit_next:
    lsl r8
    rol r9
    inc r3
    cp r3,r7
    brlo .Ladmit_row
.Ladmit_done:
    st Y+,r10
    sbrc r4,5
    std Y+63,r11
    ldi r18,4
    add r2,r18
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_count
    lsl r18
    lsl r18
    cp r2,r18
    breq .Ladmission_done
#else
    brcs .Ladmission_done
#endif
    rjmp .Ladmit_sprite
.Ladmission_done:
    ret

.section .text.spy_r13_hud_prepare,"ax",@progbits
.global spy_r13_hud_prepare
/* Read-only OAM eligibility for original $EF01/$EF12 ROM overlays. Four unique
 * HUD sprites per band plus <=4 other records guarantees NES admission in any
 * OAM order. Those other records must not intersect the HUD's x24..55 span.
 * Count even transparent/off-screen records, just like the original PPU. */
spy_r13_hud_prepare:
    sts spy_r13_keep_hud,r1
    sbrc r24,5
    rjmp .Lhud_reject
    sbrc r24,3
    rjmp .Lhud_reject
    lds r25,spy_r13_hud_color_ready
    tst r25
    SPARSE_FAR_EQ .Lhud_reject
    ldi r26,lo8(W)
    ldi r27,hi8(W)
    ldi r18,64
    clr r23
    clr r25                     /* low/high nibble = upper/lower competitors */
.Lhud_record:
    ld r19,X+
    ld r20,X+
    ld r21,X+
    ld r22,X+
    cpi r19,15
    breq .Lhud_fixed
    cpi r19,119
    breq .Lhud_fixed
    subi r19,8
    cpi r19,15
    brlo .Lhud_upper_overlap
    subi r19,104
    cpi r19,15
    SPARSE_FAR_HS .Lhud_next
    subi r25,lo8(-16)
    cpi r25,0x50
    SPARSE_FAR_HS .Lhud_reject
    rjmp .Lhud_overlap_x
.Lhud_upper_overlap:
    inc r25
    mov r19,r25
    andi r19,15
    cpi r19,5
    SPARSE_FAR_HS .Lhud_reject
.Lhud_overlap_x:
    /* An eight-pixel sprite intersects [24,56) iff left is in [17,55].
     * X clipping does not remove that sprite from the admission count. */
    subi r22,17
    cpi r22,39
    SPARSE_FAR_HS .Lhud_next
    rjmp .Lhud_reject
.Lhud_fixed:
    mov r24,r19
    subi r24,15
    subi r22,24
    cpi r22,25
    SPARSE_FAR_HS .Lhud_reject
    mov r19,r22
    andi r19,7
    SPARSE_FAR_NE .Lhud_reject
    lsr r22
    lsr r22
    lsr r22
    tst r24
    breq .Lhud_slot
    subi r22,lo8(-4)
.Lhud_slot:
    lsl r22
    ldi r30,lo8(.Lhud_match)
    ldi r31,hi8(.Lhud_match)
    add r30,r22
    adc r31,r1
    lpm r19,Z+
    cp r20,r19
    brne .Lhud_reject
    lpm r19,Z
    cp r21,r19
    brne .Lhud_reject
    lsr r22
    ldi r19,1
    tst r22
    breq .Lhud_bit
.Lhud_shift:
    lsl r19
    dec r22
    brne .Lhud_shift
.Lhud_bit:
    mov r24,r23
    and r24,r19
    SPARSE_FAR_NE .Lhud_reject  /* duplicates could exceed four HUDs per band */
    or r23,r19
.Lhud_next:
    dec r18
    SPARSE_FAR_NE .Lhud_record
    cpi r23,255
    brne .Lhud_reject
    ldi r18,8
    sts spy_r13_keep_hud,r18
.Lhud_reject:
    ret

.section .text.spy_r13_hud_install_records,"ax",@progbits
/* Destructive validation runs only after the fresh blank. Each eligible BG
 * cell must contain source colour zero; admitted sprites cannot overlap it.
 * Emit tagged ROM descriptors; remaining cells use the normal RAM blitter. */
.Lhud_install_records:
    lds r18,spy_r13_keep_hud
    tst r18
    SPARSE_FAR_EQ .Lhud_records_done
    ldi r30,lo8(.Lhud_cells)
    ldi r31,hi8(.Lhud_cells)
    movw r12,r30
    clr r16
    clr r10
.Lhud_check_cell:
    movw r30,r12
    lpm r26,Z+
    lpm r27,Z+
    adiw r30,1
    movw r12,r30
    ld r17,X
    ldi r30,lo8(.Lhud_background)
    ldi r31,hi8(.Lhud_background)
    add r30,r16
    adc r31,r1
    st Z,r17
    ldi r18,32
    mul r17,r18
    movw r30,r0
    clr r1
    inc r31
    cpi r17,64
    brlo .Lhud_check_ram
.Lhud_check_rom:
    lpm r19,Z+
    cpi r19,224
    brne .Lhud_checked
    dec r18
    brne .Lhud_check_rom
    rjmp .Lhud_mark_cell
.Lhud_check_ram:
    ld r19,Z+
    cpi r19,224
    brne .Lhud_checked
    dec r18
    brne .Lhud_check_ram
.Lhud_mark_cell:
    mov r19,r16
    ldi r18,1
.Lhud_mask_shift:
    tst r19
    breq .Lhud_mask_set
    lsl r18
    dec r19
    rjmp .Lhud_mask_shift
.Lhud_mask_set:
    or r10,r18
.Lhud_checked:
    inc r16
    cpi r16,8
    brlo .Lhud_check_cell
    ldi r28,lo8(SPY_R13_RESTORE)
    ldi r29,hi8(SPY_R13_RESTORE)
    ldi r30,lo8(.Lhud_cells)
    ldi r31,hi8(.Lhud_cells)
    sts .Lhud_rom_mask,r10
    clr r11
    clr r17
.Lhud_record_emit:
    lpm r26,Z+
    lpm r27,Z+
    lpm r18,Z+
    lsr r10
    brcc .Lhud_record_next
    inc r11
    mov r19,r17
    swap r19
    or r27,r19
    ori r27,128
    st Y+,r26
    st Y+,r27
    st Y+,r18
.Lhud_record_next:
    inc r17
    cpi r17,8
    brlo .Lhud_record_emit
    sts spy_r13_keep_hud,r11
    sts spy_r13_restore_count,r11
.Lhud_records_done:
    ret

.section .text.spy_r13_prepare,"ax",@progbits
.global spy_r13_prepare
/* Conservative eight-line-band admission test. When every band has <=8
 * overlapping sprites, exact admission is unrestricted on every scanline.
 * This read-only preparation runs while the previous picture scans out.
 * Crowded bands prepare exact masks in four unused RAM tiles when possible.
 * If the old picture occupies them, defer to the blank-time restore scratch.
 */
spy_r13_prepare:
    SPARSE_ENTER
    mov r4,r24
    ldi r26,lo8(S+0)
    ldi r27,hi8(S+0)
    ldi r18,24
.Lband_clear:
    st X+,r1
    dec r18
    brne .Lband_clear
    clr r2
.Lband_sprite:
    ldi r30,lo8(W)
    ldi r31,hi8(W)
    add r30,r2
    adc r31,r1
    ld r18,Z
    cpi r18,239
    brsh .Lband_next
    inc r18
    mov r19,r18
    ldi r20,7
    sbrc r4,5
    ldi r20,15
    add r19,r20
    cpi r19,240
    brlo .Lband_last
    ldi r19,239
.Lband_last:
    lsr r18
    lsr r18
    lsr r18
    lsr r19
    lsr r19
    lsr r19
.Lband_count:
    /* Only the 24 retained source bands can affect visible admission. */
    mov r21,r18
    subi r21,2
    cpi r21,12
    brlo .Lband_visible
    dec r21
    cpi r21,12
    brlo .Lband_count_next
    cpi r21,24
    brsh .Lband_count_next
.Lband_visible:
    ldi r26,lo8(S)
    ldi r27,hi8(S)
    add r26,r21
    adc r27,r1
    ld r20,X
    inc r20
    cpi r20,9
    SPARSE_FAR_EQ .Lband_crowded
    st X,r20
.Lband_count_next:
    inc r18
    cp r19,r18
    brsh .Lband_count
.Lband_next:
    ldi r18,4
    add r2,r18
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_count
    lsl r18
    lsl r18
    cp r2,r18
    brne .Lband_sprite
#else
    brcc .Lband_sprite
#endif
    clr r2
    ldi r28,lo8(MASK)
    ldi r29,hi8(MASK)
.Lband_masks:
    ldi r30,lo8(W)
    ldi r31,hi8(W)
    add r30,r2
    adc r31,r1
    ld r18,Z
    mov r30,r18
    clr r31
    sbrc r4,5
    rjmp .Lband_tall
    ldi r20,lo8(.Ladmit8)
    ldi r21,hi8(.Ladmit8)
    add r30,r20
    adc r31,r21
    lpm r18,Z
    st Y+,r18
    rjmp .Lband_mask_next
.Lband_tall:
    /* A tall mask is two adjacent short masks. The wrapped Y+8 lookup
     * remains zero at the hidden bottom edge; no second 512-byte table. */
    mov r19,r18
    ldi r20,lo8(.Ladmit8)
    ldi r21,hi8(.Ladmit8)
    add r30,r20
    adc r31,r21
    lpm r18,Z
    st Y+,r18
    subi r19,lo8(-8)
    mov r30,r19
    clr r31
    add r30,r20
    adc r31,r21
    lpm r18,Z
    std Y+63,r18
.Lband_mask_next:
    ldi r18,4
    add r2,r18
#ifdef SPY_R13_JOBS
    lds r18,spy_r13_job_count
    lsl r18
    lsl r18
    cp r2,r18
    brne .Lband_masks
#else
    brcc .Lband_masks
#endif
.Lband_admit_done:
    sts .Ladmission_pending,r1
    clr r24
    SPARSE_LEAVE
.Lband_crowded:
#ifdef SPY_R13_JOBS
    /* OAM has been frozen in PREV; use its retired internal copy for counts. */
    ldi r18,lo8(W)
    mov r12,r18
    ldi r18,hi8(W)
    mov r13,r18
    rcall spy_r13_admission
    rjmp .Lband_admit_done
#else
    lds r18,spy_m13_count
    cpi r18,61
    brsh .Ladmit_deferred
    /* Tiles60..63 are unreachable by the complete old picture. Never borrow
     * live restore descriptors or change any tile that scanout can address. */
    ldi r18,lo8(ram_tiles+60*32)
    mov r12,r18
    ldi r18,hi8(ram_tiles+60*32)
    mov r13,r18
    rcall spy_r13_admission
    rjmp .Lband_admit_done
.Ladmit_deferred:
    ldi r18,1
    sts .Ladmission_pending,r18
    clr r24
    SPARSE_LEAVE
#endif
