/* Packed SPI stage framebuffer, 128x112 logical pixels / 224 physical lines.
 * Adapted from SFA2's SPI scanout. GPL-3.0-or-later.
 * Sprite composition is independent of video scanout and internal RAM tiles.
 */
#include <avr/io.h>
#include "net/network_uart.inc"
.section .bss
.balign 256
.global jungle_palette
jungle_palette: .space 16

.section .text
.global JungleVideo,jungle_line,jungle_pixels,jungle_line_end,jungle_video_end
JungleVideo:
    lds r16,video_ready
    tst r16
    brne 1f
    rjmp NetworkUartVideoIdle
1:  lds r16,video_busy
    tst r16
    breq 2f
    lds r16,video_misses
    inc r16
    sts video_misses,r16
    ret
2:  lds r3,video_bank
    lds r7,video_high
    lds r6,video_xbyte
    lds r4,video_row_limit
    lds r5,video_row_base
    lds r8,render_lines_count     /* 224, fewer in Base 1; same cycles as ldi+mov */
    clr r9
    clr r2
    WAIT r19,1253
    ldi r16,3
jungle_line:
    cbi _SFR_IO_ADDR(PORTA),4
    out _SFR_IO_ADDR(SPDR),r16
    NET_RX_A
    nop
    nop
    out _SFR_IO_ADDR(SPDR),r3
    NET_RX_B
    nop
    nop
    out _SFR_IO_ADDR(SPDR),r7
    NET_RX_C
    nop
    out _SFR_IO_ADDR(SPDR),r6
    NET_RX_ERROR
    WAIT r19,5
    out _SFR_IO_ADDR(SPDR),r2
    rcall hsync_pulse
    in r10,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    NET_TX
    WAIT r19,60
    ldi ZH,hi8(jungle_palette)
jungle_pixels:
    /* Generated unrolled pixels: stable 11 cycles per pixel, 22 per byte. */
#include "pixels.inc"
jungle_line_end:
    WAIT r19,5
    out VIDEO_PORT,r2
    sbi _SFR_IO_ADDR(PORTA),4
    ldi r16,1
    eor r9,r16
    sbrs r9,0
    inc r7
    cp r7,r4
    brne 3f
    mov r7,r5
3:  dec r8
    breq jungle_video_end
    ldi r16,3
    WAIT r19,2
    rjmp jungle_line
jungle_video_end:
    WAIT r19,78
    call hsync_pulse
.global JungleFinish
JungleFinish:
    lds ZL,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    eor ZL,r20
    ori ZL,SYNC_FLAG_VSYNC
    sts sync_flags,ZL
    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    clr r1
    ret

#include "net/network_uart.S"

/* Blend cached 4bpp sprite row into scratch. Index zero is transparent.
 * r25:r24=destination; r23:r22=source; r20=byte count. */
.global JungleBlit
JungleBlit:
    movw XL,r24
    movw ZL,r22
1:  lpm r18,Z+
    mov r21,r18
    andi r21,0x0f
    breq 2f
    cpi r18,0x10
    brlo 3f
    /* Both pixels are opaque: no destination read or nibble masks. */
    st X+,r18
5:  dec r20
    breq 9f
    /* Two bytes per loop reduce the common fully opaque row overhead. */
    lpm r18,Z+
    mov r21,r18
    andi r21,0x0f
    breq 6f
    cpi r18,0x10
    brlo 7f
    st X+,r18
8:  dec r20
    brne 1b
9:  ret
2:  tst r18
    breq 4f
    ld r19,X
    andi r19,0x0f
    or r18,r19
    st X+,r18
    rjmp 5b
3:  ld r19,X
    andi r19,0xf0
    or r18,r19
    st X+,r18
    rjmp 5b
4:  adiw XL,1 /* Both pixels transparent: preserve the scratch byte. */
    rjmp 5b
6:  tst r18
    breq 10f
    ld r19,X
    andi r19,0x0f
    or r18,r19
    st X+,r18
    rjmp 8b
7:  ld r19,X
    andi r19,0xf0
    or r18,r19
    st X+,r18
    rjmp 8b
10: adiw XL,1
    rjmp 8b
