/* Alias-free original-ROM background conversion for the RGB experiment.
 * Uses the SAME 16-byte interleaved 2bpp CHR as SpyRam13, not a second atlas.
 * Four independent BG palettes each have 16 RGB pairs (32 bytes). Only
 * original colour zero shares the NES universal backdrop. Visible RGB zero
 * remains opaque when its original source colour is nonzero.
 */
.section .progmem.spy_rgb_bg_dac,"a",@progbits
.balign 64
.Ldac: .incbin "../data/rgb-background/dac.bin"
.section .progmem.spy_rgb_bg_opacity,"a",@progbits
.balign 256
.Lopacity: .incbin "../data/rgb-background/opacity4.bin"
.section .progmem.spy_rgb_bg_deplane,"a",@progbits
.balign 256
.Ldeplane: .incbin "../data/rgb-background/deplane.bin"
.section .progmem.spy_rgb_bg_reverse,"a",@progbits
.balign 256
.Lreverse: .incbin "../data/rgb-background/reverse8.bin"

/* Compact CHR row fetch, internal assembly ABI:
 * r25:r24 = FLASH pointer to two interleaved 2bpp bytes; r22 bit0=H flip.
 * Returns original-style plane0 in r16, plane1 in r14. Those two registers
 * are explicit outputs; all OTHER AVR callee saves are preserved. This lets
 * the existing RGB blitter share the production 8 KiB compact CHR atlas.
 */
.section .text.spy_rgb_fetch_sprite_row,"ax",@progbits
.global spy_rgb_fetch_sprite_row
.type spy_rgb_fetch_sprite_row,@function
spy_rgb_fetch_sprite_row:
    movw r30,r24
    lpm r18,Z+
    lpm r19,Z
    ldi r31,hi8(.Ldeplane)
    mov r30,r18
    lpm r18,Z
    mov r30,r19
    lpm r19,Z
    mov r16,r18
    andi r16,240
    mov r24,r19
    swap r24
    andi r24,15
    or r16,r24
    swap r18
    andi r18,240
    andi r19,15
    or r18,r19
    mov r14,r18
    sbrs r22,0
    rjmp .Lfetched
    ldi r31,hi8(.Lreverse)
    mov r30,r16
    lpm r16,Z
    mov r30,r14
    lpm r14,Z
.Lfetched:
    ret
.size spy_rgb_fetch_sprite_row,.-spy_rgb_fetch_sprite_row

/* Convert twelve nontransparent sprite colours directly. src=r25:r24,
 * destination=r23:r22 (12 SRAM bytes), PPUMASK=r20. BG pairs stay intact.
 */
.section .text.spy_rgb_make_sprite_palette,"ax",@progbits
.global spy_rgb_make_sprite_palette
.type spy_rgb_make_sprite_palette,@function
spy_rgb_make_sprite_palette:
    push r28
    push r29
    movw r28,r24
    movw r26,r22
    ldi r21,63
    sbrc r20,0
    ldi r21,48
    ldi r31,hi8(.Ldac)
    ldi r25,4
.Lsprite_palette:
    adiw r28,1
    .rept 3
    ld r30,Y+
    and r30,r21
    ori r30,lo8(.Ldac)
    lpm r0,Z
    st X+,r0
    .endr
    dec r25
    brne .Lsprite_palette
    pop r29
    pop r28
    ret
.size spy_rgb_make_sprite_palette,.-spy_rgb_make_sprite_palette

/* r25:r24 points to 16 original NES BG palette bytes in SRAM; r22=PPUMASK.
 * Output: 128 bytes at spy_rgb_bg_pairs (page+128). A pair index is
 *   palette*32 + 2*(left_source_colour + 4*right_source_colour).
 * Sprite palette bytes and source palette RAM are never modified.
 * Grayscale follows PPUMASK bit0; emphasis is outside this experiment's scope.
 * Preserves AVR callee saves, r1=0 on entry/return.
 */
.section .text.spy_rgb_make_bg_palette,"ax",@progbits
.global spy_rgb_make_bg_palette
.type spy_rgb_make_bg_palette,@function
spy_rgb_make_bg_palette:
    push r28
    push r29
    movw r28,r24
    ldi r26,lo8(spy_rgb_bg_pairs)
    ldi r27,hi8(spy_rgb_bg_pairs)
    ldi r23,63
    sbrc r22,0
    ldi r23,48
    ld r30,Y+
    and r30,r23
    ori r30,lo8(.Ldac)
    ldi r31,hi8(.Ldac)
    lpm r18,Z
    ldi r25,4
.Lpalette:
    ld r30,Y+
    and r30,r23
    ori r30,lo8(.Ldac)
    lpm r19,Z
    ld r30,Y+
    and r30,r23
    ori r30,lo8(.Ldac)
    lpm r20,Z
    ld r30,Y+
    and r30,r23
    ori r30,lo8(.Ldac)
    lpm r21,Z
    .irp right,18,19,20,21
    .irp left,18,19,20,21
    st X+,r\left
    st X+,r\right
    .endr
    .endr
    /* Skip the following palette's unused colour-zero entry. */
    adiw r28,1
    dec r25
    brne .Lpalette
    pop r29
    pop r28
    ret
.size spy_rgb_make_bg_palette,.-spy_rgb_make_bg_palette

.macro BG_PAIR source,high=0
    mov r28,\source
.if \high
    swap r28
.endif
    andi r28,15
    lsl r28
    or r28,r20
    ld r0,Y+
    st X+,r0
    ld r0,Y
    st X+,r0
.endm

.macro BG_SETUP
    push r28
    push r29
    movw r26,r24
    movw r30,r22
    swap r20
    lsl r20
    ori r20,lo8(spy_rgb_bg_pairs)
    ldi r29,hi8(spy_rgb_bg_pairs)
.endm

/* dst=r25:r24, packed CHR FLASH source=r23:r22, palette index=r20 (0..3).
 * Writes exactly 64 RGB bytes. The pair table is 128-byte aligned at page+128.
 * No destination pixel reads, dynamic palette aliases or SPI operations.
 */
.section .text.spy_rgb_expand_bg_tile,"ax",@progbits
.global spy_rgb_expand_bg_tile
.type spy_rgb_expand_bg_tile,@function
spy_rgb_expand_bg_tile:
    BG_SETUP
    .rept 16
    lpm r18,Z+
    BG_PAIR r18
    BG_PAIR r18,1
    .endr
    pop r29
    pop r28
    ret
.size spy_rgb_expand_bg_tile,.-spy_rgb_expand_bg_tile

/* Same inputs for one 8-pixel row (two flash bytes), with output r24=original
 * BG opacity, bit7 first. X advances by eight bytes. r20 is call-clobbered.
 * Mask formation depends on CHR source colours, never the selected RGB byte.
 */
.section .text.spy_rgb_expand_bg_row,"ax",@progbits
.global spy_rgb_expand_bg_row
.type spy_rgb_expand_bg_row,@function
spy_rgb_expand_bg_row:
    BG_SETUP
    lpm r18,Z+
    BG_PAIR r18
    BG_PAIR r18,1
    lpm r19,Z
    BG_PAIR r19
    BG_PAIR r19,1
    mov r30,r18
    ldi r31,hi8(.Lopacity)
    lpm r24,Z
    swap r24
    mov r30,r19
    lpm r0,Z
    or r24,r0
    pop r29
    pop r28
    ret
.size spy_rgb_expand_bg_row,.-spy_rgb_expand_bg_row

/* Same tile inputs, plus r19:r18=8-byte opacity destination. Used to validate
 * native original-BG data for priority. Callers needing no opacity use the
 * faster tile routine above. Preserves all AVR callee saves.
 */
.section .text.spy_rgb_expand_bg_tile_masked,"ax",@progbits
.global spy_rgb_expand_bg_tile_masked
.type spy_rgb_expand_bg_tile_masked,@function
spy_rgb_expand_bg_tile_masked:
    .irp n,10,11,12,13,14,15,16,17
    push r\n
    .endr
    mov r10,r20
    ldi r20,8
    mov r11,r20
    movw r12,r22
    movw r14,r24
    movw r16,r18
.Lmasked_row:
    movw r24,r14
    movw r22,r12
    mov r20,r10
    call spy_rgb_expand_bg_row
    movw r30,r16
    st Z+,r24
    movw r16,r30
    movw r14,r26
    ldi r18,2
    add r12,r18
    adc r13,r1
    dec r11
    brne .Lmasked_row
    .irp n,17,16,15,14,13,12,11,10
    pop r\n
    .endr
    ret
.size spy_rgb_expand_bg_tile_masked,.-spy_rgb_expand_bg_tile_masked
