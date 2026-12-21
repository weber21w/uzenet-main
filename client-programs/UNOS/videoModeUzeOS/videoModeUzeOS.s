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
#endif
#endif
.align 1
vram:
    .space 1
uzos_video_prearm_enable:
    .space 1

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

/* One-time lock to a Timer1 line. No timer polling occurs inside active video. */
.macro UZEOS_SYNC_FIRST_LINE
    ldi  r16,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),r16
1:
    lds  r16,_SFR_MEM_ADDR(TIFR1)
    sbrs r16,OCF1A
    rjmp 1b
    ldi  r16,(1<<OCF1A)
    sts  _SFR_MEM_ADDR(TIFR1),r16

    ldi  r16,31
2:
    dec  r16
    brne 2b
    nop
.endm

sub_video_mode_uzos:
    /* Active scanout now owns physical SPI until the 160-line raster ends.
     * A busy bus here is a kernel bug/failsafe condition: force SPI-RAM CS
     * high, record it, and continue rather than corrupting HSync timing. */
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
#else
    .rept UZEOS_PREPIXEL_PAD
    nop
    .endr
#endif

#if UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Restore ZH palette page (1 clk) and center 1440-clk raster at clk 299. */
    in   ZH,UZEOS_PAL_Z_IO
    .rept 23
    nop
    .endr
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

    /* Balanced 6-clock Enterprise-128 style 4+4 taskbar palette split. */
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
    tst  r27

    /* Exact falling-edge -> falling-edge scanline audit (5-clk 288px):
     *   167 update_sound + 16 hsync wrapper + 88 UART porch + 1 in ZH
     *  + 23 center pad + 1440 (288*5) raster + 5 CS/black + 3 addr
     *  +  1 dec + 6 balanced palette split + 1 tst + 61 tail + 8 loop/sync
     *  = 1820 clocks. */
    .rept 61
    nop
    .endr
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
