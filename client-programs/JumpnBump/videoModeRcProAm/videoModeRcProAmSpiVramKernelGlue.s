/*
 * R.C. Pro-Am custom video-mode shell, pass 153.
 *
 * Hardware baseline established by pass137/pass138:
 *   - conventional Mode12/Mode23 full-frame shell is stable;
 *   - bundled stock VSYNC mixer gives clean HSync/VSYNC;
 *   - 240 visible pixels at six CPU clocks/pixel are stable.
 *
 * Pass154 keeps the pass152 RAM-tile sprite overlay, fixes the hot-renderer
 * call-site range with an absolute CALL, and preserves the exact first-pixel
 * phase by reclaiming the CALL's extra clock from the preceding wait. Every
 * visible pixel remains one six-clock slot.
 */
#include <avr/io.h>
#include <defines.h>

.global sub_video_mode_rcproam
.extern hsync_pulse
.extern sync_flags
.extern rcproam_vm_ready
.extern rcproam_vm_diag_color
#if M18_LOADING_RASTER
.extern m18_loading_raster
.extern m18_loading_lines
#endif
.extern rcproam_vm_flash_tiles_base
.extern rcproam_vm_row_addr
.extern rcproam_vm_row_bank
.extern rcproam_vm_test_camera_base
.extern rcproam_vm_test_fine_x
.extern rcproam_vm_test_fine_y
.extern rcproam_vm_hot_rows
#if M18_ROW_VRAM16
.extern m18_exact_edge_ptrs
#endif
#if M18_DISPLAY_LIST
.extern rcproam_vm_row_start
.extern m18_raster_run_index
#endif

#ifndef M18_VISIBLE_LINES
#define M18_VISIBLE_LINES 192
#endif
#ifndef RCPROAM_VM_VISIBLE_LINES
#define RCPROAM_VM_VISIBLE_LINES M18_VISIBLE_LINES
#endif
#ifndef M18_LOADING_LINES
#define M18_LOADING_LINES 8
#endif
#ifndef RCPROAM_DIAG_240
#define RCPROAM_DIAG_240 1
#endif
#ifndef RCPROAM_SPI_TILE_DIAG
#define RCPROAM_SPI_TILE_DIAG 0
#endif
#ifndef RCPROAM_SPI_FLASH_TILES
#define RCPROAM_SPI_FLASH_TILES 1
#endif

.equ RCP_SPI_CS_IO,  _SFR_IO_ADDR(PORTA)
.equ RCP_SPI_CS_BIT, PA4
.equ RCP_SPDR_IO,    _SFR_IO_ADDR(SPDR)

#if !RCPROAM_DIAG_240
.section .data
.Lrcp_diag_row:
    .rept 16
        .byte 0xff
    .endr
.Lrcp_fg_color: .byte 0xff
.Lrcp_bg_color: .byte 0x00
#else
/* The production 240-pixel and loading rasters never dereference Y. */
.equ .Lrcp_diag_row,0
#endif

.section .text

sub_video_mode_rcproam:
#if M18_LOADING_RASTER
    /* SPI-free short loading raster. FAT initialization needs ordinary field
     * service, but it must not be interrupted by Mode-18 SPI-map reads.
     * The normal path pays five clocks for this gate; the gameplay entry wait
     * below removes those same five clocks so the established raster phase is
     * unchanged when the option is compiled in. */
    lds  r16,m18_loading_raster
    tst  r16
    breq .Lrcp_not_loading
    jmp  .Lrcp_loading_entry
.Lrcp_not_loading:
#endif
#if RCPROAM_SPI_TILE_DIAG || RCPROAM_SPI_FLASH_TILES
    /* The SPI renderer made the idle label too distant for BRxx.  Use a
     * trampoline only in this build; its ready path is one clock longer than
     * pass138, so WAIT 1344 preserves the exact first-HSync phase. */
    lds  r16,rcproam_vm_ready
    tst  r16
    brne .Lrcp_ready
    rjmp .Lrcp_idle
.Lrcp_ready:
    clr  r1
    ldi  YL,lo8(.Lrcp_diag_row)
    ldi  YH,hi8(.Lrcp_diag_row)
#if M18_DISPLAY_LIST
    clr  r16
    sts  m18_raster_run_index,r16
  #if M18_LOADING_RASTER
    /* Pass 22: was 1336; the emulator's sync audit showed the first raster
     * HSync 5 clocks late (the loading-gate clocks were counted twice). */
    WAIT r16,1331
  #else
    WAIT r16,1341
  #endif
#else
  #if M18_LOADING_RASTER
    WAIT r16,1339
  #else
    WAIT r16,1344
  #endif
#endif
#else
    /* Keep pass137/pass138 controls byte-for-byte on their proven ready gate. */
    lds  r16,rcproam_vm_ready
    tst  r16
    breq .Lrcp_idle
    clr  r1
    ldi  YL,lo8(.Lrcp_diag_row)
    ldi  YH,hi8(.Lrcp_diag_row)
  #if M18_LOADING_RASTER
    WAIT r16,1340
  #else
    WAIT r16,1345
  #endif
#endif

    clr  r20                        /* visible scanline 0..M18_VISIBLE_LINES-1 */
    ldi  r21,2                      /* preserve Mode23 row-state cadence */
    mov  r22,r21
    ldi  r23,RCPROAM_VM_VISIBLE_LINES
    clr  r24

.Lrcp_next_scan_line:
    call hsync_pulse
    clr  r1

#if RCPROAM_SPI_FLASH_TILES
    /* Pass152 re-enables the original six-cycle ROM/RAM tile-source core.
     * Save only the two outer shell registers that the renderer needs as its
     * live tile-ID/dummy registers. r22/r23/r24 are constants and are rebuilt
     * after the raster. These four PUSH clocks are paid back before first pixel. */
    push r20
    push r21

#if M18_DISPLAY_LIST
    /* Pass171 display-list path. The foreground compiler turns camera sections
     * into <=8-line raster runs. The raster reads one run-start list entry per
     * scanline: if the next run has not begun yet it is ignored; at its exact
     * scanline the run index advances. HOT_COMBO packs fine-X in bits 4:2 and
     * the run's starting tile-Y in bits 7:5. This 47-cycle setup replaces the
     * old 21-cycle camera/source-row calculation; the old 26-clock pre-render
     * padding is removed completely so first-pixel phase is unchanged. */
    lds  r16,m18_raster_run_index       /* 2 */
    ldi  ZL,lo8(rcproam_vm_row_start)  /* 3 */
    ldi  ZH,hi8(rcproam_vm_row_start)  /* 4 */
    add  ZL,r16                         /* 5 */
    adc  ZH,r1                          /* 6 */
    ldd  r17,Z+1                        /* 8: next run start */
    cp   r20,r17                        /* 9 */
    brne .Lm18_keep_run                 /* event: +1, no-event: +2 */
    inc  r16                            /* event +2 */
    sts  m18_raster_run_index,r16       /* event +4 */
    adiw ZL,1                           /* event +6 */
    rjmp .Lm18_run_selected             /* event +8 */
.Lm18_keep_run:
    WAIT r17,6                          /* no-event also +8 */
.Lm18_run_selected:
    ld   r17,Z                          /* 19: current run start line */
    mov  r18,r16                        /* 20 */
    ldi  r19,HOT_ROW_BYTES                         /* 21 */
    mul  r18,r19                        /* 23: hot descriptor offset */
    ldi  ZL,lo8(rcproam_vm_hot_rows)    /* 24 */
    ldi  ZH,hi8(rcproam_vm_hot_rows)    /* 25 */
    add  ZL,r0                          /* 26 */
    adc  ZH,r1                          /* 27 */
    clr  r1                             /* 28 */
    ldd  r19,Z+HOT_COMBO                       /* 30: source bits/fine-X/tile-Y */
    mov  r25,r19                        /* 31 */
    lsr  r25                            /* 32 */
    lsr  r25                            /* 33 */
    lsr  r25                            /* 34 */
    lsr  r25                            /* 35 */
    lsr  r25                            /* 36: starting tile-Y */
    mov  r18,r20                        /* 37 */
    sub  r18,r17                        /* 38: line within run */
    add  r25,r18                        /* 39: current tile-Y */
    lsl  r25                            /* 40 */
    lsl  r25                            /* 41 */
    lsl  r25                            /* 42: pixel-row byte offset */
    mov  r16,r19                        /* 43 */
    lsr  r16                            /* 44 */
    lsr  r16                            /* 45 */
    andi r16,7                          /* 46: legal ANDI high register */
    mov  r8,r16                         /* 47: current run fine-X */
#else
    /* source_y = visible line + fine_y, then source tile row.  The foreground
     * camera scalar is the row-0 SPI address of logical tile1 for BOTH aligned
     * and fine-X paths. This block remains the pass151 21-cycle address setup. */
    lds  r12,rcproam_vm_test_fine_y  /* 2 */
    mov  r17,r20                     /* 3 */
    add  r17,r12                     /* 4: source_y 0..230 */
    mov  r13,r17                     /* 5: retain source_y */
    lsr  r17                         /* 6 */
    lsr  r17                         /* 7 */
    lsr  r17                         /* 8: source tile row 0..24 */
    ldi  r18,128                     /* 9: 128-cell map stride */
    mul  r17,r18                     /* 11 */
    lds  r26,rcproam_vm_test_camera_base   /* 13 */
    lds  r27,rcproam_vm_test_camera_base+1 /* 15 */
    add  r26,r0                      /* 16 */
    adc  r27,r1                      /* 17 */
    clr  r1                          /* 18 */
    clr  r15                         /* 19: track map is in SPI bank 0 */
    ldi  r18,64                      /* 20: graphics tile bytes */
    nop                              /* 21 */
#endif

    cbi  RCP_SPI_CS_IO,RCP_SPI_CS_BIT
    ldi  r16,0x03
    out  RCP_SPDR_IO,r16

#if M18_DISPLAY_LIST
    /* 17 clocks while READ command shifts: fetch initial override state and
     * the precomputed dispatch target, plus this run's SPI bank. */
    ldd  r18,Z+0                     /* 2: gap countdown */
    ldd  r12,Z+1                     /* 4: RAM tile offset low */
    ldd  r13,Z+2                     /* 6: RAM tile offset high */
    ldd  YL,Z+3                      /* 8: successor [gap,index] stream */
    ldd  YH,Z+4                      /* 10 */
    ldd  r10,Z+HOT_TARGET_LO                    /* 12: dispatch target low */
    ldd  r11,Z+HOT_TARGET_HI                    /* 14: target high */
    ldd  r15,Z+HOT_ADDR_BANK                    /* 16: SPI bank */
    nop                              /* 17 */

    out  RCP_SPDR_IO,r15
#else
    /* 17 clocks while READ command shifts: build the descriptor pointer.
     * The single scratch set is completed during VBlank before publication. */
    mov  r25,r13                     /* 1 */
    andi r25,7                       /* 2 */
    lsl  r25                         /* 3 */
    lsl  r25                         /* 4 */
    lsl  r25                         /* 5: pixel-row byte offset */
    ldi  r19,HOT_ROW_BYTES                      /* 6 */
    mul  r17,r19                     /* 8: source row * hot-record bytes */
    ldi  ZL,lo8(rcproam_vm_hot_rows)         /* 9 */
    ldi  ZH,hi8(rcproam_vm_hot_rows)        /* 10 */
    nop                                      /* 11 */
    nop                                      /* 12 */
    add  ZL,r0                               /* 13 */
    adc  ZH,r1                               /* 14 */
    clr  r1                                  /* 15 */
    nop                                      /* 16 */
    nop                                      /* 17 */

    out  RCP_SPDR_IO,r15
#endif

#if M18_DISPLAY_LIST
#if M18_ROW_VRAM16
    /* Pass 18 exact-row path. HOT_ADDR is the row-pointer-stream address for
     * the first scanline in this <=8-line run. Unlike an 8-bit tile map, that
     * source changes on EVERY scanline, so add lineWithinRun * (44*2=88).
     * Jump'n'Bump's row-pointer VRAM lives wholly below 64 KiB, hence the hot
     * bank byte selected in the preceding window remains valid. */
    ldd  r6,Z+HOT_ADDR_LO                      /* 2: run-base address low */
    ldd  r7,Z+HOT_ADDR_HI                     /* 4: run-base address high */
    mov  r16,r20                     /* 5 */
    sub  r16,r17                     /* 6: line within run */
    ldi  r23,88                      /* 7 */
    mul  r16,r23                     /* 9: 16-bit row-stride delta */
    add  r6,r0                       /* 10 */
    adc  r7,r1                       /* 11 */
    clr  r1                          /* 12 */
    ldi  r21,0xff                    /* 13: SPI dummy */
    ldi  r22,64                      /* 14: RAM tile bytes */
    nop                              /* 15 */
    nop                              /* 16 */
    nop                              /* 17 */
#else
    /* 17 clocks while bank shifts: establish ROM/RAM row bases and fetch the
     * run's SPI address high byte. Fine-X was unpacked before CS went low. */
    lds  r2,rcproam_vm_flash_tiles_base   /* 2 */
    lds  r3,rcproam_vm_flash_tiles_base+1 /* 4 */
    add  r2,r25                      /* 5 */
    adc  r3,r1                       /* 6 */
    ldi  r16,lo8(rcproam_vm_ram_tiles)    /* 7 */
    mov  r4,r16                           /* 8 */
    ldi  r16,hi8(rcproam_vm_ram_tiles)    /* 9 */
    mov  r5,r16                           /* 10 */
    add  r4,r25                           /* 11 */
    adc  r5,r1                            /* 12 */
    ldd  r7,Z+HOT_ADDR_HI                          /* 14: address high */
    ldi  r21,0xff                         /* 15: SPI dummy */
    ldi  r22,64                           /* 16: tile bytes */
    nop                                   /* 17 */
#endif

    out  RCP_SPDR_IO,r7
#else
    /* 17 clocks while bank shifts: initial override transition state and
     * precomputed program-word target. */
    ldd  r18,Z+0                     /* 2: gap countdown */
    ldd  r12,Z+1                     /* 4: RAM tile offset low */
    ldd  r13,Z+2                     /* 6: RAM tile offset high */
    ldd  YL,Z+3                      /* 8: successor [gap,index] stream */
    ldd  YH,Z+4                      /* 10 */
    ldd  r10,Z+HOT_TARGET_LO                    /* 12: computed dispatch target low */
    ldd  r11,Z+HOT_TARGET_HI                    /* 14: target high */
    nop                              /* 15 */
    nop                              /* 16 */
    nop                              /* 17 */

    out  RCP_SPDR_IO,r27
#endif

#if M18_DISPLAY_LIST
#if M18_ROW_VRAM16
    /* Pass 21 exact edge cache fetch.  The cache is 4 bytes per visible line,
     * so an 8-bit line*4 wraps at scanline 64.  MUL keeps the full 16-bit
     * offset.  Also never LD into r26/r27 while X itself is r27:r26: AVR
     * defines post-increment pointer/destination overlap as undefined.
     *
     * This sequence is still exactly 17 clocks, matching the old address
     * transfer window.  r6:r7 receive tile0 safely; tile1 goes to r14:r15;
     * only after all four loads do we publish tile0 into r26:r27. */
#if JNB_AUDIO
    ldi r16,3
    mul r20,r16
    ldi XL,lo8(m18_exact_edge_ptrs)
    ldi XH,hi8(m18_exact_edge_ptrs)
    add XL,r0
    adc XH,r1
    clr r1
    ld r2,X+
    ld r3,X+
    ld r15,X
    movw XL,r2
    andi XH,15
    mov r14,r3
    lsr r15
    ror r14
    mov r16,r14
    andi r16,248
    mov r14,r16
    lsl XL
    rol XH
    lsl XL
    rol XH
    lsl XL
    rol XH
#else
    ldi  r16,4                       /* 1 */
    mul  r20,r16                     /* 3: r1:r0 = line * 4 */
    ldi  r26,lo8(m18_exact_edge_ptrs) /* 4 */
    ldi  r27,hi8(m18_exact_edge_ptrs) /* 5 */
    add  r26,r0                      /* 6 */
    adc  r27,r1                      /* 7 */
    clr  r1                          /* 8 */
    /* Pass 22: tile0 goes through r2:r3, NOT r6:r7.  r6 still holds the
     * row-pointer stream address LOW byte, which is sent right after this
     * window; Pass 21 overwrote it with tile0's pointer low byte, so every
     * scanline streamed row pointers from the wrong SPI address (scrambled
     * background).  r2:r3 are unused by the 16-bit exact-row hot loops. */
    ld   r2,X+                       /* 10: tile0 pointer low */
    ld   r3,X+                       /* 12: tile0 pointer high */
    ld   r14,X+                      /* 14: tile1 pointer low */
    ld   r15,X                       /* 16: tile1 pointer high */
    movw r26,r2                      /* 17: publish tile0 */
#endif
#else
    /* 17 clocks while high address shifts: prepare tile0/tile1 pointers and
     * fetch the run's SPI address low byte. r19 already holds HOT_COMBO. */
    ldd  r6,Z+HOT_ADDR_LO                      /* 2: address low */
    ldd  r26,Z+5                     /* 4 */
    ldd  r27,Z+6                     /* 6 */
    ldd  r14,Z+7                     /* 8 */
    ldd  r15,Z+8                     /* 10 */
    add  r26,r25                     /* 11 */
    adc  r27,r1                      /* 12 */
    add  r14,r25                     /* 13 */
    adc  r15,r1                      /* 14 */
    nop                              /* 15 */
    nop                              /* 16 */
    nop                              /* 17 */
#endif

    out  RCP_SPDR_IO,r6
#else
    /* 17 clocks while high address shifts: establish ROM/RAM pixel-row bases
     * and the constants consumed by the original six-cycle transition core. */
    lds  r2,rcproam_vm_flash_tiles_base   /* 2 */
    lds  r3,rcproam_vm_flash_tiles_base+1 /* 4 */
    add  r2,r25                      /* 5 */
    adc  r3,r1                       /* 6 */
    ldi  r19,lo8(rcproam_vm_ram_tiles)         /* 7 */
    mov  r4,r19                               /* 8 */
    ldi  r19,hi8(rcproam_vm_ram_tiles)        /* 9 */
    mov  r5,r19                               /* 10 */
    add  r4,r25                               /* 11 */
    adc  r5,r1                                /* 12 */
    lds  r8,rcproam_vm_test_fine_x  /* 14: actual 0..7 */
    ldi  r21,0xff                    /* 15: SPI dummy */
    ldi  r22,64                      /* 16: tile bytes */
    nop                              /* 17 */

    out  RCP_SPDR_IO,r26
#endif

#if M18_DISPLAY_LIST
#if M18_ROW_VRAM16
    /* While A7..A0 shifts, convert cached row starts to the legacy pointer ABI
     * (one byte past the first visible pixel) and establish the current RAM
     * pixel-row base. */
    add  r26,r8                      /* 1: tile0 + fineX */
    adc  r27,r1                      /* 2 */
    adiw r26,1                       /* 4: past first visible pixel */
    ldi  r16,1                       /* 5: ADIW cannot target r14:r15 */
    add  r14,r16                     /* 6 */
    adc  r15,r1                      /* 7: tile1 past pixel0 */
    ldi  r16,lo8(rcproam_vm_ram_tiles) /* 8 */
    mov  r4,r16                      /* 9 */
    ldi  r16,hi8(rcproam_vm_ram_tiles) /* 10 */
    mov  r5,r16                      /* 11 */
    add  r4,r25                      /* 12: current 0..7 RAM pixel row */
    adc  r5,r1                       /* 13 */
    nop                              /* 14 */
    nop                              /* 15 */
    nop                              /* 16 */
    nop                              /* 17 */
#else
    /* Tile pointers are already prepared. Preserve the same 17-clock low-byte
     * transfer window before launching logical tile1. */
    WAIT r16,17
#endif
#else
    /* 17 clocks while low address shifts: tile0/tile1 pointers already point
     * just past their cached first visible pixel; add this scanline's row. */
    ldd  r26,Z+5                     /* 2 */
    ldd  r27,Z+6                     /* 4 */
    ldd  r14,Z+7                     /* 6 */
    ldd  r15,Z+8                     /* 8 */
#if M18_ROW_VRAM16
    nop                              /* 9 */
    nop                              /* 10 */
    nop                              /* 11 */
    nop                              /* 12 */
#else
    add  r26,r25                     /* 9 */
    adc  r27,r1                      /* 10 */
    add  r14,r25                     /* 11 */
    adc  r15,r1                      /* 12 */
#endif
    ldd  r19,Z+HOT_COMBO                    /* 14: tile0/tile1 RAM source bits */
    nop                              /* 15 */
    nop                              /* 16 */
    nop                              /* 17 */

#endif

#if M18_ROW_VRAM16
    /* Pass 21: foreground has already patched m18_exact_edge_ptrs for any
     * tile0/tile1 RAM override.  Keep exactly the two clocks occupied by the
     * stable 8-bit renderer's tile1 launch, so first-pixel phase is identical
     * to Pass 16 instead of 14 clocks late. */
    nop
    nop
#else
    /* Launch logical tile1. rcproam_vm_render_scanline_hot receives its byte,
     * immediately launches tile2, then RET-dispatches through r10:r11. */
    out  RCP_SPDR_IO,r21
    nop
#endif

    /* Load the two edge pixels directly from the already prepared tile
     * pointers. This replaces pass154's 464-byte live edge cache. ROM LPM and
     * SRAM LD paths are balanced to nine clocks per pixel, so the two loads
     * cost 18 clocks versus the old 12; WAIT27 pays back the six-clock delta. */
    movw ZL,r26                      /* 1 */
    sbiw ZL,1                        /* 3: tile0 first visible pixel */
    sbrs r19,0                       /* RAM:2 / ROM:1 */
    rjmp .Lrcp_edge0_rom             /* ROM +2 */
    ld   r16,Z                       /* RAM +2 */
    rjmp .Lrcp_edge0_done            /* RAM +2 => 6 */
.Lrcp_edge0_rom:
    lpm  r16,Z                       /* ROM +3 => 6 */
.Lrcp_edge0_done:
    movw ZL,r14                      /* 10 */
    sbiw ZL,1                        /* 12: tile1 pixel0 */
    sbrs r19,1
    rjmp .Lrcp_edge1_rom
    ld   r17,Z
    rjmp .Lrcp_edge1_done
.Lrcp_edge1_rom:
    lpm  r17,Z
.Lrcp_edge1_done:                    /* 18 clocks total */
    /* Pass162: rcproam_vm_render_scanline_hot gained one balanced CPSE clock
     * so aligned X can retain tile1 in SPDR.  Remove one pre-render wait clock
     * to keep the first visible pixel at the exact pass151/pass161 phase. */
#if !M18_DISPLAY_LIST
    WAIT r19,26
#endif

    /* With M18_DISPLAY_LIST the 47-cycle run selector is exactly 26 clocks
     * longer than the legacy 21-cycle camera setup, so it consumes the entire
     * old WAIT26 and needs no padding here. */
    call rcproam_vm_render_scanline_hot

    /* Pass164 timing audit against the hardware-proven pass151 line found the
     * RAM-capable path was still two clocks too long HSync-to-HSync.  The hot
     * renderer's RET dispatch / close tail plus the absolute HSync CALL leave
     * two clocks more than the old ROM-only line even after the pass155 state
     * restore compensation.  Remove those two clocks here; this wait is after
     * the DAC has already been blanked, so pixel cadence and horizontal scroll
     * phase are untouched. */
    pop  r21
    pop  r20
    ldi  r22,2
    ldi  r23,RCPROAM_VM_VISIBLE_LINES
    clr  r24
    /* Pass 21 exact-row setup is phase-equivalent to the stable Pass-16
     * pre-render path again, so restore the original post-render wait too. */
    WAIT r19,(23 - (11 * JNB_AUDIO)) - CENTER_ADJUSTMENT

#elif RCPROAM_SPI_TILE_DIAG
    /*
     * Replace the pass138 146-cycle pre-render WAIT with a fixed 107-cycle
     * SPI pre-arm plus 39 cycles of padding.  The first visible DAC write is
     * therefore at exactly the same phase as the hardware-proven pass138
     * solid raster.
     *
     * Test-map contract for this isolation pass:
     *   base   = 0
     *   width  = 64 cells
     *   x      = 0
     *   y row  = visible_line >> 3
     * Thus byte address = (visible_line >> 3) * 64.
     */
    mov  r26,r20                    /* 1 */
    lsr  r26                        /* 2 */
    lsr  r26                        /* 3 */
    lsr  r26                        /* 4: source tile row */
    ldi  r18,64                     /* 5 */
    mul  r26,r18                    /* 7 */
    movw r26,r0                     /* 8: r27:r26 = row*64 */
    clr  r1                         /* 9 */

    cbi  RCP_SPI_CS_IO,RCP_SPI_CS_BIT /* +2 */
    ldi  r17,0x03                   /* READ command */
    out  RCP_SPDR_IO,r17
    WAIT r19,17

    out  RCP_SPDR_IO,r1             /* A23..A16 = bank 0 */
    WAIT r19,17
    out  RCP_SPDR_IO,r27            /* A15..A8 */
    WAIT r19,17
    out  RCP_SPDR_IO,r26            /* A7..A0 */
    WAIT r19,17

    ldi  r25,0xff                   /* sequential-read dummy byte */
    out  RCP_SPDR_IO,r25
    WAIT r19,17
    in   r16,RCP_SPDR_IO            /* source tile 0 */

    /* Convert 0..15 test-map IDs into visibly distinct BBGGGRRR colors. */
    swap r16
    ori  r16,0x07

    /* Tile 1 transfer is in flight while the renderer reaches its first
     * receive slot. */
    out  RCP_SPDR_IO,r25

    /* 107 cycles above + 39 = pass138's 146-cycle pre-render wait. */
    WAIT r19,39

    rcall .Lrcp_render_spi_ids_240

    /* SPI renderer epilogue is two clocks longer than pass138 because it
     * raises RAM CS before blanking the DAC. Move exactly two clocks out of
     * the post-render wait; total HSync-to-HSync cadence stays unchanged. */
    WAIT r19,34 - CENTER_ADJUSTMENT

#elif RCPROAM_DIAG_240
    WAIT r19,281 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT - 3 + 3
    rcall .Lrcp_render_solid_240
    WAIT r19,36 - CENTER_ADJUSTMENT
#else
    WAIT r19,281 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT - 3 + 3
    rcall .Lrcp_render_row_128
    WAIT r19,68 - CENTER_ADJUSTMENT
#endif

    /* Keep the exact pass137/pass138 Mode23 bookkeeping cadence. */
    clt
    cpi  r21,1
    breq .+2
    set
    brts .+2
    add  YL,r24
    brts .+2
    adc  YH,r1

    dec  r21
    brne .+2
    mov  r21,r22

    inc  r20
    cp   r20,r23
#if RCPROAM_SPI_FLASH_TILES
    /* New flash setup makes the backward BRNE exceed AVR's +/-64-word range.
     * Continuing path: BREQ(1)+RJMP(2)=3 vs old taken BRNE(2). Final path:
     * BREQ(2)=2 vs old not-taken BRNE(1). WAIT33 above compensates exactly. */
    breq .Lrcp_frame_done
    rjmp .Lrcp_next_scan_line
.Lrcp_frame_done:
    nop                     /* Pass 22: exit BREQ(2)+NOP = continue BREQ(1)+RJMP(2) */
#else
    brne .Lrcp_next_scan_line
#endif

    call hsync_pulse

    lds  ZL,sync_flags
    ldi  r20,SYNC_FLAG_FIELD
    ori  ZL,SYNC_FLAG_VSYNC
    eor  ZL,r20
    sts  sync_flags,ZL

    ldi  ZL,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),ZL

    clr  r1
    ret

#if M18_LOADING_RASTER
.Lrcp_loading_entry:
    clr  r1
    ldi  YL,lo8(.Lrcp_diag_row)
    ldi  YH,hi8(.Lrcp_diag_row)
    /* Loading image phase is not gameplay-critical; this matches the proven
     * solid-raster shell closely while keeping the short path independent of
     * SPI-map/display-list setup. */
    /* Pass 22: 1343 -> 1336 per the emulator sync audit (first loading-field
     * HSync was 7 clocks late). */
    WAIT r16,1336
    clr  r20
    ldi  r21,2
    mov  r22,r21
    lds  r23,m18_loading_lines
    clr  r24
.Lrcp_loading_next:
    call hsync_pulse
    WAIT r19,281 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT
    rcall .Lrcp_render_loading_240
    WAIT r19,36 - CENTER_ADJUSTMENT

    clt
    cpi  r21,1
    breq .+2
    set
    brts .+2
    add  YL,r24
    brts .+2
    adc  YH,r1
    dec  r21
    brne .+2
    mov  r21,r22
    inc  r20
    cp   r20,r23
    brne .Lrcp_loading_next
    nop                     /* Pass 22: exit BRNE(1)+NOP = loop BRNE(2) */

    call hsync_pulse
    lds  ZL,sync_flags
    ldi  r20,SYNC_FLAG_FIELD
    ori  ZL,SYNC_FLAG_VSYNC
    eor  ZL,r20
    sts  sync_flags,ZL
    ldi  ZL,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),ZL
    clr  r1
    ret
#endif

.Lrcp_idle:
    /* Pass178: even with the SPI renderer disabled, this video-mode entry is
     * still invoked once per field. Publish a normal Mode-18 VSync event so
     * WaitVsync() remains usable during SD/FAT initialization. Pass177 left
     * the flag permanently clear here, so CUzeBox's ACMD41 recovery deadlocked
     * in WaitVsync(36) while showing only the diagnostic color. */
    lds  r16,rcproam_vm_diag_color
    tst  r16
    breq .Lrcp_idle_no_color
    out  PIXOUT,r16
.Lrcp_idle_no_color:
    lds  ZL,sync_flags
    ldi  r20,SYNC_FLAG_FIELD
    ori  ZL,SYNC_FLAG_VSYNC
    eor  ZL,r20
    sts  sync_flags,ZL
    clr  r1
    ret


/* --------------------------------------------------------------------- */
/* Pass151: fine-X ROM-only SPI renderer (timing from pass149).           */
/*                                                                       */
/* effective fine X is 1..8:                                             */
/*   1..7 = ordinary fine offset,                                        */
/*   8    = aligned camera encoded as zero prefix + full 8-pixel suffix. */
/* Output is always exactly 240 six-clock pixels:                         */
/*   (8-f) tile0 + 29 full tiles + f tile30.                             */
/* --------------------------------------------------------------------- */
.Lrcp_render_spi_flash_fine_240:
    /* 13-cycle computed dispatch + four-cycle entry stub = the same
     * 17-cycle renderer-entry phase as pass141/pass147. */
    nop
    ldi  r19,29
#ifndef __clang__
    ldi  ZL,lo8(pm(.Lrcp_fine_entry_base))
    ldi  ZH,hi8(pm(.Lrcp_fine_entry_base))
#else
    ldi  ZL,lo8(.Lrcp_fine_entry_base)
    ldi  ZH,hi8(.Lrcp_fine_entry_base)
    lsr  ZH
    ror  ZL
#endif
    mov  r9,r8
    dec  r9                         /* effective 1..8 -> table 0..7 */
    mov  r11,r9
    lsl  r9
    add  r9,r11                     /* *3 program words per entry */
    add  ZL,r9
    adc  ZH,r1
    ijmp

    /* Each entry is exactly three words and four cycles. */
.Lrcp_fine_entry_base:
    nop
    movw ZL,r26
    rjmp .Lrcp_fine_p1
    nop
    movw ZL,r26
    rjmp .Lrcp_fine_p2
    nop
    movw ZL,r26
    rjmp .Lrcp_fine_p3
    nop
    movw ZL,r26
    rjmp .Lrcp_fine_p4
    nop
    movw ZL,r26
    rjmp .Lrcp_fine_p5
    nop
    movw ZL,r26
    rjmp .Lrcp_fine_p6
    nop
    movw ZL,r26
    rjmp .Lrcp_fine_p7
    movw ZL,r14
    mov  r16,r17
    rjmp .Lrcp_fine_full_p0         /* effective 8: no tile0 prefix */

    /* Prefix: starting at pN naturally emits N..7.  Every visible slot is
     * six cycles; p7 installs cached tile1 and falls into the 29-tile loop. */
.Lrcp_fine_p1:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lrcp_fine_p2:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lrcp_fine_p3:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lrcp_fine_p4:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lrcp_fine_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lrcp_fine_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lrcp_fine_p7:
    out  PIXOUT,r16
    movw ZL,r14
    mov  r16,r17
    nop
    rjmp .Lrcp_fine_full_p0

    /* Full logical tiles 1..29.  SPI contains tile2 at the first p0. */
.Lrcp_fine_full_p0:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r17,RCP_SPDR_IO
    out  RCP_SPDR_IO,r25
.Lrcp_fine_full_p1:
    out  PIXOUT,r16
    lpm  r16,Z+
    mul  r17,r18
.Lrcp_fine_full_p2:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw r10,r0
    add  r10,r12
.Lrcp_fine_full_p3:
    out  PIXOUT,r16
    lpm  r16,Z+
    adc  r11,r13
    nop
.Lrcp_fine_full_p4:
    out  PIXOUT,r16
    lpm  r16,Z+
    clr  r1                         /* MUL high byte no longer needed */
    nop
.Lrcp_fine_full_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lrcp_fine_full_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw ZL,r10
    dec  r19
.Lrcp_fine_full_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .Lrcp_fine_full_p0
    dec  r8                         /* seeds suffix last-pixel Z state */

    /* r16 is tile30 pixel0 and Z points to pixel1.  The prior DEC's Z flag
     * survives OUT/LPM.  Taken BREQ=2 and non-taken BREQ+DEC=1+1, so every
     * suffix pixel remains exactly six cycles.  Eight slots cover f=8. */
.Lrcp_fine_suffix0:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8
.Lrcp_fine_suffix1:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8
.Lrcp_fine_suffix2:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8
.Lrcp_fine_suffix3:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8
.Lrcp_fine_suffix4:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8
.Lrcp_fine_suffix5:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8
.Lrcp_fine_suffix6:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8
.Lrcp_fine_suffix7:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lrcp_fine_done
    dec  r8

.Lrcp_fine_done:
    sbi  RCP_SPI_CS_IO,RCP_SPI_CS_BIT
    clr  r16
    out  PIXOUT,r16
    ret

/* --------------------------------------------------------------------- */
/* Pass139: 30 SPI tile IDs, each held for eight 6-clock pixels.          */
/* --------------------------------------------------------------------- */

/* Plain six-clock pixel slot. */
.macro RCP_ID_PIXEL
    out PIXOUT,r16
    nop
    nop
    nop
    nop
    nop
.endm

/* Tile N for N=0..27.  Tile N+1 was launched earlier.  Read/transform that
 * byte in p4, launch N+2 in p5, and switch color in p7.  Every slot remains
 * exactly six clocks. */
.macro RCP_ID_TILE_PIPE
    RCP_ID_PIXEL                    /* p0 */
    RCP_ID_PIXEL                    /* p1 */
    RCP_ID_PIXEL                    /* p2 */
    RCP_ID_PIXEL                    /* p3 */

    out  PIXOUT,r16                 /* p4 */
    in   r17,RCP_SPDR_IO
    swap r17
    nop
    nop
    nop

    out  PIXOUT,r16                 /* p5 */
    out  RCP_SPDR_IO,r25            /* launch following tile ID */
    ori  r17,0x07
    nop
    nop
    nop

    RCP_ID_PIXEL                    /* p6 */

    out  PIXOUT,r16                 /* p7 */
    mov  r16,r17
    nop
    nop
    nop
    nop
.endm

/* Tile 28 receives tile29 but deliberately does not launch tile30. */
.macro RCP_ID_TILE_PENULT
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL

    out  PIXOUT,r16
    in   r17,RCP_SPDR_IO
    swap r17
    nop
    nop
    nop

    out  PIXOUT,r16
    ori  r17,0x07
    nop
    nop
    nop
    nop

    RCP_ID_PIXEL

    out  PIXOUT,r16
    mov  r16,r17
    nop
    nop
    nop
    nop
.endm

/* Tile29: final source color; no SPI transaction remains in flight. */
.macro RCP_ID_TILE_LAST
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL
    RCP_ID_PIXEL
.endm

.Lrcp_render_spi_ids_240:
    /* Match pass138's 17-cycle renderer-entry phase before the first OUT. */
    .rept 17
        nop
    .endr

    /* tiles 0..27 */
    .rept 28
        RCP_ID_TILE_PIPE
    .endr
    RCP_ID_TILE_PENULT             /* tile28 -> receives tile29 */
    RCP_ID_TILE_LAST               /* tile29 */

    /* Pass138 blanking epilogue was CLR+OUT+RET = 6 clocks.  Raising CS adds
     * two clocks, compensated by shell WAIT 34 instead of 36. */
    sbi  RCP_SPI_CS_IO,RCP_SPI_CS_BIT
    clr  r16
    out  PIXOUT,r16
    ret

/* --------------------------------------------------------------------- */
/* Pass138 control: 240 white pixels at six clocks/pixel.                 */
/* --------------------------------------------------------------------- */
#if M18_LOADING_RASTER
.Lrcp_render_loading_240:
#if JNB_AUDIO
    lds  r16,m18_loading_raster
    cpi  r16,2
    breq .Lrcp_progress_240
#endif
    lds  r16,rcproam_vm_diag_color
    ldi  r18,240
#if JNB_AUDIO
    .rept 10
#else
    .rept 14
#endif
        nop
    .endr
.Lrcp_loading_240_loop:
    out  PIXOUT,r16
    nop
    nop
    dec  r18
    brne .Lrcp_loading_240_loop
    nop
    clr  r16
    out  PIXOUT,r16
    ret
#if JNB_AUDIO
.Lrcp_progress_240:
    /* Reuse the idle PCM ring; never touch the SD/SPI bus in this raster.
     * Both paths have the same first-pixel phase and total cycle count. */
    ldi  XL,lo8(jnb_audio_ring)
    ldi  XH,hi8(jnb_audio_ring)
    ldi  r18,240
    .rept 7
        nop
    .endr
.Lrcp_progress_loop:
    ld   r16,X+
    out  PIXOUT,r16
    dec  r18
    brne .Lrcp_progress_loop
    nop
    nop
    nop
    clr  r16
    out  PIXOUT,r16
    ret
#endif
#endif

.Lrcp_render_solid_240:
    ldi  r16,0xff
    ldi  r18,240
    .rept 15
        nop
    .endr
.Lrcp_solid_240_loop:
    out  PIXOUT,r16
    nop
    nop
    dec  r18
    brne .Lrcp_solid_240_loop
    nop
    clr  r16
    out  PIXOUT,r16
    ret

/* --------------------------------------------------------------------- */
/* Pass137 control: known-good Mode23-shaped 128-pixel white scanline.    */
/* --------------------------------------------------------------------- */
#if !RCPROAM_DIAG_240
.Lrcp_render_row_128:
    movw r2,YL
    ldi  r18,16

    lds  r14,.Lrcp_fg_color
    lds  r15,.Lrcp_bg_color

    lpm
    lpm

    ld   r16,Y+

.Lrcp_main_loop_128:
    /* pixels 0..6: each block is timing-balanced whether the bit is set or not */
    mov  r0,r14
    sbrs r16,7
    mov  r0,r15
    out  PIXOUT,r0
    lpm
    lpm
    nop

    mov  r0,r14
    sbrs r16,6
    mov  r0,r15
    out  PIXOUT,r0
    lpm
    lpm
    nop

    mov  r0,r14
    sbrs r16,5
    mov  r0,r15
    out  PIXOUT,r0
    lpm
    lpm
    nop

    mov  r0,r14
    sbrs r16,4
    mov  r0,r15
    out  PIXOUT,r0
    lpm
    lpm
    nop

    mov  r0,r14
    sbrs r16,3
    mov  r0,r15
    out  PIXOUT,r0
    lpm
    lpm
    nop

    mov  r0,r14
    sbrs r16,2
    mov  r0,r15
    out  PIXOUT,r0
    lpm
    lpm
    nop

    mov  r0,r14
    sbrs r16,1
    mov  r0,r15
    out  PIXOUT,r0
    lpm
    lpm
    nop

    /* pixel 7 and byte-loop bookkeeping share the same Mode23 cadence */
    mov  r0,r14
    sbrs r16,0
    mov  r0,r15
    out  PIXOUT,r0
    rjmp .

    ld   r16,Y+
    dec  r18
    brne .Lrcp_main_loop_128

    lpm
    clr  r0
    out  PIXOUT,r0
    movw YL,r2
    ret
#endif
