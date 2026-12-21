#include <avr/io.h>
#include "frontend_data.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.FrontLoad,"ax",@progbits
.global FrontLoad
.type FrontLoad,@function
FrontLoad:
    ldi r26,49
    clr r27
    ldi r30,lo8(pm(.Lfront_start))
    ldi r31,hi8(pm(.Lfront_start))
    jmp __prologue_saves__
.Lfront_start:
    mov r2,r24
    mov r3,r22
    lds r24,s240_address+1
    lds r25,s240_address+2
    or r24,r25
    ldi r24,0
    ldi r25,0
    brne 1f
    ldi r24,lo8(FRONT_BUFFER)
    ldi r25,hi8(FRONT_BUFFER)
1:  movw r4,r24
    movw r14,r24
    ldi r24,lo8(FRONT_RECORD)
    mul r2,r24
    movw r6,r0
    ldi r24,hi8(FRONT_RECORD)
    mul r2,r24
    add r7,r0
    mov r8,r1
    clr r1
    adc r8,r1
    ldi r24,lo8(FRONT_ARCHIVE+16)
    ldi r25,hi8(FRONT_ARCHIVE+16)
    add r6,r24
    adc r7,r25
    adc r8,r1
    movw r12,r6
    ldi r24,32
    add r12,r24
    adc r13,r1
    ldi r16,lo8(FRONT_MAP)
    ldi r17,hi8(FRONT_MAP)
    clr r9
.Lfront_row:
    rcall .Lfront_yield
    tst r3
    breq 1f
    mov r24,r9
    cpi r24,12
    brsh 1f
    subi r24,-3
    clr r22
    call FrontWipeRow
1:  clr r10
.Lfront_tile:
    mov r24,r10
    cpi r24,15
    brne 1f
    rcall .Lfront_yield
1:  mov r24,r8
    movw r22,r12
    movw r20,r28
    subi r20,lo8(-48)
    sbci r21,hi8(-48)
    ldi r18,2
    call SpiReadSmall
    ldi r24,2
    add r12,r24
    adc r13,r1
    ldd r24,Y+48
    ldd r25,Y+49
    sbrs r25,7
    rjmp .Lfront_pixels
    lsl r24
    lsl r24
    subi r24,-96
    rcall .Lfront_descriptor
    movw r24,r28
    adiw r24,1
    clr r22
    clr r23
    ldi r20,16
    clr r21
    call memset
    rjmp .Lfront_write
.Lfront_pixels:
    mov r18,r24
    mov r24,r25
    swap r24
    andi r24,15
    inc r24
    rcall .Lfront_descriptor
    mov r24,r18
    /* Low twelve bits index sixteen-byte packed tiles in bank one. */
    swap r25
    andi r25,240
    mov r18,r24
    swap r18
    andi r18,15
    or r25,r18
    swap r24
    andi r24,240
    subi r24,lo8(-FRONT_TILE_BANK)
    sbci r25,hi8(-FRONT_TILE_BANK)
    movw r22,r28
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    ldi r20,16
    call SpiReadSmall1
.Lfront_write:
    movw r24,r14
    movw r22,r28
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call GuiWriteTile
    ldi r24,2
    add r14,r24
    adc r15,r1
    inc r10
    mov r24,r10
    cpi r24,30
    breq 2f
    rjmp .Lfront_tile
2:  ldd r24,Y+46
    std Y+47,r24
    movw r24,r16
    movw r22,r28
    subi r22,lo8(-17)
    sbci r23,hi8(-17)
    ldi r20,31
    call SpiWriteSmall0
    subi r16,lo8(-31)
    sbci r17,hi8(-31)
    ldi r24,lo8(436)
    ldi r25,hi8(436)
    add r14,r24
    adc r15,r25
    inc r9
    mov r24,r9
    cpi r24,28
    breq 3f
    rjmp .Lfront_row
3:  lds r24,s240_enabled
    tst r24
    breq 4f
    call WaitFrame
4:
.global gauntlet_front_swap_begin
gauntlet_front_swap_begin:
    movw r22,r6
    mov r24,r8
    clr r25
    tst r2
    brne 5f
    ldi r22,lo8(FRONT_CYCLES)
    ldi r23,hi8(FRONT_CYCLES)
    ldi r24,hh8(FRONT_CYCLES)
5:  call FrontPalette
    movw r22,r6
    mov r24,r8
    clr r25
    subi r22,lo8(-1712)
    sbci r23,hi8(-1712)
    sbci r24,hh8(-1712)
    call GuiReadTiles
    ldi r24,lo8(FRONT_MAP)
    ldi r25,hi8(FRONT_MAP)
    call GuiReadMap
    ldi r16,3
.Lfront_cover:
    tst r3
    breq .Lfront_reset
    mov r24,r16
    clr r22
    call FrontWipeRow
    inc r16
    cpi r16,15
    brlo .Lfront_cover
.Lfront_reset:
    ldi r24,1
    cp r2,r24
    brne 1f
    ldi r30,lo8(s240_map_rows+6)
    ldi r31,hi8(s240_map_rows+6)
    lpm r24,Z+
    lpm r25,Z
    adiw r24,7
    ldi r22,192
    clr r23
    ldi r20,16
    clr r21
    call memset
1:
#if GAUNTLET_WRAP_RENDERER
    sts w_delta,r1
#endif
    sts s240_x,r1
    sts s240_x+1,r1
    sts s240_y,r1
    sts s240_y+1,r1
    sts s240_fine,r1
    sts s240_yfine,r1
    sts s240_stride_hi,r1
    ldi r24,62
    sts s240_stride_lo,r24
    sts s240_address,r1
    sts s240_address+1,r5
    sts s240_address+2,r4
    call ResetSpriteCache
    call GameAudioStart
    sts SpeechEnabled,r1
    call ApuSilence
.global gauntlet_front_swap_end
gauntlet_front_swap_end:
    ldi r16,15
.Lfront_reveal:
    tst r3
    breq .Lfront_enable
    call WaitFrame
    call WaitFrame
    dec r16
    mov r24,r16
    ldi r22,1
    call FrontWipeRow
    cpi r16,3
    brne .Lfront_reveal
.Lfront_enable:
    lds r24,s240_enabled
    tst r24
    brne .Lfront_done
    ldi r24,20
    ldi r22,224
    call PresentScreen
.Lfront_done:
    adiw r28,49
    ldi r30,18
    jmp __epilogue_restores__
.Lfront_yield:
    lds r24,s240_enabled
    tst r24
    breq 1f
    call WaitFrame
    ldi r24,1
    jmp GameAudioTick
1:  ret
.Lfront_descriptor:
    movw r30,r28
    adiw r30,17
    add r30,r10
    adc r31,r1
    st Z,r24
    ret
.size FrontLoad,.-FrontLoad
#endif
