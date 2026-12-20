/*
 * Native 256-pixel mixed 4bpp raster.
 * Sync/timer framing derived from Uzebox Mode 13, Copyright (C) 2015 Alec
 * Bourque, GPL-3.0-or-later. Pixel pipeline and direct tile address encoding
 * are specific to this port. Keep CALLs unrelaxed: timing is cycle counted.
 *
 * Tile map values are already physical address >> 5:
 *   8..62    = 55 SRAM tiles at $0100..$07DF
 *   63       = black guard tile at $07E0..$07FF (encoded byte $FE)
 *   128..255 = 128 ROM tiles in the selected aligned 4 KiB flash bank
 * MUL therefore computes the complete source pointer, without masking or
 * bank-base addition. A ROM-only XOR selects its bank without adding cycles.
 * The T bit selects LD versus LPM once per tile.
 * Pixel intervals repeat 6,6,5,6,6,6,5,6 clocks: 46 clocks per eight pixels.
 */
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
.global TIMER1_OVF_vect,ram_tiles,palette,vram
.section .noinit,"aw",@nobits
ram_tiles: .skip 56*32
palette: .skip 256
vram: .skip 33*30

.section .text
.section .bss
.global spy_rom_bank_xor
/* High byte of bank address XOR $10; initially zero selects $1000.
 * Main code changes this together with its map during vertical blank. */
spy_rom_bank_xor: .skip 1
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_256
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

spy_video_256:
    /* Match the stock mode's field entry at a stable line phase. */
    lds r23,spy_rom_bank_xor
    WAIT r16,51
    ldi r16,240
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
    WAIT r19,242-AUDIO_OUT_HSYNC_CYCLES-4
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
    adiw r28,33
    WAIT r19,2
    rjmp .Lnext_line
.Lframe_end:
    WAIT r16,7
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

.Lrender_line:
    push r28
    push r29
    /* Let the pipeline emit both final pixels and the first black guard
     * pixel before interrupting it. The guard prevents the ISR's jitter
     * normalization from consuming logical picture pixels. */
    ldi r16,lo8(0xffff-32*46+21-45)
    ldi r17,hi8(0xffff-32*46+21-45)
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
    bst r17,7
    mul r17,r15
    add r0,r24
    movw r30,r0
    brts .Lfirst_rom
    ld r26,Z+
    nop
    rjmp .Lfirst_loaded
.Lfirst_rom:
    eor r31,r23
    lpm r26,Z+
    nop
.Lfirst_loaded:
    ld r16,X+
    brts .Lrom_pixel0
    rjmp .Lram_pixel0

.Lnext_rom:
    eor r31,r23
    out VIDEO,r17
    lpm r26,Z+
    ld r16,X+
.Lrom_pixel0:
    out VIDEO,r16
    ld r17,Y+
    bst r17,7
    ld r16,X
    out VIDEO,r16
    lpm r26,Z+
    ld r16,X+
    out VIDEO,r16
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
    add r30,r24
    brts .Lnext_rom
.Lnext_ram:
    nop
    nop
.Lram_out7:
    out VIDEO,r17
    ld r26,Z+
    ld r16,X+
    nop
.Lram_pixel0:
    out VIDEO,r16
    ld r17,Y+
    bst r17,7
    ld r16,X
    out VIDEO,r16
    ld r26,Z+
    ld r16,X+
    nop
    out VIDEO,r16
    mul r17,r15
    ld r16,X
    out VIDEO,r16
    ld r26,Z+
    ld r16,X+
    nop
    out VIDEO,r16
    ld r16,X
    ld r26,Z
    nop
    out VIDEO,r16
    ld r16,X+
    ld r17,X
    movw r30,r0
    out VIDEO,r16
    add r30,r24
    brts .Lnext_rom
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
