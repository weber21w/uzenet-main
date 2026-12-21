/* Sequential 4bpp SPI framebuffer. Each SPI byte supplies two pixels at
 * nine CPU cycles/pixel. All command/address traffic is outside active video.
 * The palette of each 8x8 cell supplies four BG and three OBJ colors. */
#define SPI_DATA _SFR_IO_ADDR(SPDR)
.macro LIVE_PAIR palette, next, phase, last=0
    mov XL,r10
    swap XL
    andi XL,15
    or XL,\palette
    ld r16,X
    out VIDEO,r16
    .if \phase == 1
        ld \next,Y+
        andi \next,7
    .elseif \phase == 2
        swap \next
        ori \next,lo8(live_palette)
        nop
    .else
        nop
        nop
        nop
    .endif
    mov XL,r10
    andi XL,15
    or XL,\palette
    ld r16,X
    out VIDEO,r16
    .if \last
        /* No unused transfer may cross CS into the next line's command. */
        nop
        nop
    .else
        in r10,SPI_DATA
        out SPI_DATA,r2
    .endif
.endm
.macro LIVE_CELL palette, next, last=0
    LIVE_PAIR \palette,\next,0
    LIVE_PAIR \palette,\next,1
    LIVE_PAIR \palette,\next,2
    LIVE_PAIR \palette,\next,0,\last
.endm

live_render:
    lds r16,live_busy
    tst r16
    breq 1f
    lds r16,live_missed
    inc r16
    sts live_missed,r16
    /* A missed preparation deadline gives a blank frame, never steals SPI
     * from the interrupted main loop. Exposed to the emulator regression. */
    jmp live_blank
1:
    lds r16,live_frames
    lds r17,live_frames+1
    subi r16,255
    sbci r17,255
    sts live_frames,r16
    sts live_frames+1,r17
#if COMBAT
    WAIT r16,1442 - (AUDIO_OUT_HSYNC_CYCLES - 213)
#else
    WAIT r16,1447
#endif
    clr r2
    ldi r16,1
    mov r3,r16
    ldi r16,3
    mov r11,r16
    ldi r16,lo8(attributes)
    ldi r17,hi8(attributes)
    movw r4,r16
#if COMBAT
    lds r16,live_stride
    mov r12,r16
    lds r16,live_origin
    lds r17,live_origin+1
#else
    ldi r16,0
    ldi r17,0x20
#endif
    movw r6,r16
    ldi r16,SCREEN_TILES_V*8
    mov r8,r16
    clr r9
live_line:
    cbi _SFR_IO_ADDR(PORTA),4
    out SPI_DATA,r11
    movw YL,r4
    ldi XH,hi8(live_palette)
    ld r17,Y+
    andi r17,7
    swap r17
    ori r17,lo8(live_palette)
    WAIT r19,9
    out SPI_DATA,r3
    WAIT r19,16
    out SPI_DATA,r7
    WAIT r19,16
    out SPI_DATA,r6
#if COMBAT
    add r6,r12
    nop
#else
    ldi r16,80
    add r6,r16
#endif
    adc r7,r2
    inc r9
    mov r16,r9
    andi r16,7
    brne 2f
    ldi r16,20
    add r4,r16
    adc r5,r2
    rjmp 3f
2:
    WAIT r16,4
3:
    WAIT r19,4
    out SPI_DATA,r2
    call hsync_pulse
    /* First active DAC output is calibrated by the linked-instruction test. */
#if COMBAT
    /* Select the following line's HUD address after HSYNC, where there is
       room for the extra work without moving the sync or first pixel. */
    mov r16,r9
    andi r16,0xf7
    cpi r16,128
    brne 4f
    sbrc r9,3
    rjmp live_banner_line
    ldi r16,0
    mov r6,r16
    ldi r16,0x48
    mov r7,r16
    ldi r16,80
    mov r12,r16
    WAIT r19,5
    rjmp 5f
live_banner_line:
    lds r16,live_banner
    tst r16
    breq live_no_banner
    mov r7,r16
    clr r6
    ldi r16,lo8(banner_attributes)
    mov r4,r16
    ldi r16,hi8(banner_attributes)
    mov r5,r16
    rjmp 5f
live_no_banner:
    WAIT r19,5
    rjmp 5f
4:  WAIT r19,14
5:
#else
    WAIT r19,131 - (AUDIO_OUT_HSYNC_CYCLES - 141)
#endif
    in r10,SPI_DATA
    out SPI_DATA,r2
    .rept 9
        LIVE_CELL r17,r18
        LIVE_CELL r18,r17
    .endr
    LIVE_CELL r17,r18
    LIVE_CELL r18,r17,1
    WAIT r19,6
    out VIDEO,r2
    sbi _SFR_IO_ADDR(PORTA),4
    dec r8
    breq live_end
    rjmp live_line
live_end:
    WAIT r19,20
    clr r1
    jmp text_frame_end

live_blank:
    WAIT r16,800
    WAIT r16,744
    ldi r16,SCREEN_TILES_V*8
    mov r8,r16
    clr r1
    out VIDEO,r1
live_blank_line:
    call hsync_pulse
    dec r8
    breq live_blank_end
    WAIT r19,800
    WAIT r19,853 - (AUDIO_OUT_HSYNC_CYCLES - 141)
    rjmp live_blank_line
live_blank_end:
    WAIT r19,800
    WAIT r19,803 - (AUDIO_OUT_HSYNC_CYCLES - 141)
    jmp text_frame_end
