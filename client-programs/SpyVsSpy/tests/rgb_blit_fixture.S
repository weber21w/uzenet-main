/* Isolated native primitive fixture, not a gameplay or raster candidate.
 * Up to 24 independent two-tile row cases per batch fit physical 4 KiB SRAM.
 * Row records: p0,p1,mask,bg-opacity,flags,nleft,row,x,pal1,pal2,pal3,pad,
 * eight original BG RGB bytes (distinct from the composed destination).
 * flags: bit0 horizontal flip, bit1 behind BG. All geometry is host supplied.
 */
#include <avr/io.h>
.global spy_rgb_pair_palette
.set spy_rgb_pair_palette,0xd00
.section .progmem.rgb_bg,"a",@progbits
.global rgb_backgrounds
rgb_backgrounds: .incbin "../data/mode13/rom-tiles.bin"
.section .progmem.rgb_reverse,"a",@progbits
.balign 256
.Lreverse: .incbin "../data/rgb/bitreverse.bin"
.section .bss
.global rgb_records,rgb_count,rgb_operation,rgb_tile,rgb_cycles
rgb_records: .skip 480
rgb_count: .skip 1
rgb_operation: .skip 1
rgb_tile: .skip 2
/* Native instruction costs measured by host via call entry/return stops. */
rgb_cycles: .skip 1
.section .text.main,"ax",@progbits
.global main,rgb_ready,rgb_done,rgb_row_begin,rgb_row_done
.global rgb_expand_begin,rgb_expand_done
main:
    cli
    clr r3
    inc r3
    clr r5
rgb_ready:
    lds r18,rgb_operation
    tst r18
    breq .Lrows
    rjmp .Lexpand
.Lrows:
    ldi r28,lo8(rgb_records)
    ldi r29,hi8(rgb_records)
    lds r2,rgb_count
    clr r3
    inc r3
.Lrow:
    ld r16,Y+
    ld r14,Y+
    ld r18,Y+
    ld r10,Y+
    ld r17,Y+
    ld r20,Y+
    ld r24,Y+
    lsl r24
    lsl r24
    lsl r24
    mov r22,r24
    ld r0,Y+
    add r24,r0
    mov r25,r3
    mov r23,r3
    ori r22,64
    /* r5 is the pair's low base, advanced by 128 bytes per record. */
    add r24,r5
    add r22,r5
    sbrs r17,0
    rjmp .Lnot_flipped
    mov r30,r16
    ldi r31,hi8(.Lreverse)
    lpm r16,Z
    mov r30,r14
    lpm r14,Z
.Lnot_flipped:
    ld r19,Y+
    ld r21,Y+
    ld r30,Y+
    adiw r28,1
    movw r12,r28
    adiw r28,8
    mov r0,r10
rgb_row_begin:
    sbrc r17,1
    rjmp .Lbehind
    call spy_rgb_blit_row
    rjmp rgb_row_done
.Lbehind:
    call spy_rgb_blit_behind_row
rgb_row_done:
    ldi r18,128
    add r5,r18
    adc r3,r1
    dec r2
    breq .Lrows_done
    rjmp .Lrow
.Lrows_done:
    rjmp rgb_done
.Lexpand:
    lds r22,rgb_tile
    lds r23,rgb_tile+1
    ldi r18,32
    mul r22,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(rgb_backgrounds))
    sbci r23,hi8(-(rgb_backgrounds))
    clr r24
    ldi r25,1
rgb_expand_begin:
    call spy_rgb_expand_tile
rgb_expand_done:
rgb_done:
    clr r3
    inc r3
    clr r5
    rjmp rgb_ready
