/* Sequential SPI PCM block writer. Interrupts may extend these waits.
 * Keep at least 21 CPU cycles between SPDR writes. The old 17-cycle
 * duplicate slot stored 0xFF instead of the second sample on real hardware;
 * the emulator accepted that timing. Do not reduce it to the nominal
 * 16-cycle shift duration without a full physical RAM round-trip test.
 * No instruction changes chip select or controller GPIO. ABI arguments:
 * r25:r24 source SRAM pointer, r22 source count, r20 duplicate (0 or 1).
 */
#include <avr/io.h>
.section .text.RadioSpiWritePcm,"ax",@progbits
.global RadioSpiWritePcm
.type RadioSpiWritePcm,@function
RadioSpiWritePcm:
    movw ZL,r24
    mov r18,r22
    tst r18
    breq 4f
    ; Finish the address transfer started by SpiRamSeqWriteStart.
    .rept 10
    rjmp .
    .endr
    tst r20
    brne 2f
1:
    ld r24,Z+
    out _SFR_IO_ADDR(SPDR),r24
    .rept 8
    rjmp .
    .endr
    dec r18
    brne 1b
    ret
2:
    ld r24,Z+
    out _SFR_IO_ADDR(SPDR),r24
    .rept 10
    rjmp .
    .endr
    out _SFR_IO_ADDR(SPDR),r24
    .rept 8
    rjmp .
    .endr
    dec r18
    brne 2b
4:
    ret
.size RadioSpiWritePcm,.-RadioSpiWritePcm

/* Native47 nibble decoder. Keep predictor/adaptation in registers for a
 * bounded block; foreground refills the mixer between blocks. Exact parity
 * with the packet-local C codec.
 * r25:r24 packed, r22 count, r21:r20 state, r19:r18 SRAM destination.
 * Returns next packed pointer; output goes directly into the free mixer bank.
 * State keeps unused packed bits across arbitrary SPI bank/ring boundaries.
 * The encoded packet was already copied and CRC-checked. No SPI access or
 * interrupt masking occurs in these sample loops.
 */
.section .text.RadioDecode4Ram,"ax",@progbits
.global RadioDecode4Ram
.type RadioDecode4Ram,@function
RadioDecode4Ram:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push YL
    push YH
    clr r12
    movw ZL,r24
    movw YL,r20
    movw XL,r18
    mov r20,r22
    ld r16,Y
    ldd r17,Y+1
    ldd r14,Y+2
    ldd r15,Y+3
    ldd r13,Y+4
    ldd r22,Y+6
    ldd r23,Y+7
    tst r20
    breq .Ldecode_done
.Ldecode_pair:
    tst r23
    brne .Ldecode_have_byte
    ld r22,Z+
    ldi r23,8
.Ldecode_have_byte:
    mov r24,r22
    andi r24,15
    swap r22
    andi r22,15
    subi r23,4
    rcall .Ldecode_nibble
    dec r20
    brne .Ldecode_pair
.Ldecode_done:
    st Y,r16
    std Y+1,r17
    std Y+2,r14
    std Y+3,r15
    std Y+4,r13
    std Y+6,r22
    std Y+7,r23
    movw r24,ZL
    clr r1
    pop YH
    pop YL
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.Ldecode_nibble:
    mov r18,r24
    andi r18,8
    mov r21,r24
    lsl r21
    tst r18
    breq .Ldecode_negative_magnitude
    subi r21,15
    rjmp .Ldecode_magnitude
.Ldecode_negative_magnitude:
    ldi r25,15
    sub r25,r21
    mov r21,r25
.Ldecode_magnitude:
    mul r21,r17
    ldi r24,8
    add r0,r24
    adc r1,r12
    mov r24,r0
    swap r24
    andi r24,15
    swap r1
    or r24,r1
    mov r1,r12
    brne .Ldecode_delta
    ldi r24,1
.Ldecode_delta:
    tst r18
    breq .Ldecode_negative
    add r16,r24
    brcc .Ldecode_store
    ldi r16,255
    rjmp .Ldecode_store
.Ldecode_negative:
    sub r16,r24
    brcc .Ldecode_store
    clr r16
.Ldecode_store:
    st X+,r16
    cp r18,r14
    brne .Ldecode_sign_change
    tst r15
    breq .Ldecode_sign_change
    inc r15
    rjmp .Ldecode_quiet
.Ldecode_sign_change:
    mov r14,r18
    ldi r25,1
    mov r15,r25
.Ldecode_quiet:
    inc r13
    ldi r25,4
    cp r13,r25
    brlo .Ldecode_run
    clr r13
    clr r15
    cpi r17,3
    brlo .Ldecode_run
    dec r17
.Ldecode_run:
    ldi r25,2
    cp r15,r25
    brlo .Ldecode_return
    clr r15
    clr r13
    cpi r17,127
    brsh .Ldecode_return
    inc r17
.Ldecode_return:
    ret
.size RadioDecode4Ram,.-RadioDecode4Ram

/* Native47 fallback bitstream decoder (depths1..3). Keep predictor/adaptation in registers for a
 * bounded block; foreground refills the mixer between blocks. Exact parity
 * with the packet-local C codec.
 * r25:r24 packed, r22 count, r21:r20 state, r19:r18 SRAM destination.
 * Returns next packed pointer; output goes directly into the free mixer bank.
 * State keeps unused packed bits across arbitrary SPI bank/ring boundaries.
 * The encoded packet was already copied and CRC-checked. No SPI access or
 * interrupt masking occurs in these sample loops.
 */
.section .text.RadioDecodeLowRam,"ax",@progbits
.global RadioDecodeLowRam
.type RadioDecodeLowRam,@function
RadioDecodeLowRam:
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push YL
    push YH
    clr r12
    movw ZL,r24
    movw YL,r20
    movw XL,r18
    mov r20,r22
    ld r16,Y
    ldd r17,Y+1
    ldd r14,Y+2
    ldd r15,Y+3
    ldd r13,Y+4
    ldd r11,Y+5
    ldi r24,1
    mov r19,r11
.Llow_levels:
    lsl r24
    dec r19
    brne .Llow_levels
    mov r9,r24
    dec r9
    lsr r24
    mov r10,r24
    ldd r22,Y+6
    ldd r23,Y+7
    tst r20
    breq .Llow_done
    mov r24,r11
    cpi r24,2
    breq .Llow_two_loop
.Llow_pair:
    clr r24
    ldi r21,1
    mov r19,r11
.Llow_unpack:
    tst r23
    brne .Llow_have_byte
    ld r22,Z+
    ldi r23,8
.Llow_have_byte:
    lsr r22
    brcc .Llow_zero
    or r24,r21
.Llow_zero:
    lsl r21
    dec r23
    dec r19
    brne .Llow_unpack
    rcall .Llow_nibble
    dec r20
    brne .Llow_pair
.Llow_done:
    st Y,r16
    std Y+1,r17
    std Y+2,r14
    std Y+3,r15
    std Y+4,r13
    std Y+6,r22
    std Y+7,r23
    movw r24,ZL
    clr r1
    pop YH
    pop YL
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    ret
.Llow_two_loop:
    tst r23
    brne .Llow_two_byte
    ld r22,Z+
    ldi r23,8
.Llow_two_byte:
    mov r24,r22
    andi r24,3
    lsr r22
    lsr r22
    subi r23,2
    rcall .Llow_nibble
    dec r20
    brne .Llow_two_loop
    rjmp .Llow_done
.Llow_nibble:
    mov r18,r24
    and r18,r10
    mov r19,r11
    cpi r19,1
    brne .Llow_multiple_bits
    /* One-bit ADPCM is only rounded half-slope. Avoid MUL, the variable
     * scale loop and magnitude construction for the fallback stream. */
    mov r24,r17
    inc r24
    lsr r24
    rjmp .Ldecode_delta
.Llow_multiple_bits:
    mov r21,r24
    lsl r21
    tst r18
    breq .Llow_negative_magnitude
    sub r21,r9
    rjmp .Llow_magnitude
.Llow_negative_magnitude:
    mov r25,r9
    sub r25,r21
    mov r21,r25
.Llow_magnitude:
    mul r21,r17
    mov r24,r10
    add r0,r24
    adc r1,r12
    /* Both remaining depths need two shifts; only3-bit needs a third.
     * Keep the common aligned2-bit fallback out of the variable unpack loop. */
    lsr r1
    ror r0
    lsr r1
    ror r0
    sbrs r11,0
    rjmp .Llow_scaled
    lsr r1
    ror r0
.Llow_scaled:
    mov r24,r0
    clr r1
    tst r24
    brne .Llow_delta
    ldi r24,1
.Llow_delta:
    /* All depths share the same predictor clamp and adaptation. */
    rjmp .Ldecode_delta
.size RadioDecodeLowRam,.-RadioDecodeLowRam
