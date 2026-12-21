/* MegaBomber INTRO: compact 8x8 Mode-1 raster, based on the Uzebox Mode 1 ABI. */
.global vram
.global SetTile
.global ClearVram
.global SetFont
.global SetFontTable

.section .bss
vram:            .space VRAM_SIZE
font_table_lo:   .space 1
font_table_hi:   .space 1

.section .text
sub_video_mode1:
#ifdef MEGABOMBER_LOADING_TEST
    ; Pass 312 deliberately uses the original fixed-height Mode-1 entry path.
    ; This removes all runtime raster changes from the diagnostic equation.
    WAIT r19,1347
#else
    ; Normal BASE path retains runtime line-count support for later work.
    WAIT r19,1334
#endif
    ldi YL,lo8(vram)
    ldi YH,hi8(vram)
#ifdef MEGABOMBER_LOADING_TEST
    ldi r16,SCREEN_TILES_V*TILE_HEIGHT
#else
    lds r16,render_lines_count
#endif
    mov r10,r16
    clr r22
    ldi r23,TILE_WIDTH
next_tile_line:
    rcall hsync_pulse
    WAIT r19,HSYNC_USABLE_CYCLES - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT
    call render_tile_line
    WAIT r19,51 - CENTER_ADJUSTMENT
    dec r10
    breq frame_end
    lpm
    inc r22
    cpi r22,TILE_HEIGHT
    breq next_tile_row
    WAIT r19,10
    rjmp next_tile_line
next_tile_row:
    clr r22
    clr r0
    ldi r19,VRAM_TILES_H*2
    add YL,r19
    adc YH,r0
    lpm
    nop
    rjmp next_tile_line
frame_end:
    WAIT r19,17
    rcall hsync_pulse

    ; This project carries the older Uzebox kernel ABI: field/frame state and
    ; WaitVsync() use curr_field/curr_frame/vsync_flag, not newer sync_flags.
    ldi r17,1
    lds r16,curr_field
    eor r16,r17
    sts curr_field,r16

    lds r18,curr_frame
#if MODE1_FAST_VSYNC == 0
    tst r16
    breq .+2
#endif
    eor r18,r17
    sts curr_frame,r18

    ldi ZL,1
    sts vsync_flag,ZL

    ; clear any pending timer interrupt before returning to the sync engine
    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    clr r1
    ret

render_tile_line:
    movw XL,YL
    ld r20,X+
    ld r21,X+
    mul r22,r23
    movw r24,r0
    add r20,r24
    adc r21,r25
    movw ZL,r20
    ldi r18,SCREEN_TILES_H
mode1_loop:
    lpm r16,Z+
    out VIDEO_PORT,r16
    ld r20,X+
    lpm r16,Z+
    out VIDEO_PORT,r16
    ld r21,X+
    lpm r16,Z+
    out VIDEO_PORT,r16
    rjmp .
    lpm r16,Z+
    out VIDEO_PORT,r16
    add r20,r24
    adc r21,r25
    lpm r16,Z+
    out VIDEO_PORT,r16
    lpm r16,Z+
    rjmp .
    out VIDEO_PORT,r16
    lpm r16,Z+
    rjmp .
    out VIDEO_PORT,r16
    lpm r16,Z+
    movw ZL,r20
    dec r18
    out VIDEO_PORT,r16
    brne mode1_loop
    lpm
    clr r16
    out VIDEO_PORT,r16
    ret

.section .text.ClearVram
ClearVram:
    ldi r30,lo8(VRAM_TILES_H*VRAM_TILES_V)
    ldi r31,hi8(VRAM_TILES_H*VRAM_TILES_V)
    ldi XL,lo8(vram)
    ldi XH,hi8(vram)
    lds r22,font_table_lo
    lds r23,font_table_hi
fill_vram_loop:
    st X+,r22
    st X+,r23
    sbiw r30,1
    brne fill_vram_loop
    clr r1
    ret

.section .text.SetFont
SetFont:
    clr r25
    clr r21
    ldi r18,VRAM_TILES_H
    lsl r18
    mul r22,r18
    lsl r24
    add r0,r24
    adc r1,r25
    ldi XL,lo8(vram)
    ldi XH,hi8(vram)
    add XL,r0
    adc XH,r1
    lds r22,font_table_lo
    lds r23,font_table_hi
    ldi r18,(TILE_WIDTH*TILE_HEIGHT)
    mul r20,r18
    add r22,r0
    adc r23,r1
    st X+,r22
    st X,r23
    clr r1
    ret

.section .text.SetTile
SetTile:
    clr r25
    clr r23
    ldi r18,VRAM_TILES_H
    lsl r18
    mul r22,r18
    lsl r24
    add r0,r24
    adc r1,r25
    ldi XL,lo8(vram)
    ldi XH,hi8(vram)
    add XL,r0
    adc XH,r1
    lds r22,tile_table_lo
    lds r23,tile_table_hi
    ldi r18,(TILE_WIDTH*TILE_HEIGHT)
    mul r20,r18
    add r22,r0
    adc r23,r1
    mul r21,r18
    add r23,r0
    st X+,r22
    st X,r23
    clr r1
    ret

.section .text.SetFontTable
SetFontTable:
    sts font_table_lo,r24
    sts font_table_hi,r25
    ret

