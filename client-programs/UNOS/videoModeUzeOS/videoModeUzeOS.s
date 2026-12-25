/*
 * UNOS packed SPI-RAM video: 376x160 1bpp or 248x160 2bpp.
 *
 * Framebuffer at SPI RAM 0x000000. Monochrome uses 47 bytes/line and exact
 * four-clock pixels; four-color uses 62 bytes/line and exact six-clock pixels.
 * Neither profile modulates pixel widths.
 *
 * The normal Uzebox render wrapper enters once. Like Mode 3, this routine owns
 * all 160 active scanlines and calls hsync_pulse itself.
 *
 * Register contract across hsync_pulse/update_sound:
 *   r22:r23:r24 = 24-bit framebuffer address, low..high
 *   r25          = framebuffer byte 0 returned by mixer pre-arm
 *   r26          = 0xff SPI dummy
 *   r27          = scanlines remaining
 *   YH           = 2bpp palette page, preserved across HSync/UART
 */
#include <avr/io.h>
#include <defines.h>
#if UOS_REMOTE
#include "../remote/uart_rx.inc"
#endif

.global sub_video_mode_uzos
.global uzos_video_prearm_enable
.global vram
#if UZEOS_BPP == 2
.global uzos_palette_lut
.global uzos_color_scanline_begin
.global uzos_color_scanline_end
#if UZEOS_COLOR5
.global uzos_palette_lut_lo
.global uzos_palette_tb_lut
.global uzos_palette_tb_lut_lo
.global uzos_hires_r27_hi
.global uzos_hires_r27_lo
.global uzos_hires_res_lo
.global uzos_hires_res_hi
.global uzos_hires_bg
.global uzos_hires_fg
#if UOS_COPROC
.global uzos_uart_rx_ring
.global uzos_uart_rx_wr
#endif
#endif
#endif
.extern uos_spi_video_request
.extern uos_spi_video_active
.extern uos_spi_busy
.extern uos_spi_faults

.equ UZEOS_PIXOUT, _SFR_IO_ADDR(DATA_PORT)
.equ UZEOS_SPDR,   _SFR_IO_ADDR(SPDR)
.equ UZEOS_CS_IO,  _SFR_IO_ADDR(PORTA)
.equ UZEOS_CS_BIT, PA4
.equ UZEOS_PAL_Z_IO, _SFR_IO_ADDR(GPIOR0)

.section .bss
#if UZEOS_BPP == 2
/* Lookup by the whole shifted byte: low six bits intentionally ignored. */
.balign 256
uzos_palette_lut:
    .space 256
#if UZEOS_COLOR5
/* Dual-LUT 5-clock/pixel tables (bits 7..6 in YH, bits 5..4 in ZH)
 * plus Enterprise-128 style 4+4 taskbar split bank. */
.balign 256
uzos_palette_lut_lo:
    .space 256
.balign 256
uzos_palette_tb_lut:
    .space 256
.balign 256
uzos_palette_tb_lut_lo:
    .space 256
#if UOS_COPROC
.balign 256
uzos_uart_rx_ring:
    .space 256
#endif
#endif
#endif
.align 1
vram:
    .space 1
uzos_video_prearm_enable:
    .space 1
#if UZEOS_BPP == 2 && UZEOS_COLOR5
uzos_hires_r27_hi:
    .space 1
uzos_hires_r27_lo:
    .space 1
uzos_hires_res_lo:
    .space 1
uzos_hires_res_hi:
    .space 1
uzos_hires_bg:
    .space 1
uzos_hires_fg:
    .space 1
uzos_hires_line:
    .space 1
#if UOS_COPROC
uzos_uart_rx_wr:
    .space 1
#endif
#endif

.section .text

/* Eight pixels in exactly 32 clocks: 4,4,4,4,4,4,4,4.
 *
 * Each pixel uses LSL/SBC/OUT plus one fourth-clock slot. The first slot reads
 * the next completed SPI byte. The fourth slot launches the byte after that.
 * Launch at byte clock 16 -> read at next byte clock 4 = 20 clocks, safely
 * beyond the proven 17-clock F_CPU/2 SPDR requirement.
 */
.macro UZEOS_MONO_BYTE_STREAM CUR,NEXT
    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    in   \NEXT,UZEOS_SPDR

    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    nop

    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    nop

    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    out  UZEOS_SPDR,r26

    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    nop

    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    nop

    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    nop

    lsl  \CUR
    sbc  r18,r18
    out  UZEOS_PIXOUT,r18
    nop
.endm

.macro UZEOS_MONO_BYTE_LAST CUR
    .rept 8
        lsl  \CUR
        sbc  r18,r18
        out  UZEOS_PIXOUT,r18
        nop
    .endr
.endm

/* Four 2bpp pixels in exactly 20 clocks (5,5,5,5) using dual 256B LUT pages:
 * YH maps bits 7..6, ZH maps bits 5..4, with one SWAP mid-byte.
 * Launch at byte clock 18 -> read at next byte clock 17 = 19 clocks,
 * safely beyond the proven 17-clock F_CPU/2 SPDR requirement. */
.macro UZEOS_COLOR5_BYTE_STREAM CUR,NEXT
    mov  YL,\CUR
    ld   r18,Y
    mov  ZL,\CUR
    out  UZEOS_PIXOUT,r18

    ld   r18,Z
    swap \CUR
    mov  YL,\CUR
    out  UZEOS_PIXOUT,r18

    ld   r18,Y
    mov  ZL,\CUR
    nop
    out  UZEOS_PIXOUT,r18

    ld   r18,Z
    in   \NEXT,UZEOS_SPDR
    out  UZEOS_SPDR,r26
    out  UZEOS_PIXOUT,r18
.endm

.macro UZEOS_COLOR5_BYTE_LAST CUR
    mov  YL,\CUR
    ld   r18,Y
    mov  ZL,\CUR
    out  UZEOS_PIXOUT,r18

    ld   r18,Z
    swap \CUR
    mov  YL,\CUR
    out  UZEOS_PIXOUT,r18

    ld   r18,Y
    mov  ZL,\CUR
    nop
    out  UZEOS_PIXOUT,r18

    ld   r18,Z
    nop
    nop
    out  UZEOS_PIXOUT,r18
.endm

/* Four 2bpp pixels in 24 clocks, with one SRAM palette lookup per pixel.
 * YH is fixed for the entire raster and is preserved by the mixer and UART.
 * The final pixel needs no shifts, freeing slots for SPI read and launch.
 * Launch->read = 23 clocks, safely beyond the 17-clock SPI requirement. */
.macro UZEOS_COLOR_BYTE_STREAM CUR,NEXT
    .rept 3
    mov  YL,\CUR
    ld   r18,Y
    out  UZEOS_PIXOUT,r18
    lsl  \CUR
    lsl  \CUR
    .endr
    mov  YL,\CUR
    ld   r18,Y
    out  UZEOS_PIXOUT,r18
    in   \NEXT,UZEOS_SPDR
    out  UZEOS_SPDR,r26
.endm

.macro UZEOS_COLOR_BYTE_LAST CUR
    .rept 3
    mov  YL,\CUR
    ld   r18,Y
    out  UZEOS_PIXOUT,r18
    lsl  \CUR
    lsl  \CUR
    .endr
    mov  YL,\CUR
    ld   r18,Y
    out  UZEOS_PIXOUT,r18
    nop
    nop
.endm

#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
/* Constant 16-clock UART RX drain into 256B page-aligned ring buffer.
 * Clobbers r16, r18, ZL, ZH only; preserves r1, YH, r22..r27! */
.macro UZEOS_UART_DRAIN_16 lbl
    lds  r16,_SFR_MEM_ADDR(UCSR0A)         /* 2 */
    sbrs r16,RXC0                          /* 1 (empty) / 2 (has byte) */
    rjmp \lbl\()_no                        /* 2 (empty -> 5) */
    lds  r18,_SFR_MEM_ADDR(UDR0)           /* 2 */
    lds  ZL,uzos_uart_rx_wr                /* 2 */
    ldi  ZH,hi8(uzos_uart_rx_ring)         /* 1 */
    st   Z,r18                             /* 2 */
    inc  ZL                                /* 1 */
    sts  uzos_uart_rx_wr,ZL                /* 2 */
    rjmp \lbl\()_end                       /* 2 => 16 clks exact */
\lbl\()_no:
    .rept 11
    nop
    .endr                                  /* => 5+11 = 16 clks exact */
\lbl\()_end:
.endm
#endif

/* One-time lock to a Timer1 line. No timer polling occurs inside active video. */
.macro UZEOS_SYNC_FIRST_LINE
    ldi  r16,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),r16
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Drain UDR0 every ~23 clks until TCNT1 >= 1536 (<= 284 clks before OCF1A=1820),
     * then enter the tight 5-clk OCF1A lock with zero extra HSync jitter. */
0:
    UZEOS_UART_DRAIN_16 .Lpre0
    lds  r16,_SFR_MEM_ADDR(TCNT1L)
    lds  r16,_SFR_MEM_ADDR(TCNT1H)
    cpi  r16,6
    brlo 0b
#endif
1:
    lds  r16,_SFR_MEM_ADDR(TIFR1)
    sbrs r16,OCF1A
    rjmp 1b
    ldi  r16,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),r16

#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Exact 94-clock post-sync pad: 2x16-clk UART drains (32) + 60-clk loop + 2 nop = 94 */
    UZEOS_UART_DRAIN_16 .Lsync0
    UZEOS_UART_DRAIN_16 .Lsync1
    ldi  r16,20
2:
    dec  r16
    brne 2b
    nop
    nop
#else
    ldi  r16,31
2:
    dec  r16
    brne 2b
    nop
#endif
.endm

sub_video_mode_uzos:
    /* Active scanout now owns physical SPI until the 160-line raster ends.
     * Release PA7 open-drain HIGH 1 full scanline before active pixel 0 so
     * ESP8266 pauses TX during scanout (<=8-byte in-flight burst drains in
     * UZEOS_SYNC_FIRST_LINE with 0 DOR0 at 1,789,772 bps). */
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    cbi  _SFR_IO_ADDR(DDRA),PA7
#endif
    ldi  r16,1
    sts  uos_spi_video_active,r16
    lds  r17,uos_spi_busy
    tst  r17
    breq .Luzos_bus_clean
    sbi  UZEOS_CS_IO,UZEOS_CS_BIT
    lds  r17,uos_spi_faults
    inc  r17
    sts  uos_spi_faults,r17
    sts  uos_spi_busy,r1
.Luzos_bus_clean:
    sts  uzos_video_prearm_enable,r16

    clr  r22
    clr  r23
    clr  r24
    ldi  r26,0xff
    ldi  r27,UZEOS_SCREEN_H

#if UZEOS_BPP == 2
    ldi  YH,hi8(uzos_palette_lut)
#if UZEOS_COLOR5
    ldi  r18,hi8(uzos_palette_lut_lo)
    out  UZEOS_PAL_Z_IO,r18
    clr  r1
    sts  uzos_hires_line,r1
#endif
#endif
    UZEOS_SYNC_FIRST_LINE

.Luzos_line:
    /* Buffered normal update_sound is 167 clocks. Its pre-edge work keeps the
     * CBI->SBI HSync pulse width unchanged while pre-arming framebuffer SPI. */
    rcall hsync_pulse

    /* NTSC-like horizontal placement. Visible output begins at falling-edge
     * clock 271: 135 clocks (~4.71 us) after HSync rises. With 376 exact
     * four-clock pixels, visible output ends at clock 1775, leaving a
     * 45-clock (~1.57 us) front porch before the next falling edge. */
#if UOS_REMOTE
    /* Two FIFO drains + one TX slot replace exactly 88 porch clocks. */
    UOS_UART_RX_32
    UOS_UART_RX_32
    UOS_UART_TX_24
#elif UZEOS_BPP == 2 && UZEOS_COLOR5
    /* 6-clock balanced per-row mode dispatch: 0=288px 2bpp GUI, 1=80-col code tiles */
    lds  r16,uzos_hires_line               /* 2 */
    tst  r16                               /* 1 */
    breq .Luzos_gui_go                     /* 1 hires / 2 gui */
    jmp  .Luzos_hires_line                 /* +3 => 7 clks hires (clk 190) */
.Luzos_gui_go:
    nop                                    /* +1 */
    nop                                    /* +1 => 7 clks gui (clk 190) */
#if UOS_COPROC
    /* Exact 72-clk delay + 2x16-clk UART RX drains (104 clks) + 1 in ZH = 105 clks -> clk 295 */
    ldi  r16,24
1:  dec  r16
    brne 1b
    UZEOS_UART_DRAIN_16 .Lgbp0
    UZEOS_UART_DRAIN_16 .Lgbp1
#else
    /* Exact 81-clock delay loop (3 * 27 = 81 => clk 271) */
    ldi  r16,27
1:  dec  r16
    brne 1b
#endif
#else
    .rept UZEOS_PREPIXEL_PAD
    nop
    .endr
#endif

#if UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Restore ZH palette page (1 clk) and center 1440-clk raster at clk 299. */
    in   ZH,UZEOS_PAL_Z_IO
#if !UOS_COPROC
    .rept 23
    nop
    .endr
#endif
uzos_color_scanline_begin:
#include "../videoModeUzeOS/color5_scanline.inc"
uzos_color_scanline_end:
    /* Pixel 287 emitted at byte-71 clk 19; hold 5 clks -> black at clk 24. */
    sbi  UZEOS_CS_IO,UZEOS_CS_BIT
    nop
    clr  r18
    out  UZEOS_PIXOUT,r18

    /* Advance one packed row: 72 bytes. */
    subi r22,lo8(-(UZEOS_FB_STRIDE))
    sbci r23,hi8(-(UZEOS_FB_STRIDE))
    sbci r24,hh8(-(UZEOS_FB_STRIDE))

    dec  r27

    /* Pad GUI path from clk 1744 -> 1789 (45 clks exact). */
#if UOS_COPROC
    UZEOS_UART_DRAIN_16 .Lgfp0             /* 16 */
    UZEOS_UART_DRAIN_16 .Lgfp1             /* 16 */
    ldi  r16,4                             /* 1 */
2:  dec  r16                               /* 4 */
    brne 2b                                /* 7 => 12 clks */
    nop                                    /* 1 => 32+12+1 = 45 clks exact */
#else
    ldi  r16,15
2:  dec  r16
    brne 2b
#endif

.Luzos_line_tail:
    /* Balanced 6-clock Enterprise-128 style 4+4 taskbar palette split (1789..1795). */
    cpi  r27,UZEOS_TASKBAR_H
    breq .Luzos_pal_tb
    nop
    nop
    rjmp .Luzos_pal_done
.Luzos_pal_tb:
    ldi  YH,hi8(uzos_palette_tb_lut)
    ldi  r18,hi8(uzos_palette_tb_lut_lo)
    out  UZEOS_PAL_Z_IO,r18
.Luzos_pal_done:

    /* Balanced 16-clock per-row 80-col band entry/exit transition (1795..1811).
     * When disabled, r27_hi = r27_lo = 0xFF so neither matches r27 (0..215). */
    lds  r16,uzos_hires_r27_hi             /* 2 */
    cp   r27,r16                           /* 1 */
    breq .Lhr_enter                        /* 1 no / 2 yes */
    lds  r16,uzos_hires_r27_lo             /* 2 */
    cp   r27,r16                           /* 1 */
    breq .Lhr_exit                         /* 1 no / 2 yes */
    nop                                    /* 1 */
    nop                                    /* 1 */
    nop                                    /* 1 */
    nop                                    /* 1 */
    nop                                    /* 1 */
    nop                                    /* 1 */
    rjmp .Lhr_done                         /* 2 => stay total = 16 */
.Lhr_enter:
    ldi  r22,0x00                          /* 1: Bank 0 @ 0x4000 */
    ldi  r23,0x40                          /* 1 */
    clr  r24                               /* 1 */
    ldi  r16,1                             /* 1 */
    sts  uzos_hires_line,r16               /* 2 */
    nop                                    /* 1 */
    nop                                    /* 1 */
    nop                                    /* 1 */
    rjmp .Lhr_done                         /* 2 => enter total = 16 */
.Lhr_exit:
    lds  r22,uzos_hires_res_lo             /* 2: resume GUI row y1*72 */
    lds  r23,uzos_hires_res_hi             /* 2 */
    clr  r24                               /* 1 */
    sts  uzos_hires_line,r1                /* 2 => exit total = 16 */
.Lhr_done:
    tst  r27                               /* 1 => clk 1812 */

    /* Exact falling-edge -> falling-edge scanline audit (both GUI & 80-col):
     *   GUI:   183 hsync + 7 disp + 81 porch + 1 in ZH + 23 center + 1440 raster
     *        + 5 CS/blk + 3 addr + 1 dec + 45 pad + 6 pal + 16 split + 1 tst + 8 loop = 1820
     *   80col: 183 hsync + 7 disp + 12 setup + 95 porch + 2 ijmp + 1440 (80*18) raster
     *        + 8 blk/CS/addr/dec + 39 pad + 3 jmp + 6 pal + 16 split + 1 tst + 8 loop = 1820 */
    breq .Luzos_frame_done
    rjmp .Luzos_line
#else
#if UZEOS_BPP == 2
uzos_color_scanline_begin:
#include "../videoModeUzeOS/color_scanline.inc"
uzos_color_scanline_end:
#else
#include "../videoModeUzeOS/mono_scanline.inc"
#endif

    sbi  UZEOS_CS_IO,UZEOS_CS_BIT
    clr  r18
    out  UZEOS_PIXOUT,r18

    /* Advance one packed row: 47 bytes at 1bpp, 62 bytes at 2bpp. */
    subi r22,lo8(-(UZEOS_FB_STRIDE))
    sbci r23,hi8(-(UZEOS_FB_STRIDE))
    sbci r24,hh8(-(UZEOS_FB_STRIDE))

    dec  r27

    /* Exact falling-edge -> falling-edge scanline audit:
     *
     *   167  update_sound normal-HSync path
     *    16  hsync_pulse instructions after CBI around update_sound
     *    88  NTSC-like back-porch padding
     *  1504  376 pixels * 4 clocks
     *     4  framebuffer CS high + black
     *     3  24-bit address += 47
     *     1  DEC line count
     *    29  tail/front-porch pad
     *     1  BREQ not taken
     *     2  RJMP line head
     *     3  RCALL hsync_pulse
     *     2  next CBI instruction
     *  ----
     *  1820 clocks
     *  2bpp substitutes 1488 raster + 45 tail, preserving the same total.
     */
#if UZEOS_BPP == 2
    /* 1488 raster clocks recover 16 clocks relative to monochrome. */
    .rept 45
#else
    .rept 29
#endif
    nop
    .endr
    breq .Luzos_frame_done
    rjmp .Luzos_line
#endif

.Luzos_frame_done:
    /* Continuing path has BREQ(1)+RJMP(2); final taken BREQ is 2. One NOP
     * keeps the final handoff phase equal. */
    nop
    rcall hsync_pulse

    sts  uzos_video_prearm_enable,r1
    sts  uos_spi_video_active,r1
    sts  uos_spi_video_request,r1
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    sbi  _SFR_IO_ADDR(DDRA),PA7            /* Pull PA7 LOW -> READY for VBlank burst */
#endif
    sbi  UZEOS_CS_IO,UZEOS_CS_BIT
    clr  r18
    out  UZEOS_PIXOUT,r18
    clr  r1

    ldi  r17,1
    lds  r16,curr_field
    eor  r16,r17
    sts  curr_field,r16

    lds  r18,curr_frame
    tst  r16
    breq .+2
    eor  r18,r17
    sts  curr_frame,r18

    ldi  ZL,1
    sts  vsync_flag,ZL

    ldi  ZL,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),ZL

    ret

#if UZEOS_BPP == 2 && UZEOS_COLOR5
/* =========================================================================
 * 80-Column High-Resolution Code-Tile Table (32 5-bit patterns + sentinel)
 * 15 words (30 B) per tile, zero alignment padding => 960 B flash total.
 * Each column = 18 clocks (6 uniform 3-clk px: 5 ink + 1 bg), 80*18 = 1440
 * clocks EXACT — flush left-and-right with the 288*5 = 1440-clk GUI window!
 * SPI gap: 17 clks out->in, 18 clks out->out (real ATmega644 WCOL safe).
 * Tile 32 (.Lhires_row_end) is reached via sentinel byte 32 at column 80.
 * ========================================================================= */
.section .text.zz_hires_tiles,"ax",@progbits
.macro UZEOS_HIRES_TILE P
    .if (\P & 16)
        out UZEOS_PIXOUT,r19
    .else
        out UZEOS_PIXOUT,r18
    .endif
    in   r16,UZEOS_SPDR                    /* clk 1: next pattern (0..32) */
    out  UZEOS_SPDR,r26                    /* clk 2: launch byte+2 (17 out->in, 18 out->out) */
    .if (\P & 8)
        out UZEOS_PIXOUT,r19
    .else
        out UZEOS_PIXOUT,r18
    .endif
    mul  r16,r17                           /* clk 4..5: next * 15 -> r1:r0 */
    .if (\P & 4)
        out UZEOS_PIXOUT,r19
    .else
        out UZEOS_PIXOUT,r18
    .endif
    movw ZL,r0                             /* clk 7 */
    add  ZL,r20                            /* clk 8: + lo8(pm(uzos_hires_tiles)) */
    .if (\P & 2)
        out UZEOS_PIXOUT,r19
    .else
        out UZEOS_PIXOUT,r18
    .endif
    adc  ZH,r21                            /* clk 10: + hi8(pm(uzos_hires_tiles)) */
    nop                                    /* clk 11 */
    .if (\P & 1)
        out UZEOS_PIXOUT,r19
    .else
        out UZEOS_PIXOUT,r18
    .endif
    rjmp .+0                               /* clk 13..14 */
    out  UZEOS_PIXOUT,r18                  /* clk 15: 3-clk bg spacing */
    ijmp                                   /* clk 16..17 -> next tile @ clk 18 */
.endm

/* Zero alignment padding needed! Exact 15 words (30 B) x 32 = 960 B */
uzos_hires_tiles:
    .irp pat,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        UZEOS_HIRES_TILE \pat
    .endr
/* Tile 32: exact offset +480 words (+960 B) — row-end sentinel at clk 1739 */
.Lhires_row_end:
    clr  r1                                /* 1 => clk 1740 (restore GCC zero) */
    out  UZEOS_PIXOUT,r1                   /* 1 => clk 1741 (blank DAC, matches GUI!) */
    sbi  UZEOS_CS_IO,UZEOS_CS_BIT          /* 2 => clk 1743 */
    subi r22,lo8(-81)                      /* 1 => clk 1744 */
    sbci r23,hi8(-81)                      /* 1 => clk 1745 */
    sbci r24,hh8(-81)                      /* 1 => clk 1746 */
    dec  r27                               /* 1 => clk 1747 */
    /* Pad from clk 1750 -> 1786 (36 clks exact). */
#if UOS_COPROC
    UZEOS_UART_DRAIN_16 .Lhfp0             /* 16 */
    UZEOS_UART_DRAIN_16 .Lhfp1             /* 16 */
    .rept 4
    nop
    .endr                                  /* => 32+4 = 36 clks exact */
#else
    ldi  r16,12
4:  dec  r16
    brne 4b
#endif
    jmp  .Luzos_line_tail                  /* 3 => clk 1789 */

/* 80-column high-resolution code-tile scanline entry (entered at clk 190). */
.Luzos_hires_line:
#if UOS_COPROC
    UZEOS_UART_DRAIN_16 .Lhbp0             /* 16 */
    UZEOS_UART_DRAIN_16 .Lhbp1             /* 16 => 32 clks */
#endif
    lds  r18,uzos_hires_bg                 /* 2: background RGB332 */
    lds  r19,uzos_hires_fg                 /* 2: foreground RGB332 */
    ldi  r17,15                            /* 1: 15 words per tile */
    ldi  r20,lo8(pm(uzos_hires_tiles))     /* 1: tile table base word lo */
    ldi  r21,hi8(pm(uzos_hires_tiles))     /* 1: tile table base word hi */
    mul  r25,r17                           /* 2: byte 0 * 15 -> r1:r0 */
    movw ZL,r0                             /* 1 */
    add  ZL,r20                            /* 1 */
    adc  ZH,r21                            /* 1 => setup = 12 (clk 202 / 234) */
#if UOS_COPROC
    /* Exact 66-clock delay (3 * 22 = 66 => clk 300, +3 clks right of ROW_BEGINCY=299) */
    ldi  r16,22
3:  dec  r16
    brne 3b
#else
    /* Exact 98-clock delay (3 * 32 + 2 = 98 => clk 300) */
    ldi  r16,32
3:  dec  r16
    brne 3b
    rjmp .+0
#endif
    ijmp                                   /* 2 => Pixel 0 at clk 299 (flush with GUI)! */
.section .text
#endif
