/*
 * Oregon Trail mixed HGR / 40-column text renderer for Uzebox
 * -----------------------------------------------------------
 * HGR:  280x192, 40 SPI-RAM bytes/scanline, 4 clocks/pixel.
 * Text: 40 columns x 7 pixels, 8 scanlines/glyph, 1bpp SRAM tilemap.
 *
 * Mixed mode is intentionally one-way within a frame: HGR occupies scanlines
 * 0..split-1, then text row 0 begins exactly at split. This matches the Oregon
 * Trail travel/status screens and keeps the hot path simple.
 *
 * Both line renderers are exactly 1510 clocks. Together with the Oregon audio
 * ABI and the outer shell, ordinary manual HSYNC-to-HSYNC periods remain 1820
 * clocks. Boundary calibration remains independent of the steady state.
 */

#include <avr/io.h>

#define A2HGR_ROWS             192
#define A2HGR_BYTES_PER_ROW     40
#define A2_CODELET_WORDS        22
#define A2HGR_LEFT_PAD          80
#define A2HGR_RENDER_PAD       190
#define A2TEXT_STARTUP_PAD     137
#define A2TEXT_RENDER_PAD      195

#ifndef A2HGR_ENTRY_HSYNC_TRIM
#define A2HGR_ENTRY_HSYNC_TRIM 4
#endif
#ifndef A2HGR_FIRST_LINE_DELAY
#define A2HGR_FIRST_LINE_DELAY 0
#endif
#ifndef A2HGR_FINAL_HSYNC_DELAY
#define A2HGR_FINAL_HSYNC_DELAY 0
#endif
#if A2HGR_ENTRY_HSYNC_TRIM < 0 || A2HGR_ENTRY_HSYNC_TRIM > 24
#error "A2HGR_ENTRY_HSYNC_TRIM must be 0..24 clocks"
#endif
#if A2HGR_FIRST_LINE_DELAY < 0 || A2HGR_FIRST_LINE_DELAY > 24
#error "A2HGR_FIRST_LINE_DELAY must be 0..24 clocks"
#endif
#if A2HGR_FINAL_HSYNC_DELAY < 0 || A2HGR_FINAL_HSYNC_DELAY > 24
#error "A2HGR_FINAL_HSYNC_DELAY must be 0..24 clocks"
#endif

#define A2HGR_SPI_CS_PORT      PORTA
#define A2HGR_SPI_CS_PIN       PA4
#define A2VIDEO_HGR_FULL       0
#define A2VIDEO_HGR_TEXT       1
#define A2VIDEO_BOOT_SAFE      2
#define A2BOOT_SAFE_ROWS     200

#ifndef A2TEXT_RENDERER_ENABLE
#define A2TEXT_RENDERER_ENABLE 1
#endif

.global sub_video_mode_a2hgr
.global a2hgr_render_line
.global a2text_render_line
.extern a2hgr_fb_bank
.extern a2hgr_fb_addr
.extern a2video_mode
.extern a2text_split_line
.extern a2text_cells
.extern a2text_row_palette
.extern a2hgr_dispatch_bank0
.extern a2hgr_dispatch_bank1
#if A2TEXT_RENDERER_ENABLE
.extern a2text_codelets
.extern a2text_font_planes
#endif

.section .text

/* Register ownership while VMODE_FUNC owns the frame.
 * HGR phase:
 *   r2..r7  HGR palette
 *   r8:r9   terminal codelet word address
 *   r10:11  HGR parity-0 lookup byte base
 *   r12:13  spare in HGR lookup mode
 *   r14:15  current 16-bit SPI-RAM row address
 *   r18     SPI dummy byte ($ff)
 *   r21     lookup high-byte parity XOR mask
 *   r25     lines remaining in current phase
 *   r27     SPI-RAM bank (until mixed-mode transition)
 *
 * Text phase repurposes registers no longer needed by HGR:
 *   r2/r3   style-0 background/foreground
 *   r4/r5   style-1 background/foreground
 *   r8:r9   text terminal codelet word address
 *   r10:11  text codelet word base
 *   r12:13  current 256-byte font scanline plane base
 *   X       current 40-byte text tile row in SRAM
 *   Y       current row's two color-pair table
 *   r18     zero for font-address carry
 *   r24     text scanline index from the split (0..)
 *   r25     text scanlines remaining
 */
sub_video_mode_a2hgr:
    /* Nominal entry pulse is 1360 clocks after VMODE_FUNC entry. Hardware /
     * CUzeBox boundary trim advances only this wasted/alignment pulse. The
     * first rendered line immediately returns to the normal 1820-clock cadence. */
    WAIT r19,1314-A2HGR_ENTRY_HSYNC_TRIM

    lds r14,a2hgr_fb_addr
    lds r15,a2hgr_fb_addr+1
    lds r27,a2hgr_fb_bank
    ldi r25,A2HGR_ROWS
    ldi r18,0xff
    ldi r21,2

    ldi r16,lo8(pm(a2hgr_render_end))
    mov r8,r16
    ldi r16,hi8(pm(a2hgr_render_end))
    mov r9,r16
    ldi r16,lo8(a2hgr_lookup)
    mov r10,r16
    ldi r16,hi8(a2hgr_lookup)
    mov r11,r16
    mov r21,r11
    ldi r16,hi8(a2hgr_lookup+512)
    eor r21,r16
    nop

    /* BBGGGRRR HGR palette. */
    ldi r16,0x00
    mov r2,r16
    ldi r16,0xff
    mov r3,r16
    ldi r16,0xcd
    mov r4,r16
    ldi r16,0x32
    mov r5,r16
    ldi r16,0xd8
    mov r6,r16
    ldi r16,0x1f
    mov r7,r16
    out VIDEO_PORT,r2
    /* Pass 53: Bootloader5 SD init is known to time out on very short active
     * screens. Detect the temporary 200-line boot-safe mode here, after all
     * HGR register setup but before the first SPI-RAM access. Both paths keep
     * the exact old 9-cycle tail before their first manual HSYNC. */
    WAIT r19,2
    lds r16,a2video_mode
    cpi r16,A2VIDEO_BOOT_SAFE
    breq .a2boot_first_line
    nop                              /* normal-path balance */
    rjmp .a2hgr_first_line

.a2boot_first_line:
    ldi r25,A2BOOT_SAFE_ROWS         /* taken-path balance; VIDEO_PORT is black */
    nop
    /* 200 black scanlines, no SPI peripheral access.  The line shell mirrors
     * the steady-state HGR 1820-clock cadence: the omitted CALL+renderer costs
     * 1514 clocks (4-clock CALL + 1510-clock renderer). */
.a2boot_next_line:
    rcall hsync_pulse
    WAIT r19,HSYNC_USABLE_CYCLES-AUDIO_OUT_HSYNC_CYCLES-30-2
    WAIT r19,1514
    WAIT r19,36
    dec r25
    breq .a2boot_frame_end
    WAIT r19,28
    rjmp .a2boot_next_line
.a2boot_frame_end:
    WAIT r19,27+A2HGR_FINAL_HSYNC_DELAY
    rjmp .a2_frame_terminal_hsync

.a2hgr_first_line:
    rcall hsync_pulse

    /* Keep the first-line setup at exactly eight clocks.  Production builds
     * render all UI text directly into the HGR framebuffer and compile the
     * legacy SRAM mixed-text renderer out, saving 11.5 KiB of codelets. */
#if A2TEXT_RENDERER_ENABLE
    lds r16,a2video_mode             /* 2 */
    tst r16                          /* 1 */
    breq 1f                          /* mixed:1, full:2 */
    lds r25,a2text_split_line        /* mixed:2 */
    rjmp 2f                          /* mixed:2 => 8 total */
1:  nop                              /* full padding */
    nop
    nop                              /* full => 8 total */
2:
#else
    WAIT r19,8
#endif
    /* The eight-clock mode-selection block above is paid for by the -8 here.
     * ENTRY_HSYNC_TRIM intentionally does NOT get added back: doing so made
     * the first rendered scanline longer than the steady-state 1820 clocks. */
    WAIT r19,HSYNC_USABLE_CYCLES-AUDIO_OUT_HSYNC_CYCLES-30-2-8+A2HGR_FIRST_LINE_DELAY
    call a2hgr_render_line
    WAIT r19,36
    dec r25
    breq .a2hgr_phase_done
    WAIT r19,28
    rjmp .a2hgr_next_line

.a2hgr_next_line:
    rcall hsync_pulse
    WAIT r19,HSYNC_USABLE_CYCLES-AUDIO_OUT_HSYNC_CYCLES-30-2
    call a2hgr_render_line
    WAIT r19,36
    dec r25
    breq .a2hgr_phase_done
    WAIT r19,28
    rjmp .a2hgr_next_line

.a2hgr_phase_done:
#if A2TEXT_RENDERER_ENABLE
    /* If this frame is full HGR, this is the final visible line. */
    lds r16,a2video_mode             /* 2 */
    tst r16                          /* 1 */
    brne .a2hgr_to_text              /* mixed taken:2, HGR not:1 */
    WAIT r19,23+A2HGR_FINAL_HSYNC_DELAY
    rjmp .a2_frame_terminal_hsync

.a2hgr_to_text:
    ldi r16,lo8(pm(a2text_render_end))
    mov r8,r16
    ldi r16,hi8(pm(a2text_render_end))
    mov r9,r16
    ldi r16,lo8(pm(a2text_codelets))
    mov r10,r16
    ldi r16,hi8(pm(a2text_codelets))
    mov r11,r16
    ldi r21,23
    ldi r24,0
    ldi r25,A2HGR_ROWS
    lds r16,a2text_split_line
    sub r25,r16
    WAIT r19,10
    rcall hsync_pulse
    WAIT r19,HSYNC_USABLE_CYCLES-AUDIO_OUT_HSYNC_CYCLES-30-2
    call a2text_render_line
    WAIT r19,36
    inc r24
    dec r25
    breq .a2text_frame_end
    WAIT r19,27
    rjmp .a2text_next_line

.a2text_next_line:
    rcall hsync_pulse
    WAIT r19,HSYNC_USABLE_CYCLES-AUDIO_OUT_HSYNC_CYCLES-30-2
    call a2text_render_line
    WAIT r19,36
    inc r24
    dec r25
    breq .a2text_frame_end
    WAIT r19,27
    rjmp .a2text_next_line

.a2text_frame_end:
    WAIT r19,26+A2HGR_FINAL_HSYNC_DELAY
    rjmp .a2_frame_terminal_hsync
#else
    /* Same 29-clock terminal tail as the full-HGR branch above, without any
     * references to mixed-text data/codelets. */
    WAIT r19,27+A2HGR_FINAL_HSYNC_DELAY
    rjmp .a2_frame_terminal_hsync
#endif

.a2_frame_terminal_hsync:
    rcall hsync_pulse

    lds ZL,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori ZL,SYNC_FLAG_VSYNC
    eor ZL,r20
    sts sync_flags,ZL

    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    ret

/* HGR line renderer: exactly 1510 cycles.
 * 80 pad + 108 SPI startup/first dispatch + 1120 codelets + 8 shutdown +
 * 190 tail + RET(4). */
a2hgr_render_line:
    WAIT r19,A2HGR_LEFT_PAD

    mov r24,r27
    movw r22,r14
    ldi r20,A2HGR_BYTES_PER_ROW

    cbi _SFR_IO_ADDR(A2HGR_SPI_CS_PORT),A2HGR_SPI_CS_PIN
    ldi r16,0x03
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r19,16
    out _SFR_IO_ADDR(SPDR),r24
    WAIT r19,16
    out _SFR_IO_ADDR(SPDR),r23
    WAIT r19,16
    out _SFR_IO_ADDR(SPDR),r22
    WAIT r19,16
    out _SFR_IO_ADDR(SPDR),r18
    WAIT r19,16

    in r17,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r18
    WAIT r19,5
    mov ZL,r17
    ldi ZH,hi8(a2hgr_lookup)
    ld r0,Z
    inc ZH
    ld r1,Z
    movw ZL,r0
    ijmp

a2hgr_render_end:
    sbi _SFR_IO_ADDR(A2HGR_SPI_CS_PORT),A2HGR_SPI_CS_PIN
    clr r16
    out VIDEO_PORT,r16
    clr r1
    ldi r16,A2HGR_BYTES_PER_ROW
    add r14,r16
    adc r15,r1
    WAIT r19,A2HGR_RENDER_PAD
    ret

#if A2TEXT_RENDERER_ENABLE
/* Text line renderer: exactly 1510 cycles and the same visible horizontal
 * start as HGR. The tilemap stays as 40x24 bytes in AVR SRAM; no SPI transfer
 * occurs during the text portion of a mixed frame.
 *
 * Current text scanline is r24, measured from the split. We derive:
 *   tile row = r24 >> 3
 *   glyph row = r24 & 7
 * and then select one of eight 256-byte flash font planes. Each font-plane
 * entry copies the cell's style bit into bit7 of the seven-pixel row code.
 */
a2text_render_line:
    mov r16,r24                       /* 1 */
    mov r17,r24                       /* 1 */
    lsr r16                           /* tile row */
    lsr r16
    lsr r16                           /* +3 */
    andi r17,7                        /* glyph scanline; +1 = 6 */

    /* X = &a2text_cells[tile_row*40]. */
    ldi r26,lo8(a2text_cells)
    ldi r27,hi8(a2text_cells)
    ldi r19,40
    mul r16,r19
    add r26,r0
    adc r27,r1
    clr r1                            /* 8 clocks -> cumulative 14 */

    /* Y = &a2text_row_palette[tile_row*4]. */
    mov r19,r16
    lsl r19
    lsl r19
    ldi r28,lo8(a2text_row_palette)
    ldi r29,hi8(a2text_row_palette)
    add r28,r19
    adc r29,r1                       /* 7 -> 21 */

    /* Font planes are 256-byte aligned and exactly 256 bytes apart. */
    ldi r19,lo8(a2text_font_planes)
    mov r12,r19
    ldi r19,hi8(a2text_font_planes)
    mov r13,r19
    add r13,r17                      /* 5 -> 26 */

    ldd r2,Y+0                       /* style 0 background */
    ldd r3,Y+1                       /* style 0 foreground */
    ldd r4,Y+2                       /* style 1 background */
    ldd r5,Y+3                       /* style 1 foreground; +8 -> 34 */

    clr r18                          /* permanent zero during text codelets */
    ldi r20,40                       /* +2 -> 36 */

    /* First SRAM character -> current glyph-row byte -> first codelet. */
    ld r17,X+                        /* +2 -> 38 */
    movw ZL,r12                      /* 39 */
    add ZL,r17                       /* 40 */
    adc ZH,r18                       /* 41 */
    lpm r17,Z                        /* 44 */
    mul r17,r21                      /* 46 */
    add r0,r10                       /* 47 */
    adc r1,r11                       /* 48 */
    movw ZL,r0                       /* 49 */
    WAIT r19,A2TEXT_STARTUP_PAD      /* 49 + 137 */
    ijmp                             /* +2: first OUT begins at clock 188 */

a2text_render_end:
    clr r16
    out VIDEO_PORT,r16
    clr r1                            /* 3 cycles */
    WAIT r19,A2TEXT_RENDER_PAD        /* 195 */
    ret                               /* +4 => 202 clocks after active video */

#endif /* A2TEXT_RENDERER_ENABLE */
