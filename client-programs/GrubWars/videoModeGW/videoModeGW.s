/*
 * GrubWars 160x208 16-color 4bpp Hardware-Scrolling SPI-RAM video mode.
 *
 * Single scanline loop (saves ~4 KiB flash) with cycle-exact 3-band switching:
 *   Band 0 (Top HUD):     24 lines @ Bank 0 0x0000, stride 80  (fixed)
 *   Band 1 (Battlefield): 160 lines @ Bank 0 0x1000 + gw_cam_x_bytes, stride 160 (scrolls 320px!)
 *   Band 2 (Bottom HUD):  24 lines @ Bank 0 0x0800, stride 80  (fixed)
 *
 * Every scanline and every band transition is EXACTLY 1,820 CPU clocks.
 */
#include <avr/io.h>
#include <defines.h>

.global sub_video_mode_gw
.global uzos_video_prearm_enable
.global vram
.global coleco_pal_hi
.global coleco_pal_lo
.global gw_cam_x_bytes
.global gw_cam_y
.global gw_cam_addr_lo
.global gw_cam_addr_hi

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
gw_cam_x_bytes:
    .space 1
gw_cam_y:
    .space 1
gw_cam_addr_lo:
    .space 1
gw_cam_addr_hi:
    .space 1

.section .text

.macro COLECO_4BPP_BYTE_STREAM CUR,NEXT
    mov  YL,\CUR                /* clk 0      (1) */
    ld   r18,Y                  /* clk 1..2   (2) */
    mov  ZL,\CUR                /* clk 3      (1) */
    out  COLECO_PIXOUT,r18      /* clk 4      (1) -> LEFT pixel */
    ld   r18,Z                  /* clk 5..6   (2) */
    rjmp .+0                    /* clk 7..8   (2) */
    nop                         /* clk 9      (1) */
    in   \NEXT,COLECO_SPDR      /* clk 10     (1) */
    out  COLECO_SPDR,r26        /* clk 11     (1) */
    nop                         /* clk 12     (1) */
    out  COLECO_PIXOUT,r18      /* clk 13     (1) -> RIGHT pixel */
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
    out  COLECO_PIXOUT,r18      /* clk 13     (1) -> pixel 159 */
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

sub_video_mode_gw:
    ldi  r16,1
    sts  uos_spi_video_active,r16
    lds  r17,uos_spi_busy
    tst  r17
    breq .Lgw_bus_clean
    sbi  COLECO_CS_IO,COLECO_CS_BIT
    lds  r17,uos_spi_faults
    inc  r17
    sts  uos_spi_faults,r17
    sts  uos_spi_busy,r1
.Lgw_bus_clean:
    sts  uzos_video_prearm_enable,r16

    /* Band 0: Top HUD @ Bank 0 0x0000, stride 80, 24 lines */
    clr  r22
    clr  r23
    clr  r24
    ldi  r20,GW_HUD_STRIDE
    clr  r21
    ldi  r26,0xff
    ldi  r27,GW_TOP_H

    ldi  YH,hi8(coleco_pal_hi)
    ldi  r18,hi8(coleco_pal_lo)
    out  COLECO_PAL_Z_IO,r18

    COLECO_SYNC_FIRST_LINE

.Lgw_line:
    /* 183 clocks: 167 buffered mixer + 16 hsync_pulse wrapper */
    rcall hsync_pulse

    /* Exact 112-clock back porch + restore ZH */
    in   ZH,COLECO_PAL_Z_IO     /* 1 */
    ldi  r16,37                 /* 1 */
1:  dec  r16                    /* 37*3 - 1 = 110 => total 112 */
    brne 1b

    /* 80 bytes x 18 clocks = 1,440 clocks exact */
#include "../videoModeGW/color4bpp_scanline.inc"

    /* Hold pixel 159 + blank & CS high = 5 clocks */
    sbi  COLECO_CS_IO,COLECO_CS_BIT /* 2 */
    nop                             /* 1 */
    clr  r18                        /* 1 */
    out  COLECO_PIXOUT,r18          /* 1 */

    /* Exact 75 clocks from here to next rcall hsync_pulse on EVERY path! */
    add  r22,r20                    /* 1 */
    adc  r23,r1                     /* 1 */
    adc  r24,r1                     /* 1 => 3 */
    dec  r27                        /* 1 => 4 */
    breq .Lgw_next_band             /* 1 (not taken) / 2 (taken) */

    /* Normal scanline: 5 clocks so far; need 68 + rjmp(2) = 70 */
    ldi  r16,22                     /* 1 */
2:  dec  r16                        /* 65 => 66 */
    brne 2b
    rjmp .+0                        /* 2 => 5+68 = 73 */
    rjmp .Lgw_line                  /* 2 => 75 clocks exact! */

.Lgw_next_band:
    /* 6 clocks so far */
    inc  r21                        /* 1 => 7 */
    cpi  r21,1                      /* 1 => 8 */
    breq .Lgw_enter_field           /* 1 (not taken) / 2 (taken) */
    cpi  r21,2                      /* 1 => 10 */
    breq .Lgw_enter_bot             /* 1 (not taken) / 2 (taken) */

    /* Band 2 finished (r21 == 3): 11 clocks so far; need 62 + rjmp(2) = 64 */
    ldi  r16,20                     /* 1 */
3:  dec  r16                        /* 59 => 60 */
    brne 3b
    rjmp .+0                        /* 2 => 11+62 = 73 */
    rjmp .Lgw_frame_done            /* 2 => 75 clocks exact! */

.Lgw_enter_field:
    /* 10 clocks so far; need 63 + rjmp(2) = 65 */
    lds  r22,gw_cam_addr_lo         /* 2 => 12 */
    lds  r23,gw_cam_addr_hi         /* 2 => 14 (0x1000 + cam_y*216 + cam_x/2) */
    clr  r24                        /* 1 => 15 */
    ldi  r20,GW_WORLD_STRIDE        /* 1 => 16 */
    ldi  r27,GW_FIELD_H             /* 1 => 17 */
    ldi  r16,18                     /* 1 */
4:  dec  r16                        /* 53 => 54 */
    brne 4b
    rjmp .+0                        /* 2 => 17+56 = 73 */
    rjmp .Lgw_line                  /* 2 => 75 clocks exact! */

.Lgw_enter_bot:
    /* 12 clocks so far; need 61 + rjmp(2) = 63 */
    clr  r22                        /* 1 => 13 */
    ldi  r23,0x08                   /* 1 => 14 (0x000800 Bottom HUD) */
    clr  r24                        /* 1 => 15 */
    ldi  r20,GW_HUD_STRIDE          /* 1 => 16 */
    ldi  r27,GW_BOT_H               /* 1 => 17 */
    ldi  r16,18                     /* 1 */
5:  dec  r16                        /* 53 => 54 */
    brne 5b
    rjmp .+0                        /* 2 => 17+56 = 73 */
    rjmp .Lgw_line                  /* 2 => 75 clocks exact! */

.Lgw_frame_done:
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
