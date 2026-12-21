/* Read a live 31x25 window from the 64x60 pattern-ID grid at SPI 220000.
 * X wraps at 64 tiles; Y clamps at row59, including the guard rows. Fine
 * scroll is published from the same camera words. C ABI, six saved bytes,
 * no static SRAM. Caller owns busy; allocation/composition follow this call.
 */
#include <avr/io.h>
#include "cache-layout.h"
.section .text.FullColorMapWindow,"ax",@progbits
.global FullColorMapWindow,FullColorWindowLoad
.set FullColorWindowLoad,FullColorMapWindow
.type FullColorMapWindow,@function
FullColorMapWindow:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    lds r24,fc_camera_x
    lds r25,fc_camera_x+1
    mov r18,r24
    andi r18,7
    sts fc_xfine,r18
    .rept 3
    lsr r24
    .endr
    /* Only nine world-X bits survive modulo 64 tiles. Copy the high
     * word's low bit into tile bit five instead of shifting the whole word. */
    bst r25,0
    bld r24,5
    mov r14,r24
    lds r24,fc_camera_y
    lds r25,fc_camera_y+1
    mov r18,r24
    andi r18,7
    sts fc_yfine,r18
    .rept 3
    lsr r25
    ror r24
    .endr
    cpi r24,60
    cpc r25,r1
    brlo 1f
    ldi r24,59
1:  mov r17,r24
    ldi r24,64
    sub r24,r14
    cpi r24,32
    brlo 2f
    ldi r24,31
2:  mov r16,r24
    ldi r24,25
    mov r15,r24
    ldi r28,0
    ldi r29,1
.Lmap_row:
    movw r20,r28
    mov r18,r16
    mov r24,r14
    rcall .Lmap_read
    cpi r16,31
    breq .Lmap_row_done
    movw r20,r28
    add r20,r16
    adc r21,r1
    ldi r18,31
    sub r18,r16
    clr r24
    rcall .Lmap_read
.Lmap_row_done:
    dec r15
    breq .Lmap_done
    adiw r28,31
    cpi r28,lo8(0x100+744)
    brne 3f
    ldi r28,lo8(FC_LAST_ROW)
    ldi r29,hi8(FC_LAST_ROW)
3:  cpi r17,59
    breq .Lmap_row
    inc r17
    rjmp .Lmap_row
.Lmap_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.Lmap_read:
    ldi r19,64
    mul r17,r19
    movw r22,r0
    clr r1
    add r22,r24
    adc r23,r1
    subi r22,lo8(-(FC_WORLD_GRID_BASE-196608))
    sbci r23,hi8(-(FC_WORLD_GRID_BASE-196608))
    ldi r24,3
    clr r19
    jmp SpiRamReadInto
.size FullColorMapWindow,.-FullColorMapWindow
