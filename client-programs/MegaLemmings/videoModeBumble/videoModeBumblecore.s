/*
 * Bumble Bots custom Uzebox video mode
 *
 * Hybrid output:       224x16 direct-color tile HUD + 96x64 4bpp framebuffer
 * Bitmap output:       96 logical pixels wide, 128 NTSC scanlines
 * Total active:        144 NTSC scanlines
 * Bitmap scaling:      each source row is emitted twice
 * Horizontal scaling:  packed pairs use 13/14 CPU-cycle pixel holds
 * HUD colors:          dedicated direct-DAC colors in 5-column compact tiles
 * HUD storage:         five source columns expand to 8 output pixels at the
 *                      original fixed six-clocks-per-pixel cadence
 * Bitmap palette:      independent per-level 16-color palette in SRAM
 *
 * Three-source presentation plus foreground SPI reservation:
 *
 *   displaySpiReserved != 0
 *      Scan from AVR SRAM without touching SPI. If this consumes a newly
 *      published frame, leave displayBackingDirty set for a later repair copy.
 *
 *   displaySpiReserved == 0 && displayFrameReady != 0
 *      Scan the immutable new frame from SRAM while writing the same bytes to
 *      the SPI repeat buffer in parallel. Retire both ownership flags at end.
 *
 *   displaySpiReserved == 0 && displayFrameReady == 0
 *      Repeat the most recently completed frame from SPI RAM.
 *
 * The ownership flags are latched exactly once when this full-frame renderer starts.
 * Foreground cannot run while this routine owns the scanlines, so re-checking
 * the flag per line or at frame end would add work without changing semantics.
 *
 * Pass 19 preserves the hardware-tested first-pixel phase while widening the
 * bitmap again. The 16-byte-aligned SRAM palette keeps ZH constant. One filler cycle is now
 * removed from the high-nibble pixel hold, so each packed pair is 27 clocks:
 * 48 * 27 = 1296 active clocks versus Pass 18's 46 * 28 = 1288. Only eight
 * clocks are removed from each line tail, preserving the full 1820-cycle
 * scanline cadence while gaining four logical pixels.
 */

#include "videoModeConfig.h"
#include "network/uart.inc"
#define NETWORK_LINE_CYCLES 91

#define VIDEO       _SFR_IO_ADDR(DATA_PORT)
#define SR_PORT     _SFR_IO_ADDR(PORTA)
#define SR_PIN      PA4
#define SR_DR       _SFR_IO_ADDR(SPDR)

.global sub_video_mode_bumble
.extern displayBuffer
.extern displayFrameReady
.extern displayFramesPresented
.extern displaySpiReserved
.extern displayBackingDirty
.extern SpiRamSeqReadStart
.extern SpiRamSeqWriteStart
.extern hudVram
.extern hudFrontPage
.extern hudTiles
.extern displayPalette

.section .progmem.data
/* HUD tile bytes remain direct DAC values in flash. The bitmap palette moved
 * to a 16-byte-aligned SRAM table (`displayPalette`). */

.section .text

.macro SPI_WAIT16 reg
    WAIT \reg, 16
.endm

/*
 * Register allocation while the full-frame routine owns r1-r29:
 *   r2  packed framebuffer byte
 *   r4  palette color
 *   r5  constant zero / SPI dummy byte
 *   r7  duplicate-line parity (0 first line, 1 second line after toggle)
 *   r16 timing temporary
 *   r17 palette index
 *   r18 physical scanlines remaining
 *   r19 SPI address low
 *   r20 SPI address middle
 *   r21 SPI address high/bank
 *   r22 packed-byte counter
 *   r23 latched frame-ready state
 *   r24 latched SPI reservation (selector cache owns SPI when nonzero)
 *   X   SRAM framebuffer pointer (SRAM paths)
 *   Z   HUD flash pointer / bitmap SRAM palette pointer
 */
sub_video_mode_bumble:
    clr   r5
    ldi   r18, DISPLAY_SCANLINES
    ldi   r25, HUD_SCANLINES
    ldi   r16, 40
    mov   r14, r16                /* compact HUD tile stride; LDI cannot target r14 */
    clr   r7
    ldi   r19, lo8(DISPLAY_BUFFER_ADDR)
    ldi   r20, hi8(DISPLAY_BUFFER_ADDR)
    ldi   r21, DISPLAY_BUFFER_BANK

    /* Latch framebuffer/SPI ownership and the HUD page once for the complete
     * 144-line active frame. Foreground may build the opposite HUD page while
     * this one is being scanned. */
    lds   r23, displayFrameReady
    lds   r24, displaySpiReserved
    lds   r8, hudFrontPage
    ldi   XL, lo8(displayBuffer)
    ldi   XH, hi8(displayBuffer)

    /* Full-frame modes manually own Timer1 for the following scanlines. */
    ldi   r16, (1 << OCF1B) + (1 << OCF1A) + (1 << TOV1)
    sts   _SFR_MEM_ADDR(TIFR1), r16
    clr   r16
    sts   _SFR_MEM_ADDR(TIMSK1), r16
    ldi   r16, (1 << CS10)
    sts   _SFR_MEM_ADDR(TCCR1B), r16

    /* Keep the original frame-entry phase. The 16 high-resolution HUD lines
     * are drawn first; the 96x64 bitmap renderer then follows. */
    WAIT  r16, 1325
    rjmp  bumble_hud_line

/* ======================================================================== */
/* 224x16 direct-color 8x8 tile HUD. 28 tiles wide, two tile rows.           */
/*                                                                            */
/* The pixel loop is the ROM-only Mode-3 cadence: one 8-bit DAC pixel every  */
/* six AVR clocks. Address arithmetic for the next tile is hidden between    */
/* pixel outputs, so there is no per-tile horizontal seam.                   */
/* ======================================================================== */
bumble_hud_line:
    rcall hsync_pulse

    /* Physical HUD line index = 16 - remaining. Pass 77 stores five
     * direct-color source pixels per 8-pixel tile row. The row stride is
     * therefore five bytes; r10:r11 is the row base shared by every tile. */
    ldi   r16, HUD_SCANLINES
    sub   r16, r25
    mov   r17, r16
    andi  r17, 7
    mov   r12, r17
    lsl   r17
    lsl   r17
    add   r17, r12                /* row * 5 */
    ldi   ZL, lo8(hudTiles)
    ldi   ZH, hi8(hudTiles)
    add   ZL, r17
    adc   ZH, r5
    movw  r10, ZL

    ldi   YL, lo8(hudVram)
    ldi   YH, hi8(hudVram)
    tst   r8
    breq  bumble_hud_page0
    adiw  r28, HUD_PAGE_BYTES
    rjmp  bumble_hud_page_ready
bumble_hud_page0:
    rjmp  .
    nop
bumble_hud_page_ready:
    sbrs  r16, 3
    rjmp  bumble_hud_row0
    adiw  r28, HUD_COLS
    nop
    rjmp  bumble_hud_row_ready
bumble_hud_row0:
    rjmp  .
    rjmp  .
bumble_hud_row_ready:

    /* Prime all five direct-DAC source pixels for the first tile. The output
     * mapping is 0,0,1,2,3,4,4,4. During those repeated edge pixels the next
     * tile is fetched completely, so every physical output pixel remains
     * exactly six CPU clocks apart with no tile seam. */
    ld    r20, Y+
    mul   r20, r14               /* tile * 40 */
    movw  ZL, r10
    add   ZL, r0
    adc   ZH, r1
    lpm   r2, Z+
    lpm   r3, Z+
    lpm   r4, Z+
    lpm   r6, Z+
    lpm   r9, Z+
    ldi   r16, HUD_COLS
    mov   r15, r16

    /* Compact-row setup is ten clocks longer than the Pass-76 direct
     * 8-column path before Pixel 0. Pull exactly ten clocks from the centering
     * wait so the hardware-tested first-pixel phase and 1820-clock line cadence
     * are preserved on real NTSC hardware. */
    WAIT  r16, (HUD_HCENTER_CYCLES - 10)

bumble_hud_tile_loop:
    out   VIDEO, r2               /* Pixel 0: source 0 */
    ld    r20, Y+                  /* next tile ID */
    mul   r20, r14                 /* next tile offset */
    nop

    out   VIDEO, r2               /* Pixel 1: source 0 */
    add   r0, r10
    adc   r1, r11
    movw  ZL, r0
    rjmp  .

    out   VIDEO, r3               /* Pixel 2: source 1 */
    lpm   r2, Z+                   /* next tile source 0 */
    rjmp  .

    out   VIDEO, r4               /* Pixel 3: source 2 */
    lpm   r3, Z+                   /* next tile source 1 */
    rjmp  .

    out   VIDEO, r6               /* Pixel 4: source 3 */
    lpm   r4, Z+                   /* next tile source 2 */
    rjmp  .

    out   VIDEO, r9               /* Pixel 5: source 4 */
    lpm   r6, Z+                   /* next tile source 3 */
    rjmp  .

    out   VIDEO, r9               /* Pixel 6: source 4 */
    lpm   r12, Z+                  /* next tile source 4 */
    rjmp  .

    out   VIDEO, r9               /* Pixel 7: source 4 */
    mov   r9, r12
    dec   r15
    nop
    brne  bumble_hud_tile_loop
    nop                            /* final path balances taken BRNE */
    out   VIDEO, r5                /* blank one six-clock cell after Pixel 7 */

    clr   r1                       /* ABI/mixer zero register before HSYNC */
    dec   r25
    breq  bumble_hud_done
    rcall NetworkUartLine
    WAIT  r16, (408 - AUDIO_OUT_HSYNC_CYCLES - HUD_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_hud_line

bumble_hud_done:
    /* Restore the bitmap address-middle register. The normal three-way
     * dispatch costs eight clocks, so the established final HUD tail remains
     * eight clocks shorter to keep the HUD->bitmap boundary cycle matched. */
    ldi   r20, hi8(DISPLAY_BUFFER_ADDR)
    rcall NetworkUartLine
    WAIT  r16, (398 - AUDIO_OUT_HSYNC_CYCLES - HUD_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_dispatch_from_hud

/* Exactly eight clocks on all three bitmap source paths. */
bumble_dispatch_from_hud:
    tst   r24
    breq  bumble_dispatch_normal
    nop
    nop
    nop
    nop
    rjmp  bumble_nospi_line
bumble_dispatch_normal:
    tst   r23
    breq  bumble_dispatch_spi
    nop
    rjmp  bumble_sram_line       /* new frame: SRAM video + SPI backing refresh */
bumble_dispatch_spi:
    rjmp  bumble_spi_line

/* ======================================================================== */
/* SPI-RAM repeat path: 13/14-clock 96-pixel repeat scanline core.           */
/* ======================================================================== */
bumble_spi_line:
    rcall hsync_pulse

    /* Do not maintain a second hand-timed implementation of the RAM chip's
     * sequential-read prologue here. The stock kernel routine is already used
     * successfully by the game and carries the hardware-tested SPDR cadence.
     * Inputs are bank:r21 and address r20:r19. On this dispatch path r23/r24
     * were both latched as zero, so borrowing them for the ABI is harmless. */
    mov   r24, r21
    mov   r22, r19
    mov   r23, r20
    call  SpiRamSeqReadStart

    /* 3 MOV + absolute CALL + stock prologue/RET reach here five clocks
     * earlier than the previous local prologue. Restore those clocks before
     * centering so the first pixel and complete scanline phase stay fixed. */
    WAIT  r16, 5
    ldi   ZH, hi8(displayPalette)
    WAIT  r16, (DISPLAY_HCENTER_CYCLES - 5)
    ldi   r22, DISPLAY_STRIDE

bumble_spi_pixels:
    in    r2, SR_DR
    out   SR_DR, r5              /* start next byte immediately */

    mov   r17, r2
    swap  r17
    andi  r17, 0x0F
    ldi   ZL, lo8(displayPalette)
    add   ZL, r17
    ld    r4, Z
    nop                            /* LD(2)+NOP keeps old LPM(3) cadence */
    out   VIDEO, r4

    mov   r17, r2
    andi  r17, 0x0F
    ldi   ZL, lo8(displayPalette)
    add   ZL, r17
    ld    r4, Z
    nop                            /* LD(2)+NOP keeps old LPM(3) cadence */
    rjmp  .
    rjmp  .
    nop                            /* 13-clock high-nibble pixel hold */
    out   VIDEO, r4

    dec   r22
    brne  bumble_spi_pixels

    /* Low pixel -> blank is exactly one 14-cycle pixel cell. */
    WAIT  r16, 11
    out   VIDEO, r5
    sbi   SR_PORT, SR_PIN

    /* Repeat source row twice; both parity paths are nine cycles. */
    ldi   r16, 1
    eor   r7, r16
    tst   r7
    brne  bumble_spi_no_advance
    subi  r19, lo8(-DISPLAY_STRIDE)
    sbci  r20, hi8(-DISPLAY_STRIDE)
    sbci  r21, 0xFF
    rjmp  bumble_spi_advance_done
bumble_spi_no_advance:
    rjmp  .
    nop
    nop
bumble_spi_advance_done:

    dec   r18
    /* AVR BRxx instructions only have a +/-64-word reach.  Keep the frame-end
     * decision local and balance the one-cycle branch asymmetry in the waits. */
    brne  bumble_spi_more_lines

    /* Final path: BRNE-not-taken is one cycle shorter than the old taken BREQ. */
    rcall NetworkUartLine
    WAIT  r16, (380 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_frame_finish

bumble_spi_more_lines:
    /* Continuing path: taken BRNE is one cycle longer than the old untaken BREQ. */
    rcall NetworkUartLine
    WAIT  r16, (385 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_spi_line

/* ======================================================================== */
/* Normal newly-published frame: display from immutable SRAM while refreshing
 * the SPI repeat backing store in parallel. This recovers the large post-active
 * foreground budget previously spent copying all 3072 bytes before every draw. */
/* ======================================================================== */
bumble_sram_line:
    rcall hsync_pulse

    /* Use the kernel's relax-safe sequential-write prologue rather than the
     * old private 17-clock command/address cadence. The stock start reaches
     * the caller in 69 clocks from these three MOVs; WAIT 18 restores the
     * legacy SRAM path's exact 87-clock pre-palette phase. Pixel-data writes
     * remain 27 clocks apart, comfortably beyond a 16-clock SPI transfer. */
    mov   r24, r21
    mov   r22, r19
    mov   r23, r20
    call  SpiRamSeqWriteStart
    WAIT  r16, 18

    ldi   ZH, hi8(displayPalette)
    WAIT  r16, (DISPLAY_HCENTER_CYCLES - 1)
    ldi   r22, DISPLAY_STRIDE

bumble_sram_pixels:
    /* LD is 2 cycles versus the SPI path's 1-cycle IN. */
    ld    r2, X+
    out   SR_DR, r2              /* backing-store write overlaps pixel dwell */

    mov   r17, r2
    swap  r17
    andi  r17, 0x0F
    ldi   ZL, lo8(displayPalette)
    add   ZL, r17
    ld    r4, Z
    nop                            /* LD(2)+NOP keeps old LPM(3) cadence */
    out   VIDEO, r4

    /*
     * Pass 19 intentionally makes high->low 13 clocks and low->next-high 14.
     * DEC moves into the high-nibble dwell; its flags survive the RJMP fillers,
     * so the branch can occur immediately after the low-pixel OUT. This also
     * compensates the extra LD cycle and keeps the SRAM/no-SPI cadence exactly
     * matched to the 27/26-cycle SPI packed-byte loop.
     */
    mov   r17, r2
    andi  r17, 0x0F
    ldi   ZL, lo8(displayPalette)
    add   ZL, r17
    ld    r4, Z
    nop                            /* LD(2)+NOP keeps old LPM(3) cadence */
    dec   r22
    rjmp  .
    rjmp  .
    out   VIDEO, r4

    brne  bumble_sram_pixels

    /* SRAM reaches here one cycle sooner after the final low OUT than SPI;
     * 12 clocks preserves the 14-cycle low-nibble/final-pixel hold. */
    WAIT  r16, 12
    out   VIDEO, r5
    sbi   SR_PORT, SR_PIN

    /*
     * On the first physical copy of a logical row, X has advanced DISPLAY_STRIDE bytes but
     * the second scanline must reread the same SRAM row. Replace the SPI path's
     * four-cycle no-advance filler with SBIW(2)+RJMP(2), keeping parity timing
     * identical. After the second scanline, X already points at the next row.
     */
    ldi   r16, 1
    eor   r7, r16
    tst   r7
    brne  bumble_sram_no_advance
    subi  r19, lo8(-DISPLAY_STRIDE)
    sbci  r20, hi8(-DISPLAY_STRIDE)
    sbci  r21, 0xFF
    rjmp  bumble_sram_advance_done
bumble_sram_no_advance:
    sbiw  r26, DISPLAY_STRIDE
    rjmp  .
bumble_sram_advance_done:

    dec   r18
    /* Keep the conditional branch local: BRxx only reaches +/-64 words on AVR.
     * Keep the widened 96-pixel line on the original 1820-cycle cadence. */
    brne  bumble_sram_more_lines

    /* Final SRAM line: retire both ownership flags and count the frame. The
     * backing-dirty clear adds two clocks versus the former eight-clock
     * ready/counter update, borrowed back from the final wait below. */
    clr   r16                         /* 1 */
    sts   displayFrameReady, r16      /* 2 */
    sts   displayBackingDirty, r16    /* 2: SPI backing now matches SRAM */
    lds   r16, displayFramesPresented /* 2 */
    inc   r16                         /* 1 */
    sts   displayFramesPresented, r16 /* 2 */
    /* Two extra clocks clear displayBackingDirty; borrow them from the tail so
     * the complete 1820-clock scanline cadence is unchanged. */
    rcall NetworkUartLine
    WAIT  r16, (370 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_frame_finish

bumble_sram_more_lines:
    /* Continuing SRAM line: taken BRNE costs one extra cycle, so use the
     * same 385-base wait as the SPI continuation path. */
    rcall NetworkUartLine
    WAIT  r16, (385 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_sram_line

/* ======================================================================== */
/* SRAM selector path: display from SRAM while foreground exclusively owns  */
/* SPI RAM for the cached level-selector world. Every SPI instruction in the */
/* ordinary SRAM path is replaced by an equal-cycle harmless instruction.    */
/* ======================================================================== */
bumble_nospi_line:
    rcall hsync_pulse

    /* Cycle-identical replacement for CS + WRITE command/address setup. */
    rjmp  .                       /* replaces 2-cycle CBI */
    ldi   r16, 0x02
    nop                            /* replaces OUT SPDR */
    SPI_WAIT16 r16
    nop
    SPI_WAIT16 r16
    nop
    SPI_WAIT16 r16
    nop
    SPI_WAIT16 r16
    WAIT  r16, 16

    ldi   ZH, hi8(displayPalette)
    WAIT  r16, (DISPLAY_HCENTER_CYCLES - 1)
    ldi   r22, DISPLAY_STRIDE

bumble_nospi_pixels:
    ld    r2, X+
    nop                            /* replaces backing-store OUT SPDR */

    mov   r17, r2
    swap  r17
    andi  r17, 0x0F
    ldi   ZL, lo8(displayPalette)
    add   ZL, r17
    ld    r4, Z
    nop                            /* LD(2)+NOP keeps old LPM(3) cadence */
    out   VIDEO, r4

    mov   r17, r2
    andi  r17, 0x0F
    ldi   ZL, lo8(displayPalette)
    add   ZL, r17
    ld    r4, Z
    nop                            /* LD(2)+NOP keeps old LPM(3) cadence */
    dec   r22
    rjmp  .
    rjmp  .
    out   VIDEO, r4

    brne  bumble_nospi_pixels

    WAIT  r16, 12
    out   VIDEO, r5
    rjmp  .                       /* replaces 2-cycle SBI */

    /* Same duplicate-row timing and SRAM pointer rewind as normal SRAM. */
    ldi   r16, 1
    eor   r7, r16
    tst   r7
    brne  bumble_nospi_no_advance
    subi  r19, lo8(-DISPLAY_STRIDE)
    sbci  r20, hi8(-DISPLAY_STRIDE)
    sbci  r21, 0xFF
    rjmp  bumble_nospi_advance_done
bumble_nospi_no_advance:
    sbiw  r26, DISPLAY_STRIDE
    rjmp  .
bumble_nospi_advance_done:

    dec   r18
    breq  bumble_nospi_frame_end

    rcall NetworkUartLine
    WAIT  r16, (386 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_nospi_line

bumble_nospi_frame_end:
    /* If foreground published a new selector frame, consume/count it exactly
     * like the normal SRAM path. If not, this was simply a 60-Hz repeat of the
     * unchanged SRAM image. Both branches consume exactly twelve clocks. */
    tst   r23
    breq  bumble_nospi_not_new
    clr   r16
    sts   displayFrameReady, r16
    lds   r16, displayFramesPresented
    inc   r16
    sts   displayFramesPresented, r16
    rjmp  bumble_nospi_consumed
bumble_nospi_not_new:
    WAIT  r16, 9
bumble_nospi_consumed:
    rcall NetworkUartLine
    WAIT  r16, (367 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES - NETWORK_LINE_CYCLES)
    rjmp  bumble_frame_finish

/* ======================================================================== */
/* Cycle-matched final-line handoff.                                        */
/* ======================================================================== */
bumble_frame_finish:
    ldi   r16, hi8(101 - TIMER1_DISPLACE)
    sts   _SFR_MEM_ADDR(TCNT1H), r16
    ldi   r16, lo8(101 - TIMER1_DISPLACE)
    sts   _SFR_MEM_ADDR(TCNT1L), r16
    rcall hsync_pulse

    ldi   r16, (1 << OCF1B) + (1 << OCF1A) + (1 << TOV1)
    sts   _SFR_MEM_ADDR(TIFR1), r16
    ldi   r16, (1 << WGM12) + (1 << CS10)
    sts   _SFR_MEM_ADDR(TCCR1B), r16
    ldi   r16, (1 << OCIE1A)
    sts   _SFR_MEM_ADDR(TIMSK1), r16

    clr   r1
    ret

#include "network/uart.S"
