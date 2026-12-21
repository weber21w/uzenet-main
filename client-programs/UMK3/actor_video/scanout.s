/* GPL-3.0-or-later. Packed SPI framebuffer, nine cycles per pixel. */
#include "assets.h"
#if MK_NETWORK
#include "network_uart.inc"
#endif
.section .bss
.balign 256
.global walk_palette,walk_cache
walk_palette: .space 16
walk_cache: .space 256
#if MK_NETWORK
/* The 98-byte UART adapter fills part of this block's 256-byte alignment
 * padding, so the network ROM needs no extra SRAM for it. */
.global un_uart
un_uart: .space 98
#endif

.section .text
.global walk_video,walk_line,walk_end
walk_video:
    lds r16,walk_error
    tst r16
    breq .Lnormal_video
    jmp walk_error_video
.Lnormal_video:
    lds r16,walk_ready
    and r16,r16
    brne 1f
    ret
1:
    lds r16,walk_busy
    and r16,r16
    breq 2f
    .global walk_deadline_miss
walk_deadline_miss:
    lds r16,walk_busy
    sts mk_deadline_work,r16
    lds r16,walk_missed
    inc r16
    sts walk_missed,r16
    ret
2:
    WAIT r19,1256
    clr r2
    ldi r16,WALK_HEIGHT
    mov r8,r16
    ldi XL,lo8(walk_scanrows)
    ldi XH,hi8(walk_scanrows)
    ld r3,X+
    ld r7,X+
    ld r6,X+
    nop
walk_line:
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r16,3
    out _SFR_IO_ADDR(SPDR),r16
#if MK_NETWORK
    NET_RX_A
#else
    WAIT r19,15
#endif
    out _SFR_IO_ADDR(SPDR),r3
#if MK_NETWORK
    NET_RX_B
#else
    WAIT r19,15
#endif
    out _SFR_IO_ADDR(SPDR),r7
#if MK_NETWORK
    NET_RX_C
#else
    WAIT r19,16
#endif
    out _SFR_IO_ADDR(SPDR),r6
    ld r3,X+
    ld r7,X+
    ld r6,X+
    ldi r24,lo8(pm(walk_kernel_0))
    ldi r25,hi8(pm(walk_kernel_0))
#if MK_NETWORK
    NET_RX_ERROR
#else
    nop
    nop
    nop
    WAIT r19,5
#endif
    out _SFR_IO_ADDR(SPDR),r2
    call hsync_pulse
    in r10,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
#if MK_NETWORK
    NET_TX
#else
    WAIT r19,(44-(AUDIO_OUT_HSYNC_CYCLES-224))
#endif
    movw ZL,r24
    ijmp

/* Unrolled packed-pixel palette lookup overlaps the next SPI byte transfer.
 * Its first DAC write follows six cycles of nibble lookup. */
#include "kernels.inc"

walk_end:
    WAIT r19,3
    out VIDEO_PORT,r2
    sbi _SFR_IO_ADDR(PORTA),4
    dec r8
    breq walk_frame_end
    jmp walk_line
walk_frame_end:
    WAIT r19,72
    call hsync_pulse
walk_finish_flags:
    lds ZL,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    eor ZL,r20
    ori ZL,SYNC_FLAG_VSYNC
    sts sync_flags,ZL
    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    clr r1
    ret

/* void WalkBlitRow(u8 *dst, const u8 *src, u8 bytes).
 * Nibble zero is transparent; all other indices replace the destination. */
.global WalkBlitRow
WalkBlitRow:
    push r28
    push r29
    movw r28,r24
    movw r26,r22
1:  ld r18,X+
    ld r19,Y
    mov r21,r18
    andi r21,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r21
2:  andi r18,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r18
3:  st Y+,r19
    dec r20
    brne 1b
    pop r29
    pop r28
    ret

/* Read packed sprite bytes and blend during the next SPI transfer.
 * ABI: r24 bank, r23:r22 address, r21:r20 destination, r18 nonzero count.
 * The shortest (both nibbles transparent) path leaves 17 cycles between
 * starting a transfer and reading it. Interrupts may only lengthen this.
 * The final dummy read finishes before CS is released.
 */
.global WalkSpiBlit
WalkSpiBlit:
    call SpiRamSeqReadStart
    movw XL,r20
    WAIT r25,12
1:  in r22,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r25
    ld r19,X
    mov r23,r22
    andi r23,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r23
2:  andi r22,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r22
3:  st X+,r19
    nop
    nop
    dec r18
    brne 1b
    nop
    sbi _SFR_IO_ADDR(PORTA),4
    ret

/* WalkSpiBlit for a mirrored picture: the source row is read forwards and
 * written from the destination's far end backwards, each byte's two pixels
 * swapped. SWAP takes one of the two idle cycles, so the shortest path
 * between transfers stays 17 cycles. Same ABI as WalkSpiBlit.
 */
.global WalkSpiBlitMirror
WalkSpiBlitMirror:
    call SpiRamSeqReadStart
    movw XL,r20
    add XL,r18
    adc XH,r1
    WAIT r25,12
1:  in r22,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r25
    swap r22
    ld r19,-X
    mov r23,r22
    andi r23,0xf0
    breq 2f
    andi r19,0x0f
    or r19,r23
2:  andi r22,0x0f
    breq 3f
    andi r19,0xf0
    or r19,r22
3:  st X,r19
    nop
    dec r18
    brne 1b
    nop
    sbi _SFR_IO_ADDR(PORTA),4
    ret

/* SFA2 asset-independent loading raster using a dedicated 20-byte SRAM line. */
.global walk_error_video,walk_error_line,walk_error_frame_end
/* The UART pieces use r16..r20 and Z, so the network ROM keeps the two
 * loading colours in r22/r23 and the saved status in r21. */
#if MK_NETWORK
#define LOAD_BG r22
#define LOAD_INK r23
#else
#define LOAD_BG r18
#define LOAD_INK r20
#endif
walk_error_video:
    ldi LOAD_BG,0
    ldi LOAD_INK,255
    cpi r16,255
    breq .Lloading_colors
    nop
    rjmp .Lstatus_colors_ready
.Lloading_colors:
    ldi LOAD_BG,255
    ldi LOAD_INK,7
.Lstatus_colors_ready:
    WAIT r19,1331
    clr r2
    lds r16,render_lines_count
    mov r8,r16
    ldi XL,lo8(mk_load_bitmap)
    ldi XH,hi8(mk_load_bitmap)
walk_error_line:
    ldi r16,20
    mov r9,r16
    call hsync_pulse
#if MK_NETWORK
    NET_RX_A
    NET_RX_B
    mov r21,r16
    WAIT r19,4
#else
    WAIT r19,(51-(AUDIO_OUT_HSYNC_CYCLES-224))
#endif
    ld r10,X+
walk_error_byte:
    .rept 7
    mov r16,LOAD_BG
    sbrc r10,7
    mov r16,LOAD_INK
    out VIDEO_PORT,r16
    lsl r10
    rjmp .
    rjmp .
    .endr
    mov r16,LOAD_BG
    sbrc r10,7
    mov r16,LOAD_INK
    out VIDEO_PORT,r16
    ld r10,X+
    dec r9
    brne walk_error_byte
    sbiw XL,1
    WAIT r19,2
    out VIDEO_PORT,r2
#if MK_NETWORK
    mov r16,r21
    NET_RX_C
    NET_RX_ERROR
    NET_TX
#endif
    dec r8
    breq walk_error_frame_end
    WAIT r19,70-53*MK_NETWORK
    jmp walk_error_line
walk_error_frame_end:
    WAIT r19,74-53*MK_NETWORK
    call hsync_pulse
    jmp walk_finish_flags

#if MK_NETWORK
#include "network_uart.S"
#endif
