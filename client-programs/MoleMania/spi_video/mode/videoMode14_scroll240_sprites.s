/* Mode-13-style direct pair lookup. Each RAM tile owns four bytes in each
 * of eight 256-byte row pages (32 bytes total); descriptors share the gaps.
 * No limit on RAM tiles per scanline beyond the frame's 48-tile physical pool. */
#if SMB3_GAME
/* Fixed-address, zero-initialized renderer SRAM; do not store 3,328 zero
 * bytes in application flash. The linker reserves 0x100..0xdff here. */
.section .s240_memory,"aw",@nobits
#else
.section .data
#endif
.balign 256
.global s240_lut,s240_pair_lut,s240_workspace,s240_cache
s240_lut: .space 1024
s240_pair_lut: .space 257
s240_workspace: .space 2047
#if SMB3_GAME
.section .init3,"ax",@progbits
    ldi r26,lo8(s240_lut)
    ldi r27,hi8(s240_lut)
    ldi r24,lo8(s240_workspace+2047)
    ldi r25,hi8(s240_workspace+2047)
1:  st X+,r1
    cp r26,r24
    cpc r27,r25
    brne 1b
/* Fall through into the normal CRT data/bss initialization. */
.set s240_cache,s240_workspace+95
.global s240_extra_map
.set s240_extra_map,s240_workspace
#else
.set s240_cache,s240_workspace+63
.global s240_extra_map
s240_extra_map: .space 248
#endif
.section .progmem.data.s240_map_rows,"a",@progbits
.global s240_map_rows
s240_map_rows:
#if SMB3_GAME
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
#if SMB3_GAME
.word s240_bottom_map
.section .bss.s240_bottom_map,"aw",@nobits
.global s240_bottom_map
s240_bottom_map: .space 31
.section .progmem.data.s240_map_rows,"a",@progbits
#endif
.word s240_workspace /* harmless guard after final tile band */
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
    WAIT r16,1504
    clr r2
    clr r13
    lds r14,s240_fine_y
    ldi r16,3
    mov r11,r16
    ldi r16,lo8(s240_workspace)
    ldi r17,hi8(s240_workspace)
    movw r4,r16
    lds r6,s240_address+2
    lds r7,s240_address+1
    lds r12,s240_address
    ldi r16,192
    mov r8,r16
    ldi r16,8
    sub r16,r14
    mov r9,r16
    ldi r16,1<<TOIE1
    sts _SFR_MEM_ADDR(TIMSK1),r16
    ldi r16,1<<CS10
    sts _SFR_MEM_ADDR(TCCR1B),r16
s240_line:
#if SMB3_GAME
    call s240_hsync_spi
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
#if !SMB3_GAME
    WAIT r25,8
    out S240_SPI,r12
    WAIT r25,16
    out S240_SPI,r7
    WAIT r25,16
    out S240_SPI,r6
#endif
#if SMB3_GAME
    lds r16,s240_stride_lo
#else
    ldi r16,lo8(354)
#endif
    add r6,r16
#if SMB3_GAME
    lds r16,s240_stride_hi
#else
    ldi r16,hi8(354)
#endif
    adc r7,r16
    adc r12,r2
#if SMB3_GAME
    /* 256-row circular cache: subtract its 48 KiB at the wrap.
     * Every path consumes 19 cycles. Two porch clocks moved to the end of
     * the line for the SPI PCM hook; pixel position and period stay fixed. */
    ldi r16,0x58
    cp r7,r16
    brne .Lnowrapshort
    ldi r16,1
    cp r12,r16
    brne .Lnowraplong
    ldi r16,0xc0
    sub r7,r16
    sbc r12,r2
    WAIT r25,8
    rjmp .Lwrapdone
.Lnowrapshort:
    WAIT r25,13
    rjmp .Lwrapdone
.Lnowraplong:
    WAIT r25,12
.Lwrapdone:
#else
    WAIT r25,11
#endif
    out S240_SPI,r2
    WAIT r25,16
    in XL,S240_SPI
    out S240_SPI,r2
    lds r21,s240_fine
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
    ldi r16,(1<<OCF1B)+(1<<OCF1A)+(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r16
    ldi r16,hi8(65536-1461)
    sts _SFR_MEM_ADDR(TCNT1H),r16
    ldi r16,lo8(65536-1461)
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    ijmp

#include "../default/scroll240sprites/generated.s"

.global s240_overflow
s240_overflow:
    out VIDEO,r2
    pop r0
    pop r0
    lds r16,_SFR_MEM_ADDR(TCNT1L)
    sbrc r16,0
    rjmp .
    cli
    /* No pending SPI transfer may be interrupted by deasserting CS. */
    WAIT r25,16
    sbi _SFR_IO_ADDR(PORTA),4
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
2:  dec r8
    breq s240_end
#if SMB3_GAME
    WAIT r25,15
#else
    WAIT r25,16
#endif
    jmp s240_line
s240_end:
#if SMB3_GAME
    nop
    nop
#endif
    clr r1
    jmp text_frame_end
.global s240_blank
s240_blank:
    WAIT r16,800
    WAIT r16,744
    ldi r16,192
    mov r8,r16
    clr r1
    out VIDEO,r1
s240_blank_line:
    call hsync_pulse
    dec r8
    breq s240_blank_end
    WAIT r25,800
    WAIT r25,847-(AUDIO_OUT_HSYNC_CYCLES-141)+8*SMB3_GAME
    rjmp s240_blank_line
s240_blank_end:
    WAIT r25,800
    WAIT r25,831-(AUDIO_OUT_HSYNC_CYCLES-141)+9*SMB3_GAME
    jmp text_frame_end
