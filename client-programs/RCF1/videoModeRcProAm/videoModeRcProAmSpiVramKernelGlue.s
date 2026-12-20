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
#if RCPROAM_ADPCM4
.extern update_sound_rcproam
.extern rcproam_vm_prime_frame_start
.extern sync_pulse
#endif
.extern sync_flags
.extern first_render_line
.extern rcproam_vm_ready
.extern rcproam_vm_diag_color
.extern rcproam_vm_flash_tiles_base
.extern rcproam_vm_row_addr
.extern rcproam_vm_test_camera_base
.extern rcproam_vm_test_fine_x
.extern rcproam_vm_test_fine_y
.extern rcproam_vm_hot_rows

#ifndef RCPROAM_VM_VISIBLE_LINES
#define RCPROAM_VM_VISIBLE_LINES 192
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

.section .bss
#if RCPROAM_ADPCM4
rcproam_vm_fused_lines_left: .space 1
#endif

.section .data
.Lrcp_diag_row:
    .rept 16
        .byte 0xff
    .endr
.Lrcp_fg_color: .byte 0xff
.Lrcp_bg_color: .byte 0x00

.section .text

sub_video_mode_rcproam:
#if RCPROAM_SPI_TILE_DIAG || RCPROAM_SPI_FLASH_TILES
    /* The SPI renderer made the idle label too distant for BRxx. */
    lds  r16,rcproam_vm_ready
    tst  r16
    brne .Lrcp_ready
    rjmp .Lrcp_idle
#else
    /* Keep pass137/pass138 controls byte-for-byte on their proven ready gate. */
    lds  r16,rcproam_vm_ready
    tst  r16
    breq .Lrcp_idle
#endif

.Lrcp_ready:
#if RCPROAM_ADPCM4 && RCPROAM_SPI_FLASH_TILES
    /* Pass220: conventional Mode-18 frame entry with a fused visible-line
     * scheduler.  The MegaBomber-derived mixer owns audio SPI first, raises
     * HSync at its fixed phase, closes audio SPI, then spools the VRAM READ
     * address while advancing already-prepared row state.  The renderer starts
     * with logical tile1 already in flight. */
    /* Pass221: only start a fused frame on the FIRST render line. While
     * ready==0 the kernel calls this mode on every render-window line, so
     * ready can flip to 1 mid-window. Starting 192 fused lines from line k>0
     * then made the "sync_pulse -= 192" accounting wrap, and the kernel
     * skipped two VSYNCs (765-line field) at game start. 9 clocks on the
     * normal path; paid back from the alignment WAIT below. */
    lds  r16,sync_pulse
    lds  r17,first_render_line
    ldi  r18,SYNC_HSYNC_PULSES-1
    sub  r18,r17
    cp   r16,r18
    breq .+2
    rjmp .Lrcp_idle
    clr  r1
    ldi  YL,lo8(.Lrcp_diag_row)
    ldi  YH,hi8(.Lrcp_diag_row)
    call rcproam_vm_prime_frame_start

    /* rcproam_vm_prime_frame_start costs 77 clocks including CALL/RET.
     * The old ready path had 9 clocks between WAIT completion and hsync_pulse's
     * CBI (five shell-seed clocks + four CALL-entry clocks); the fused path has
     * three clocks for the SRAM line counter before its inlined CBI.
     * 1344 + 9 - 3 - 77 = 1273, preserving the Pass205 first-HSync phase. */
    /* Pass221: measured cycle-exact in an instrumented emulator, 1273 put
     * the first fused CBI 1825 clocks after the kernel's HSync (5 late). */
    WAIT r16,1268-9
    ldi  r19,RCPROAM_VM_VISIBLE_LINES
    sts  rcproam_vm_fused_lines_left,r19

.Lrcp_fused_line:
    cbi  _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    ldi  ZL,2
    rjmp .
    call update_sound_rcproam

    /* 224 pixels are exactly 96 clocks shorter than the proven 240-pixel
     * six-clock raster. The current linked renderer requires absolute CALL
     * (one clock more than the historical RCALL), so 95 of those clocks become
     * the fixed left-side porch and one pays for CALL. Audio and VRAM setup
     * finish first, then visible output begins farther right. */
    /* Pass221: the fused line measured 1822 clocks HSync-to-HSync (two
     * long), and the mixer entry gained one clock to make the pulse 136
     * wide, so the porch gives back three: 95 -> 92. Every visible line is
     * now exactly 1820 clocks. The hot renderer's r24 save/clear/restore
     * (+5) and r26:r27 save/restore (+8) are paid here too: 92 -> 79. */
    /* Exactly 78 clocks, including the one-row HUD -> track phase switch.
     * The extra clock in the longer loop branch is paid here. HSync cadence
     * and mixer timing stay unchanged; visible pixels start one clock earlier. */
    lds  r19,rcproam_vm_fused_lines_left
    cpi  r19,RCPROAM_VM_VISIBLE_LINES-8
    breq .Lrcp_hud_boundary
    brlo .Lrcp_normal_porch
    lds  r19,rcproam_vm_hud_active
    cpi  r19,2
    breq .Lrcp_rom_hud_porch
    WAIT r19,65
    rjmp .Lrcp_hud_porch_done
.Lrcp_normal_porch:
    WAIT r19,68
    rjmp .Lrcp_hud_porch_done
.Lrcp_rom_hud_porch:
    WAIT r19,44
    rjmp .Lrcp_hud_porch_done
.Lrcp_hud_boundary:
    lds  r19,rcproam_vm_hud_active
    tst  r19
    brne .Lrcp_hud_restore
    WAIT r19,65
    rjmp .Lrcp_hud_porch_done
.Lrcp_hud_restore:
    lds  r19,rcproam_vm_hud_fine_x
    sts  rcproam_vm_scan_fine_x,r19
    mov  r8,r19
    lds  r20,rcproam_vm_hud_fine_y
    lsl  r20
    lsl  r20
    lsl  r20                     /* camera's pixel row offset */
    add  r2,r20
    adc  r3,r1
    add  r4,r20
    adc  r5,r1
    add  r26,r20
    adc  r27,r1
    add  r14,r20
    adc  r15,r1
    mov  r19,r20
    lsr  r19
    lsr  r19                     /* edge cache: two bytes per pixel row */
    add  r6,r19
    adc  r7,r1
    movw ZL,r6
    sbiw ZL,2
    ld   r16,Z+
    ld   r17,Z
    mov  r9,r20
    lsl  r9
    lsl  r9
    ldi  r19,32
    add  r9,r19                  /* next source pixel row */
    brcc .Lrcp_hud_no_wrap
    adiw r24,15
    rjmp .Lrcp_hud_phase_done
.Lrcp_hud_no_wrap:
    nop
    nop
    nop
.Lrcp_hud_phase_done:
    WAIT r19,26
.Lrcp_hud_porch_done:
    call rcproam_vm_render_scanline_hot

    lds  r19,rcproam_vm_fused_lines_left
    dec  r19
    sts  rcproam_vm_fused_lines_left,r19
    breq .Lrcp_fused_done
    rjmp .Lrcp_fused_line
.Lrcp_fused_done:

    /* Match the steady-state taken-branch cadence at the end of the raster,
     * then let one ordinary kernel HSync begin the blanking tail. */
    /* Pass221: inline hsync_pulse. CALL hsync_pulse put its CBI 4 clocks
     * after the BRNE-not-taken point, making this line 1826 clocks; the
     * kernel timer then produced a 1427-clock catch-up line. The long loop's
     * two-clock exit branch now supplies the former branch + NOP clocks. */
    cbi  _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    ldi  ZL,2
    rjmp .
    call update_sound
    lds  ZL,sync_pulse
    dec  ZL
    sts  sync_pulse,ZL

    /* Visible fused lines emitted HSync directly and therefore did not update
     * the kernel's line countdown individually. Account for them in one step;
     * the blank-tail hsync_pulse above already counted its own line. */
    lds  r20,sync_pulse
    subi r20,RCPROAM_VM_VISIBLE_LINES
    sts  sync_pulse,r20
    rjmp .Lrcp_publish_vsync
#else
    clr  r1
    ldi  YL,lo8(.Lrcp_diag_row)
    ldi  YH,hi8(.Lrcp_diag_row)
#if RCPROAM_SPI_TILE_DIAG || RCPROAM_SPI_FLASH_TILES
    WAIT r16,1344
#else
    WAIT r16,1345
#endif

    clr  r20                        /* visible scanline 0..191 */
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

    cbi  RCP_SPI_CS_IO,RCP_SPI_CS_BIT
    ldi  r16,0x03
    out  RCP_SPDR_IO,r16

    /* 17 clocks while READ command shifts: build the descriptor pointer.
     * The single scratch set is completed during VBlank before publication. */
    mov  r25,r13                     /* 1 */
    andi r25,7                       /* 2 */
    lsl  r25                         /* 3 */
    lsl  r25                         /* 4 */
    lsl  r25                         /* 5: pixel-row byte offset */
    ldi  r19,15                      /* 6 */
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
    /* 17 clocks while bank shifts: initial override transition state and
     * precomputed program-word target. */
    ldd  r18,Z+0                     /* 2: gap countdown */
    ldd  r12,Z+1                     /* 4: RAM tile offset low */
    ldd  r13,Z+2                     /* 6: RAM tile offset high */
    ldd  YL,Z+3                      /* 8: successor [gap,index] stream */
    ldd  YH,Z+4                      /* 10 */
    ldd  r10,Z+13                    /* 12: computed dispatch target low */
    ldd  r11,Z+14                    /* 14: target high */
    nop                              /* 15 */
    nop                              /* 16 */
    nop                              /* 17 */

    out  RCP_SPDR_IO,r27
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
    /* 17 clocks while low address shifts: tile0/tile1 pointers already point
     * just past their cached first visible pixel; add this scanline's row. */
    ldd  r26,Z+5                     /* 2 */
    ldd  r27,Z+6                     /* 4 */
    ldd  r14,Z+7                     /* 6 */
    ldd  r15,Z+8                     /* 8 */
    add  r26,r25                     /* 9 */
    adc  r27,r1                      /* 10 */
    add  r14,r25                     /* 11 */
    adc  r15,r1                      /* 12 */
    ldd  r19,Z+12                    /* 14: tile0/tile1 RAM source bits */
    nop                              /* 15 */
    nop                              /* 16 */
    nop                              /* 17 */

    /* Launch logical tile1. rcproam_vm_render_scanline_hot receives its byte,
     * immediately launches tile2, then RET-dispatches through r10:r11. */
    out  RCP_SPDR_IO,r21
    nop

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
    WAIT r19,26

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
    WAIT r19,23 - CENTER_ADJUSTMENT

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
#else
    brne .Lrcp_next_scan_line
#endif

    call hsync_pulse
#endif

.Lrcp_publish_vsync:
    lds  ZL,sync_flags
    ldi  r20,SYNC_FLAG_FIELD
    ori  ZL,SYNC_FLAG_VSYNC
    eor  ZL,r20
    sts  sync_flags,ZL

    ldi  ZL,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),ZL

    clr  r1
    ret

.Lrcp_idle:
#if RCPROAM_ADPCM4
    /* SD initialization retains its full-height window. Once mounted, the
     * loader selects one line; this raster reads only reserved SRAM, never
     * the SPI bus or the 512-byte SD sector buffer. */
    lds  r16,render_lines_count
    cpi  r16,1
    breq .Lrcp_load_bar
    clr  r1
    ret
.Lrcp_load_bar:
#endif
    /* Pass218 loader raster: keep sync completely conventional while SD owns
     * the SPI bus, but render only 24 active lines.  This is the pass138
     * six-clock solid-line shell with the same HSync-to-HSync cadence and no
     * SPI-RAM accesses.  Returning after 24 lines leaves substantially more
     * CPU time for the startup SD->SPI copy than the 192-line game raster. */
    clr  r1
    ldi  YL,lo8(.Lrcp_diag_row)
    ldi  YH,hi8(.Lrcp_diag_row)
#if RCPROAM_SPI_TILE_DIAG || RCPROAM_SPI_FLASH_TILES
    /* Idle reaches this label through BRNE-not-taken + RJMP: one clock longer
     * than the ready gate, so remove one clock from pass138's alignment. */
#if RCPROAM_ADPCM4
    WAIT r16,1333             /* gate plus measured kernel/CALL entry phase */
#else
    WAIT r16,1343
#endif
#else
    WAIT r16,1344
#endif

    clr  r20
    ldi  r21,2
    mov  r22,r21
#if RCPROAM_ADPCM4
    ldi  r23,1
#else
    ldi  r23,24
#endif
    clr  r24

.Lrcp_loader_scan_line:
    call hsync_pulse
    clr  r1

    /* LDS costs one clock more than the pass138 LDI color setup inside the
     * renderer.  Pay those two LDS clocks out of the pre-render wait so the
     * first DAC write remains at the proven phase. */
    lds  r14,rcproam_vm_diag_color
    WAIT r19,279 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT - 3 + 3
#if RCPROAM_ADPCM4
    rcall .Lrcp_render_load_bar_224
    WAIT r19,133 - CENTER_ADJUSTMENT /* 224 pixels and final-row branch phase */
#else
    rcall .Lrcp_render_loader_solid_240
    WAIT r19,36 - CENTER_ADJUSTMENT
#endif

    /* Exact pass138 row bookkeeping cadence. */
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
    brne .Lrcp_loader_scan_line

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

/* --------------------------------------------------------------------- */
/* Pass151: fine-X ROM-only SPI renderer (timing from pass149).           */
/*                                                                       */
/* effective fine X is 1..8:                                             */
/*   1..7 = ordinary fine offset,                                        */
/*   8    = aligned camera encoded as zero prefix + full 8-pixel suffix. */
/* Output is always exactly 240 six-clock pixels:                         */
/*   (8-f) tile0 + 29 full tiles + f tile30.                             */
/* --------------------------------------------------------------------- */
#if !RCPROAM_ADPCM4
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

#endif /* legacy SPI renderers: the fused mode uses the hot renderer */
#if RCPROAM_ADPCM4
/* 224 SRAM pixels, six clocks each; sector reads use only bytes 0..511.
 * Entry padding matches the legacy solid-row renderer exactly. */
.Lrcp_render_load_bar_224:
    ldi  XL,lo8(rcproam_vm_ram_tiles+512)
    ldi  XH,hi8(rcproam_vm_ram_tiles+512)
    ldi  r18,224
    .rept 12
        nop
    .endr
.Lrcp_load_bar_pixel:
    ld   r16,X+
    out  PIXOUT,r16
    dec  r18
    brne .Lrcp_load_bar_pixel
    nop
    nop
    clr  r16
    out  PIXOUT,r16
    ret
#else
/* --------------------------------------------------------------------- */
/* Pass218 loader: 240 diagnostic-color pixels at six clocks/pixel.       */
/* Entry r14 = BBGGGRRR diagnostic color. MOV is cycle-identical to the    */
/* pass138 LDI, so the pixel loop itself is byte-for-byte timing-equivalent. */
/* --------------------------------------------------------------------- */
.Lrcp_render_loader_solid_240:
    mov  r16,r14
    ldi  r18,240
    .rept 15
        nop
    .endr
.Lrcp_loader_solid_240_loop:
    out  PIXOUT,r16
    nop
    nop
    dec  r18
    brne .Lrcp_loader_solid_240_loop
    nop
    clr  r16
    out  PIXOUT,r16
    ret

/* --------------------------------------------------------------------- */
/* Pass138 control: 240 white pixels at six clocks/pixel.                 */
/* --------------------------------------------------------------------- */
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

#endif /* legacy diagnostic helpers */
