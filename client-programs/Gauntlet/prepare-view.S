#include <avr/io.h>
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
#ifndef GAUNTLET_DEADLINE_YIELD
#define GAUNTLET_DEADLINE_YIELD 1
#endif
.section .text.Prepare,"ax",@progbits
.global Prepare
.type Prepare,@function
Prepare:
    push r16
    push r17
    lds r24,s240_x
    lds r25,s240_x+1
    .rept 3
    lsr r25
    ror r24
    .endr
    mov r16,r24
    lds r24,s240_y
    lds r25,s240_y+1
    .rept 3
    lsr r25
    ror r24
    .endr
    mov r17,r24
    lds r24,cached_x
    cp r24,r16
    brne 1f
    lds r24,cached_y
    cp r24,r17
    breq 2f
1:
#if GAUNTLET_DEADLINE_YIELD
    ldi r24,8
    lds r25,cached_x
    cpi r25,255
    brne 3f
    ldi r24,16
3:  call RenderCheckpoint
#endif
    mov r24,r16
    mov r22,r17
    call DescriptorWindow
2:  pop r17
    pop r16
    lds r20,s240_x
    lds r21,s240_x+1
    movw r18,r20
    .rept 2
    lsr r19
    ror r18
    .endr
#if GAUNTLET_WRAP_RENDERER
    sts w_delta,r1
    cpi r20,lo8(273)
    ldi r24,hi8(273)
    cpc r21,r24
    brsh 0f
    rjmp .Lprepare_linear
0:  andi r18,254
    mov r24,r18
    subi r24,6
    sts w_delta,r24
    movw r24,r18
    lsr r25
    ror r24
    ldi r25,65
    sub r25,r24
    sts s240_fine,r25
    ldi r22,63
    sub r22,r24
    mov r24,r22
    ldi r22,3
    call __udivmodqi4
    mov r22,r24
    or r22,r25
    brne 1f
    sts w_groups,r1
    ldi r22,3
    rjmp 2f
1:  ldi r22,128
    sub r22,r24
    sts w_groups,r22
    mov r22,r25
2:  lsl r22
    ldi r30,lo8(w_entries)
    ldi r31,hi8(w_entries)
    add r30,r22
    adc r31,r1
    lpm r24,Z+
    lpm r22,Z
    sts w_entry_bg,r24
    sts w_entry_bg+1,r22
    tst r25
    breq 3f
    ldi r24,3
    sub r24,r25
    mov r25,r24
3:  mov r24,r25
    swap r24
    mov r22,r20
    andi r22,7
    lsl r22
    add r24,r22
    sts w_head,r24
    lsl r25
    ldi r30,lo8(w_mixers)
    ldi r31,hi8(w_mixers)
    add r30,r25
    adc r31,r1
    lpm r24,Z+
    lpm r25,Z
    sts w_mixer,r24
    sts w_mixer+1,r25
.Lprepare_linear:
    lds r24,w_delta
    clr r25
    subi r24,lo8(-134)
    sbci r25,hi8(-134)
    sts s240_stride_lo,r24
    sts s240_stride_hi,r25
#endif
    /* Exact 24-bit multiply; no truncated 16-bit panorama address. */
    lds r24,s240_y
    lds r25,s240_y+1
    ldi r22,134
    mul r24,r22
    movw r20,r0
    mul r25,r22
    add r21,r0
    mov r23,r1
    clr r1
    adc r23,r1
    subi r21,lo8(-64)
    sbci r23,hi8(-64)
    add r20,r18
    adc r21,r19
    adc r23,r1
    sts s240_address,r23
    sts s240_address+1,r21
    sts s240_address+2,r20
#if GAUNTLET_WRAP_RENDERER
    lds r25,w_delta
    tst r25
    brne 1f
#endif
    lds r25,s240_x
    andi r25,7
    sts s240_fine,r25
1:  andi r24,7
    sts s240_yfine,r24
    ret
.size Prepare,.-Prepare
#endif
