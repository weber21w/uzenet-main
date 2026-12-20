/*
 * Native 224-pixel mixed 4bpp raster.
 * Sync/timer framing derived from Uzebox Mode 13, Copyright (C) 2015 Alec
 * Bourque, GPL-3.0-or-later. Pixel pipeline and direct tile address encoding
 * are specific to this port. Keep CALLs unrelaxed: timing is cycle counted.
 *
 * Physical source address is tile ID *32 +$0100 in its memory space:
 *   0..63    = 64 SRAM tiles at $0100..$08FF
 *   64..254  =191 original-ROM background patterns at $0900..$20DF
 *   255      = black ROM guard tile at $20E0..$20FF (encoded byte $FE)
 * The T bit selects LD versus LPM once per tile, retaining the classification
 * across MUL's flag changes. Mixed ROM/RAM transitions have equal timing.
 * All224 pixels have six-clock intervals:48 clocks per eight-pixel tile.
 * The raster accesses internal SRAM/flash only; it never selects SPI RAM.
 */
#include "../src/ram13_config.h"
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
.global TIMER1_OVF_vect,ram_tiles,palette,vram
.section .noinit,"aw",@nobits
ram_tiles: .skip 64*32
palette: .skip 256
vram: .skip 29*25
.skip 3
.global spy_r13_restore,spy_r13_colors
spy_r13_restore: .skip 64*3
.skip 4

.section .text
.section .bss
.global spy_rom_bank_xor,spy_r13_field_number
spy_r13_field_number: .skip 1
/* Reserved entry preload, retained in the cycle-counted field prologue.
 * This mode uses one fixed resident ROM catalog rather than bank switching. */
spy_rom_bank_xor: .skip 1
spy_r13_colors: .skip 16
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_13
InitializeVideoMode:
DisplayLogo:
    ret
VideoModeVsync:
    /* With scanout blanked during scene construction, no raster end sets
     * the frame flag. Keep controller polling and WaitVsync alive. */
    lds r24,render_lines_count
    tst r24
    brne .Lvsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Lvsync_done:
    ret

spy_video_13:
    /* Match the stock mode's field entry at a stable line phase. */
    lds r23,spy_rom_bank_xor
    call spy_r13_band_upper
    call spy_r13_install
    WAIT r16,1330-1230-42
    ldi r16,FRAME_LINES
    mov r10,r16
    clr r22
    ldi r28,lo8(vram)
    ldi r29,hi8(vram)
    clr r2
    ldi r16,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r16
    ldi r16,(1<<TOIE1)
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ldi r16,(1<<CS10)
    sts _SFR_MEM_ADDR(TCCR1B),r16
.Lnext_line:
    rcall hsync_pulse
    WAIT r19,242-AUDIO_OUT_HSYNC_CYCLES-4-66+96
    call .Lrender_line
    /* Exactly 96 clocks on both paths. Source palettes 0/1 may have
     * different third colours in the two retained room/HUD bands. */
    mov r16,r10
    cpi r16,97
    brne .Lsame_band
    call spy_r13_band_lower
    WAIT r19,51
    rjmp .Lband_ready
.Lsame_band:
    WAIT r19,92
.Lband_ready:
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
    adiw r28,29
    WAIT r19,2
    rjmp .Lnext_line
.Lframe_end:
    WAIT r16,7
    ldi r16,hi8(101-TIMER1_DISPLACE)
    sts _SFR_MEM_ADDR(TCNT1H),r16
    ldi r16,lo8(101-TIMER1_DISPLACE)
    sts _SFR_MEM_ADDR(TCNT1L),r16
    rcall hsync_pulse
 .global spy_m13_field_finished
spy_m13_field_finished:
    call spy_r13_restore_background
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
    /* Count physical fields at the start of foreground time. The timer is
     * already running: these instructions do not shift any sync/pixel edge. */
    lds r30,spy_r13_field_number
    inc r30
    sts spy_r13_field_number,r30
    ret

.Lrender_line:
    push r28
    push r29
    /* Let the pipeline emit both final pixels and the first black guard
     * pixel before interrupting it. The guard prevents the ISR's jitter
     * normalization from consuming logical picture pixels. */
    ldi r16,lo8(0xffff-28*48+21-45-2)
    ldi r17,hi8(0xffff-28*48+21-45-2)
    sts _SFR_MEM_ADDR(TCNT1H),r17
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    mov r24,r22
    lsl r24
    lsl r24
    ldi r27,hi8(palette)
    ldi r18,32
    mov r15,r18
    ld r17,Y+
    cpi r17,64
    in r25,_SFR_IO_ADDR(SREG)
    bst r25,0
    mul r17,r15
    or r0,r24
    movw r30,r0
    inc r31
    brtc .Lfirst_rom
    ld r26,Z+
    rjmp .Lfirst_loaded
.Lfirst_rom:
    lpm r26,Z+
    nop
.Lfirst_loaded:
    ld r16,X+
    brtc .Lrom_pixel0
    rjmp .Lram_pixel0

.Lram_to_rom:
    nop
.Lnext_rom:
    out VIDEO,r17
    lpm r26,Z+
    ld r16,X+
.Lrom_pixel0:
    out VIDEO,r16
    ld r17,Y+
    cpi r17,64
    ld r16,X
    out VIDEO,r16
    lpm r26,Z+
    ld r16,X+
    out VIDEO,r16
    in r25,_SFR_IO_ADDR(SREG)
    mul r17,r15
    ld r16,X
    out VIDEO,r16
    lpm r26,Z+
    ld r16,X+
    out VIDEO,r16
    ld r16,X
    lpm r26,Z
    out VIDEO,r16
    ld r16,X+
    ld r17,X
    movw r30,r0
    out VIDEO,r16
    or r30,r24
    inc r31
    bst r25,0
    brtc .Lnext_rom
.Lnext_ram:
    nop
.Lram_out7:
    out VIDEO,r17
    ld r26,Z+
    ld r16,X+
    nop
.Lram_pixel0:
    out VIDEO,r16
    ld r17,Y+
    cpi r17,64
    ld r16,X
    out VIDEO,r16
    ld r26,Z+
    ld r16,X+
    nop
    out VIDEO,r16
    in r25,_SFR_IO_ADDR(SREG)
    mul r17,r15
    ld r16,X
    out VIDEO,r16
    ld r26,Z+
    ld r16,X+
    inc r1
    out VIDEO,r16
    ld r16,X
    ld r26,Z
    nop
    out VIDEO,r16
    ld r16,X+
    ld r17,X
    movw r30,r0
    out VIDEO,r16
    or r30,r24
    bst r25,0
    brtc .Lram_to_rom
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
