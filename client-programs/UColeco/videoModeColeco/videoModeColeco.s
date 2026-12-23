/*
 * UColeco 160x208 16-color 4bpp SPI-RAM video mode with UNOS buffered HSync audio.
 *
 * Framebuffer at SPI RAM Bank 0 (0x000000): 80 bytes/line x 208 lines = 16,640 B.
 * Each byte packs two 4-bit TMS9918A color indices:
 *   - High nibble (bits 7..4) = left pixel  (looked up via YH = hi8(coleco_pal_hi))
 *   - Low  nibble (bits 3..0) = right pixel (looked up via ZH = hi8(coleco_pal_lo))
 *
 * Timing: 18 clocks/byte = 9 exact clocks/pixel, 80 bytes = 1,440 active clocks.
 * SPI gap: 17 clks out->in, 18 clks out->out (ATmega644 F_CPU/2 hardware safe).
 * Total scanline period: EXACT 1,820 clocks/line.
 */
#include <avr/io.h>
#include <defines.h>

.global sub_video_mode_coleco
.global uzos_video_prearm_enable
.global vram
.global coleco_pal_hi
.global coleco_pal_lo

.extern uos_spi_video_request
.extern uos_spi_video_active
.extern uos_spi_busy
.extern uos_spi_faults

.equ COLECO_PIXOUT,   _SFR_IO_ADDR(DATA_PORT)
.equ COLECO_SPDR,     _SFR_IO_ADDR(SPDR)
.equ COLECO_CS_IO,    _SFR_IO_ADDR(PORTA)
.equ COLECO_CS_BIT,   PA4
.equ COLECO_PAL_Z_IO, _SFR_IO_ADDR(GPIOR0)

.section .bss
.balign 256
coleco_pal_hi:
    .space 256
.balign 256
coleco_pal_lo:
    .space 256
.align 1
vram:
    .space 1
uzos_video_prearm_enable:
    .space 1

.section .text

/* Two 4bpp pixels in exactly 18 clocks (9, 9) using dual 256B LUT pages.
 * Launch at byte clk 11 -> next read at byte clk 10 (+18-11+10 = 17 clks!). */
.macro COLECO_4BPP_BYTE_STREAM CUR,NEXT
    mov  YL,\CUR                /* clk 0      (1) */
    ld   r18,Y                  /* clk 1..2   (2) */
    mov  ZL,\CUR                /* clk 3      (1) */
    out  COLECO_PIXOUT,r18      /* clk 4      (1) -> LEFT pixel */
    ld   r18,Z                  /* clk 5..6   (2) */
    rjmp .+0                    /* clk 7..8   (2) */
    nop                         /* clk 9      (1) */
    in   \NEXT,COLECO_SPDR      /* clk 10     (1) -> 17 clks after prev out */
    out  COLECO_SPDR,r26        /* clk 11     (1) -> 18 clks after prev out */
    nop                         /* clk 12     (1) */
    out  COLECO_PIXOUT,r18      /* clk 13     (1) -> RIGHT pixel (+9 clks) */
    rjmp .+0                    /* clk 14..15 (2) */
    rjmp .+0                    /* clk 16..17 (2) */
.endm

.macro COLECO_4BPP_BYTE_LAST CUR
    mov  YL,\CUR                /* clk 0      (1) */
    ld   r18,Y                  /* clk 1..2   (2) */
    mov  ZL,\CUR                /* clk 3      (1) */
    out  COLECO_PIXOUT,r18      /* clk 4      (1) -> pixel 158 */
    ld   r18,Z                  /* clk 5..6   (2) */
    rjmp .+0                    /* clk 7..8   (2) */
    nop                         /* clk 9      (1) */
    nop                         /* clk 10     (1) */
    nop                         /* clk 11     (1) */
    nop                         /* clk 12     (1) */
    out  COLECO_PIXOUT,r18      /* clk 13     (1) -> pixel 159 (+9 clks) */
    rjmp .+0                    /* clk 14..15 (2) */
    rjmp .+0                    /* clk 16..17 (2) */
.endm

.macro COLECO_SYNC_FIRST_LINE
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

sub_video_mode_coleco:
    ldi  r16,1
    sts  uos_spi_video_active,r16
    lds  r17,uos_spi_busy
    tst  r17
    breq .Lcoleco_bus_clean
    sbi  COLECO_CS_IO,COLECO_CS_BIT
    lds  r17,uos_spi_faults
    inc  r17
    sts  uos_spi_faults,r17
    sts  uos_spi_busy,r1
.Lcoleco_bus_clean:
    sts  uzos_video_prearm_enable,r16

    clr  r22
    clr  r23
    clr  r24
    ldi  r26,0xff
    ldi  r27,COLECO_FB_H

    ldi  YH,hi8(coleco_pal_hi)
    ldi  r18,hi8(coleco_pal_lo)
    out  COLECO_PAL_Z_IO,r18

    COLECO_SYNC_FIRST_LINE

.Lcoleco_line:
    /* 183 clocks: 167 buffered mixer + 16 hsync_pulse wrapper */
    rcall hsync_pulse

    /* Exact 112-clock back porch + restore ZH (matches clk 295 -> pixel 0 @ clk 299) */
    in   ZH,COLECO_PAL_Z_IO     /* 1 */
    ldi  r16,37                 /* 1 */
1:  dec  r16                    /* 37*3 - 1 = 110 => total 112 */
    brne 1b

    /* 80 bytes x 18 clocks = 1,440 clocks exact (160 pixels @ 9 clks/px) */
#include "../videoModeColeco/color4bpp_scanline.inc"

    /* Hold pixel 159 for 4 more clocks (5 + 4 = 9 clks exact), then blank & CS high */
    sbi  COLECO_CS_IO,COLECO_CS_BIT /* 2 */
    nop                             /* 1 */
    clr  r18                        /* 1 */
    out  COLECO_PIXOUT,r18          /* 1 => 5 clks */

    /* Advance 24-bit SPI-RAM address by 80 bytes */
    subi r22,lo8(-(COLECO_FB_STRIDE)) /* 1 */
    sbci r23,hi8(-(COLECO_FB_STRIDE)) /* 1 */
    sbci r24,hh8(-(COLECO_FB_STRIDE)) /* 1 => 3 clks */

    dec  r27                        /* 1 */

    /* Pad 67 clocks + tst r27 (1) = 68 clocks to reach clk 1812 */
    ldi  r16,22                     /* 1 */
2:  dec  r16                        /* 22*3 - 1 = 65 => 66 */
    brne 2b
    nop                             /* 1 => 67 */
    tst  r27                        /* 1 => 68 (clk 1812) */

    /* Exact audit:
     *   183 hsync + 112 porch/ZH + 1440 (80*18) raster + 5 CS/blk + 3 addr
     * + 1 dec + 67 pad + 1 tst + 8 loop (breq+rjmp+rcall+cbi) = 1820 clocks! */
    breq .Lcoleco_frame_done
    rjmp .Lcoleco_line

.Lcoleco_frame_done:
    nop
    rcall hsync_pulse

    sts  uzos_video_prearm_enable,r1
    sts  uos_spi_video_active,r1
    sts  uos_spi_video_request,r1
    sbi  COLECO_CS_IO,COLECO_CS_BIT
    clr  r18
    out  COLECO_PIXOUT,r18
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
