/*
 * R.C. Pro-Am Uzebox SPI-VRAM renderer, pass 123.
 *
 * 240x192 output, 8x8 tiles, 8-bit tile IDs in SPI RAM.
 * The raster is six CPU cycles per pixel.  Per-line renderer setup is not
 * performed in the porch: the custom ADPCM4 mixer executes it inside the
 * three mandatory 16-cycle SPI address-transfer waits.
 *
 * Persistent visible-frame registers:
 *   r2:r3   flash row base for current pixel row
 *   r4:r5   RAM-tile row base for current pixel row
 *   r6:r7   reserved in the stock-VSYNC sprite path
 *   r8      fine-X/suffix countdown; mixer reloads it before every raster
 *   r9      tile-y in bits 7..5
 *   r14:r15 tile1 pointer, already advanced past pixel0
 *   r21     SPI dummy 0xff
 *   r22     constant 64
 *   r24:r25 current 15-byte hot-row descriptor
 *   r26:r27 tile0 pointer, already advanced past its first visible pixel
 *
 * The mixer publishes per-line state in r10:r11/r12:r13/r16/r17/r18/Y/r23
 * before returning.  rcproam_vm_render_scanline_hot therefore starts with
 * only the tile1 receive/next-byte launch and a computed RET.
 */
#include <avr/io.h>
#include <defines.h>

.global rcproam_vm_render_scanline_hot
.global rcproam_vm_render_scanline_aligned
.global rcproam_vm_prime_frame_start
.global RcProAmVmFinalizeHotTargets
.extern rcproam_vm_hot_rows
.extern rcproam_vm_scan_fine_x
.extern rcproam_vm_scan_tile_y
.extern rcproam_vm_flash_tiles_base
.extern rcproam_vm_ram_tiles
#if M18_DISPLAY_LIST
.extern m18_raster_run_count
#endif

.equ PIXOUT, _SFR_IO_ADDR(DATA_PORT)
.equ SPD_IO, _SFR_IO_ADDR(SPDR)
.equ CS_IO,  _SFR_IO_ADDR(PORTA)
.equ CS_BIT, PA4

/* Hot-row record offsets. Keep synchronized with rcproam_spivram_mode.h. */
.equ HOT_GAP,         0
.equ HOT_RAMOFF_LO,   1
.equ HOT_RAMOFF_HI,   2
.equ HOT_STREAM_LO,   3
.equ HOT_STREAM_HI,   4
.equ HOT_TILE0PTR_LO, 5
.equ HOT_TILE0PTR_HI, 6
.equ HOT_TILE1PTR_LO, 7
.equ HOT_TILE1PTR_HI, 8
#if JNB_AUDIO
.equ HOT_ADDR_LO,     5
.equ HOT_ADDR_HI,    6
.equ HOT_ADDR_BANK,  7
.equ HOT_COMBO,      8
.equ HOT_TARGET_LO,  9
.equ HOT_TARGET_HI,  10
.equ HOT_ROW_BYTES,  11
#else
.equ HOT_ADDR_LO,     9
.equ HOT_ADDR_HI,    10
.equ HOT_ADDR_BANK,  11
.equ HOT_COMBO,      12
.equ HOT_TARGET_LO,  13
.equ HOT_TARGET_HI,  14
.equ HOT_ROW_BYTES,  15
#endif

.macro BUILD_ROM PTRLO, PTRHI, TILE
    mul  \TILE,r22
    movw \PTRLO,r0
    add  \PTRLO,r2
    adc  \PTRHI,r3
.endm

/* Keep only index*64.  Adding r4:r5 is delayed until a RAM transition; the
 * gap stream gives the ROM path enough cycles to do that without a bubble. */
.macro BUILD_RAM_OFFSET IDX
    mul  \IDX,r22
    movw r12,r0
.endm

.macro VM_PUSH_ALL
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r18
    push r19
    push r20
    push r21
    push r22
    push r23
    push r24
    push r25
    push r26
    push r27
    push r28
    push r29
    push r30
    push r31
.endm

.macro VM_POP_ALL
    pop  r31
    pop  r30
    pop  r29
    pop  r28
    pop  r27
    pop  r26
    pop  r25
    pop  r24
    pop  r23
    pop  r22
    pop  r21
    pop  r20
    pop  r19
    pop  r18
    pop  r17
    pop  r16
    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  r11
    pop  r10
.endm

/* Prime persistent frame state once, before the first visible HSync.
 * There is deliberately no per-line prime call.  The mixer advances this
 * state during its address-transfer waits.
 *
 * fine_y==0: bases are seeded at row7 so the first mixer's transition path
 * subtracts 56 and lands on row0.  fine_y>0: bases/pointers are seeded at
 * fine_y-1 so the same-row path adds eight and lands on fine_y.
 */
rcproam_vm_prime_frame_start:
    clr  r1
    lds  r8,rcproam_vm_scan_fine_x
    lds  r20,rcproam_vm_scan_tile_y
    mov  r9,r20
    lsl  r9
    lsl  r9
    lsl  r9
    lsl  r9
    lsl  r9
    ldi  r21,0xff
    ldi  r22,64

    ldi  r24,lo8(rcproam_vm_hot_rows)
    ldi  r25,hi8(rcproam_vm_hot_rows)
    nop
    nop

    /* Pass155 removed the live edge-pixel cache.  The current stock-VSYNC
     * renderer loads both edge pixels directly from the hot-row tile pointers
     * in videoModeRcProAmSpiVramKernelGlue.s, so r6:r7 are no longer a cursor.
     * Keep this legacy prime helper cycle-neutral in case it is reached by a
     * diagnostic build: seven one-cycle instructions replace the old setup. */
    clr  r6
    clr  r7
    nop
    nop
    nop
    nop
    nop

    /* Base offset is 56 for first-row transition, otherwise (fine_y-1)*8. */
    lds  r20,rcproam_vm_scan_tile_y
    tst  r20
    brne .Lprime_nonzero_y
    ldi  r20,56
    nop
    nop                            /* balance nonzero BRNE+DEC/LSL prefix */
    rjmp .Lprime_bases
.Lprime_nonzero_y:
    dec  r20
    lsl  r20
    lsl  r20
    lsl  r20
.Lprime_bases:
    lds  r2,rcproam_vm_flash_tiles_base
    lds  r3,rcproam_vm_flash_tiles_base+1
    add  r2,r20
    adc  r3,r1
    ldi  r18,lo8(rcproam_vm_ram_tiles)
    mov  r4,r18
    ldi  r18,hi8(rcproam_vm_ram_tiles)
    mov  r5,r18
    add  r4,r20
    adc  r5,r1

    /* For nonzero fine_y, seed source pointers at the previous pixel row.
     * fine_y==0 loads fresh row0 pointers in the first mixer wait window. */
    lds  r20,rcproam_vm_scan_tile_y
    tst  r20
    breq .Lprime_zero_y
    movw ZL,r24
    ldd  r26,Z+HOT_TILE0PTR_LO
    ldd  r27,Z+HOT_TILE0PTR_HI
    ldd  r14,Z+HOT_TILE1PTR_LO
    ldd  r15,Z+HOT_TILE1PTR_HI
    dec  r20
    lsl  r20
    lsl  r20
    lsl  r20
    add  r26,r20
    adc  r27,r1
    add  r14,r20
    adc  r15,r1
    rjmp .Lprime_done
.Lprime_zero_y:
    /* Nonzero path is 18 cycles from post-BREQ to .Lprime_done.  Burn the
     * same amount here so first-line phase is independent of fine_y. */
    ldi  r20,6
.Lprime_zero_wait:
    dec  r20
    brne .Lprime_zero_wait
.Lprime_done:
    ret

/* Fill precomputed program-word dispatch targets in all 25 hot-row records.
 * This runs during frame preparation, never in the raster.  Fine-X targets
 * point DIRECTLY at their 3-word entry stubs; pass122's extra RJMP table hop
 * shifted every fine-X scanline two cycles to the right. */
RcProAmVmFinalizeHotTargets:
    push r16
    push r17
    push r18
    push r19
    push r20
    push r24
    push r25
    push r30
    push r31
    clr  r1
    ldi  r30,lo8(rcproam_vm_hot_rows)
    ldi  r31,hi8(rcproam_vm_hot_rows)
#if M18_DISPLAY_LIST
    lds  r19,m18_raster_run_count
    tst  r19
    breq .Ltarget_done
#else
    lds  r18,rcproam_vm_scan_fine_x
    ldi  r19,25
#endif
.Ltarget_loop:
#if M18_DISPLAY_LIST
    /* Split-screen hot records pack tile source bits in 1:0 and the run's
     * fine-X value in 4:2. Tile-y start occupies 7:5 and is raster-only. */
    ldd  r16,Z+HOT_COMBO
    mov  r18,r16
    lsr  r18
    lsr  r18
    andi r18,7
    andi r16,3
#endif
    tst  r18
    brne .Ltarget_fine
#if !M18_DISPLAY_LIST
    ldd  r16,Z+HOT_COMBO
#endif
    sbrc r16,0
    rjmp .Ltarget_aligned_ram
#ifndef __clang__
    ldi  r24,lo8(pm(rcproam_vm_aligned_rom_target))
    ldi  r25,hi8(pm(rcproam_vm_aligned_rom_target))
#else
    ldi  r24,lo8(rcproam_vm_aligned_rom_target)
    ldi  r25,hi8(rcproam_vm_aligned_rom_target)
    lsr  r25
    ror  r24
#endif
    rjmp .Ltarget_store
.Ltarget_aligned_ram:
#ifndef __clang__
    ldi  r24,lo8(pm(rcproam_vm_aligned_ram_target))
    ldi  r25,hi8(pm(rcproam_vm_aligned_ram_target))
#else
    ldi  r24,lo8(rcproam_vm_aligned_ram_target)
    ldi  r25,hi8(rcproam_vm_aligned_ram_target)
    lsr  r25
    ror  r24
#endif
    rjmp .Ltarget_store

.Ltarget_fine:
    /* Select one of four 8-entry stub blocks.  Every stub is exactly three
     * program words (NOP, MOVW, RJMP), so fine_x*3 is its word offset. */
#if !M18_DISPLAY_LIST
    ldd  r16,Z+HOT_COMBO
#endif
    cpi  r16,1
    breq .Ltarget_fine_qr
    cpi  r16,2
    breq .Ltarget_fine_rq
    cpi  r16,3
    breq .Ltarget_fine_qq
.Ltarget_fine_rr:
#ifndef __clang__
    ldi  r24,lo8(pm(rcproam_vm_fine_rr_base))
    ldi  r25,hi8(pm(rcproam_vm_fine_rr_base))
#else
    ldi  r24,lo8(rcproam_vm_fine_rr_base)
    ldi  r25,hi8(rcproam_vm_fine_rr_base)
    lsr  r25
    ror  r24
#endif
    rjmp .Ltarget_fine_offset
.Ltarget_fine_qr:
#ifndef __clang__
    ldi  r24,lo8(pm(rcproam_vm_fine_qr_base))
    ldi  r25,hi8(pm(rcproam_vm_fine_qr_base))
#else
    ldi  r24,lo8(rcproam_vm_fine_qr_base)
    ldi  r25,hi8(rcproam_vm_fine_qr_base)
    lsr  r25
    ror  r24
#endif
    rjmp .Ltarget_fine_offset
.Ltarget_fine_rq:
#ifndef __clang__
    ldi  r24,lo8(pm(rcproam_vm_fine_rq_base))
    ldi  r25,hi8(pm(rcproam_vm_fine_rq_base))
#else
    ldi  r24,lo8(rcproam_vm_fine_rq_base)
    ldi  r25,hi8(rcproam_vm_fine_rq_base)
    lsr  r25
    ror  r24
#endif
    rjmp .Ltarget_fine_offset
.Ltarget_fine_qq:
#ifndef __clang__
    ldi  r24,lo8(pm(rcproam_vm_fine_qq_base))
    ldi  r25,hi8(pm(rcproam_vm_fine_qq_base))
#else
    ldi  r24,lo8(rcproam_vm_fine_qq_base)
    ldi  r25,hi8(rcproam_vm_fine_qq_base)
    lsr  r25
    ror  r24
#endif
.Ltarget_fine_offset:
    ldi  r20,3
    mul  r18,r20
    add  r24,r0
    adc  r25,r1
    clr  r1
.Ltarget_store:
    std  Z+HOT_TARGET_LO,r24
    std  Z+HOT_TARGET_HI,r25
    adiw r30,HOT_ROW_BYTES
    dec  r19
    brne .Ltarget_loop
.Ltarget_done:
    pop  r31
    pop  r30
    pop  r25
    pop  r24
    pop  r20
    pop  r19
    pop  r18
    pop  r17
    pop  r16
    ret

/* Debug/compatibility aligned wrapper. The real visible loop primes once and
 * calls update_sound_rcproam + rcproam_vm_render_scanline_hot directly. */
rcproam_vm_render_scanline_aligned:
    clr  r8
    rjmp rcproam_vm_render_scanline_hot

/* Mixer returns with logical tile1 complete in SPDR.
 *
 * Fine-X path: tile1 is already staged in r14:r15, so launch tile2 here; the
 * prefix consumes tile0 before the full-tile loop reaches its first SPI IN.
 *
 * Aligned path: DO NOT launch tile2 here.  The aligned tile0 loop must first
 * consume the tile1 ID already in SPDR.  Pass152 accidentally launched tile2
 * here for both paths, so aligned frames discarded tile1 and rendered
 * tile0,tile2,tile3... .  That made X fine-scroll look correct for phases
 * 1..7 and then jump at every 8-pixel boundary, with the left edge visibly
 * out of phase.
 *
 * CPSE is cycle-balanced: fine is 1+OUT(1), aligned skips the one-word OUT in
 * two cycles.  Both paths therefore add exactly one clock versus pass161. */
rcproam_vm_render_scanline_hot:
#if M18_ROW_VRAM16
    /* Address transfer is complete but no data byte has been launched yet.
     * Three NOPs preserve the exact 11-cycle computed-dispatch ABI. */
    nop
    nop
    nop
#else
    in   r20,SPD_IO
    cpse r8,r1
    out  SPD_IO,r21
#endif
    push r10
    push r11
    ret

#if M18_ROW_VRAM16
.global rcproam_vm_aligned_rom_target
rcproam_vm_aligned_rom_target:
    ldi  r23,30
    movw ZL,r26
    rjmp .Lx_a_rom_p0
.global rcproam_vm_aligned_ram_target
rcproam_vm_aligned_ram_target:
    ldi  r23,30
    movw XL,r26
    rjmp .Lx_a_ram_p0

/* Exact-row aligned loop. Each current 8-pixel chunk uses 48 clocks. While
 * those pixels are emitted, SPI streams the little-endian absolute flash
 * pointer for the NEXT background row chunk. */
.Lx_a_ram_to_rom_p5:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r19,r22
    dec  r23
.Lx_a_ram_to_rom_p6:
    out  PIXOUT,r16
    ld   r16,X+
    in   r11,SPD_IO
    movw r12,r0
    movw ZL,r10
.Lx_a_ram_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .Lx_a_rom_p0
    nop
    rjmp .Lscanline_done

.Lx_a_rom_p0:
    out  PIXOUT,r16
    lpm  r16,Z+
    out  SPD_IO,r21
    nop
.Lx_a_rom_p1:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lx_a_rom_p2:
    out  PIXOUT,r16
    lpm  r16,Z+
    dec  r18                     /* Pass 22: moved from p4 (flags survive p3) */
    nop
.Lx_a_rom_p3:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r10,SPD_IO
    out  SPD_IO,r21
.Lx_a_rom_p4:
    /* Pass 22: OUT 1 + LPM 3 + BREQ (taken 2 / not taken 1 + NOP 1) = 6.
     * Passes 18-21 also decremented r18 here, making every ROM chunk 49
     * clocks: +30 clocks per all-ROM scanline (1850 instead of 1820). */
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lx_a_rom_to_ram_p5
    nop
.Lx_a_rom_to_rom_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    dec  r23
    nop
.Lx_a_rom_to_rom_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r11,SPD_IO
    movw ZL,r10
.Lx_a_rom_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .Lx_a_rom_p0
    nop
    rjmp .Lscanline_done

.Lx_a_rom_to_ram_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw XL,r4
    add  XL,r12
.Lx_a_rom_to_ram_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r11,SPD_IO
    adc  XH,r13
.Lx_a_rom_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    dec  r23
    brne .Lx_a_ram_p0
    nop
    rjmp .Lscanline_done

/* Pass 22 RAM chunk: the successor RAM row is built in Z and only moved
 * into X at p7.  Passes 18-21 overwrote X at p5, so p6 read pixel 7 from
 * address idx*64 (a black/garbage column at the right edge of every sprite
 * cell) and the following RAM tile started at its pixel 1. */
.Lx_a_ram_p0:
    out  PIXOUT,r16
    ld   r16,X+
    out  SPD_IO,r21
    ld   r18,Y+                  /* successor gap */
.Lx_a_ram_p1:
    out  PIXOUT,r16
    ld   r16,X+
    ld   r19,Y+                  /* successor RAM index */
    nop
.Lx_a_ram_p2:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r19,r22
    nop
.Lx_a_ram_p3:
    out  PIXOUT,r16
    ld   r16,X+
    in   r10,SPD_IO
    out  SPD_IO,r21
    movw r12,r0                  /* successor RAM offset */
.Lx_a_ram_p4:
    out  PIXOUT,r16
    ld   r16,X+
    cpse r18,r24
    rjmp .Lx_a_ram_to_rom_p5
    nop
.Lx_a_ram_to_ram_p5:
    out  PIXOUT,r16
    ld   r16,X+
    movw ZL,r4
    add  ZL,r12
    adc  ZH,r13
.Lx_a_ram_to_ram_p6:
    out  PIXOUT,r16
    ld   r16,X+                  /* pixel 7 still from the current tile */
    in   r11,SPD_IO
    dec  r23
    nop
.Lx_a_ram_to_ram_p7:
    out  PIXOUT,r16
    movw XL,ZL
    ld   r16,X+                  /* successor pixel 0 */
    brne .Lx_a_ram_p0
    nop
    rjmp .Lscanline_done

#else
.global rcproam_vm_aligned_rom_target
rcproam_vm_aligned_rom_target:
.Lhot_aligned_rom_stub:
    ldi  r23,30
    movw ZL,r26
    rjmp .La_rom_p0
.global rcproam_vm_aligned_ram_target
rcproam_vm_aligned_ram_target:
.Lhot_aligned_ram_stub:
    ldi  r23,30
    movw XL,r26
    rjmp .La_ram_p0

/* ===================================================================== */
/* Aligned path: 30 full source tiles.                                    */
/* ===================================================================== */
.La_hot_entry:
    ldi  r23,30

    /* Legacy entry only; the hot entry uses the pre-staged r7/r9 state. */
    mov  r20,r7
    BUILD_ROM ZL,ZH,r20

    tst  r18
    breq .La_first_ram
    lpm  r16,Z+
    rjmp .La_rom_p0
.La_first_ram:
    movw XL,r4
    add  XL,r12
    adc  XH,r13
    ld   r16,X+
    rjmp .La_ram_p0

/* Keep RAM->ROM adjacent to the ROM loop: AVR BRxx reaches only +/-64 words.
 * The RAM p4 selector reaches this block with an RJMP, so relocation does not
 * change any six-cycle pixel slot. */
/* Current source is RAM, so Z is free: construct the immediate ROM pointer
 * directly in Z and avoid the old 7-cycle MOVW+LPM boundary. */
.La_ram_to_rom_p5:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r20,r22
    movw ZL,r0
.La_ram_to_rom_p6:
    out  PIXOUT,r16
    ld   r16,X+
    add  ZL,r2
    adc  ZH,r3
    dec  r23
.La_ram_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .La_rom_p0
    nop
    rjmp .Lscanline_done

/* ROM base cost: OUT 1 + LPM 3, leaving two work cycles. */
.La_rom_p0:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r20,SPD_IO
    out  SPD_IO,r21
.La_rom_p1:
    out  PIXOUT,r16
    lpm  r16,Z+
    mul  r20,r22
.La_rom_p2:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw r10,r0
    add  r10,r2
.La_rom_p3:
    out  PIXOUT,r16
    lpm  r16,Z+
    adc  r11,r3
    dec  r18
.La_rom_p4:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .La_rom_to_ram_p5       /* taken 2 */
    nop                           /* not-taken 1 + NOP = 2 */
.La_rom_to_rom_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.La_rom_to_rom_p6:
    out  PIXOUT,r16
    lpm  r16,Z+                  /* current p7 is now buffered */
    movw ZL,r10
    dec  r23
.La_rom_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+                  /* next ROM p0 */
    brne .La_rom_p0
    nop
    rjmp .Lscanline_done

.La_rom_to_ram_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw XL,r4
    add  XL,r12
.La_rom_to_ram_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    adc  XH,r13
    dec  r23
.La_rom_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    breq .La_rom_to_ram_done
    rjmp .La_ram_p0
.La_rom_to_ram_done:
    nop
    rjmp .Lscanline_done

/* RAM base cost: OUT 1 + LD 2, leaving three work cycles. */
.La_ram_p0:
    out  PIXOUT,r16
    ld   r16,X+
    in   r20,SPD_IO
    out  SPD_IO,r21
    nop
.La_ram_p1:
    out  PIXOUT,r16
    ld   r16,X+
    ld   r18,Y+                  /* successor gap */
    nop
.La_ram_p2:
    out  PIXOUT,r16
    ld   r16,X+
    ld   r19,Y+                  /* successor RAM index */
    nop
.La_ram_p3:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r19,r22
    movw r12,r0                  /* successor RAM offset */
.La_ram_p4:
    out  PIXOUT,r16
    ld   r16,X+
    /* Balanced three-cycle selector.  Do NOT compare against r1 here:
     * MUL above leaves index*64 high in r1, so r1 stops being zero at RAM
     * tile index 4 (4*64 = 0x0100).  r24 is the outer-shell zero constant,
     * cleared before the first line and again after every line.  Using it
     * keeps adjacent RAM->RAM chains valid for every configured RAM tile. */
    cpse r18,r24
    rjmp .La_ram_to_rom_p5
    nop
/* For RAM->RAM, Z is a scratch pointer. Build next X one pixel early. */
.La_ram_to_ram_p5:
    out  PIXOUT,r16
    ld   r16,X+
    movw ZL,r4
    add  ZL,r12
    adc  ZH,r13
.La_ram_to_ram_p6:
    out  PIXOUT,r16
    ld   r16,X+
    movw XL,ZL
    dec  r23
    nop
.La_ram_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    breq .La_ram_to_ram_done
    rjmp .La_ram_p0
.La_ram_to_ram_done:
    nop
    rjmp .Lscanline_done

#endif /* M18_ROW_VRAM16 */

/* ===================================================================== */
/* Fine-X setup.                                                          */
/* Output = (8-fine_x) pixels of tile0 + 29 full tiles + fine_x pixels    */
/* of tile30.  Tile1 is fully staged before the first visible pixel.      */
/* ===================================================================== */
.Lfine_entry:
    /* Legacy setup retained as an alias only; the mixer pre-primes before HSYNC. */
    rjmp rcproam_vm_render_scanline_hot

/* Fine-X targets now point straight at the entry stubs.  The pass122
 * 32-entry RJMP table was removed to save two hot-path cycles and 64 bytes. */
/* Entry stubs restore the tile0 pointer after RET consumed Z.  Every stub is
 * NOP + MOVW + RJMP: three words / four cycles, independent of source and fine_x.
 * Keep each instruction on its own line: AVR GAS/LLVM use semicolon as comment. */
.macro FINE_ROM_ENTRY PFX,N
.Lf_\PFX\()_e\N:
    nop
    movw ZL,r26
    rjmp .Lf_\PFX\()_p\N
.endm
.macro FINE_RAM_ENTRY PFX,N
.Lf_\PFX\()_e\N:
    nop
    movw XL,r26
    rjmp .Lf_\PFX\()_p\N
.endm
.macro FINE_ROM_ENTRIES PFX
    FINE_ROM_ENTRY \PFX,0
    FINE_ROM_ENTRY \PFX,1
    FINE_ROM_ENTRY \PFX,2
    FINE_ROM_ENTRY \PFX,3
    FINE_ROM_ENTRY \PFX,4
    FINE_ROM_ENTRY \PFX,5
    FINE_ROM_ENTRY \PFX,6
    FINE_ROM_ENTRY \PFX,7
.endm
.macro FINE_RAM_ENTRIES PFX
    FINE_RAM_ENTRY \PFX,0
    FINE_RAM_ENTRY \PFX,1
    FINE_RAM_ENTRY \PFX,2
    FINE_RAM_ENTRY \PFX,3
    FINE_RAM_ENTRY \PFX,4
    FINE_RAM_ENTRY \PFX,5
    FINE_RAM_ENTRY \PFX,6
    FINE_RAM_ENTRY \PFX,7
.endm

.global rcproam_vm_fine_rr_base
rcproam_vm_fine_rr_base:
FINE_ROM_ENTRIES rr
.global rcproam_vm_fine_qr_base
rcproam_vm_fine_qr_base:
FINE_RAM_ENTRIES qr
.global rcproam_vm_fine_rq_base
rcproam_vm_fine_rq_base:
FINE_ROM_ENTRIES rq
.global rcproam_vm_fine_qq_base
rcproam_vm_fine_qq_base:
FINE_RAM_ENTRIES qq

/* Prefix sequences. Starting at pN naturally emits pixels N..7.  Non-final
 * intervals are exactly six cycles. p7 spends its five post-OUT cycles
 * installing staged tile1 and jumping to the shared fine full-tile loop. */
.macro ROM_PREFIX_STEP PFX,N
.Lf_\PFX\()_p\N:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.endm
.macro RAM_PREFIX_STEP PFX,N
.Lf_\PFX\()_p\N:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    nop
    nop
.endm
.macro ROM_PREFIX_LAST_TO_ROM PFX
.Lf_\PFX\()_p7:
    out  PIXOUT,r16
    movw ZL,r14
    mov  r16,r17
    ldi  r23,29
    rjmp .Lf_rom_p0
.endm
.macro ROM_PREFIX_LAST_TO_RAM PFX
.Lf_\PFX\()_p7:
    out  PIXOUT,r16
    movw XL,r14
    mov  r16,r17
    ldi  r23,29
    rjmp .Lf_ram_p0
.endm
.macro RAM_PREFIX_LAST_TO_ROM PFX
.Lf_\PFX\()_p7:
    out  PIXOUT,r16
    movw ZL,r14
    mov  r16,r17
    ldi  r23,29
    rjmp .Lf_rom_p0
.endm
.macro RAM_PREFIX_LAST_TO_RAM PFX
.Lf_\PFX\()_p7:
    out  PIXOUT,r16
    movw XL,r14
    mov  r16,r17
    ldi  r23,29
    rjmp .Lf_ram_p0
.endm

ROM_PREFIX_STEP rr,0
ROM_PREFIX_STEP rr,1
ROM_PREFIX_STEP rr,2
ROM_PREFIX_STEP rr,3
ROM_PREFIX_STEP rr,4
ROM_PREFIX_STEP rr,5
ROM_PREFIX_STEP rr,6
ROM_PREFIX_LAST_TO_ROM rr

RAM_PREFIX_STEP qr,0
RAM_PREFIX_STEP qr,1
RAM_PREFIX_STEP qr,2
RAM_PREFIX_STEP qr,3
RAM_PREFIX_STEP qr,4
RAM_PREFIX_STEP qr,5
RAM_PREFIX_STEP qr,6
RAM_PREFIX_LAST_TO_ROM qr

ROM_PREFIX_STEP rq,0
ROM_PREFIX_STEP rq,1
ROM_PREFIX_STEP rq,2
ROM_PREFIX_STEP rq,3
ROM_PREFIX_STEP rq,4
ROM_PREFIX_STEP rq,5
ROM_PREFIX_STEP rq,6
ROM_PREFIX_LAST_TO_RAM rq

RAM_PREFIX_STEP qq,0
RAM_PREFIX_STEP qq,1
RAM_PREFIX_STEP qq,2
RAM_PREFIX_STEP qq,3
RAM_PREFIX_STEP qq,4
RAM_PREFIX_STEP qq,5
RAM_PREFIX_STEP qq,6
RAM_PREFIX_LAST_TO_RAM qq


/* Source-specific suffix. r16=p0 of tile30; source pointer is at p1.
 * r8 is decremented once before entry.  The Z flag is carried across OUT/LPM
 * or OUT/LD, so both continuing and terminal suffix pixels are exactly six
 * cycles: ROM 1+3+(1+1 or 2), RAM 1+2+1+(1+1 or 2). */
.macro FINE_ROM_SUFFIX TAG
/* r8 was decremented once in the terminal full-tile p7 slot.  Its Z flag
 * therefore says whether the next suffix pixel is the last one.  OUT/LPM do
 * not disturb Z.  A terminal BREQ costs two cycles; a continuing BREQ+DEC
 * costs 1+1, so every visible suffix pixel is exactly six cycles. */
.Lf_srom_\TAG\()_0:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lsuffix_rom_done\@
    dec  r8
.Lf_srom_\TAG\()_1:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lsuffix_rom_done\@
    dec  r8
.Lf_srom_\TAG\()_2:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lsuffix_rom_done\@
    dec  r8
.Lf_srom_\TAG\()_3:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lsuffix_rom_done\@
    dec  r8
.Lf_srom_\TAG\()_4:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lsuffix_rom_done\@
    dec  r8
.Lf_srom_\TAG\()_5:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lsuffix_rom_done\@
    dec  r8
.Lf_srom_\TAG\()_6:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lsuffix_rom_done\@
    dec  r8
.Lsuffix_rom_done\@:
    rjmp .Lscanline_done
.endm

.macro FINE_RAM_SUFFIX TAG
/* RAM loads are one cycle cheaper than LPM, so one NOP keeps the same
 * BREQ/DEC state machine at six cycles per suffix pixel. */
.Lf_sram_\TAG\()_0:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    breq .Lsuffix_ram_done\@
    dec  r8
.Lf_sram_\TAG\()_1:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    breq .Lsuffix_ram_done\@
    dec  r8
.Lf_sram_\TAG\()_2:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    breq .Lsuffix_ram_done\@
    dec  r8
.Lf_sram_\TAG\()_3:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    breq .Lsuffix_ram_done\@
    dec  r8
.Lf_sram_\TAG\()_4:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    breq .Lsuffix_ram_done\@
    dec  r8
.Lf_sram_\TAG\()_5:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    breq .Lsuffix_ram_done\@
    dec  r8
.Lf_sram_\TAG\()_6:
    out  PIXOUT,r16
    ld   r16,X+
    nop
    breq .Lsuffix_ram_done\@
    dec  r8
.Lsuffix_ram_done\@:
    rjmp .Lscanline_done
.endm

#if M18_ROW_VRAM16
/* ===================================================================== */
/* Fine full-tile loop: exact 16-bit row-pointer variant.                 */
/* ===================================================================== */
/* Exact-row fine full-tile loop: tile1..tile29. Tile0 was emitted by the
 * prefix and tile1 was pre-staged in the hot descriptor. SPI therefore begins
 * at tile2 and supplies one absolute 16-bit row pointer per full tile. */
.Lf_ram_to_rom_p5:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r19,r22
    dec  r23
.Lf_ram_to_rom_p6:
    out  PIXOUT,r16
    ld   r16,X+
    in   r11,SPD_IO
    movw r12,r0
    movw ZL,r10
.Lf_ram_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .Lf_rom_p0
    dec  r8
    FINE_ROM_SUFFIX qr

.Lf_rom_p0:
    out  PIXOUT,r16
    lpm  r16,Z+
    out  SPD_IO,r21
    nop
.Lf_rom_p1:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lf_rom_p2:
    out  PIXOUT,r16
    lpm  r16,Z+
    dec  r18                     /* Pass 22: moved from p4 (flags survive p3) */
    nop
.Lf_rom_p3:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r10,SPD_IO
    out  SPD_IO,r21
.Lf_rom_p4:
    /* Pass 22: OUT 1 + LPM 3 + BREQ (taken 2 / not taken 1 + NOP 1) = 6.
     * Passes 18-21 also decremented r18 here, making every ROM chunk 49
     * clocks: +30 clocks per all-ROM scanline (1850 instead of 1820). */
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lf_rom_to_ram_p5
    nop
.Lf_rom_to_rom_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    dec  r23
    nop
.Lf_rom_to_rom_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r11,SPD_IO
    movw ZL,r10
.Lf_rom_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .Lf_rom_p0
    dec  r8
    FINE_ROM_SUFFIX rr

.Lf_rom_to_ram_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw XL,r4
    add  XL,r12
.Lf_rom_to_ram_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r11,SPD_IO
    adc  XH,r13
.Lf_rom_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    dec  r23
    brne .Lf_ram_p0
    dec  r8
    FINE_RAM_SUFFIX rq

/* Pass 22 RAM chunk: the successor RAM row is built in Z and only moved
 * into X at p7.  Passes 18-21 overwrote X at p5, so p6 read pixel 7 from
 * address idx*64 (a black/garbage column at the right edge of every sprite
 * cell) and the following RAM tile started at its pixel 1. */
.Lf_ram_p0:
    out  PIXOUT,r16
    ld   r16,X+
    out  SPD_IO,r21
    ld   r18,Y+                  /* successor gap */
.Lf_ram_p1:
    out  PIXOUT,r16
    ld   r16,X+
    ld   r19,Y+                  /* successor RAM index */
    nop
.Lf_ram_p2:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r19,r22
    nop
.Lf_ram_p3:
    out  PIXOUT,r16
    ld   r16,X+
    in   r10,SPD_IO
    out  SPD_IO,r21
    movw r12,r0                  /* successor RAM offset */
.Lf_ram_p4:
    out  PIXOUT,r16
    ld   r16,X+
    cpse r18,r24
    rjmp .Lf_ram_to_rom_p5
    nop
.Lf_ram_to_ram_p5:
    out  PIXOUT,r16
    ld   r16,X+
    movw ZL,r4
    add  ZL,r12
    adc  ZH,r13
.Lf_ram_to_ram_p6:
    out  PIXOUT,r16
    ld   r16,X+                  /* pixel 7 still from the current tile */
    in   r11,SPD_IO
    dec  r23
    nop
.Lf_ram_to_ram_p7:
    out  PIXOUT,r16
    movw XL,ZL
    ld   r16,X+                  /* successor pixel 0 */
    brne .Lf_ram_p0
    dec  r8
    FINE_RAM_SUFFIX qq
#else
/* ===================================================================== */
/* Fine full-tile loop: same six-cycle core, 29 tiles (source 1..29).     */
/* Its terminal p7 falls directly into a short source-specific suffix.    */
/* ===================================================================== */
/* Keep RAM->ROM adjacent to the ROM loop for the AVR BRNE range. */
.Lf_ram_to_rom_p5:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r20,r22
    movw ZL,r0
.Lf_ram_to_rom_p6:
    out  PIXOUT,r16
    ld   r16,X+
    add  ZL,r2
    adc  ZH,r3
    dec  r23
.Lf_ram_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .Lf_rom_p0
    dec  r8
    FINE_ROM_SUFFIX qr

.Lf_rom_p0:
    out  PIXOUT,r16
    lpm  r16,Z+
    in   r20,SPD_IO
    out  SPD_IO,r21
.Lf_rom_p1:
    out  PIXOUT,r16
    lpm  r16,Z+
    mul  r20,r22
.Lf_rom_p2:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw r10,r0
    add  r10,r2
.Lf_rom_p3:
    out  PIXOUT,r16
    lpm  r16,Z+
    adc  r11,r3
    dec  r18
.Lf_rom_p4:
    out  PIXOUT,r16
    lpm  r16,Z+
    breq .Lf_rom_to_ram_p5
    nop
.Lf_rom_to_rom_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    nop
    nop
.Lf_rom_to_rom_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw ZL,r10
    dec  r23
.Lf_rom_to_rom_p7:
    out  PIXOUT,r16
    lpm  r16,Z+
    brne .Lf_rom_p0
    dec  r8                       /* sets suffix last-pixel state */
    FINE_ROM_SUFFIX rr

.Lf_rom_to_ram_p5:
    out  PIXOUT,r16
    lpm  r16,Z+
    movw XL,r4
    add  XL,r12
.Lf_rom_to_ram_p6:
    out  PIXOUT,r16
    lpm  r16,Z+
    adc  XH,r13
    dec  r23
.Lf_rom_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    breq .Lf_rom_to_ram_suffix
    rjmp .Lf_ram_p0
.Lf_rom_to_ram_suffix:
    dec  r8                       /* 3 + BREQ(2) + DEC(1) = six cycles */
    FINE_RAM_SUFFIX rq

.Lf_ram_p0:
    out  PIXOUT,r16
    ld   r16,X+
    in   r20,SPD_IO
    out  SPD_IO,r21
    nop
.Lf_ram_p1:
    out  PIXOUT,r16
    ld   r16,X+
    ld   r18,Y+
    nop
.Lf_ram_p2:
    out  PIXOUT,r16
    ld   r16,X+
    ld   r19,Y+
    nop
.Lf_ram_p3:
    out  PIXOUT,r16
    ld   r16,X+
    mul  r19,r22
    movw r12,r0
.Lf_ram_p4:
    out  PIXOUT,r16
    ld   r16,X+
    /* Same zero-register rule as the aligned loop: r1 contains the high
     * byte of successor_index*64 after MUL and therefore cannot be used as
     * zero once the successor index reaches 4. */
    cpse r18,r24
    rjmp .Lf_ram_to_rom_p5
    nop
.Lf_ram_to_ram_p5:
    out  PIXOUT,r16
    ld   r16,X+
    movw ZL,r4
    add  ZL,r12
    adc  ZH,r13
.Lf_ram_to_ram_p6:
    out  PIXOUT,r16
    ld   r16,X+
    movw XL,ZL
    dec  r23
    nop
.Lf_ram_to_ram_p7:
    out  PIXOUT,r16
    ld   r16,X+
    breq .Lf_ram_to_ram_suffix
    rjmp .Lf_ram_p0
.Lf_ram_to_ram_suffix:
    dec  r8
    FINE_RAM_SUFFIX qq
#endif /* M18_ROW_VRAM16 */
.Lscanline_done:
    sbi  CS_IO,CS_BIT
    clr  r16
    out  PIXOUT,r16
    clr  r1
    ret
