; 32-column ROM-only HUD, 44 cycles per eight pixels (mixed5/6 cadence).
; Precomputed aligned glyph pointers avoid per-tile multiply/bank selection.
; The ordinary timer-overflow trampoline restores Y and returns to the caller.
render_hud_line:
    push YL
    push YH
    ldi r16,lo8(0xffff-44*32+20-30)
    ldi r17,hi8(0xffff-44*32+20-30)
    sts _SFR_MEM_ADDR(TCNT1H),r17
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    ldi XH,hi8(palette)
    mov r24,r22
    lsl r24
    lsl r24
    ld ZL,Y+
    ld ZH,Y+
    or ZL,r24
    clr r2
    rjmp dd_hud_load_pixel0

dd_hud_pixel7:
    out VIDEO,r17
dd_hud_load_pixel0:
    lpm XL,Z+
    ld r16,X+
dd_hud_pixel0:
    out VIDEO,r16
    ld r20,Y+
    ld r16,X
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    out VIDEO,r16
    ld r21,Y+
    ld r16,X
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    out VIDEO,r16
    ld r16,X
    lpm XL,Z
    out VIDEO,r16
    ld r16,X+
    ld r17,X
    out VIDEO,r16
    movw ZL,r20
    or ZL,r24
    rjmp dd_hud_pixel7
