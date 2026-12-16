/* Exact integer edge stepping and vertical page fills for the 128x64 buffer.
 * Keep both edges resident in registers across columns. All caller-saved
 * registers may change; r2..r17/Y and the AVR zero-register ABI are preserved. */
#include <avr/io.h>
.macro AG_RASTER_KERNEL name,flat0,flat1

\name:
    .if \flat0
    ldi r24,64
    cp r12,r24
    cpc r13,r1
    brlt 1f
    rjmp .Ldone
1:  sbrs r13,7
    rjmp 2f
    clr r12
    clr r13
2:  mov r30,r12
    andi r30,7
    ldi r31,0
    subi r30,lo8(-(.Lmask0))
    sbci r31,hi8(-(.Lmask0))
    lpm r18,Z
    .endif
    .if \flat1
    sbrc r15,7
    rjmp .Ldone
    ldi r24,64
    cp r14,r24
    cpc r15,r1
    brlt 1f
    ldi r24,63
    mov r14,r24
    clr r15
1:  mov r30,r14
    andi r30,7
    ldi r31,0
    subi r30,lo8(-(.Lmask1))
    sbci r31,hi8(-(.Lmask1))
    lpm r19,Z
    .endif
.Lcolumn_\@:
    .if !\flat0
    /* while(e > 0) { y += signed_step; e -= dx; } */
    cp r1,r8
    cpc r1,r9
    brge .Ledge1_\@
    add r12,r18
    adc r13,r1
    sbrc r18,7
    dec r13
    sub r8,r2
    sbc r9,r3
    rjmp .Lcolumn_\@
    .endif
.Ledge1_\@:
    .if !\flat1
    cp r1,r10
    cpc r1,r11
    brge .Lclip_\@
    add r14,r19
    adc r15,r1
    sbrc r19,7
    dec r15
    sub r10,r2
    sbc r11,r3
    rjmp .Ledge1_\@
    .endif
.Lclip_\@:
    .if !\flat1
    sbrc r15,7
    rjmp .Lnext_\@
    .endif
    ldi r24,64
    .if !\flat0
    cp r12,r24
    cpc r13,r1
    brlt .Lclamp_\@
    rjmp .Lnext_\@
    .endif
.Lclamp_\@:
    mov r22,r12
    mov r23,r14
    .if \flat0
    mov r28,r18
    .else
    sbrs r13,7
    rjmp .Lmask_top_\@
    clr r22
    ldi r28,255
    rjmp .Lbottom_bound_\@
.Lmask_top_\@:
    mov r30,r22
    andi r30,7
    ldi r31,0
    subi r30,lo8(-(.Lmask0))
    sbci r31,hi8(-(.Lmask0))
    lpm r28,Z
    .endif
.Lbottom_bound_\@:
    .if \flat1
    mov r29,r19
    .else
    cp r14,r24
    cpc r15,r1
    brlt .Lmask_bottom_\@
    ldi r23,63
    ldi r29,255
    rjmp .Lpattern_\@
.Lmask_bottom_\@:
    mov r30,r23
    andi r30,7
    ldi r31,0
    subi r30,lo8(-(.Lmask1))
    sbci r31,hi8(-(.Lmask1))
    lpm r29,Z
    .endif
.Lpattern_\@:
    mov r25,r20
    sbrc r16,0
    mov r25,r21
    andi r22,0x38
    andi r23,0x38
    ldi r24,16
    mul r22,r24
    movw r26,r0
    clr r1
    subi r26,lo8(-(sBuffer))
    sbci r27,hi8(-(sBuffer))
    add r26,r16
    adc r27,r1
    cp r22,r23
    brne .Lfirst_\@
    and r28,r29
    ld r24,X
    mov r0,r25
    eor r0,r24
    and r28,r0
    eor r28,r24
    st X,r28
    rjmp .Lnext_\@
.Lfirst_\@:
    ld r24,X
    mov r0,r25
    eor r0,r24
    and r28,r0
    eor r28,r24
    st X,r28
    subi r26,0x80
    sbci r27,0xff
    sub r23,r22
    subi r23,8
    breq .Llast_\@
    brmi .Llast_\@
.Lfill_\@:
    st X,r25
    subi r26,0x80
    sbci r27,0xff
    subi r23,8
    brne .Lfill_\@
.Llast_\@:
    ld r24,X
    eor r25,r24
    and r29,r25
    eor r29,r24
    st X,r29
.Lnext_\@:
    inc r16
    add r8,r4
    adc r9,r5
    add r10,r6
    adc r11,r7
    cp r16,r17
    breq .Lkernel_exit_\@
    rjmp .Lcolumn_\@
.Lkernel_exit_\@:
    rjmp .Ldone
.endm
.section .text.ag_draw_columns,"ax",@progbits
.global ag_draw_columns
.type ag_draw_columns,@function
ag_draw_columns:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r30,r24
    ld r2,Z+
    ld r3,Z+
    ld r4,Z+
    ld r5,Z+
    ld r6,Z+
    ld r7,Z+
    ld r8,Z+
    ld r9,Z+
    ld r10,Z+
    ld r11,Z+
    ld r12,Z+
    ld r13,Z+
    ld r14,Z+
    ld r15,Z+
    ld r16,Z+
    ld r17,Z+
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z
    cp r16,r17
    brne 1f
    rjmp .Ldone
1:  mov r24,r4
    or r24,r5
    breq 2f
    mov r24,r6
    or r24,r7
    brne 3f
    rjmp ag_raster_flat_bottom
3:  rjmp ag_raster_general
2:  mov r24,r6
    or r24,r7
    brne 4f
    rjmp ag_raster_flat_both
4:  rjmp ag_raster_flat_top
    AG_RASTER_KERNEL ag_raster_general,0,0
    AG_RASTER_KERNEL ag_raster_flat_top,1,0
    AG_RASTER_KERNEL ag_raster_flat_bottom,0,1
    AG_RASTER_KERNEL ag_raster_flat_both,1,1
.Ldone:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    ret
.size ag_draw_columns,.-ag_draw_columns
.section .progmem.data.ag_raster_masks,"a",@progbits
.Lmask0: .byte 255,254,252,248,240,224,192,128
.Lmask1: .byte 1,3,7,15,31,63,127,255
