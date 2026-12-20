/* Direct sequential SPI BG pixels plus one resident composed FG row.
 * Experimental field timing fixture. Full-field FG cache and tile metadata
 * updates remain open; palette-band selectors update at their original rows. The source image and all four16-identity LUT pages stay
 * resident. SPI is released at field exit; foreground ownership is not scheduled.
 */
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
#include "src/apu_inline.h"
.section .noinit,"aw",@nobits
.global spy_packed_source,spy_packed_lut,palette,direct_lut
spy_packed_source: .skip 2048
spy_packed_lut:
direct_lut:
palette: .skip 1025
.section .bss
.global direct_workspace,spy_packed_rows,spy_direct_mask,spy_packed_palrow,spy_packed_audio
spy_packed_rows:
direct_workspace: .skip 278
.set spy_direct_mask,direct_workspace+128
spy_packed_palrow: .skip 256
spy_packed_audio: .skip 24
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_direct
InitializeVideoMode:
    sts render_lines_count,r1
    jmp InitSound
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Ldirect_field_vsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Ldirect_field_vsync_done:
    ret
spy_video_direct:
    /* Sequential READ start is85 clocks including RET; its CALL and three
     * arguments plus the existing counter setup preserve first-line phase. */
    WAIT r16,1181
    ldi r24,1
    ldi r22,0
    ldi r23,0x80
    call spy_sparse_prefetch_begin
    clr r20
    ldi r30,lo8(spy_packed_palrow+248)
    ldi r31,hi8(spy_packed_palrow+248)
    call spy_direct_palette_finish
    ldi r30,lo8(spy_packed_palrow+16)
    ldi r31,hi8(spy_packed_palrow+16)
    ldi r16,240
    mov r3,r16
    clr r2
.Ldirect_field_video_line:
    ldi r24,lo8(direct_workspace)
    ldi r25,hi8(direct_workspace)
    WAIT r16,16
    call spy_direct_hsync
    call spy_direct_prefix
    call spy_direct_palette_finish
    WAIT r16,10
    call spy_direct_draw_line
    dec r3
    breq .Ldirect_field_video_end
    WAIT r16,16
    rjmp .Ldirect_field_video_line
.Ldirect_field_video_end:
    sbi _SFR_IO_ADDR(PORTA),PA4
    WAIT r16,34
    rcall hsync_pulse
    clr r1
    lds r30,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori r30,SYNC_FLAG_VSYNC
    eor r30,r20
    sts sync_flags,r30
    ldi r30,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r30
    ret

/* r20 counts rows until the next palette band. Z traverses immutable bands
 * 1..14 and a copy of band0; the first16 page selectors are the live band.
 * At a boundary the preceding last cell copied entries0..7. Prefix uses only
 * entry0, then this43-clock helper finishes entries8..15 before more pixels.
 * X and all RGB/mask registers are preserved. Both paths include RET. */
.section .text.spy_direct_palette_finish,"ax",@progbits
.global spy_direct_palette_finish
spy_direct_palette_finish:
    tst r20
    brne .Ldirect_palette_finish_skip
    movw r22,r26
    ldi r26,lo8(spy_packed_palrow+8)
    ldi r27,hi8(spy_packed_palrow+8)
    .rept 8
    ld r24,Z+
    st X+,r24
    .endr
    movw r26,r22
    ldi r20,16
    ret
.Ldirect_palette_finish_skip:
    .rept 18
    rjmp .
    .endr
    ret
#include "data/sparse/direct-field-scanline.inc"
