/* Sequential 2bpp SPI panorama, four per-tile palettes, six cycles/pixel.
 * Two 256-byte LUT pages per palette decode bits 7:6 and 5:4. Swapping XL
 * reuses those pages for bits 3:2 and 1:0. SPI runs concurrently at 24 cycles
 * per byte. Eight entry paths keep fine scrolling and tile boundaries exact.
 */
.section .bss
.balign 256
.global s240_lut
s240_lut: .space 2048
.section .text
#define S240_SPI _SFR_IO_ADDR(SPDR)
.global s240_render
s240_render:
    lds r16,s240_enabled
    tst r16
    brne 1f
    jmp s240_blank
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
    WAIT r16,1447
    clr r2
    ldi r16,3
    mov r11,r16
    ldi r16,lo8(s240_attributes)
    ldi r17,hi8(s240_attributes)
    movw r4,r16
    lds r6,s240_address+2
    lds r7,s240_address+1
    lds r12,s240_address
    ldi r16,216
    mov r8,r16
    ldi r16,8
    mov r9,r16
s240_line:
    cbi _SFR_IO_ADDR(PORTA),4
    out S240_SPI,r11
    movw YL,r4
    dec r9
    brne 1f
    ldi r16,8
    mov r9,r16
    ldi r16,31
    add r4,r16
    adc r5,r2
    rjmp 2f
1:  WAIT r19,6
2:  WAIT r19,6
    out S240_SPI,r12
    WAIT r19,16
    out S240_SPI,r7
    WAIT r19,16
    out S240_SPI,r6
    ldi r16,lo8(354)
    add r6,r16
    ldi r16,hi8(354)
    adc r7,r16
    adc r12,r2
    WAIT r19,8
    call hsync_pulse
    out S240_SPI,r2
    WAIT r19,16
    in XL,S240_SPI
    out S240_SPI,r2
    ld XH,Y+
    WAIT r19,16
    lds ZL,s240_entry
    lds ZH,s240_entry+1
    ijmp

/* Every path begins with the first byte in XL and the second byte ready in
 * SPDR. For a partial first byte, collect the second and begin the third now.
 * For phase 7, also preload the next tile's palette (phase 6 was skipped).
 */
.macro S240_PATH fine
.global s240_pixels_\fine
s240_pixels_\fine:
    .if (\fine & 3)
        in r10,S240_SPI
        out S240_SPI,r2
    .else
        nop
        nop
    .endif
    .if (\fine & 2)
        swap XL
    .else
        nop
    .endif
    .if (\fine & 1)
        inc XH
    .else
        nop
    .endif
    .if (\fine == 7)
        ld r17,Y+
    .else
        nop
        nop
    .endif
    WAIT r19,88
    ld r16,X
    out VIDEO,r16
    .set s240_i,0
    .rept 239
        .set s240_phase,((\fine+s240_i)&7)
        .if ((s240_phase & 3)==0)
            /* Read the next byte, then start the following one only if used. */
            .if (s240_i+4<240)
                in r10,S240_SPI
            .else
                nop
            .endif
            .if (s240_i+8<240)
                out S240_SPI,r2
            .else
                nop
            .endif
            inc XH
        .elseif ((s240_phase & 3)==1)
            swap XL
            dec XH
            nop
        .elseif (s240_phase==6)
            ld r17,Y+
            inc XH
        .elseif (s240_phase==2)
            nop
            nop
            inc XH
        .else
            mov XL,r10
            .if (s240_phase==7)
                mov XH,r17
            .else
                dec XH
            .endif
            nop
        .endif
        ld r16,X
        out VIDEO,r16
        .set s240_i,s240_i+1
    .endr
    WAIT r19,5
    out VIDEO,r2
    jmp s240_line_end
.endm
S240_PATH 0
S240_PATH 1
S240_PATH 2
S240_PATH 3
S240_PATH 4
S240_PATH 5
S240_PATH 6
S240_PATH 7

s240_line_end:
    sbi _SFR_IO_ADDR(PORTA),4
    dec r8
    breq s240_end
    jmp s240_line
s240_end:
    WAIT r19,17
    clr r1
    jmp text_frame_end
.global s240_blank
s240_blank:
    WAIT r16,800
    WAIT r16,744
    ldi r16,216
    mov r8,r16
    clr r1
    out VIDEO,r1
s240_blank_line:
    call hsync_pulse
    dec r8
    breq s240_blank_end
    WAIT r19,800
    WAIT r19,847-(AUDIO_OUT_HSYNC_CYCLES-141)
    rjmp s240_blank_line
s240_blank_end:
    WAIT r19,800
    WAIT r19,797-(AUDIO_OUT_HSYNC_CYCLES-141)
    jmp text_frame_end

.section .progmem.data.s240_entries,"a",@progbits
.global s240_entries
s240_entries:
.word pm(s240_pixels_0),pm(s240_pixels_1),pm(s240_pixels_2),pm(s240_pixels_3)
.word pm(s240_pixels_4),pm(s240_pixels_5),pm(s240_pixels_6),pm(s240_pixels_7)
.section .text
