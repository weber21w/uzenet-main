/* 128x72 doubled SPI playfield followed by a 28x3 ROM-tile HUD.
 * Adapted from SFA2's SPI scanout. GPL-3.0-or-later.
 * Sprite composition is independent of video scanout and internal RAM tiles.
 */
#include <avr/io.h>
.section .data
/* Cache + HUD page occupy the zeroed palette-alignment gap. Neither needs
 * an initialized flash copy; build.py checks that both fit completely. */
.global wolf_hud0,wolf_hud1,wolf_hud_front
.set wolf_hud0,wolf_palette-85
wolf_hud_front: .byte 0
.global wolf_graphics_started,wolf_menu_keys
.set wolf_graphics_started,wolf_hud0+84
.set wolf_menu_keys,wolf_hud1+84
.section .bss
.balign 256
.global wolf_palette
wolf_palette: .space 256
.section .bss.wolf_hud1,"aw",@nobits
wolf_hud1: .space 85

.section .text
.global WolfVideo,wolf_line,wolf_pixels,wolf_line_end,wolf_video_end
WolfVideo:
    lds r16,video_ready
    tst r16
    brne 1f
    ret
1:  lds r16,video_busy
    tst r16
    breq 2f
    lds r16,video_misses
    inc r16
    sts video_misses,r16
    ret
2:  lds r3,video_bank
    lds r7,video_high
    lds r11,video_xbyte
    lds r4,video_row_limit
    lds r5,video_row_base
    /* A nonzero row base selects bitmap + HUD, including defeat portraits. */
    lds r13,video_row_base
    tst r13
    breq .Ltitle_count
    mov r6,r11
    ldi r16,144
    rjmp .Lcount_ready
.Ltitle_count:
    clr r6
    ldi r16,167
    nop
.Lcount_ready:
    mov r8,r16
    clr r9
    clr r2
    /* Pause the entered endpoint before scanout, without truncating the
     * preceding 33 ms custom-mode entry pulse. Both paths cost 8 clocks. */
    lds r16,wolf_net_flow_pause
    tst r16
    breq .Lflow_skip
    cbi _SFR_IO_ADDR(DDRA),7
    rjmp .Lflow_done
.Lflow_skip:
    nop
    nop
    nop
.Lflow_done:
    WAIT r19,1238
    ldi r16,3
wolf_line:
    cbi _SFR_IO_ADDR(PORTA),4
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r3
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r7
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r6
    WAIT r19,17
    out _SFR_IO_ADDR(SPDR),r2
    rcall hsync_pulse
    in r10,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    /* Enable the vertical/horizontal column masks for this source row.
     * Both CPSE paths take two clocks. All rows have identical timing. */
    mov r18,r7
    lsr r18
    clr r12
    .irp p,0,1
    mov r19,r18
    lds r20,wolf_cursor_y+\p
    sub r19,r20
    ldi r21,(32 << (\p * 2))
    cpse r19,r1
    ldi r21,0
    subi r19,253
    cpi r19,7
    sbc r20,r20
    andi r20,(16 << (\p * 2))
    or r21,r20
    or r12,r21
    .endr
    ldi XL,lo8(wolf_overlay)
    ldi XH,hi8(wolf_overlay)
    WAIT r19,37
    ldi ZH,hi8(wolf_palette)
wolf_pixels:
    /* Generated unrolled pixels: stable 11 cycles per pixel, 22 per byte. */
#include "pixels.inc"
    nop
    nop
    nop
    nop
wolf_line_end:
    WAIT r19,5
    out VIDEO_PORT,r2
    sbi _SFR_IO_ADDR(PORTA),4
    ldi r16,1
    eor r9,r16
    ldi r16,2
    sbrs r9,0
    add r7,r16
    cp r7,r4
    brne 3f
    mov r7,r5
3:  dec r8
    breq wolf_video_end
    /* Scroll only the 144 source playfield rows. HUD and borders stay fixed.
     * All three paths cost ten clocks, including the leading clear. */
    clr r6
    ldi r16,16
    cp r7,r16
    brlo .Lstatic_top
    ldi r16,160
    cp r7,r16
    brsh .Lstatic_bottom
    mov r6,r11
    rjmp .Lscroll_done
.Lstatic_top:
    nop
    nop
    nop
    rjmp .Lscroll_done
.Lstatic_bottom:
    nop
    nop
.Lscroll_done:
    ldi r16,3
    WAIT r19,2
    rjmp wolf_line
wolf_video_end:
    tst r13
    breq .Ltitle_finish
    /* The HUD's first HSYNC has the same phase as another bitmap line. */
    WAIT r19,78
    jmp wolf_hud_begin
.Ltitle_finish:
    WAIT r19,85
    call hsync_pulse
    rjmp WolfFinish
#include "hud_scanout.s"
.global WolfFinish
WolfFinish:
    lds ZL,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    eor ZL,r20
    ori ZL,SYNC_FLAG_VSYNC
    sts sync_flags,ZL
    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    clr r1
    ret

