/* Compose admitted original sprites directly into the immutable row's pair
 * representation. Background opacity is its original nonzero2bpp identity.
 * A separate160-bit claim map preserves first-sprite priority even when a
 * behind-background sprite leaves the background visible. No tile/color cap.
 */
#include "sparse_config.h"
#include "owned_config.h"
#include "stream_config.h"
#include "../data/stream/config.inc"
#define CACHE SPY_OWNED_BG_BASE
.section .progmem.spy_owned_bg_pairs,"a",@progbits
.Lowned_bg_pair_low: .incbin "../data/owned/background-pairs-low.bin"
.Lowned_bg_pair_high: .incbin "../data/owned/background-pairs-high.bin"
.section .text.spy_owned_pairs,"ax",@progbits
.global spy_owned_pair_compose
spy_owned_pair_compose:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    mov r18,r2
    subi r18,8
    ldi r19,50
    mul r18,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-CACHE)
    sbci r23,hi8(-CACHE)
    ldi r24,1
    SPARSE_PTR r20,r21,128
    ldi r18,50
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r26,r27,128
    movw r28,r14
    ldi r18,10
.Lowned_pair_palette:
    ld r19,X+
    ldi r20,hi8(spy_owned_lut)
    add r19,r20
    st Y+,r19
    dec r18
    brne .Lowned_pair_palette
    ldi r17,40
.Lowned_pair_background:
    ld r18,X+
    ldi r30,lo8(.Lowned_bg_pair_low)
    ldi r31,hi8(.Lowned_bg_pair_low)
    add r30,r18
    adc r31,r1
    lpm r19,Z
    st Y+,r19
    ldi r30,lo8(.Lowned_bg_pair_high)
    ldi r31,hi8(.Lowned_bg_pair_high)
    add r30,r18
    adc r31,r1
    lpm r19,Z
    st Y+,r19
    dec r17
    brne .Lowned_pair_background
    ldi r18,20
.Lowned_pair_clear_claim:
    st Y+,r1
    dec r18
    brne .Lowned_pair_clear_claim
    sbrs r4,4
    rjmp .Lowned_pairs_done
    lds r18,spy_owned_admitted
    tst r18
    SPARSE_FAR_EQ .Lowned_pairs_done
    clr r5
.Lowned_pair_sprite:
    mov r18,r5
    lsl r18
    lsl r18
    ldi r26,lo8(spy_owned_oam)
    ldi r27,hi8(spy_owned_oam)
    add r26,r18
    adc r27,r1
    ld r18,X+
    mov r16,r2
    sub r16,r18
    dec r16
    ld r24,X+
    ld r6,X+
    ld r7,X
    sbrs r6,7
    rjmp .Lowned_pair_y_ready
    ldi r18,7
    sbrc r3,5
    ldi r18,15
    sub r18,r16
    mov r16,r18
.Lowned_pair_y_ready:
    clr r20
    sbrc r3,5
    rjmp .Lowned_pair_tall
    sbrc r3,3
    inc r20
    rjmp .Lowned_pair_chr
.Lowned_pair_tall:
    mov r20,r24
    andi r20,1
    andi r24,254
    sbrc r16,3
    subi r24,255
.Lowned_pair_chr:
    mov r18,r16
    andi r18,7
    call spy_owned_chr_row
    clr r12
.Lowned_pair_pixel:
    mov r18,r7
    add r18,r12
    SPARSE_FAR_HS .Lowned_pair_no_wrap
    rjmp .Lowned_pair_pixel_next
.Lowned_pair_no_wrap:
    cpi r18,48
    brsh .Lowned_pair_crop_left
    rjmp .Lowned_pair_pixel_next
.Lowned_pair_crop_left:
    cpi r18,208
    SPARSE_FAR_HS .Lowned_pair_pixel_next
    subi r18,48
    mov r8,r18
    mov r18,r12
    sbrs r6,6
    rjmp .Lowned_pair_source_x
    ldi r18,7
    sub r18,r12
.Lowned_pair_source_x:
    mov r19,r18
    lsr r19
    SPARSE_PTR r30,r31,SPY_OWNED_CHR_ROW
    add r30,r19
    adc r31,r1
    ld r19,Z
    sbrc r18,0
    swap r19
    andi r19,3
    SPARSE_FAR_EQ .Lowned_pair_pixel_next
    mov r13,r19
    mov r18,r8
    lsr r18
    lsr r18
    lsr r18
    SPARSE_PTR r26,r27,90
    add r26,r18
    adc r27,r1
    mov r19,r8
    andi r19,7
    ldi r18,1
.Lowned_pair_claim_mask:
    tst r19
    breq .Lowned_pair_claim_ready
    lsl r18
    dec r19
    rjmp .Lowned_pair_claim_mask
.Lowned_pair_claim_ready:
    ld r19,X
    mov r20,r19
    and r20,r18
    SPARSE_FAR_NE .Lowned_pair_pixel_next
    or r19,r18
    st X,r19
    mov r18,r8
    lsr r18
    SPARSE_PTR r26,r27,10
    add r26,r18
    adc r27,r1
    ld r9,X
    ldi r30,lo8(spy_owned_pair_vertices)
    ldi r31,hi8(spy_owned_pair_vertices)
    add r30,r9
    adc r31,r1
    lpm r10,Z+
    lpm r11,Z
    sbrs r6,5
    rjmp .Lowned_pair_draw
    mov r18,r10
    sbrc r8,0
    mov r18,r11
    tst r18
    SPARSE_FAR_NE .Lowned_pair_pixel_next
.Lowned_pair_draw:
    mov r18,r6
    andi r18,3
    mov r19,r18
    lsl r18
    add r18,r19
    add r18,r13
    subi r18,253
    sbrc r8,0
    rjmp .Lowned_pair_odd
    mov r10,r18
    rjmp .Lowned_pair_store
.Lowned_pair_odd:
    mov r11,r18
.Lowned_pair_store:
    mov r18,r11
    swap r18
    or r18,r10
    ldi r30,lo8(spy_owned_pair_encode)
    ldi r31,hi8(spy_owned_pair_encode)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    st X,r24
.Lowned_pair_pixel_next:
    inc r12
    ldi r18,8
    cp r12,r18
    brsh .Lowned_pair_next_sprite
    rjmp .Lowned_pair_pixel
.Lowned_pair_next_sprite:
    inc r5
    lds r18,spy_owned_admitted
    cp r5,r18
    brsh .Lowned_pairs_done
    rjmp .Lowned_pair_sprite
.Lowned_pairs_done:
    clr r24
    ldi r22,90
    SPARSE_LEAVE
