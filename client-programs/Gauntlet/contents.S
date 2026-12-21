/* Cold object creation. The C translation is kept for C_REFERENCE checks. */
#include <avr/io.h>
#if !GAUNTLET_C_REFERENCE
/* Initialization data is split around live dragon state and sound streams. */
.section .text.Initial,"ax",@progbits
.global Initial
Initial:
    clr r25
    cpi r24,112
    brlo 1f
    subi r24,152
    sbci r25,0
1:  subi r24,lo8(-(97088+0x190))
    sbci r25,hi8(-(97088+0x190))
    jmp SpiReadByte1

.section .text.SpecialRegister,"ax",@progbits
.global SpecialRegister
SpecialRegister:
    cpi r22,25
    breq 1f
    cpi r22,27
    breq 1f
    cpi r22,75
    breq 1f
    ret
1:  mov r18,r24
    ldi r24,lo8(11824)
    ldi r25,hi8(11824)
    call SpiReadByte0
    mov r19,r24
    clr r21
.Lregister_next:
    cp r21,r19
    breq .Lregister_store
    mov r24,r21
    clr r25
    subi r24,lo8(-11825)
    sbci r25,hi8(-11825)
    call SpiReadByte0
    cp r24,r18
    breq .Lregister_done
    ldi r25,4
    call NesReadSlow
    cpi r24,25
    breq 1f
    cpi r24,27
    breq 1f
    cpi r24,75
    brne .Lregister_store
1:  inc r21
    rjmp .Lregister_next
.Lregister_store:
    cpi r21,7
    breq .Lregister_done
    mov r24,r21
    clr r25
    subi r24,lo8(-11825)
    sbci r25,hi8(-11825)
    mov r22,r18
    call SpiWriteByte0
    cp r21,r19
    brne .Lregister_done
    mov r22,r19
    inc r22
    ldi r24,lo8(11824)
    ldi r25,hi8(11824)
    jmp SpiWriteByte0
.Lregister_done:
    ret

.section .text.PlaceContents,"ax",@progbits
.global PlaceContents
.type PlaceContents,@function
/* r10 slot, r11 kind, r12 state, r13 initialize, r14 x, r15 y,
 * r16 live, r17 blocked. Eight-byte Monster on the stack. */
PlaceContents:
    ldi r26,8
    clr r27
    ldi r30,lo8(pm(.Lcontents_start))
    ldi r31,hi8(pm(.Lcontents_start))
    jmp __prologue_saves__+16
.Lcontents_start:
    mov r10,r24
    mov r11,r22
    mov r12,r20
    mov r13,r18
    call SpecialRegister
    clr r16
    ldi r17,1
    mov r24,r11
    cpi r24,3
    breq .Lcontents_live
    subi r24,18
    cpi r24,9
    brlo .Lcontents_live
    subi r24,10
    cpi r24,18
    brlo .Lcontents_live
    mov r24,r11
    subi r24,10
    cpi r24,3
    brsh 1f
#if !GAUNTLET_TAS_COMPAT
    sts plate_present,r17
#endif
    rjmp .Lcontents_floor
1:  subi r24,44
    cpi r24,6
    brlo .Lcontents_floor
    subi r24,8
    cpi r24,2
    brlo .Lcontents_floor
    cpi r24,9
    brne .Lcontents_xy
.Lcontents_floor:
    clr r17
    rjmp .Lcontents_xy
.Lcontents_live:
    ldi r16,1
    clr r17
.Lcontents_xy:
    mov r24,r10
    call ObjectX
    lsr r24
    lsr r24
    mov r14,r24
    mov r24,r10
    ldi r25,5
    call NesReadSlow
    lsr r24
    lsr r24
    mov r15,r24
    std Y+1,r14
    std Y+2,r15
    std Y+3,r11
    std Y+5,r12
    /* Four corners, including the original wrapped X at column 63. */
    clr r19
.Lcontents_cell:
    mov r24,r15
    sbrc r19,1
    inc r24
    ldi r18,64
    mul r24,r18
    movw r24,r0
    clr r1
    mov r18,r14
    sbrc r19,0
    inc r18
    andi r18,63
    add r24,r18
    adc r25,r1
    subi r24,lo8(-88384)
    sbci r25,hi8(-88384)
    mov r22,r17
    call SpiWriteByte1
    movw r24,r22
    subi r24,lo8(88384-11840)
    sbci r25,hi8(88384-11840)
    clr r22
    tst r16
    brne 1f
    mov r22,r10
    inc r22
1:  call SpiWriteByte0
    inc r19
    cpi r19,4
    brne .Lcontents_cell
    mov r20,r11
    cpi r20,75
    breq .Lcontents_blank
    tst r16
    breq 1f
    cpi r20,28
    brsh 1f
.Lcontents_blank:
    clr r20
1:  mov r24,r14
    mov r22,r15
    call LevelObject
    tst r16
    breq .Lcontents_done
    tst r13
    breq .Lcontents_draw
    clr r24
    mov r18,r11
    cpi r18,25
    brne 1f
    ldi r24,8
1:  std Y+4,r24
    ldi r24,1
    cpi r18,26
    brne 1f
    clr r24
1:  std Y+6,r24
    mov r24,r10
    ldi r25,6
    call NesReadSlow
    std Y+7,r24
    std Y+8,r1
    mov r24,r10
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    call Put
    mov r24,r14
    mov r22,r15
    mov r20,r10
    inc r20
    call Occupy
    lds r24,monster_active
    inc r24
    sts monster_active,r24
#if GAUNTLET_DIAGNOSTICS
    lds r18,monster_peak
    cp r18,r24
    brsh 1f
    sts monster_peak,r24
1:
#endif
.Lcontents_draw:
    mov r24,r11
    cpi r24,28
    brsh .Lcontents_done
    cpi r24,26
    breq .Lcontents_done
    ldi r18,8
    mul r10,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-(96064+3))
    sbci r25,hi8(-(96064+3))
    call SpiReadByte1
    mov r18,r24
    mov r24,r14
    mov r22,r15
    mov r20,r11
    call LevelMonster
.Lcontents_done:
    adiw r28,8
    ldi r30,10
    jmp __epilogue_restores__+16
.size PlaceContents,.-PlaceContents
#endif
