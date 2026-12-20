/* Experimental RGB332 RAM-tile primitives. No production raster is changed.
 * Original NES sprite pixel semantics: CHR colour zero is transparent;
 * priority tests ORIGINAL background opacity, independently of its RGB byte.
 * Inputs remain original 2bpp planes. There is no expanded sprite atlas.
 */

/* Internal row ABI, for assembly callers:
 * r25:r24 = first destination, r23:r22 = next tile's row start
 * r20 = pixels before switching destination (1..8)
 * r18 = admitted/cropped pixels, bit7 first
 * r16/r14 = CHR plane0/plane1, bit7 first (already flipped if required)
 * r19/r21/r30 = original palette colours 1/2/3 as RGB332 bytes
 * Behind entry additionally accepts ORIGINAL BG opacity in r0, bit7 first,
 * and r13:r12 points to eight ORIGINAL background RGB bytes. An opaque
 * behind-BG sprite owns its pixel even where BG hides it: restore that BG
 * byte over any lower-priority sprite already drawn. Skipping would be wrong.
 * Preserves AVR callee saves, including the two source planes; r1 stays zero.
 * Each destination fragment stays inside a 64-byte-aligned RAM tile. This
 * permits INC XL. A masked fragment may have a dummy pointer: no load/store.
 */
.macro RGB_PIXEL last=0,behind=0
.if \behind
    bst r31,7
    lsl r31
.endif
    lsl r18
    brcc .Lskip\@
.if \behind
    brtc .Lsprite_color\@
    ld r0,Y
    rjmp .Lcolor\@
.Lsprite_color\@:
.endif
    mov r0,r19
    sbrs r14,7
    rjmp .Lcolor\@
    mov r0,r21
    sbrc r16,7
    mov r0,r30
.Lcolor\@:
    st X,r0
.Lskip\@:
.if !\last
.if \behind
    adiw r28,1
.endif
    inc r26
    lsl r16
    lsl r14
    dec r20
    brne .Lsame\@
    movw r26,r22
.Lsame\@:
.endif
.endm

.section .text.spy_rgb_blit_row,"ax",@progbits
.global spy_rgb_blit_behind_row,spy_rgb_blit_row
.type spy_rgb_blit_behind_row,@function
.type spy_rgb_blit_row,@function
spy_rgb_blit_behind_row:
    mov r31,r0
    mov r0,r16
    or r0,r14
    and r18,r0
    brne .Lbehind_nonempty
    ret
.Lbehind_nonempty:
    push r16
    push r14
    push r28
    push r29
    movw r28,r12
    movw r26,r24
    .rept 7
    RGB_PIXEL 0,1
    .endr
    RGB_PIXEL 1,1
    pop r29
    pop r28
    pop r14
    pop r16
    ret
.size spy_rgb_blit_behind_row,.-spy_rgb_blit_behind_row
spy_rgb_blit_row:
    mov r0,r16
    or r0,r14
    and r18,r0
    brne .Lnonempty
    ret
.Lnonempty:
    push r16
    push r14
    movw r26,r24
    .rept 7
    RGB_PIXEL
    .endr
    RGB_PIXEL 1
    pop r14
    pop r16
.Lempty:
    ret
.size spy_rgb_blit_row,.-spy_rgb_blit_row

/* Expand a packed flash background into an RGB RAM tile, using the existing
 * 256-byte consecutive-pair DAC lookup (including its original 15 colours).
 * r25:r24 destination, r23:r22 FLASH source. Callee saves preserved.
 * spy_rgb_pair_palette must be page aligned; a valid pair index is <=254.
 * No SPI access and no RGB sentinel values or palette reductions.
 */
.section .text.spy_rgb_expand_tile,"ax",@progbits
.global spy_rgb_expand_tile
.type spy_rgb_expand_tile,@function
spy_rgb_expand_tile:
    push r28
    push r29
    movw r26,r24
    movw r30,r22
    ldi r29,hi8(spy_rgb_pair_palette)
    .rept 32
    lpm r28,Z+
    ld r0,Y+
    st X+,r0
    ld r0,Y
    st X+,r0
    .endr
    pop r29
    pop r28
    ret
.size spy_rgb_expand_tile,.-spy_rgb_expand_tile
