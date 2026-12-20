/* Immutable SPI pixel rows, independent of the full resident source RAM.
 * Each row: ten palette-page selectors, eighty encoded pixel-pair bytes.
 * Continuous READ is private to this ISR; foreground transactions finish
 * before entry. All foreground CPU registers are saved by the Uzebox kernel.
 * Pixel and receiver instructions are emitted/checked by the build tool.
 */
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
.section .noinit,"aw",@nobits
.global spy_source_ram,ram_tiles,spy_owned_lut,palette
spy_source_ram:
ram_tiles: .skip 2048
spy_owned_lut:
palette: .skip 1025
.section .bss
.global spy_owned_line,spy_owned_palrow,spy_owned_front,spy_owned_enabled
spy_owned_line: .skip 80
spy_owned_palrow: .skip 10
spy_owned_front: .skip 2
spy_owned_enabled: .skip 1
.global spy_owned_first
spy_owned_first: .skip 17
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_owned
InitializeVideoMode:
    sts render_lines_count,r1
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Lowned_vsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Lowned_vsync_done:
    jmp spy_owned_prime
.global spy_owned_prime
spy_owned_prime:
    ldi r26,lo8(spy_owned_first)
    ldi r27,hi8(spy_owned_first)
    ldi r30,lo8(spy_owned_palrow)
    ldi r31,hi8(spy_owned_palrow)
    .rept 10
    ld r18,X+
    st Z+,r18
    .endr
    ldi r30,lo8(spy_owned_line)
    ldi r31,hi8(spy_owned_line)
    .rept 7
    ld r18,X+
    st Z+,r18
    .endr
    ret
spy_video_owned:
    clr r2
    sbi _SFR_IO_ADDR(PORTA),PA4
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r16,3
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    ldi r16,1
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    lds r18,spy_owned_front
    lds r19,spy_owned_front+1
    subi r18,lo8(-17)
    sbci r19,hi8(-17)
    mov r16,r19
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    mov r16,r18
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    out _SFR_IO_ADDR(SPDR),r2
    WAIT r16,17
    ldi r16,224
    mov r10,r16
    /* The kernel has already emitted this line's sync pulse. Start our
     * first pulse on the following physical line, at TCNT1 phase104. */
    WAIT r16,1258
.Lowned_line:
    rcall hsync_pulse
    WAIT r16,2
    ldi r26,lo8(spy_owned_line+7)
    ldi r27,hi8(spy_owned_line+7)
    .rept 25
    out _SFR_IO_ADDR(SPDR),r2
    in r18,_SFR_IO_ADDR(SPDR)
    st X+,r18
    WAIT r16,12
    .endr
    call spy_owned_draw_line
    ldi r26,lo8(spy_owned_palrow)
    ldi r27,hi8(spy_owned_palrow)
    .rept 10
    out _SFR_IO_ADDR(SPDR),r2
    in r18,_SFR_IO_ADDR(SPDR)
    st X+,r18
    WAIT r16,12
    .endr
    ldi r26,lo8(spy_owned_line)
    ldi r27,hi8(spy_owned_line)
    .rept 7
    out _SFR_IO_ADDR(SPDR),r2
    in r18,_SFR_IO_ADDR(SPDR)
    st X+,r18
    WAIT r16,12
    .endr
    dec r10
    breq .Lowned_end
    WAIT r16,35
    rjmp .Lowned_line
.Lowned_end:
    sbi _SFR_IO_ADDR(PORTA),PA4
    WAIT r16,36
    rcall hsync_pulse
.global spy_owned_field_finished
spy_owned_field_finished:
    clr r1
    lds r30,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori r30,SYNC_FLAG_VSYNC
    eor r30,r20
    sts sync_flags,r30
    ldi r30,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r30
    ret
#include "data/owned/scanline.inc"
