/* Foreground sprite-only actors. Scratch image and twelve destination cells
 * live in the borrowed pair LUT; never in persistent gameplay RAM. */
#if !GAUNTLET_TAS_COMPAT
#include "dragon_presentation.h"
.section .text.SpecialDraw,"ax",@progbits
.global SpecialDraw
.type SpecialDraw,@function
SpecialDraw:
    lds r24,dragon_scene
    tst r24
    breq .Lspecial_world
    cpi r24,DRAGON_EXPLOSION_FIELDS+1
    brsh .Lspecial_empty
    ldi r24,19
    rjmp 1f
.Lspecial_world:
    ldi r24,lo8(11824)
    ldi r25,hi8(11824)
    call SpiReadByte0
    tst r24
    brne 1f
.Lspecial_empty:
    ret
1:  ldi r26,8
    clr r27
    ldi r30,lo8(pm(.Lspecial_start))
    ldi r31,hi8(pm(.Lspecial_start))
    jmp __prologue_saves__
.Lspecial_start:
    ldi r26,1
    sts pair_lut_dirty,r26
    mov r2,r24
    mov r3,r24
    mov r22,r24
    clr r23
    lds r24,dragon_scene
    clr r25
    tst r24
    brne 2f
    lds r24,monster_tick
    lds r25,monster_tick+1
2:
    call __udivmodhi4
    mov r4,r24
.Lspecial_loop:
    lds r24,dragon_scene
    tst r24
    breq .Lspecial_actor
    mov r24,r4
    ldi r18,3
    mul r24,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-(117746-65536+384))
    sbci r25,hi8(-(117746-65536+384))
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ldi r20,3
    call SpiReadSmall1
    lds r24,dragon_scene
    dec r24
    ldd r18,Y+1
    sub r24,r18
    cpi r24,28
    brlo 2f
    rjmp .Lspecial_next
2:  lsr r24
    lsr r24
    mov r6,r24
    clr r5
    ldi r24,16
    mov r7,r24
    ldd r24,Y+2
    clr r25
    subi r24,lo8(-176)
    sbci r25,hi8(-176)
    movw r8,r24
    ldd r24,Y+3
    clr r25
    subi r24,lo8(-144)
    sbci r25,hi8(-144)
    movw r10,r24
    rjmp .Lspecial_visible
.Lspecial_actor:
    mov r24,r4
    clr r25
    subi r24,lo8(-11825)
    sbci r25,hi8(-11825)
    call SpiReadByte0
    mov r13,r24
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    call Get
    ldd r24,Y+1
    ldi r18,8
    mul r24,r18
    movw r8,r0
    ldd r24,Y+2
    mul r24,r18
    movw r10,r0
    clr r1
    ldi r24,16
    mov r7,r24
    ldd r24,Y+3
    ldd r6,Y+4
    clr r5
    cpi r24,25
    brne 1f
    rjmp .Lspecial_visible
1:
    inc r5
    cpi r24,27
    breq .Lspecial_dragon
    inc r5
    mov r24,r13
    clr r25
    subi r24,lo8(-15808)
    sbci r25,hi8(-15808)
    call SpiReadByte0
    cpi r24,75
    breq 1f
    rjmp .Lspecial_next
1:  mov r24,r13
    clr r25
    subi r24,lo8(-(97088+0x480))
    sbci r25,hi8(-(97088+0x480))
    call SpiReadByte1
    lsl r24
    clr r25
    rol r25
    movw r8,r24
    mov r24,r13
    clr r25
    subi r24,lo8(-(97088+0x500))
    sbci r25,hi8(-(97088+0x500))
    call SpiReadByte1
    lsl r24
    clr r25
    rol r25
    movw r10,r24
    clr r6
    rjmp .Lspecial_visible
.Lspecial_dragon:
    mov r14,r6
    mov r24,r6
    andi r24,7
    mov r15,r24
    lsl r24
    mov r6,r24
    mov r24,r14
    andi r24,248
    breq 1f
    lds r24,game_frame
    lsr r24
    cp r24,r13
    brne 2f
1:  inc r6
2:  ldi r24,24
    mov r7,r24
    mov r24,r15
    clr r25
    subi r24,lo8(-(117746-65536+9))
    sbci r25,hi8(-(117746-65536+9))
    call SpiReadByte1
    rcall .Lspecial_sign
    add r8,r24
    adc r9,r25
    mov r24,r15
    clr r25
    subi r24,lo8(-(117746-65536+16))
    sbci r25,hi8(-(117746-65536+16))
    call SpiReadByte1
    rcall .Lspecial_sign
    adiw r24,1
    add r10,r24
    adc r11,r25
.Lspecial_visible:
    lds r24,cached_x
    ldi r18,8
    mul r24,r18
    movw r22,r0
    clr r1
    movw r24,r8
    sub r24,r22
    sbc r25,r23
    adiw r24,16
    andi r25,1
    cpi r24,8
    ldi r18,1
    cpc r25,r18
    brlo 1f
    rjmp .Lspecial_next
1:  add r24,r22
    adc r25,r23
    subi r24,lo8(-(512-16))
    sbci r25,hi8(-(512-16))
    movw r8,r24
    lds r24,cached_y
    inc r24
    ldi r18,8
    mul r24,r18
    movw r22,r0
    clr r1
    movw r24,r10
    add r24,r7
    adc r25,r1
    sbiw r24,1
    cp r24,r22
    cpc r25,r23
    brlo .Lspecial_skip
    subi r22,lo8(-192)
    sbci r23,hi8(-192)
    cp r10,r22
    cpc r11,r23
    brlo .Lspecial_draw
.Lspecial_skip:
    rjmp .Lspecial_next
.Lspecial_draw:
#if GAUNTLET_DEADLINE_YIELD || !defined(GAUNTLET_DEADLINE_YIELD)
    ldi r24,12
    call RenderCheckpoint
    cpse r24,r1
    call RenderResume
#endif
    rcall .Lspecial_tables
    ldi r16,255
    ldi r17,255
    mov r24,r5
    cpi r24,1
    brne .Lspecial_slots
    mov r22,r6
    lsl r22
    clr r23
    subi r22,lo8(-(117746-65536+2065))
    sbci r23,hi8(-(117746-65536+2065))
    ldi r24,1
    call SpiRamReadU16
    movw r16,r24
.Lspecial_slots:
    movw r24,r8
    movw r22,r10
    mov r20,r7
    ldi r18,lo8(s240_pair_lut+240)
    ldi r19,hi8(s240_pair_lut+240)
    call HeroSlotsMasked
    mov r24,r5
    cpi r24,2
    breq .Lspecial_power
    mov r24,r6
    tst r5
    breq 1f
    subi r24,-9
1:  clr r25
    subi r24,lo8(-(117746-65536+32))
    sbci r25,hi8(-(117746-65536+32))
    call SpiReadByte1
    mov r12,r24
    andi r24,127
    ldi r18,64
    tst r5
    breq 1f
    ldi r18,96
1:  mul r24,r18
    movw r14,r0
    clr r1
    ldi r24,lo8(117746-65536+64)
    ldi r25,hi8(117746-65536+64)
    tst r5
    breq 1f
    ldi r24,lo8(117746-65536+512)
    ldi r25,hi8(117746-65536+512)
1:  add r14,r24
    adc r15,r25
    rjmp .Lspecial_pixels
.Lspecial_power:
    clr r12
    ldi r24,lo8(117746-65536+1280)
    ldi r25,hi8(117746-65536+1280)
    movw r14,r24
.Lspecial_pixels:
    mov r24,r5
    lsl r24
    lsl r24
    clr r25
    subi r24,lo8(-(119883-65536))
    sbci r25,hi8(-(119883-65536))
    ldi r22,lo8(s240_pair_lut+252)
    ldi r23,hi8(s240_pair_lut+252)
    ldi r20,4
    call SpiReadSmall1
    movw r24,r14
    ldi r22,lo8(s240_pair_lut)
    ldi r23,hi8(s240_pair_lut)
    mov r20,r7
    lsl r20
    lsl r20
    call SpiReadSmall1
    ldi r24,lo8(s240_pair_lut)
    ldi r25,hi8(s240_pair_lut)
    ldi r22,lo8(s240_pair_lut+252)
    ldi r23,hi8(s240_pair_lut+252)
    mov r20,r7
    lsl r20
    lsl r20
    call SpecialPixels
    sbrs r12,7
    rjmp 1f
    ldi r24,lo8(s240_pair_lut)
    ldi r25,hi8(s240_pair_lut)
    mov r22,r7
    call SpecialMirror
1:  ldi r24,lo8(s240_pair_lut)
    ldi r25,hi8(s240_pair_lut)
    ldi r22,lo8(s240_pair_lut+240)
    ldi r23,hi8(s240_pair_lut+240)
    mov r20,r8
    andi r20,7
    mov r18,r10
    andi r18,7
    clr r16
    mov r14,r7
    call ComposeHeroRows
    rcall .Lspecial_reset
.Lspecial_next:
    inc r4
    cp r4,r2
    brlo 1f
    clr r4
1:  dec r3
    breq .Lspecial_done
    rjmp .Lspecial_loop
.Lspecial_done:
    rcall .Lspecial_tables
    adiw r28,8
    ldi r30,18
    jmp __epilogue_restores__
.Lspecial_tables:
    ldi r24,lo8(126912-65536)
    ldi r25,hi8(126912-65536)
    ldi r22,lo8(s240_pair_lut+160)
    ldi r23,hi8(s240_pair_lut+160)
    ldi r20,64
    call SpiReadSmall1
.Lspecial_reset:
    sts s240_pair_lut+153,r1
    sts s240_pair_lut+155,r1
    ret
.Lspecial_sign:
    clr r25
    sbrc r24,7
    dec r25
    ret
.size SpecialDraw,.-SpecialDraw
#endif
