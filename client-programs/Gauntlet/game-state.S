/* Untimed foreground storage helpers. The kernel owns SPI transfer timing. */
.section .text.ClearFields,"ax",@progbits
.global ClearFields
.type ClearFields,@function
/* Flash table r25:r24, nonzero count r22. Each word contains a twelve-bit
 * (address-256) and length-minus-one in its upper nibble. */
ClearFields:
    movw r30,r24
1:  lpm r26,Z+
    lpm r27,Z+
    mov r18,r27
    swap r18
    andi r18,15
    inc r18
    andi r27,15
    inc r27
2:  st X+,r1
    dec r18
    brne 2b
    dec r22
    brne 1b
    ret
.size ClearFields,.-ClearFields
#if !GAUNTLET_TAS_COMPAT
.section .text.SpiClear1,"ax",@progbits
.global SpiClear1
.type SpiClear1,@function
/* Nonzero byte count, bank-one address. Sequential SPI routines preserve
 * r18; no stack buffer or per-record command/address transactions. */
SpiClear1:
    mov r18,r22
    movw r22,r24
    ldi r24,1
    call SpiRamSeqWriteStart
    clr r24
1:  call SpiRamSeqWriteU8
    dec r18
    brne 1b
    jmp SpiRamSeqWriteEnd
.size SpiClear1,.-SpiClear1
#if !GAUNTLET_C_REFERENCE
.global apu_reset_span
.set apu_reset_span,27
.section .text.ApuResetCompact,"ax",@progbits
.global ApuResetCompact
.global ApuReset
.type ApuResetCompact,@function
ApuReset:
ApuResetCompact:
    ldi r26,lo8(ApuPulse1PhaseLo)
    ldi r27,hi8(ApuPulse1PhaseLo)
    ldi r24,27
1:  st X+,r1
    dec r24
    brne 1b
    ldi r24,1
    sts ApuNoiseLfsr,r24
    sts ApuNoiseDivider,r24
    sts ApuNoiseReload,r24
    sts ApuNoiseDivider8,r24
    sts ApuNoiseReload8,r24
    jmp ApuSilence
.size ApuResetCompact,.-ApuResetCompact
.section .text.ApuSilence,"ax",@progbits
.global ApuSilence
.type ApuSilence,@function
ApuSilence:
    ldi r24,lo8(.Lapu_clear)
    ldi r25,hi8(.Lapu_clear)
    ldi r22,5
    call ClearFields
    ldi r24,128
    sts ApuLastSample,r24
    sts ApuPulse1DutyLimit,r24
    sts ApuPulse2DutyLimit,r24
    ret
.size ApuSilence,.-ApuSilence
.section .progmem.data.apu_clear,"a",@progbits
.Lapu_clear:
    .word ApuStatus-256,ApuPulse1Amp-256,ApuPulse2Amp-256
    .word ApuTriAmp-256,ApuNoiseAmp-256
#endif
.section .text.StateCopy,"ax",@progbits
.global StateCopy
.type StateCopy,@function
/* load r24: any nonzero value reads. Field table preserves its original
 * byte order, pointer encoding and length-15 escape for the 33-byte context.
 * Raw SPI bulk calls preserve r0, Z, r20:r23 and all callee-saved registers.
 * Their r18:r19 byte count is consumed; r17 retains it for address advance.
 * Table length is nonzero and <256, so ZL reaches the end once before repeat. */
StateCopy:
    push r17
    mov r0,r24
    ldi r30,lo8(state_fields)
    ldi r31,hi8(state_fields)
    ldi r22,lo8(120000)
    ldi r23,hi8(120000)
.Lstate_field:
    lpm r20,Z+
    lpm r21,Z+
    mov r18,r21
    swap r18
    andi r18,15
    inc r18
    andi r21,15
    inc r21
    cpi r18,16
    brne .Lstate_length
    ldi r18,37
.Lstate_length:
    mov r17,r18
    clr r19
    ldi r24,1
    tst r0
    breq .Lstate_write
    call SpiRamReadInto
    rjmp .Lstate_advance
.Lstate_write:
    call SpiRamWriteFrom
.Lstate_advance:
    add r22,r17
    adc r23,r1
    cpi r30,lo8(state_fields_end)
    brne .Lstate_field
    pop r17
    ret
.size StateCopy,.-StateCopy

.section .text.LobWrite,"ax",@progbits
.global LobWrite
.type LobWrite,@function
/* Byte-wrapped NES address r24, value r22. This leaf and its assembly SPI
 * tail preserve r18, used by FireballPut's two ordered writes. */
LobWrite:
    ldi r25,0
    subi r24,lo8(-97088)
    sbci r25,hi8(-97088)
    jmp SpiWriteByte1
.size LobWrite,.-LobWrite

.section .text.FireballPut,"ax",@progbits
.global FireballPut
.type FireballPut,@function
/* slot r24, Shot* r23:r22. All six fireball records retain the original
 * storage and count. A dead lob clears its timer then owner, with u8 wrap.
 * Active lobs are unchanged. No stack frame; only call-clobbered registers. */
FireballPut:
    cpi r24,6
    brsh .Lput_lob
    ldi r18,6
    mul r24,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-120160)
    sbci r25,hi8(-120160)
    ldi r20,6
    jmp SpiWriteSmall1
.Lput_lob:
    movw r30,r22
    ldd r18,Z+5
    cpse r18,r1
    ret
    mov r18,r24
    ldi r24,0x42
    sub r24,r18
    ldi r22,128
    call LobWrite
    ldi r24,0x38
    sub r24,r18
    ldi r22,128
    jmp LobWrite
.size FireballPut,.-FireballPut
#endif
