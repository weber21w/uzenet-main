.section .text.MmDirectCopyTile,"ax",@progbits
.global MmDirectCopyTile
.type MmDirectCopyTile,@function
MmDirectCopyTile:
    push r28
    push r29
    movw r26,r24
    movw r30,r22
    ldi r29,hi8(direct_pair_lut)
.rept 32
    lpm r28,Z+
    ld r0,Y+
    st X+,r0
    ld r0,Y
    st X+,r0
.endr
    pop r29
    pop r28
    ret
.size MmDirectCopyTile,.-MmDirectCopyTile

/* Measured foreground reservation for the future simulation/audio frontend.
 * This burns cycles; it does not execute or qualify the campaign simulation. */
.section .text.MmDirectSimulationReserve,"ax",@progbits
.global MmDirectSimulationReserve
.type MmDirectSimulationReserve,@function
MmDirectSimulationReserve:
    ldi r24,lo8(12500)
    ldi r25,hi8(12500)
2:  sbiw r24,1
    brne 2b
    ret
.size MmDirectSimulationReserve,.-MmDirectSimulationReserve

.section .text.MmDirectBlitPart,"ax",@progbits
.global MmDirectBlitPart
.type MmDirectBlitPart,@function
MmDirectBlitPart:
    push r28
    push r29
    movw r26,r22
    movw r28,r24
    movw r22,r16
    mov r21,r14
    mov r19,r18
    ldi r24,8
    sub r24,r20
    mov r20,r24
    ldi r25,3
    mul r24,r25
    ldi r24,lo8(pm(.Lblit_entries))
    ldi r25,hi8(pm(.Lblit_entries))
    add r24,r0
    adc r25,r1
    clr r1
2:  movw r30,r28
    lpm r0,Z
    adiw r28,1
    ldi r18,8
    mul r0,r18
    movw r30,r0
    clr r1
    add r30,r22
    adc r31,r23
    add r30,r21
    adc r31,r1
    movw r0,r30
    movw r30,r24
    ijmp
.Lblit_entries:
    movw r30,r0
    clr r1
    rjmp .Lpixel8
    movw r30,r0
    clr r1
    rjmp .Lpixel7
    movw r30,r0
    clr r1
    rjmp .Lpixel6
    movw r30,r0
    clr r1
    rjmp .Lpixel5
    movw r30,r0
    clr r1
    rjmp .Lpixel4
    movw r30,r0
    clr r1
    rjmp .Lpixel3
    movw r30,r0
    clr r1
    rjmp .Lpixel2
    movw r30,r0
    clr r1
    rjmp .Lpixel1
.Lpixel8:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
.Lpixel7:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
.Lpixel6:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
.Lpixel5:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
.Lpixel4:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
.Lpixel3:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
.Lpixel2:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
.Lpixel1:
    lpm r18,Z+
    cpi r18,254
    breq .+2
    st X,r18
    inc r26
    add r26,r20
    adc r27,r1
    dec r19
    breq .Lblit_done
    rjmp 2b
.Lblit_done:
    pop r29
    pop r28
    ret
.size MmDirectBlitPart,.-MmDirectBlitPart
/* Restore all25 linear tile rows. Seven-byte groups avoid the libc
 * per-byte16-bit count update; only caller-clobbered registers are used. */
.section .text.MmDirectCopyMap,"ax",@progbits
.global MmDirectCopyMap
MmDirectCopyMap:
    movw r30,r24
    ldi r26,lo8(vram)
    ldi r27,hi8(vram)
    ldi r18,100
1:
.rept 7
    lpm r0,Z+
    st X+,r0
.endr
    dec r18
    brne 1b
    ret
