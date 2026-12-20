#include <avr/io.h>
#if RCP_SPRITE_OPACITY
.section .progmem.rcp_sprite_opacity,"a",@progbits
.global rcp_sprite_opacity
rcp_sprite_opacity:
#include "assets/sprite_opacity.inc"

.section .text.RcpBuildSpriteOpacity,"ax",@progbits
.global RcpBuildSpriteOpacity
.type RcpBuildSpriteOpacity,@function
/* Eight five-byte descriptors, fine X/Y. Results use the existing edge
 * scratch after decoded-car space, and are dead before edge-cache commit. */
RcpBuildSpriteOpacity:
    .irp reg,2,16,17,28,29
    push r\reg
    .endr
    movw r26,r24
    mov r16,r22
    mov r17,r20
    ldi r28,lo8(rcproam_vm_edge_pixels+192)
    ldi r29,hi8(rcproam_vm_edge_pixels+192)
    clr r2
.Lopacity_sprite:
    ld r20,X+
    add r20,r16
    andi r20,7
    ld r19,X+
    add r19,r17
    andi r19,7
    ld r25,X+
    ld r24,X+
    adiw r26,1
    tst r25
    brne .Lopacity_visible
    st Y+,r1
    st Y+,r1
    st Y+,r1
    rjmp .Lopacity_next
.Lopacity_visible:
    clr r21
    ldi r18,16
    ldi r25,4
    cp r2,r25
    brsh .Lopacity_effect
    andi r24,63
    cpi r24,33
    brlo 1f
    ori r21,1
1:  cpi r24,17
    brlo 2f
    cpi r24,49
    brsh 2f
    ori r21,2
2:  andi r24,31
    cpi r24,17
    brlo 3f
    ldi r25,32
    sub r25,r24
    mov r24,r25
3:  ldi r25,16
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(rcp_sprite_opacity))
    sbci r31,hi8(-(rcp_sprite_opacity))
    sbrc r21,1
    adiw r30,15
    rjmp .Lopacity_rows
.Lopacity_effect:
    cpi r24,5
    brlo 12f
    ldi r24,4
12:
    ldi r18,8
    ldi r25,8
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(rcp_sprite_opacity+272))
    sbci r31,hi8(-(rcp_sprite_opacity+272))
.Lopacity_rows:
    ldi r23,3
    clr r24
.Lopacity_row:
    lpm r25,Z+
    sbrc r21,1
    sbiw r30,2
    cpi r25,0xf0
    breq .Lopacity_advance
    sbrs r21,0
    rjmp 4f
    swap r25
    com r25
4:  mov r22,r25
    swap r22
    andi r22,15
    add r22,r20
    lsr r22
    lsr r22
    lsr r22
    andi r25,15
    add r25,r20
    lsr r25
    lsr r25
    lsr r25
    cpi r25,2
    breq .Lopacity_seven
    cpi r25,1
    breq .Lopacity_three
    ldi r25,1
    rjmp .Lopacity_first
.Lopacity_seven:
    ldi r25,7
    rjmp .Lopacity_first
.Lopacity_three:
    ldi r25,3
.Lopacity_first:
    tst r22
    breq .Lopacity_merge
    cpi r22,1
    breq 5f
    andi r25,4
    rjmp .Lopacity_merge
5:  andi r25,6
.Lopacity_merge:
    or r24,r25
.Lopacity_advance:
    inc r19
    cpi r19,8
    brlo 6f
    st Y+,r24
    clr r24
    clr r19
    dec r23
6:  dec r18
    brne .Lopacity_row
    st Y+,r24
    dec r23
    breq .Lopacity_next
    st Y+,r1
.Lopacity_next:
    inc r2
    ldi r25,8
    cp r2,r25
    breq .Lopacity_done
    rjmp .Lopacity_sprite
.Lopacity_done:
    .irp reg,29,28,17,16,2
    pop r\reg
    .endr
    ret
.size RcpBuildSpriteOpacity,.-RcpBuildSpriteOpacity

.section .text.RcpClaimSpriteCells,"ax",@progbits
.global RcpClaimSpriteCells
.type RcpClaimSpriteCells,@function
/* masks=r24, three row bytes=r22, fc=r20, fr=r18, available=r16.
 * Count first, then commit: rejection never changes the shared masks. */
RcpClaimSpriteCells:
    movw r30,r24
    movw r26,r22
    lsl r18
    lsl r18
    add r30,r18
    adc r31,r1
    mov r19,r20
    lsr r19
    lsr r19
    lsr r19
    add r30,r19
    adc r31,r1
    andi r20,7
    mov r0,r20
    ldi r22,3
    clr r24
.Lcells_count_row:
    rcall .Lcells_span
    mov r18,r20
    or r18,r21
    breq .Lcells_count_next
    ld r18,Z
    com r18
    and r18,r20
    rcall .Lcells_popcount
    tst r21
    breq .Lcells_count_next
    adiw r30,1
    ld r18,Z
    sbiw r30,1
    com r18
    and r18,r21
    rcall .Lcells_popcount
.Lcells_count_next:
    adiw r30,4
    dec r22
    brne .Lcells_count_row
    cp r16,r24
    brlo .Lcells_full
    sbiw r30,12
    sbiw r26,3
    ldi r22,3
.Lcells_commit_row:
    rcall .Lcells_span
    mov r18,r20
    or r18,r21
    breq .Lcells_commit_next
    ld r18,Z
    or r18,r20
    st Z,r18
    tst r21
    breq .Lcells_commit_next
    adiw r30,1
    ld r18,Z
    or r18,r21
    st Z,r18
    sbiw r30,1
.Lcells_commit_next:
    adiw r30,4
    dec r22
    brne .Lcells_commit_row
    ret
.Lcells_full:
    ldi r24,255
    ret
.Lcells_span:
    ld r20,X+
    clr r21
    mov r19,r0
    tst r19
    breq 8f
7:  lsl r20
    rol r21
    dec r19
    brne 7b
8:  ret
.Lcells_popcount:
    tst r18
    breq 10f
9:  inc r24
    mov r19,r18
    dec r18
    and r18,r19
    brne 9b
10: ret
.size RcpClaimSpriteCells,.-RcpClaimSpriteCells

.section .text.RcpSpriteTileIndices,"ax",@progbits
.global RcpSpriteTileIndices
.type RcpSpriteTileIndices,@function
/* out=r24, fc=r22, fr=r20, cols=r18, rows=r16. Missing cells use 255.
 * Ordered row walks share the single RAM tile already assigned to a cell. */
RcpSpriteTileIndices:
    movw r26,r24
    mov r25,r16
.Lindices_row:
    ldi r30,lo8(rcproam_vm_row_start)
    ldi r31,hi8(rcproam_vm_row_start)
    add r30,r20
    adc r31,r1
    ld r23,Z+
    lds r0,rcproam_vm_ram_tile_used
    cpi r20,24
    brsh 11f
    ld r0,Z
11: mov r24,r23
    clr r19
    lsl r24
    rol r19
    ldi r30,lo8(rcproam_vm_ram_tiles_list)
    ldi r31,hi8(rcproam_vm_ram_tiles_list)
    add r30,r24
    adc r31,r19
    mov r21,r22
    mov r19,r18
.Lindices_col:
    cp r23,r0
    brsh .Lindices_missing
    ld r24,Z
    cp r24,r21
    breq .Lindices_found
    brsh .Lindices_missing
    adiw r30,2
    inc r23
    rjmp .Lindices_col
.Lindices_found:
    st X+,r23
    rjmp .Lindices_next
.Lindices_missing:
    ldi r24,255
    st X+,r24
.Lindices_next:
    inc r21
    dec r19
    brne .Lindices_col
    inc r20
    dec r25
    brne .Lindices_row
    ret
.size RcpSpriteTileIndices,.-RcpSpriteTileIndices

.section .text.RcpProjectCar,"ax",@progbits
.global RcpProjectCar
.type RcpProjectCar,@function
/* c=r24, camX=r22, camY=r20, descriptor=r18. Palette is untouched. */
RcpProjectCar:
    movw r30,r24
    movw r26,r18
    ldd r24,Z+2
    ldd r25,Z+3
    sub r24,r22
    sbc r25,r23
    sbiw r24,8
    ldd r22,Z+4
    ldd r23,Z+5
    sub r22,r20
    sbc r23,r21
    subi r22,8
    sbci r23,0
    st X+,r24
    st X+,r22
    clr r20
    or r25,r23
    brne 13f
    cpi r24,209
    brsh 13f
    cpi r22,177
    brsh 13f
    ldi r20,1
13: st X+,r20
    ldd r20,Z+6
    subi r20,-128
    lsr r20
    lsr r20
    st X,r20
    ret
.size RcpProjectCar,.-RcpProjectCar

.section .text.RcpSeriesApply,"ax",@progbits
.global RcpSeriesApply
.type RcpSeriesApply,@function
/* car=r24, input=r22. Purchases retain engine/acceleration/grip order. */
RcpSeriesApply:
    ldi r18,1
    mov r20,r24
    tst r20
    breq 15f
14: lsl r18
    dec r20
    brne 14b
15: lds r20,rcp_series+12
    and r20,r18
    breq 16f
    clr r24
    ret
16: ldi r26,lo8(rcp_series+8)
    ldi r27,hi8(rcp_series+8)
    add r26,r24
    adc r27,r1
    ldi r30,lo8(rcp_series)
    ldi r31,hi8(rcp_series)
    lsl r24
    add r30,r24
    adc r31,r1
    ld r19,X
    ld r24,Z
    ldd r25,Z+1
    clr r23
    sbrs r22,5
    rjmp .Lbuy_accel
    mov r20,r25
    andi r20,7
    rcall .Lbuy_cost
    brcs .Lbuy_accel
    inc r25
    ldi r23,1
.Lbuy_accel:
    sbrs r22,6
    rjmp .Lbuy_tire
    mov r20,r24
    swap r20
    lsr r20
    andi r20,7
    rcall .Lbuy_cost
    brcs .Lbuy_tire
    subi r24,-32
    ldi r23,1
.Lbuy_tire:
    sbrs r22,7
    rjmp .Lbuy_store
    mov r20,r24
    lsr r20
    lsr r20
    andi r20,7
    rcall .Lbuy_cost
    brcs .Lbuy_store
    subi r24,-4
    ldi r23,1
.Lbuy_store:
    st Z,r24
    std Z+1,r25
    st X,r19
    sbrs r22,3
    rjmp 17f
    lds r20,rcp_series+12
    or r20,r18
    sts rcp_series+12,r20
    ldi r23,1
17: mov r24,r23
    ret
.Lbuy_cost:
    cpi r20,4
    brsh .Lbuy_no
    lsl r20
    subi r20,-2
    cp r19,r20
    brlo .Lbuy_no
    sub r19,r20
    clc
    ret
.Lbuy_no:
    sec
    ret
.size RcpSeriesApply,.-RcpSeriesApply
#endif
