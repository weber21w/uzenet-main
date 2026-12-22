/* Disposable prediction orchestration. All scratch is caller-owned or stack
 * local. The only published result is the five-byte preview pose. */
#include <avr/io.h>
#include "joust_asm_offsets.h"
#include "joust_prediction_fields.h"
#include "native_packed_flags_avr.inc"
.macro predict_eq dest
    brne 99f
    rjmp \dest
99:
.endm
.macro predict_ne dest
    breq 99f
    rjmp \dest
99:
.endm
.macro predict_sp_write
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
.endm

#if !defined(JOUST_PREVIEW_STEP_TEST)
.section .text.JoustPreview_Build,"ax",@progbits
.global JoustPreview_Build
.type JoustPreview_Build,@function
JoustPreview_Build:
    movw r30,r24
    ldi r18,255
    st Z,r18
#if WITH_UZENET
    lds r18,joust_frontend_mode
    cpi r18,2
    breq 1f
#endif
    ret
#if WITH_UZENET
1:  push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r12,r24
    call JoustNet_Playing
    tst r24
    predict_eq .Lbuild_pop
    lds r24,ram+JO_GameActiveFlag
    tst r24
    predict_ne .Lbuild_pop
    lds r24,ram+JO_DemoMode
    tst r24
    predict_ne .Lbuild_pop
    call JoustNet_Seat
    cpi r24,2
    brlo 2f
    rjmp .Lbuild_pop
2:  mov r14,r24
    ldi r30,lo8(ram+JO_GameObjectState)
    ldi r31,hi8(ram+JO_GameObjectState)
    add r30,r14
    adc r31,r1
    ld r24,Z
    cpi r24,4
    predict_ne .Lbuild_pop
    JP_OFFSET JO_GameObjectAlive
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,r14
    adc r31,r1
    JP_LOAD r24,JO_GameObjectAlive
    tst r24
    predict_eq .Lbuild_pop
    ldi r30,lo8(ram+JO_P0Lives)
    ldi r31,hi8(ram+JO_P0Lives)
    add r30,r14
    adc r31,r1
    ld r24,Z
    sbrc r24,7
    rjmp .Lbuild_pop
    ldi r30,lo8(ram+JO_ObjectBirdLevelAndType)
    ldi r31,hi8(ram+JO_ObjectBirdLevelAndType)
    add r30,r14
    adc r31,r1
    ld r24,Z
    cpi r24,3
    predict_ne .Lbuild_pop
    /* Nineteen motion bytes and the protocol's two pending input samples. */
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    sbiw r28,21
    predict_sp_write
    call UzeboxInput_ReadRaw
    mov r24,r22
    movw r22,r28
    subi r22,-20
    sbci r23,-1
    call JoustNet_Preview
    tst r24
    predict_eq .Lbuild_release
    mov r15,r24
    ldd r16,Y+20
    ldd r17,Y+21
    movw r24,r28
    adiw r24,1
    mov r22,r14
    call JoustPreview_Load
.Lbuild_step:
    movw r24,r28
    adiw r24,1
    mov r22,r16
    mov r20,r14
    call JoustPreview_Step
    tst r24
    predict_eq .Lbuild_release
    movw r30,r12
    st Z+,r14
    ldd r18,Y+1+PM_x
    st Z+,r18
    ldd r18,Y+1+PM_y
    st Z+,r18
    ldd r18,Y+1+PM_direction
    st Z+,r18
    /* 16 == 1 modulo both 3 and 5. Fold nibbles, then use a bounded
     * reduction tree rather than data-dependent repeated subtraction. */
    ldd r24,Y+1+PM_air
    tst r24
    breq .Lbuild_ground_tile
    ldd r24,Y+1+PM_animation
    rcall .Lbuild_fold
    cpi r24,24
    brlo 3f
    subi r24,24
3:  cpi r24,12
    brlo 4f
    subi r24,12
4:  cpi r24,6
    brlo 5f
    subi r24,6
5:  cpi r24,3
    brlo .Lbuild_tile
    subi r24,3
    rjmp .Lbuild_tile
.Lbuild_ground_tile:
    ldd r24,Y+1+PM_foot
    rcall .Lbuild_fold
    cpi r24,20
    brlo 6f
    subi r24,20
6:  cpi r24,10
    brlo 7f
    subi r24,10
7:  cpi r24,5
    brlo 8f
    subi r24,5
8:  subi r24,-3
.Lbuild_tile:
    mov r18,r14
    lsl r18
    lsl r18
    lsl r18
    subi r18,-32
    add r24,r18
    st Z,r24
.global joust_preview_applied
joust_preview_applied:
    nop
    mov r16,r17
    dec r15
    breq .Lbuild_release
    rjmp .Lbuild_step
.Lbuild_release:
    adiw r28,21
    predict_sp_write
.Lbuild_pop:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.Lbuild_fold:
    mov r25,r24
    andi r24,15
    swap r25
    andi r25,15
    add r24,r25
    ret
#endif
.size JoustPreview_Build,.-JoustPreview_Build
#endif

#if !defined(JOUST_PREVIEW_BUILD_TEST)
.section .text.JoustPreview_Step,"ax",@progbits
.global JoustPreview_Step
.type JoustPreview_Step,@function
JoustPreview_Step:
    sbrc r22,3
    rjmp .Lstep_early_no
    cpi r20,2
    brlo 1f
.Lstep_early_no:
    clr r24
    ret
1:  push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
    mov r16,r20
    mov r17,r22
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    sbiw r28,7
    predict_sp_write
    adiw r28,1
    call JoustPreview_Input
    movw r30,r14
    ldd r18,Z+PM_air
    tst r18
    predict_ne .Lstep_air
    movw r24,r14
    call JoustPreview_Supported
    tst r24
    breq .Lstep_unsupported
    rcall .Lstep_probe
    ldd r18,Y+PC_uncertain
    tst r18
    predict_ne .Lstep_no
    cpi r24,8
    predict_ne .Lstep_advance
    movw r30,r14
    ldd r18,Z+PM_x
    inc r18
    std Z+PM_x,r18
    ldd r18,Z+PM_xv
    neg r18
    std Z+PM_xv,r18
    ldd r18,Z+PM_direction
    neg r18
    std Z+PM_direction,r18
    ldd r18,Z+PM_skid
    neg r18
    std Z+PM_skid,r18
    rjmp .Lstep_advance
.Lstep_unsupported:
    movw r30,r14
    ldd r18,Z+PM_skid
    tst r18
    breq 2f
    ldd r18,Z+PM_y
    dec r18
    std Z+PM_y,r18
    std Z+PM_skid,r1
    std Z+PM_foot,r1
2:  ldd r18,Z+PM_air
    tst r18
    predict_eq .Lstep_lower
.Lstep_air:
    rcall .Lstep_probe
    ldd r18,Y+PC_uncertain
    tst r18
    predict_ne .Lstep_no
    movw r30,r14
    tst r24
    brne 3f
    std Z+PM_skip,r1
    rjmp .Lstep_lower
3:  sbrs r24,7
    rjmp .Lstep_side
    ldd r18,Z+PM_skip
    tst r18
    brne .Lstep_lower
    ldi r18,2
    std Z+PM_animation,r18
    std Z+PM_air,r1
    std Z+PM_yvlo,r1
    std Z+PM_yvhi,r1
    ldd r18,Z+PM_xv
    tst r18
    breq 4f
    ldi r19,1
    sbrc r18,7
    ldi r19,255
    std Z+PM_direction,r19
4:  ldd r18,Y+PC_x
    std Z+PM_x,r18
    ldd r18,Y+PC_y
    std Z+PM_y,r18
    rjmp .Lstep_advance
.Lstep_side:
    mov r18,r24
    andi r18,9
    breq .Lstep_lower
    rcall .Lstep_shallow
    ldd r18,Y+PC_uncertain
    tst r18
    predict_ne .Lstep_no
    tst r24
    brne .Lstep_bounce
    movw r30,r14
    ldd r18,Z+PM_y
    cpi r18,146
    brsh .Lstep_lower
    ldi r18,1
    std Z+PM_skip,r18
.Lstep_lower:
    movw r30,r14
    ldi r18,1
    std Z+PM_air,r18
    ldd r18,Z+PM_y
    cpi r18,16
    brsh .Lstep_lower_probe
    ldd r18,Z+PM_yvhi
    sbrs r18,7
    rjmp .Lstep_advance
    com r18
    std Z+PM_yvhi,r18
    ldd r18,Z+PM_yvlo
    neg r18
    std Z+PM_yvlo,r18
    rjmp .Lstep_advance
.Lstep_lower_probe:
    rcall .Lstep_shallow
    ldd r18,Y+PC_uncertain
    tst r18
    brne .Lstep_no
    tst r24
    breq .Lstep_advance
.Lstep_bounce:
    mov r22,r24
    movw r24,r14
    movw r20,r28
    call JoustPreview_Bounce
.Lstep_advance:
    movw r24,r14
    mov r22,r16
    call JoustPreview_Advance
    tst r24
    breq .Lstep_no
    movw r24,r14
    call JoustPreview_Ground
    movw r30,r14
    ldi r18,128
    sbrc r17,2
    clr r18
    std Z+PM_last_fire,r18
    std Z+PM_current_fire,r18
    ldi r24,1
    rjmp .Lstep_done
.Lstep_no:
    clr r24
.Lstep_done:
    adiw r28,6
    predict_sp_write
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.Lstep_probe:
    movw r30,r14
    ldd r18,Z+PM_skid
    tst r18
    ldi r22,0
    breq 5f
    ldi r22,10
5:  movw r24,r14
    movw r20,r28
    jmp JoustPreview_Probe
.Lstep_shallow:
    movw r24,r14
    mov r22,r16
    movw r20,r28
    jmp JoustPreview_Shallow
.size JoustPreview_Step,.-JoustPreview_Step
#endif
