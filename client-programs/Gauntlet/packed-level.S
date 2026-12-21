#include <avr/io.h>
.section .text.PackedRead,"ax",@progbits
.global PackedRead
.type PackedRead,@function
PackedRead:
    rcall .Lpacked_address
    jmp SpiRamReadU8
.size PackedRead,.-PackedRead
.section .text.PackedWrite,"ax",@progbits
.global PackedWrite
.type PackedWrite,@function
PackedWrite:
    mov r20,r22
    rcall .Lpacked_address
    jmp SpiRamWriteU8
.size PackedWrite,.-PackedWrite
/* Private decoder calls: compact positions exclude the 64,320-byte panorama.
 * The tail maps to bank one at position-1216. Linear assets select their bank
 * through r13. Keep r20 intact for the byte writer. */
.Lpacked_address:
    movw r22,r24
    clr r24
    sbrs r13,1
    rjmp .Lpacked_compact
    sbrc r13,2
    inc r24
    ret
.Lpacked_compact:
#if GAUNTLET_UZENET && !GAUNTLET_TAS_COMPAT
    lds r18,join_baseline
    tst r18
    breq 9f
    subi r23,-64
    ret
9:
#endif
    cpi r23,64
    brlo .Lpacked_address_done
    inc r24
    subi r22,lo8(1216)
    sbci r23,hi8(1216)
.Lpacked_address_done:
    ret

.section .text.PackedDelta,"ax",@progbits
.global PackedDelta
.type PackedDelta,@function
.global PackedAsset
.type PackedAsset,@function
/* Input buffer r25:r24 (512 bytes), root flag r22. X is the byte cursor,
 * r15:r14 its end, Y the compact output cursor, r17:r16 token length,
 * r11:r10 copy distance or fill value, r13 kind|root, r12 IO error.
 * r7:r6 output start, r9:r8 exclusive end. Flags: root bit0, linear bit1,
 * linear bank bit2. SPI primitives preserve X and call-saved registers. */
PackedDelta:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Ldelta_start))
    ldi r31,hi8(pm(.Ldelta_start))
#if GAUNTLET_TAS_COMPAT
    jmp __prologue_saves__+8
#else
    jmp __prologue_saves__+8
#endif
.Ldelta_start:
    mov r13,r22
    clr r28
    clr r29
    movw r6,r28
    ldi r18,lo8(43905)
    mov r8,r18
    ldi r18,hi8(43905)
    mov r9,r18
    rjmp .Ldelta_buffer
/* Linear SPI asset: buffer r24, address r22, size r20, bank r18. */
PackedAsset:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lasset_start))
    ldi r31,hi8(pm(.Lasset_start))
#if GAUNTLET_TAS_COMPAT
    jmp __prologue_saves__+8
#else
    jmp __prologue_saves__+8
#endif
.Lasset_start:
    movw r28,r22
    movw r6,r22
    movw r8,r20
    add r8,r22
    adc r9,r23
    lsl r18
    lsl r18
    ori r18,3
    mov r13,r18
.Ldelta_buffer:
    movw r14,r24
    ldi r18,2
    add r15,r18
    movw r26,r14
    clr r12
.Ldelta_next:
    rcall .Ldelta_byte
    mov r18,r13
    andi r18,7
    mov r19,r24
    andi r19,192
    or r18,r19
    mov r13,r18
    andi r24,63
    ldi r25,0
    brne .Ldelta_length
    rcall .Ldelta_word
.Ldelta_length:
    movw r16,r24
    or r24,r25
    brne 1f
    rjmp .Ldelta_bad
1:
    tst r12
    breq 1f
    rjmp .Ldelta_bad
1:
    movw r24,r8
    sub r24,r28
    sbc r25,r29
    cp r24,r16
    cpc r25,r17
    brsh 1f
    rjmp .Ldelta_bad
1:
    mov r18,r13
    cpi r18,192
    brne .Ldelta_payload
    add r28,r16
    adc r29,r17
    rjmp .Ldelta_finished_token
.Ldelta_payload:
    andi r18,192
    clr r10
    cpi r18,128
    breq .Ldelta_copy
    cpi r18,64
    brne .Ldelta_emit
    rcall .Ldelta_byte
    mov r10,r24
    rjmp .Ldelta_emit
.Ldelta_copy:
    rcall .Ldelta_word
    movw r10,r24
    or r24,r25
    brne 1f
    rjmp .Ldelta_bad
1:
    movw r24,r28
    sub r24,r6
    sbc r25,r7
    cp r24,r10
    cpc r25,r11
    brsh 1f
    rjmp .Ldelta_bad
1:
.Ldelta_emit:
    mov r18,r13
    andi r18,192
    cpi r18,128
    breq .Ldelta_copy_byte
    rcall .Ldelta_burst_start
.Ldelta_burst_byte:
    mov r24,r10
    sbrc r13,6
    rjmp .Ldelta_burst_write
    cp r26,r14
    cpc r27,r15
    brne .Ldelta_literal_ready
    /* SD must never be selected while an SPI RAM burst remains open. */
    call SpiRamSeqWriteEnd
    rcall .Ldelta_byte
    push r24
    rcall .Ldelta_burst_start
    pop r24
    rjmp .Ldelta_burst_write
.Ldelta_literal_ready:
    ld r24,X+
.Ldelta_burst_write:
    call SpiRamSeqWriteU8
    adiw r28,1
    subi r16,1
    sbci r17,0
    breq .Ldelta_burst_end
    /* End the compact bank-zero region exactly at the omitted panorama. */
    cpi r28,0
    ldi r18,64
    cpc r29,r18
    brne .Ldelta_burst_byte
    call SpiRamSeqWriteEnd
    rcall .Ldelta_burst_start
    rjmp .Ldelta_burst_byte
.Ldelta_burst_end:
    call SpiRamSeqWriteEnd
    rjmp .Ldelta_finished_token
.Ldelta_copy_byte:
    movw r24,r28
    sub r24,r10
    sbc r25,r11
#if GAUNTLET_TAS_COMPAT
    call PackedRead
#else
    call PackedRead
#endif
    mov r22,r24
    movw r24,r28
#if GAUNTLET_TAS_COMPAT
    call PackedWrite
#else
    call PackedWrite
#endif
    adiw r28,1
    subi r16,1
    sbci r17,0
    brne .Ldelta_copy_byte
.Ldelta_finished_token:
    cp r28,r8
    cpc r29,r9
    brsh .Ldelta_result
    rjmp .Ldelta_next
.Ldelta_result:
    clr r24
    tst r12
    breq .Ldelta_return
.Ldelta_bad:
    ldi r24,4
.Ldelta_return:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,14
#if GAUNTLET_TAS_COMPAT
    jmp __epilogue_restores__+8
#else
    jmp __epilogue_restores__+8
#endif
.Ldelta_burst_start:
    movw r24,r28
    rcall .Lpacked_address
    jmp SpiRamSeqWriteStart
.Ldelta_word:
    rcall .Ldelta_byte
    push r24
    rcall .Ldelta_byte
    mov r25,r24
    pop r24
    ret
.Ldelta_byte:
    cp r26,r14
    cpc r27,r15
    brne .Ldelta_have_byte
    movw r24,r14
    subi r25,2
    ldi r22,0
    ldi r23,2
    call ReadExact
    tst r24
    brne .Ldelta_refilled
    inc r12
.Ldelta_refilled:
    movw r26,r14
    subi r27,2
.Ldelta_have_byte:
    ld r24,X+
    ret
.size PackedDelta,.-PackedDelta

.section .text.PackedChain,"ax",@progbits
.global PackedChain
.type PackedChain,@function
/* node r24, input r22. Index records always move forward; retain up to sixteen
 * records at input+520, selected raw CRC at input+928. */
PackedChain:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lchain_start))
    ldi r31,hi8(pm(.Lchain_start))
#if GAUNTLET_TAS_COMPAT
    jmp __prologue_saves__+20
#else
    jmp __prologue_saves__+20
#endif
.Lchain_start:
    movw r16,r24
    movw r14,r22
    movw r28,r22
    subi r28,lo8(-520)
    sbci r29,hi8(-520)
    clr r12
.Lchain_index:
    cpi r16,255
    ldi r18,255
    cpc r17,r18
    breq .Lchain_decode_start
    cpi r16,lo8(354)
    ldi r18,hi8(354)
    cpc r17,r18
    brsh .Lchain_bad_index
    ldi r18,16
    cp r12,r18
    breq .Lchain_bad_index
    movw r22,r16
    .rept 3
    lsl r22
    rol r23
    .endr
    subi r23,-2
    clr r24
    clr r25
    call pf_lseek
    tst r24
    brne .Lchain_bad_index
    movw r24,r28
    ldi r22,8
    clr r23
    call ReadExact
    tst r24
    breq .Lchain_bad_index
    tst r12
    brne .Lchain_parent
    movw r30,r14
    subi r30,lo8(-928)
    sbci r31,hi8(-928)
    ldd r24,Y+6
    ldd r25,Y+7
    st Z+,r24
    st Z,r25
.Lchain_parent:
    ld r16,Y
    ldd r17,Y+1
    adiw r28,8
    inc r12
    rjmp .Lchain_index
.Lchain_bad_index:
    ldi r24,3
    rjmp .Lchain_return
.Lchain_decode_start:
    tst r12
    breq .Lchain_bad_index
    mov r13,r12
.Lchain_decode:
    sbiw r28,8
    ldd r22,Y+2
    ldd r23,Y+3
    ldd r24,Y+4
    ldd r25,Y+5
    call pf_lseek
    tst r24
    brne .Lchain_bad_data
    /* Only depth==total is a zero-root reconstruction. */
    ldi r22,0
    cp r12,r13
    brne 1f
    inc r22
1:  movw r24,r14
#if GAUNTLET_TAS_COMPAT
    call PackedDelta
#else
    call PackedDelta
#endif
    tst r24
    brne .Lchain_return
#if !GAUNTLET_TAS_COMPAT
    mov r18,r13
    sub r18,r12
    lsl r18
    ldi r30,lo8(s240_pair_lut+224)
    ldi r31,hi8(s240_pair_lut+224)
    add r30,r18
    adc r31,r1
    ldi r18,255
    st Z+,r18
    st Z,r18
#endif
    dec r12
    brne .Lchain_decode
    clr r24
    rjmp .Lchain_return
.Lchain_bad_data:
    ldi r24,4
.Lchain_return:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,8
#if GAUNTLET_TAS_COMPAT
    jmp __epilogue_restores__+20
#else
    jmp __epilogue_restores__+20
#endif
.size PackedChain,.-PackedChain
