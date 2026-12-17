/* 26 x 3 full-width direct-DAC tiles, stored with a 28-tile row stride;
 * the final all-black row is omitted.
 * Shared 8-pixel rows keep native SMS icons affordable in flash. Each cell
 * takes 53 clocks, with pixel periods 7,7,6,7,7,6,6,7. No SPI access. */
.global wolf_hud_begin,wolf_hud_line,wolf_hud_pixels,wolf_hud_line_end
wolf_hud_begin:
    clr r15
    clr r17
    ldi r18,23
    ldi r16,8
    mov r14,r16
wolf_hud_line:
    call hsync_pulse
    /* Tile row address shared by all columns. */
    mov r20,r17
    andi r20,7
    ldi ZL,lo8(wolf_hud_indices)
    ldi ZH,hi8(wolf_hud_indices)
    add ZL,r20
    adc ZH,r1
    movw r10,r30
    /* SRAM tilemap row, latched front page. Foreground cannot publish
     * another page while this full-frame ISR owns the CPU. */
    mov r20,r17
    lsr r20
    lsr r20
    lsr r20
    ldi r21,28
    mul r20,r21
    lds r20,wolf_hud_front
    tst r20
    breq .Lhud_page0
    ldi XL,lo8(wolf_hud1)
    ldi XH,hi8(wolf_hud1)
    rjmp .Lhud_page_ready
.Lhud_page0:
    ldi XL,lo8(wolf_hud0)
    ldi XH,hi8(wolf_hud0)
    nop
.Lhud_page_ready:
    add XL,r0
    adc XH,r1
    ld r20,X+
    mul r20,r14
    movw r30,r10
    add ZL,r0
    adc ZH,r1
    lpm r20,Z
    mul r20,r14
    movw r30,r0
    subi ZH,hi8(-(wolf_hud_rows))
    lpm r2,Z+
    lpm r3,Z+
    lpm r4,Z+
    lpm r5,Z+
    lpm r6,Z+
    lpm r7,Z+
    lpm r8,Z+
    lpm r9,Z+
    ldi r16,26
    WAIT r19,33
wolf_hud_pixels:
    out VIDEO_PORT,r2
    ld r20,X+
    mul r20,r14
    movw r30,r10
    add ZL,r0
    out VIDEO_PORT,r3
    adc ZH,r1
    lpm r20,Z
    mul r20,r14
    out VIDEO_PORT,r4
    movw r30,r0
    subi ZH,hi8(-(wolf_hud_rows))
    lpm r2,Z+
    out VIDEO_PORT,r5
    lpm r3,Z+
    lpm r4,Z+
    out VIDEO_PORT,r6
    lpm r5,Z+
    lpm r6,Z+
    out VIDEO_PORT,r7
    lpm r7,Z+
    nop
    nop
    out VIDEO_PORT,r8
    lpm r8,Z+
    nop
    nop
    out VIDEO_PORT,r9
    lpm r9,Z+
    dec r16
    brne wolf_hud_pixels
    nop
    out VIDEO_PORT,r15
wolf_hud_line_end:
    clr r1
    inc r17
    dec r18
    breq .Lhud_finish
    WAIT r19,108
    jmp wolf_hud_line
.Lhud_finish:
    WAIT r19,110
    call hsync_pulse
    jmp WolfFinish
