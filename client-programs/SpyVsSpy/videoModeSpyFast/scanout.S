/* SPI background / native 4bpp RAM tile raster, AVR assembly.
 * Frame/sync structure derives from videoModeSpy256 (GPL-3.0-or-later),
 * itself based on Uzebox Mode13. Game integration and hardware checks pending.
 * SPI background is 65 bytes per scanline: two nibble-coded pixel pairs per
 * byte, 64 picture bytes plus one guard-prefetch padding byte. All executable
 * code stays resident. No flash loading or source-opcode dispatch is used.
 */
#include "src/stream_config.h"
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
.global TIMER1_OVF_vect,ram_tiles,palette,spy_stream_bg_palettes
.section .noinit,"aw",@nobits
ram_tiles: .skip 56*32
spy_stream_bg_palettes: .skip 1024
palette: .skip 256

.section .text
.section .bss
/* LDD palette+1 for encoded pair $FF reads this closing Euler vertex.
 * Keep it immediately after the foreground LUT at $0C00..$0CFF. */
.global spy_stream_fg_wrap
spy_stream_fg_wrap: .skip 1
/* 6-bit cell symbols: 0..54=RAM tile8..62, 55=guard63,
 * 56..59=background palettes0..3. Four cells occupy three bytes.
 * Two 33-byte decoded rows include a RAM guard at column32. */
.global spy_stream_cells,spy_stream_rows,spy_stream_enabled
spy_stream_cells: .skip SPY_STREAM_CELL_BYTES
spy_stream_rows: .skip 66
spy_stream_enabled: .skip 1
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_stream
InitializeVideoMode:
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Lvsync_displayed
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
    ret
.Lvsync_displayed:
    lds r24,spy_stream_enabled
    tst r24
    breq .Lvsync_done
    /* Prime the first four cells of row1; the other 239 scanlines each
     * decode four cells of the following tile row, including next row0. */
    ldi r26,lo8(spy_stream_cells+48)
    ldi r27,hi8(spy_stream_cells+48)
    ldi r30,lo8(spy_stream_rows+33)
    ldi r31,hi8(spy_stream_rows+33)
    rcall .Ldecode_four
.Lvsync_done:
    ret

.global spy_stream_prime
spy_stream_prime:
    push r16
    ldi r26,lo8(spy_stream_cells+24)
    ldi r27,hi8(spy_stream_cells+24)
    ldi r30,lo8(spy_stream_rows)
    ldi r31,hi8(spy_stream_rows)
    ldi r16,8
.Lprime_group:
    rcall .Ldecode_four
    dec r16
    brne .Lprime_group
    /* The first active field can precede the first kernel Vsync callback. */
    ldi r30,lo8(spy_stream_rows+33)
    ldi r31,hi8(spy_stream_rows+33)
    rcall .Ldecode_four
    ldi r24,63
    sts spy_stream_rows+32,r24
    sts spy_stream_rows+65,r24
    pop r16
    ret

/* Constant-cycle four-cell decoder. X=packed source, Z=decoded destination.
 * Preserves r2-r17/Y; clobbers r18..r25/X/Z, r1 is untouched. */
.macro HEADER
    cpi r24,56
    brlo .Lram_header\@
    subi r24,lo8(-80)
    rjmp .Lheader_ready\@
.Lram_header\@:
    subi r24,lo8(-8)
    nop
.Lheader_ready\@:
    st Z+,r24
.endm
.Ldecode_four:
    ld r18,X+
    ld r19,X+
    ld r20,X+
    mov r24,r18
    andi r24,63
    HEADER
    mov r24,r19
    lsl r24
    lsl r24
    mov r25,r18
    swap r25
    lsr r25
    lsr r25
    andi r25,3
    or r24,r25
    andi r24,63
    HEADER
    mov r24,r19
    swap r24
    andi r24,15
    mov r25,r20
    swap r25
    nop
    nop
    andi r25,48
    or r24,r25
    HEADER
    mov r24,r20
    lsr r24
    lsr r24
    HEADER
    ret

spy_video_stream:
    WAIT r16,51
    ldi r16,224
    mov r10,r16
    clr r11                   /* tile row */
    clr r22                   /* scanline within tile */
    clr r2
    ldi r16,lo8(spy_stream_cells+51)
    mov r6,r16
    ldi r16,hi8(spy_stream_cells+51)
    mov r7,r16
    ldi r16,lo8(spy_stream_rows+37)
    mov r8,r16
    ldi r16,hi8(spy_stream_rows+37)
    mov r9,r16
    ldi r16,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r16
    ldi r16,(1<<TOIE1)
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ldi r16,(1<<CS10)
    sts _SFR_MEM_ADDR(TCCR1B),r16
.Lnext_line:
    rcall hsync_pulse
    /* Per-line front porch. First line opens one continuous SPI read.
     * Each line consumes 64 picture bytes and one padding byte, allowing
     * guard prefetch without losing the following line's first byte. */
    ldi r16,224
    cp r10,r16
    brne .Lline_decode
    sbi _SFR_IO_ADDR(PORTA),PA4
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r16,3
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    ldi r16,hh8(SPY_STREAM_BASE+8*SPY_STREAM_STRIDE)
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    ldi r16,hi8(SPY_STREAM_BASE+8*SPY_STREAM_STRIDE)
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    ldi r16,lo8(SPY_STREAM_BASE+8*SPY_STREAM_STRIDE)
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r16,15
    out _SFR_IO_ADDR(SPDR),r2
    WAIT r16,18
    rjmp .Lline_prepared
.Lline_decode:
    /* At the beginning of a tile row, select the other decoded row buffer. */
    tst r22
    brne .Ldecode_continue
    ldi r16,lo8(spy_stream_rows)
    mov r8,r16
    ldi r16,hi8(spy_stream_rows)
    mov r9,r16
    sbrs r11,0
    rjmp .Ldecode_even
    WAIT r16,2
    rjmp .Ldecode_dest_ready
.Ldecode_even:
    ldi r16,33
    add r8,r16
    adc r9,r2
.Ldecode_dest_ready:
    ldi r16,27
    cp r11,r16
    breq .Ldecode_wrap
    WAIT r16,4
    rjmp .Ldecode_no_wrap
.Ldecode_wrap:
    ldi r16,lo8(spy_stream_cells+24)
    mov r6,r16
    ldi r16,hi8(spy_stream_cells+24)
    mov r7,r16
    nop
.Ldecode_no_wrap:
    rjmp .Ldecode_go
.Ldecode_continue:
    WAIT r16,20
.Ldecode_go:
    movw r26,r6
    movw r30,r8
    rcall .Ldecode_four
    movw r6,r26
    movw r8,r30
.Lline_prepared:
    ldi r26,lo8(spy_stream_rows)
    ldi r27,hi8(spy_stream_rows)
    sbrs r11,0
    rjmp .Lcurrent_even
    adiw r26,33
    rjmp .Lcurrent_ready
.Lcurrent_even:
    WAIT r16,3
.Lcurrent_ready:
    call .Lrender_line
    dec r10
    breq .Lframe_end
    inc r22
    lpm
    cpi r22,8
    breq .Lnext_row
    WAIT r19,6
    rjmp .Lnext_line
.Lnext_row:
    clr r22
    inc r11
    nop
    WAIT r19,2
    rjmp .Lnext_line

.Lframe_end:
    sbi _SFR_IO_ADDR(PORTA),PA4
    WAIT r16,5
    ldi r16,hi8(101-TIMER1_DISPLACE)
    sts _SFR_MEM_ADDR(TCNT1H),r16
    ldi r16,lo8(101-TIMER1_DISPLACE)
    sts _SFR_MEM_ADDR(TCNT1L),r16
    rcall hsync_pulse
    clr r1
    lds r30,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori r30,SYNC_FLAG_VSYNC
    eor r30,r20
    sts sync_flags,r30
    ldi r30,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r30
    ldi r16,(1<<WGM12)|(1<<CS10)
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,(1<<OCIE1A)
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ret

/* Background palette pages $08..$0B repeat a closed four-color Euler
 * walk every 16 bytes. A raw packed byte and its SWAP therefore index its
 * two adjacent color pairs without masking. LDD Y+1 preserves Y even at
 * $xxFF; the following page begins with the common universal color.
 * Foreground palette $0C uses all 256 ordered pairs of sixteen colors.
 * Pixel widths remain 6,6,5,6,6,6,5,6 clocks for both paths.
 */
.Lrender_line:
    push r28
    push r29
    ldi r16,lo8(0xffff-32*46+22-45)
    ldi r17,hi8(0xffff-32*46+22-45)
    sts _SFR_MEM_ADDR(TCNT1H),r17
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    mov r23,r22
    lsl r23
    lsl r23
    ldi r16,32
    mov r15,r16
    ld r18,X+
    bst r18,7
    mul r18,r15
    movw r30,r0
    add r30,r23
    brts .Lfirst_background
    ldi r29,hi8(palette)
    ld r28,Z+
    ld r16,Y
    out _SFR_IO_ADDR(SPDR),r2
    WAIT r16,2
    rjmp .Lram_pixel0
.Lfirst_background:
    mov r29,r18
    andi r29,15
    in r28,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    ld r16,Y
    nop
    rjmp .Lbg_pixel0

.Lram_out7:
    out VIDEO,r17
    ld r28,Z+
    ld r16,Y
    out _SFR_IO_ADDR(SPDR),r2
.Lram_pixel0:
    out VIDEO,r16
    ld r18,X+
    bst r18,7
    ldd r16,Y+1
    out VIDEO,r16
    ld r28,Z+
    ld r16,Y
    nop
    out VIDEO,r16
    mul r18,r15
    ldd r16,Y+1
    out VIDEO,r16
    ld r28,Z+
    ld r16,Y
    out _SFR_IO_ADDR(SPDR),r2
    out VIDEO,r16
    ldd r16,Y+1
    ld r28,Z
    andi r18,15
    out VIDEO,r16
    ld r16,Y
    ldd r17,Y+1
    movw r30,r0
    out VIDEO,r16
    add r30,r23
    brts .Lnext_background
    rjmp .Lram_out7

.Lnext_background:
    mov r29,r18
    out VIDEO,r17
    in r28,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    ld r16,Y
    nop
.Lbg_pixel0:
    out VIDEO,r16
    ld r18,X+
    bst r18,7
    ldd r16,Y+1
    out VIDEO,r16
    swap r28
    ld r16,Y
    mul r18,r15
    out VIDEO,r16
    ldd r16,Y+1
    in r20,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    out VIDEO,r16
    mov r28,r20
    ld r16,Y
    movw r30,r0
    add r30,r23
    out VIDEO,r16
    ldd r16,Y+1
    swap r28
    andi r18,15
    nop
    out VIDEO,r16
    ld r16,Y
    ldd r17,Y+1
    ldi r29,hi8(palette)
    out VIDEO,r16
    nop
    brts .Lnext_background
    rjmp .Lram_out7

TIMER1_OVF_vect:
    /* Normalize the 0..2-cycle interrupted-instruction completion jitter.
     * An LD and an LPM at the same deadline otherwise end the line at
     * different cycles. Each branch to the following instruction pays one
     * extra cycle only when the timer snapshot shows an earlier entry.
     */
    lds r19,_SFR_MEM_ADDR(TCNT1L)
    cpi r19,9
    brlo .Loverflow_phase1
.Loverflow_phase1:
    cpi r19,10
    brlo .Loverflow_phase2
.Loverflow_phase2:
    out VIDEO,r2
    pop r0
    pop r0
    pop r29
    pop r28
    ret
