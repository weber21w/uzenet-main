#include "../audio/speech_buffer.h"
/* Mode-13-style direct pair lookup. Each RAM tile owns four bytes in each
 * of eight 256-byte row pages (32 bytes total); descriptors share the gaps.
 * Gauntlet has 40 physical cache tiles: 26 world overlays and 14 HUD glyphs. */
.section .video,"aw",@nobits
.balign 256
.global s240_lut,s240_pair_lut,s240_workspace,s240_cache
s240_lut: .space 1024
s240_pair_lut: .space 257
s240_workspace: .space 2047
#if GAUNTLET_STREAM
.set s240_cache,s240_workspace+95
.global s240_extra_map
.set s240_extra_map,s240_workspace
.global s240_hud_map
.section .bss
s240_hud_map: .space 31
.global s240_last_map
s240_last_map: .space 31
.section .data
#else
.set s240_cache,s240_workspace+63
.global s240_extra_map
s240_extra_map: .space 248
#endif
.section .progmem.data.s240_map_rows,"a",@progbits
.global s240_map_rows
s240_map_rows:
#if GAUNTLET_STREAM
 .set s240_row,0
 .rept 24
 .word s240_workspace+(s240_row/3)*256+(s240_row%3)*31
 .set s240_row,s240_row+1
 .endr
#else
.word s240_workspace+0
.word s240_workspace+31
.word s240_workspace+256
.word s240_workspace+287
.word s240_workspace+512
.word s240_workspace+543
.word s240_workspace+768
.word s240_workspace+799
.word s240_workspace+1024
.word s240_workspace+1055
.word s240_workspace+1280
.word s240_workspace+1311
.word s240_workspace+1536
.word s240_workspace+1567
.word s240_workspace+1792
.word s240_workspace+1823
.word s240_extra_map+0
.word s240_extra_map+31
.word s240_extra_map+62
.word s240_extra_map+93
.word s240_extra_map+124
.word s240_extra_map+155
.word s240_extra_map+186
.word s240_extra_map+217
#endif
.word s240_last_map
#if GAUNTLET_STREAM
/* Menus borrow the last eight cache slots for three extra descriptor rows.
 * Gameplay still owns all 40 cache slots and uses only rows 0..24. */
.word s240_workspace+223
.word s240_workspace+479
.word s240_workspace+735
.word s240_workspace /* speculative pointer after the final menu line */
#endif
.section .text
#define S240_SPI _SFR_IO_ADDR(SPDR)
/* Foreground-only palette expansion, sharing SPI transfer time with color
 * lookup. Background indices expand into four pages in one pass; pair
 * indices expand into one page. C ABI: address r25:r22, colors r21:r20,
 * background r18. No static scratch RAM or interrupt masking required. */
.global PaletteSpi
PaletteSpi:
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r19,3
    out S240_SPI,r19
    WAIT r25,18
    out S240_SPI,r24
    WAIT r25,18
    out S240_SPI,r23
    WAIT r25,18
    out S240_SPI,r22
    WAIT r25,18
    out S240_SPI,r19
    WAIT r25,18
    ldi r19,0
    tst r18
    breq .Lpalette_pair
    ldi XL,lo8(s240_lut)
    ldi XH,hi8(s240_lut)
.Lpalette_bg_loop:
    in r18,S240_SPI
    out S240_SPI,r19
    movw ZL,r20
    add ZL,r18
    adc ZH,r1
    .rept 3
    ld r0,Z
    st X,r0
    inc XH
    adiw ZL,4
    .endr
    ld r0,Z
    st X,r0
    subi XH,3
    inc XL
    dec r19
    brne .Lpalette_bg_loop
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.Lpalette_pair:
    ldi XL,lo8(s240_pair_lut)
    ldi XH,hi8(s240_pair_lut)
.Lpalette_pair_loop:
    in r18,S240_SPI
    out S240_SPI,r19
    movw ZL,r20
    add ZL,r18
    adc ZH,r1
    ld r0,Z
    st X+,r0
    WAIT r25,9
    dec r19
    brne .Lpalette_pair_loop
    sbi _SFR_IO_ADDR(PORTA),4
    ret
/* SPEECH_REFILL_CYCLES including RET on active and inactive paths. Called only
 * with exclusive SPI ownership; never from a foreground-interrupting HSYNC.
 * Re-read from the first unconsumed byte so no ring or extra staging RAM is
 * needed. SpeechPacked retains any partly decoded byte across refills. */
.global SpeechRefill
SpeechRefill:
    lds r16,SpeechEnabled
    cpi r16,1
    breq 1f
    WAIT r16,SPEECH_REFILL_CYCLES-8
    ret
1:  lds ZL,SpeechPosition
    lds ZH,SpeechPosition+1
    lds r16,SpeechRead
    add ZL,r16
    ldi r17,0
    adc ZH,r17
    sts SpeechPosition,ZL
    sts SpeechPosition+1,ZH
    sts SpeechRead,r17
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r18,3
    out S240_SPI,r18
    WAIT r16,16
    ldi r18,1
    out S240_SPI,r18
    WAIT r16,17
    out S240_SPI,ZH
    WAIT r16,17
    out S240_SPI,ZL
    WAIT r16,14
    ldi ZL,lo8(SpeechBuffer)
    ldi ZH,hi8(SpeechBuffer)
    ldi r18,SPEECH_BUFFER_BYTES
2:  out S240_SPI,r17
    WAIT r16,16
    in r16,S240_SPI
    st Z+,r16
    dec r18
    brne 2b
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.global s240_render
s240_render:
#if GAUNTLET_COLOR_WORDS
    /* Word dispatch has already admitted the frame, counted it and refilled
     * speech. Retain the native front/pause raster's first HSYNC phase. */
    WAIT r16,1512-FC_DISPATCH_CYCLES
#else
    lds r16,s240_enabled
    cpi r16,2
    brne 0f
    jmp s240_error_render
0:
    tst r16
    brne 1f
    jmp s240_blank
/* Busy is a resource-ownership guard, not just a finished-frame flag.
 * Actor/cache updates borrow sprite pixels; Stamp and composition borrow
 * the pair LUT; a foreground SPI transaction may also be in flight here.
 * Rendering a partial frame requires an explicit safe handoff of all three.
 * Do not remove this guard to hide deadline misses. The blank raster keeps
 * HSYNC/audio running but occupies the ISR until the visible region ends. */
1:  lds r16,s240_busy
    tst r16
    breq 2f
    lds r16,s240_missed
    inc r16
    sts s240_missed,r16
    jmp s240_blank
2:  lds r16,s240_frames
    lds r17,s240_frames+1
    subi r16,255
    sbci r17,255
    sts s240_frames,r16
    sts s240_frames+1,r17
    /* Refill speech while the raster owns SPI and before its first HSYNC.
     * Include the normal HSYNC calls outside the visible raster: the full
     * refill interval can consume 253 samples (seven samples per byte). */
    call SpeechRefill
#if GAUNTLET_WRAP_RENDERER
    WAIT r16,1285-(SPEECH_REFILL_CYCLES+4)-13
#else
    WAIT r16,1285-(SPEECH_REFILL_CYCLES+4)
#endif
#endif
    clr r2
    clr r13
    ldi r16,3
    mov r11,r16
    lds r6,s240_address+2
    lds r7,s240_address+1
    lds r12,s240_address
    lds r16,render_lines_count
    mov r8,r16
#if !GAUNTLET_TAS_COMPAT && GAUNTLET_WRAP_RENDERER
    /* Dedicated 8-scanline ROM-tile HUD before world scanout: zero RAM tiles,
     * zero SPI traffic, and r3 stays completely free for wrap loop counting. */
    lds r16,hud_valid
    cpi r16,1
    breq s240_hud_start
    rjmp .Lworld_start
s240_hud_start:
    ldi r16,lo8(hud_font_rows)
    ldi r17,hi8(hud_font_rows)
    movw r14,r16
    lds r20,hero_colors
    ldi r16,8
    mov r9,r16
    WAIT r25,29
s240_hud_line:
    call hsync_pulse
    ldi r16,1
    cp r9,r16
    brne .Lhud_draw
    rjmp .Lhud_row7
.Lhud_draw:
    WAIT r25,71
    ldi YL,lo8(s240_hud_map)
    ldi YH,hi8(s240_hud_map)
    ldi XL,lo8(hud_fg_colors)
    ldi XH,hi8(hud_fg_colors)
    ld r21,X
    ld r24,Y+
    movw ZL,r14
    add ZL,r24
    adc ZH,r2
    lpm r18,Z
    mov r16,r20
    sbrc r18,7
    mov r16,r21
    ldi r25,30
s240_hud_col:
    out VIDEO,r16
    mov r16,r20
    sbrc r18,6
    mov r16,r21
    ld r24,Y+
    out VIDEO,r16
    mov r16,r20
    sbrc r18,5
    mov r16,r21
    lsl r24
    adc XL,r2
    out VIDEO,r16
    mov r16,r20
    sbrc r18,4
    mov r16,r21
    adc XH,r2
    lsr r24
    out VIDEO,r16
    mov r16,r20
    sbrc r18,3
    mov r16,r21
    movw ZL,r14
    add ZL,r24
    out VIDEO,r16
    mov r16,r20
    sbrc r18,2
    mov r16,r21
    adc ZH,r2
    nop
    out VIDEO,r16
    mov r17,r20
    sbrc r18,1
    mov r17,r21
    ld r21,X
    out VIDEO,r17
    lpm r18,Z
    mov r16,r20
    nop
    out VIDEO,r20
    sbrc r18,7
    mov r16,r21
    dec r25
    brne s240_hud_col
    nop
    out VIDEO,r20
    nop
    nop
    out VIDEO,r2
    ldi r16,47
    add r14,r16
    adc r15,r2
    dec r9
    WAIT r25,68
    rjmp s240_hud_line
.Lhud_row7:
    WAIT r25,88
    out VIDEO,r20
    WAIT r25,700
    WAIT r25,742
    out VIDEO,r2
    mov r16,r8
    subi r16,8
    mov r8,r16
    breq .Lhud_only_end
    ldi r16,lo8(1072)
    add r6,r16
    ldi r16,hi8(1072)
    adc r7,r16
    adc r12,r2
    ldi r16,2
    mov r13,r16
    ldi r16,lo8(s240_workspace+31)
    ldi r17,hi8(s240_workspace+31)
    movw r4,r16
    lds r14,s240_yfine
    ldi r16,8
    sub r16,r14
    mov r9,r16
    ldi r16,1<<TOIE1
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ldi r16,1<<CS10
    sts _SFR_MEM_ADDR(TCCR1B),r16
    WAIT r25,35
    rjmp s240_line
.Lhud_only_end:
    WAIT r25,43
    jmp s240_end
.Lworld_start:
    ldi r16,lo8(s240_workspace)
    ldi r17,hi8(s240_workspace)
    movw r4,r16
    lds r14,s240_yfine
    ldi r16,8
    sub r16,r14
    mov r9,r16
    ldi r16,1<<TOIE1
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ldi r16,1<<CS10
    sts _SFR_MEM_ADDR(TCCR1B),r16
    WAIT r16,9
#else
    clr r14
    ldi r16,lo8(s240_workspace)
    ldi r17,hi8(s240_workspace)
    movw r4,r16
    lds r14,s240_yfine
    /* The first eight scanlines use a fixed HUD descriptor row and fine=0.
     * Equal cycles on both paths preserve the six-cycle pixel raster. */
    lds r3,player_enabled
    sbrs r3,0
    rjmp 8f
    ldi r16,lo8(s240_hud_map)
    ldi r17,hi8(s240_hud_map)
    movw r4,r16
    clr r14
    rjmp 9f
8:  WAIT r16,5
9:
    ldi r16,8
    sub r16,r14
    mov r9,r16
    ldi r16,1<<TOIE1
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ldi r16,1<<CS10
    sts _SFR_MEM_ADDR(TCCR1B),r16
#endif
s240_line:
#if GAUNTLET_WRAP_RENDERER
    /* Both mixer entries reach HSYNC at the original cycle (16 cy lead-in). */
    lds r16,w_delta
#if GAUNTLET_TAS_COMPAT
    nop
    sbrc r3,0
    clr r16
#endif
    tst r16
    brne s240_wrap_line
    WAIT r25,5
#endif
#if GAUNTLET_STREAM
#if GAUNTLET_PREFETCH_PROBE
    .global s240_prefetch_probe_begin
s240_prefetch_probe_begin:
    sbi _SFR_IO_ADDR(PORTA),4
    sbrc r16,0
    rjmp .Lprefetch_probe_new
    call s240_hsync_spi
    rjmp s240_prefetch_ready
.Lprefetch_probe_new:
    call s240_hsync_prefetch
    nop
    .global s240_prefetch_ready
s240_prefetch_ready:
    rjmp s240_prefetch_probe_begin
#elif GAUNTLET_WRAP_PROBE
    call s240_hsync_wrap_probe
#elif GAUNTLET_BUFFERED_RASTER
    call s240_hsync_prefetch
#else
    call s240_hsync_spi
#endif
#else
    call hsync_pulse
    cbi _SFR_IO_ADDR(PORTA),4
    out S240_SPI,r11
#endif
    movw YL,r4
    ldi r19,hi8(s240_cache)
    add r19,r14
    ld r20,Y+
    ld r18,Y+
#if !GAUNTLET_STREAM
    WAIT r25,8
    out S240_SPI,r12
    WAIT r25,16
    out S240_SPI,r7
    WAIT r25,16
    out S240_SPI,r6
#endif
#if GAUNTLET_WRAP_RENDERER
    lds r16,w_delta
    sub r6,r16
    sbc r7,r2
    sbc r12,r2
#elif GAUNTLET_WRAP_PROBE
    ldi r16,118
    sub r6,r16
    sbc r7,r2
    sbc r12,r2
    nop
    nop
    nop
#else
#if GAUNTLET_STREAM
    lds r16,s240_stride_lo
#else
    ldi r16,lo8(354)
#endif
    add r6,r16
#if GAUNTLET_STREAM
    lds r16,s240_stride_hi
#else
    ldi r16,hi8(354)
#endif
    adc r7,r16
    adc r12,r2
#endif
#if GAUNTLET_STREAM
#if GAUNTLET_WRAP_RENDERER
    WAIT r25,9
#elif GAUNTLET_WRAP_PROBE
    WAIT r25,19-(AUDIO_OUT_HSYNC_CYCLES-175)-2
#else
    WAIT r25,19-(AUDIO_OUT_HSYNC_CYCLES-175)
#endif
#else
    WAIT r25,11
#endif
#if GAUNTLET_BUFFERED_RASTER
    WAIT r25,4
#if GAUNTLET_WRAP_PROBE
    mov XL,r22
#else
    mov XL,r1
#endif
#else
    out S240_SPI,r2
    WAIT r25,16
    in XL,S240_SPI
    out S240_SPI,r2
#endif
#if GAUNTLET_BUFFERED_RASTER
    lds r24,s240_fine
    sbrc r3,0
    clr r24
    cpi r20,64
    brlo 3f
    ori r24,8
3:
    lsl r24
    ldi ZL,lo8(s240_head_codes)
    ldi ZH,hi8(s240_head_codes)
    add ZL,r24
    adc ZH,r2
    lpm r0,Z+
    lpm r25,Z
    mov ZL,r0
    mov ZH,r25
#if GAUNTLET_WRAP_PROBE
    ldd r0,Y+1
#endif
#else
    lds r21,s240_fine
#if !GAUNTLET_TAS_COMPAT && GAUNTLET_WRAP_RENDERER
    nop
    nop
#else
    sbrc r3,0
    clr r21
#endif
    cpi r20,64
    brlo 3f
    ori r21,8
3:
    lsl r21
    ldi ZL,lo8(s240_head_codes)
    ldi ZH,hi8(s240_head_codes)
    add ZL,r21
    adc ZH,r2
    lpm r22,Z+
    lpm r23,Z
    movw ZL,r22
#endif
    ldi r16,(1<<OCF1B)+(1<<OCF1A)+(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r16
    ldi r16,hi8(65536-1460)
    sts _SFR_MEM_ADDR(TCNT1H),r16
    ldi r16,lo8(65536-1460)
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    ijmp

#if GAUNTLET_WRAP_RENDERER
s240_wrap_line:
    lds ZL,w_mixer
    lds ZH,w_mixer+1
    nop
    icall
    movw YL,r4
    ldi r19,hi8(s240_cache)
    add r19,r14
    ld r20,Y+
    ld r18,Y+
    /* r16 still holds w_delta from s240_line (w_mixer preserves r16). */
    lds r3,w_groups
    sub r6,r16
    sbc r7,r2
    sbc r12,r2
    lds ZL,w_head
    cpi r20,64
    brlo 1f
    inc ZL
1:  lsl ZL
    ldi ZH,0
    subi ZL,lo8(-(w_heads))
    sbci ZH,hi8(-(w_heads))
    lpm r16,Z+
    lpm ZH,Z
    mov ZL,r16
2:  lds r24,w_entry_bg
    lds r25,w_entry_bg+1
    cpi r18,64
    brlo 3f
    subi r24,68
    sbci r25,0
    rjmp 4f
3:  nop
    rjmp 4f
4:  movw XL,r4
    lds r16,s240_fine
    add XL,r16
    adc XH,r2
    ld r0,X
    bst r3,7
    ldi r16,(1<<OCF1B)+(1<<OCF1A)+(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r16
    ldi r16,hi8(65536-1460)
    sts _SFR_MEM_ADDR(TCNT1H),r16
    ldi r16,lo8(65536-1460)
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    ijmp
#include "../default/scroll240sprites/wrapped.s"
#elif GAUNTLET_WRAP_PROBE
#include "../default/scroll240sprites/wrap-probe.s"
#elif GAUNTLET_BUFFERED_RASTER
#include "../default/scroll240sprites/buffered.s"
#else
#include "../default/scroll240sprites/generated.s"
#endif

.global s240_overflow
s240_overflow:
    out VIDEO,r2
    pop r0
    pop r0
    lds r16,_SFR_MEM_ADDR(TCNT1L)
    sbrs r16,0
    rjmp .
    cli
    /* No pending SPI transfer may be interrupted by deasserting CS. */
#if GAUNTLET_WRAP_RENDERER
    lds r16,s240_stride_lo
    add r6,r16
    lds r16,s240_stride_hi
    adc r7,r16
    adc r12,r2
#elif GAUNTLET_WRAP_PROBE
    ldi r16,252
    add r6,r16
    adc r7,r2
    adc r12,r2
    WAIT r25,12
#else
    WAIT r25,16
#endif
#if !GAUNTLET_WRAP_RENDERER
    sbi _SFR_IO_ADDR(PORTA),4
#endif
    inc r14
    mov r16,r14
    andi r16,7
    mov r14,r16
    dec r9
    brne 1f
    ldi r16,8
    mov r9,r16
    ldi r16,2
    add r13,r16
    ldi ZL,lo8(s240_map_rows)
    ldi ZH,hi8(s240_map_rows)
    add ZL,r13
    adc ZH,r2
    lpm r4,Z+
    lpm r5,Z
    rjmp 2f
1:  WAIT r25,15
2:  /* At the HUD boundary resume the world at camera Y+8. The SPI
     * address has advanced normally; only descriptors/fine Y need switching. */
#if GAUNTLET_WRAP_RENDERER && !GAUNTLET_TAS_COMPAT
    WAIT r25,11
    sbi _SFR_IO_ADDR(PORTA),4
#elif GAUNTLET_WRAP_RENDERER
    sbrs r3,0
    rjmp 8f
    tst r14
    breq 9f
    WAIT r25,5
    rjmp 7f
8:  WAIT r25,6
    rjmp 7f
9:  lds r14,s240_yfine
    ldi r16,8
    sub r16,r14
    mov r9,r16
    clr r3
7:  sbi _SFR_IO_ADDR(PORTA),4
#else
    tst r3
    breq 8f
    tst r14
    brne 9f
    lds r14,s240_yfine
    ldi r16,8
    sub r16,r14
    mov r9,r16
    clr r3
    rjmp 7f
8:  WAIT r25,7
    rjmp 7f
9:  WAIT r25,5
    rjmp 7f
7:
#endif
    dec r8
    breq s240_end
#if GAUNTLET_STREAM
#if GAUNTLET_WRAP_RENDERER && !GAUNTLET_TAS_COMPAT
    WAIT r25,3
#elif !GAUNTLET_WRAP_RENDERER
    WAIT r25,1
#endif
#else
    WAIT r25,16
#endif
    jmp s240_line
#if !GAUNTLET_TAS_COMPAT && GAUNTLET_WRAP_RENDERER
#include "hud_font_rows.s"
#endif
s240_end:
    clr r1
    jmp text_frame_end
.global s240_blank
s240_blank:
    WAIT r16,800
    WAIT r16,553
    lds r16,render_lines_count
    mov r8,r16
    clr r1
    out VIDEO,r1
s240_blank_line:
    call hsync_pulse
    dec r8
    breq s240_blank_end
    WAIT r25,800
    WAIT r25,847-(AUDIO_OUT_HSYNC_CYCLES-141)+6*GAUNTLET_STREAM
    rjmp s240_blank_line
s240_blank_end:
    WAIT r25,800
    WAIT r25,831-(AUDIO_OUT_HSYNC_CYCLES-141)+6*GAUNTLET_STREAM
    jmp text_frame_end

/* SRAM-only text or a single loading row, with no SPI/level dependency.
 * Default glyphs take 44 cycles, including an unused low-bit colour tag;
 * matching shorter row waits keep HSYNC spacing unchanged. TAS keeps 41. */
s240_error_render:
    WAIT r16,800
#if !GAUNTLET_TAS_COMPAT
    WAIT r16,550
#else
    WAIT r16,743
#endif
    ldi YL,lo8(s240_pair_lut)
    ldi YH,hi8(s240_pair_lut)
#if !GAUNTLET_TAS_COMPAT
    lds r16,render_lines_count
    mov r8,r16
    cpi r16,1
    breq .Lloading_row
    nop
    rjmp .Lerror_rows_ready
.Lloading_row:
    subi YL,lo8(-224)
    sbci YH,hi8(-224)
.Lerror_rows_ready:
#else
    ldi r16,8
    mov r8,r16
#endif
    clr r1
    out VIDEO,r1
s240_error_line:
    call hsync_pulse
    WAIT r25,100
    ldi r17,32
s240_error_char:
    ld r18,Y+
#if !GAUNTLET_TAS_COMPAT
    ldi r19,255
    sbrc r18,0
    ldi r19,7
#endif
    .rept 6
        lsl r18
        sbc r16,r16
#if !GAUNTLET_TAS_COMPAT
        and r16,r19
        out VIDEO,r16
        nop
        nop
#else
        out VIDEO,r16
        nop
        nop
        nop
#endif
    .endr
    dec r17
    brne s240_error_char
    clr r16
    out VIDEO,r16
    dec r8
    breq s240_error_end
#if !GAUNTLET_TAS_COMPAT
    WAIT r25,97
#else
    WAIT r25,193
#endif
    rjmp s240_error_line
s240_error_end:
#if !GAUNTLET_TAS_COMPAT
    WAIT r25,81
#else
    WAIT r25,177
#endif
    jmp text_frame_end
