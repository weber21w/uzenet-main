#include <avr/io.h>
/* Untimed foreground object removal. Original C remains in TAS builds. */
#if !GAUNTLET_TAS_COMPAT
.section .text.EraseObject,"ax",@progbits
.global EraseObject
.type EraseObject,@function
/* slot r24. The raw SPI bulk writer preserves r20:r23 and all saved
 * registers: retain the zero-pair pointer and advance the address directly
 * through the four layers. Order matches C, including both sack reads,
 * wall invalidation before writes and complete adjacent-wall redraws. */
EraseObject:
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    push r1
    push r1
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    mov r16,r24
    cpi r24,2
    brlo .Lerase_sack
    cpi r24,128
    brlo .Lerase_actor
    subi r24,126
.Lerase_sack:
    ldi r18,6
    mul r24,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-120196)
    sbci r25,hi8(-120196)
    /* The byte SPI adapter preserves r22:r23, including this address. */
    call SpiReadByte1
    mov r14,r24
    movw r24,r22
    adiw r24,1
    call SpiReadByte1
    mov r15,r24
    clr r17
    rjmp .Lerase_layers
.Lerase_actor:
    call ObjectX
    lsr r24
    lsr r24
    mov r14,r24
    mov r24,r16
    ldi r25,5
    call NesReadSlow
    lsr r24
    lsr r24
    mov r15,r24
.Lerase_kind:
    mov r24,r16
    ldi r25,0
    subi r24,lo8(-15808)
    sbci r25,hi8(-15808)
    call SpiReadByte0
    ldi r17,1
    subi r24,4
    cpi r24,2
    brlo .Lerase_wall
    subi r24,3
    cpi r24,3
    brlo .Lerase_wall
    clr r17
    rjmp .Lerase_layers
.Lerase_wall:
    mov r24,r14
    mov r22,r15
    call LevelWallRemoved
.Lerase_layers:
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    ldi r18,64
    mul r15,r18
    movw r22,r0
    clr r1
    add r22,r14
    adc r23,r1
    subi r22,lo8(-11840)
    sbci r23,hi8(-11840)
    ldi r18,2
    mov r13,r18
.Lerase_row:
    ldi r24,0
    rcall .Lerase_pair
    subi r22,lo8(-(88384-65536-11840))
    sbci r23,hi8(-(88384-65536-11840))
    ldi r24,1
    rcall .Lerase_pair
    subi r22,lo8(-(80704-88384))
    sbci r23,hi8(-(80704-88384))
    ldi r24,1
    rcall .Lerase_pair
    subi r22,lo8(-(84544-80704))
    sbci r23,hi8(-(84544-80704))
    ldi r24,1
    rcall .Lerase_pair
    dec r13
    breq .Lerase_unlink
    subi r22,lo8(-(11840-(84544-65536)+64))
    sbci r23,hi8(-(11840-(84544-65536)+64))
    rjmp .Lerase_row
.Lerase_unlink:
    cpi r16,2
    brlo .Lerase_sack_clear
    cpi r16,128
    brsh .Lerase_sack_clear
    mov r24,r16
    mov r22,r14
    call ObjectFree
    rjmp .Lerase_lookup
.Lerase_sack_clear:
    mov r24,r16
    cpi r24,2
    brlo 1f
    subi r24,126
1:  call GameBit
    com r24
    push r24
    ldi r24,lo8(120224)
    ldi r25,hi8(120224)
    call SpiReadByte1
    pop r22
    and r22,r24
    ldi r24,lo8(120224)
    ldi r25,hi8(120224)
    call SpiWriteByte1
    cpi r16,128
    brsh .Lerase_restore
.Lerase_lookup:
    mov r24,r16
    ldi r25,0
    subi r24,lo8(-15808)
    sbci r25,hi8(-15808)
    ldi r22,0
    call SpiWriteByte0
    mov r24,r16
    ldi r25,0
    subi r24,lo8(-15680)
    sbci r25,hi8(-15680)
    ldi r22,0
    call SpiWriteByte0
.Lerase_restore:
    mov r24,r14
    mov r22,r15
    call LevelRestore
    tst r17
    breq .Lerase_done
.Lerase_redraw:
    call LevelWallTick
    tst r24
    breq .Lerase_done
    call QueueDraw
    rjmp .Lerase_redraw
.Lerase_done:
    ldi r24,1
    sts interaction_work,r24
    pop r0
    pop r0
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    ret
.Lerase_pair:
    ldi r18,2
    clr r19
    jmp SpiRamWriteFrom
.size EraseObject,.-EraseObject
#endif
