/* Fixed-width arithmetic used by the original 6502 physics/scoring paths.
 * Keep the portable C behavior, including wrapping and non-BCD inputs. */
.section .text.AddScoreBcdByte,"ax",@progbits
.global AddScoreBcdByte
.type AddScoreBcdByte,@function
AddScoreBcdByte:
    movw r30,r18
    call AddScoreBcdByteRegisters
    st Z,r20
    ret
.size AddScoreBcdByte,.-AddScoreBcdByte

/* Same inputs in r24/r22/r20, return byte in r24 and boolean carry in r20.
 * Preserve Z so the C ABI wrapper can write through its carry-out pointer. */
.section .text.AddScoreBcdByteRegisters,"ax",@progbits
.global AddScoreBcdByteRegisters
.type AddScoreBcdByteRegisters,@function
AddScoreBcdByteRegisters:
    mov r25,r24
    andi r25,240
    mov r23,r22
    andi r23,240
    andi r24,15
    andi r22,15
    add r24,r22
    tst r20
    breq 1f
    inc r24
1:  cpi r24,10
    brlo 2f
    subi r24,250
2:  clr r20
    add r24,r25
    adc r20,r1
    add r24,r23
    adc r20,r1
    tst r20
    brne 3f
    cpi r24,154
    brlo 4f
3:  subi r24,160
    ldi r20,1
    ret
4:
    ret
.size AddScoreBcdByteRegisters,.-AddScoreBcdByteRegisters

/* Byte arguments occupy r24,r22,r20,r18,r16; r16 is read only. */
.section .text.ApplyGravityAndClampYVelocity,"ax",@progbits
.global ApplyGravityAndClampYVelocity
.type ApplyGravityAndClampYVelocity,@function
ApplyGravityAndClampYVelocity:
    add r24,r20
    adc r22,r1
    sbrc r22,7
    rjmp 2f
    cp r18,r22
    brsh 3f
    mov r22,r18
    rjmp 1f
2:  cp r22,r16
    brsh 3f
    mov r22,r16
1:  clr r24
3:  mov r25,r22
    ret
.size ApplyGravityAndClampYVelocity,.-ApplyGravityAndClampYVelocity

#ifdef JOUST_ASM_CORE_GLUE
.section .text.Cpu_GetCarry,"ax",@progbits
.global Cpu_GetCarry
.type Cpu_GetCarry,@function
Cpu_GetCarry:
    lds r24,CpuCarryFlag
    ret
.size Cpu_GetCarry,.-Cpu_GetCarry

.section .text.Cpu_SetCarry,"ax",@progbits
.global Cpu_SetCarry
.type Cpu_SetCarry,@function
Cpu_SetCarry:
    /* Unsigned 0 < input sets C. CLR preserves C; ADC materializes it. */
    cp r1,r24
    clr r24
    adc r24,r1
    sts CpuCarryFlag,r24
    ret
.size Cpu_SetCarry,.-Cpu_SetCarry
#endif
