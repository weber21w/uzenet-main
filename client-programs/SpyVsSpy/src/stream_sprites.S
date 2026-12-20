/* Native source OAM -> streamed renderer's 4bpp cache, no host composition.
 * r24=PPUCTRL, r22=effective PPUMASK; return0 success,1 tiles,2 colors,
 * 3 unsupported PPU/color mode,4 stale/invalid BG metadata. Preserve r2-r17/Y.
 * Caller owns SPI and keeps scanout blank. Build fresh background metadata
 * first. All original OAM/CHR/NT/palette reads come from the canonical cache.
 */
#include "ppu_config.h"
#include "stream_config.h"
#include "../data/stream/config.inc"
#define OAM 0x800
#define COLORS 0x900
#define FG_CODES 0x920
#define ADMISSION 0x930
#define OWNERS 0xa20
#define BG_CHR 0xbd8
#define BG_MASK 0xbf8
.section .bss
.global spy_stream_cache_used
spy_stream_cache_used: .skip 1
spy_stream_guard_code: .skip 1
.section .progmem.spy_stream_composite,"a",@progbits
spy_stream_fg_encode: .incbin "../data/stream/foreground-pair-encode.bin"
spy_stream_fg_indices: .incbin "../data/stream/foreground-pair-indices.bin"
spy_stream_bg_indices: .incbin "../data/stream/pair-indices.bin"
spy_stream_dac: .incbin "../data/stream/nes-dac.bin"
.macro FAIL_IF_ERROR
    tst r24
    breq .Lok\@
    rjmp .Lreturn
.Lok\@:
.endm
.macro FAR_EQ target
    brne .Lneq\@
    rjmp \target
.Lneq\@:
.endm
.macro FAR_NE target
    breq .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro FAR_HS target
    brlo .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro FAR_LO target
    brsh .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro FAR_CS target
    brcc .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.section .text.spy_stream_sprites,"ax",@progbits
.global spy_stream_sprites
spy_stream_sprites:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r14,r24
    mov r15,r22
    clr r13
    sts spy_stream_cache_used,r13
    sbrc r14,5
    rjmp .Lunsupported
    mov r18,r15
    andi r18,0xe1
    FAR_NE .Lunsupported
    /* Every four packed cells must initially be BG palette symbols56..59. */
    ldi r26,lo8(spy_stream_cells)
    ldi r27,hi8(spy_stream_cells)
    ldi r20,240
.Lpreflight:
    ld r18,X+
    andi r18,0x3c
    cpi r18,0x38
    FAR_NE .Lstale
    ld r18,X+
    andi r18,0xcf
    cpi r18,0x8e
    FAR_NE .Lstale
    ld r18,X+
    andi r18,0xf3
    cpi r18,0xe3
    FAR_NE .Lstale
    dec r20
    FAR_NE .Lpreflight
    ldi r24,hh8(SPY_PPU_PALETTE)
    ldi r22,lo8(SPY_PPU_PALETTE)
    ldi r23,hi8(SPY_PPU_PALETTE)
    ldi r20,lo8(COLORS)
    ldi r21,hi8(COLORS)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    ldi r24,hh8(SPY_SPI_STATE+0x200)
    ldi r22,lo8(SPY_SPI_STATE+0x200)
    ldi r23,hi8(SPY_SPI_STATE+0x200)
    ldi r20,lo8(OAM)
    ldi r21,hi8(OAM)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    ldi r26,lo8(ADMISSION)
    ldi r27,hi8(ADMISSION)
    ldi r24,lo8(680)
    ldi r25,hi8(680)
.Lclear_owners:
    st X+,r1
    sbiw r24,1
    FAR_NE .Lclear_owners
    ldi r26,lo8(FG_CODES)
    ldi r27,hi8(FG_CODES)
    ldi r18,16
    ldi r19,255
.Lclear_codes:
    st X+,r19
    dec r18
    FAR_NE .Lclear_codes
    lds r24,COLORS
    andi r24,63
    sts FG_CODES,r24
    /* The title has a nonblack universal color. Reserve the actual NES
     * black code separately so the raster guard remains physical black. */
    ldi r24,15
    rcall .Lcolor_slot
    mov r18,r24
    swap r18
    or r18,r24
    ldi r30,lo8(spy_stream_fg_encode)
    ldi r31,hi8(spy_stream_fg_encode)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    sts spy_stream_guard_code,r18
    sbrs r15,4
    rjmp .Lencode_tiles
    clr r3
.Lsprite:
    mov r18,r3
    lsl r18
    lsl r18
    ldi r26,lo8(OAM)
    ldi r27,hi8(OAM)
    add r26,r18
    adc r27,r1
    ld r18,X+
    cpi r18,255
    FAR_EQ .Lnext_sprite
    inc r18
    cpi r18,240
    FAR_LO .Lvisible_sprite
    rjmp .Lnext_sprite
.Lvisible_sprite:
    mov r4,r18
    ld r24,X+
    ld r6,X+
    ld r5,X
    ldi r18,32
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(SPY_STREAM_CHR_OFFSET))
    sbci r23,hi8(-(SPY_STREAM_CHR_OFFSET))
    sbrc r14,3
    subi r23,lo8(-0x20)
    clr r24
    ldi r20,lo8(ram_tiles+1760)
    ldi r21,hi8(ram_tiles+1760)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    clr r7
.Lsprite_row:
    mov r9,r4
    add r9,r7
    ldi r18,240
    cp r9,r18
    FAR_HS .Lnext_sprite_row
    ldi r26,lo8(ADMISSION)
    ldi r27,hi8(ADMISSION)
    add r26,r9
    adc r27,r1
    ld r18,X
    mov r19,r18
    inc r19
    st X,r19
    cpi r18,8
    FAR_HS .Lnext_sprite_row
    clr r8
.Lsprite_pixel:
    mov r10,r5
    add r10,r8
    FAR_CS .Lnext_sprite_pixel
    sbrc r15,2
    rjmp .Lleft_allowed
    ldi r18,8
    cp r10,r18
    FAR_LO .Lnext_sprite_pixel
.Lleft_allowed:
    mov r18,r7
    sbrs r6,7
    rjmp .Lsource_y
    ldi r18,7
    sub r18,r7
.Lsource_y:
    lsl r18
    lsl r18
    mov r19,r8
    sbrs r6,6
    rjmp .Lsource_x
    ldi r19,7
    sub r19,r8
.Lsource_x:
    mov r20,r19
    lsr r19
    add r18,r19
    ldi r26,lo8(ram_tiles+1760)
    ldi r27,hi8(ram_tiles+1760)
    add r26,r18
    adc r27,r1
    ld r18,X
    sbrc r20,0
    swap r18
    andi r18,3
    FAR_EQ .Lnext_sprite_pixel
    mov r11,r18
    rcall .Lensure_cell
    FAIL_IF_ERROR
    ldi r18,8
    mul r12,r18
    ldi r30,lo8(OWNERS)
    ldi r31,hi8(OWNERS)
    add r30,r0
    adc r31,r1
    clr r1
    mov r18,r9
    andi r18,7
    add r30,r18
    adc r31,r1
    ldi r17,128
    mov r18,r10
    andi r18,7
    FAR_EQ .Lowner_mask
.Lowner_shift:
    lsr r17
    dec r18
    FAR_NE .Lowner_shift
.Lowner_mask:
    ld r18,Z
    mov r19,r18
    and r19,r17
    FAR_NE .Lnext_sprite_pixel
    or r18,r17
    st Z,r18
    sbrs r6,5
    rjmp .Ldraw_pixel
    ldi r18,8
    mul r12,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(SPY_STREAM_BG_MASKS))
    sbci r23,hi8(-(SPY_STREAM_BG_MASKS))
    mov r18,r9
    andi r18,7
    add r22,r18
    adc r23,r1
    ldi r24,hh8(SPY_STREAM_BG_MASKS)
    call SpiRamReadU8
    and r24,r17
    FAR_NE .Lnext_sprite_pixel
.Ldraw_pixel:
    mov r18,r6
    andi r18,3
    lsl r18
    lsl r18
    add r18,r11
    ldi r26,lo8(COLORS+16)
    ldi r27,hi8(COLORS+16)
    add r26,r18
    adc r27,r1
    ld r24,X
    rcall .Lcolor_slot
    tst r25
    FAR_EQ .Lcolor_ok
    mov r24,r25
    rjmp .Lreturn
.Lcolor_ok:
    mov r16,r24
    ldi r18,32
    mul r12,r18
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    add r26,r0
    adc r27,r1
    clr r1
    mov r18,r9
    andi r18,7
    lsl r18
    lsl r18
    mov r19,r10
    andi r19,7
    lsr r19
    add r18,r19
    add r26,r18
    adc r27,r1
    ld r18,X
    sbrc r10,0
    rjmp .Ldraw_high
    andi r18,240
    or r18,r16
    rjmp .Lstore_pixel
.Ldraw_high:
    swap r16
    andi r18,15
    or r18,r16
.Lstore_pixel:
    st X,r18
.Lnext_sprite_pixel:
    inc r8
    ldi r18,8
    cp r8,r18
    FAR_EQ .Lnext_sprite_row
    rjmp .Lsprite_pixel
.Lnext_sprite_row:
    inc r7
    ldi r18,8
    cp r7,r18
    FAR_EQ .Lnext_sprite
    rjmp .Lsprite_row
.Lnext_sprite:
    inc r3
    ldi r18,64
    cp r3,r18
    FAR_EQ .Lencode_tiles
    rjmp .Lsprite
.Lencode_tiles:
    sts spy_stream_cache_used,r13
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    mov r16,r13
    tst r16
    FAR_EQ .Lbind
.Lencode_tile:
    ldi r17,32
.Lencode_byte:
    ld r18,X
    ldi r30,lo8(spy_stream_fg_encode)
    ldi r31,hi8(spy_stream_fg_encode)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    st X+,r18
    dec r17
    FAR_NE .Lencode_byte
    dec r16
    FAR_NE .Lencode_tile
.Lbind:
    rcall .Lbind_palettes
    rjmp .Lreturn
.Lunsupported:
    ldi r24,3
    rjmp .Lreturn
.Lstale:
    ldi r24,4
.Lreturn:
    ldi r26,lo8(ram_tiles+1760)
    ldi r27,hi8(ram_tiles+1760)
    ldi r18,32
    lds r19,spy_stream_guard_code
.Lrestore_guard:
    st X+,r19
    dec r18
    FAR_NE .Lrestore_guard
    clr r1
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret

/* Return/allocate the destination cell for the current actual screen pixel. */
.Lensure_cell:
    mov r22,r10
    mov r20,r9
    call spy_stream_cell_get
    cpi r24,55
    FAR_LO .Lexisting
    cpi r24,56
    FAR_LO .Lensure_stale
    cpi r24,60
    FAR_HS .Lensure_stale
    ldi r18,55
    cp r13,r18
    FAR_LO .Lallocate
    ldi r24,1
    ret
.Lallocate:
    mov r12,r13
    inc r13
    andi r24,3
    rcall .Lallocate_bg
    tst r24
    FAR_NE .Lensure_return
    mov r24,r12
    mov r22,r10
    mov r20,r9
    call spy_stream_cell_set
    clr r24
.Lensure_return:
    ret
.Lexisting:
    mov r12,r24
    clr r24
    ret
.Lensure_stale:
    ldi r24,4
    ret

/* r24=BG palette, r12=slot. Preserve main sprite iteration except r12/r13. */
.Lallocate_bg:
    .irp n,3,4,5,6,7,8,9,10,11,16,17,28,29
    push r\n
    .endr
    mov r8,r24
    mov r18,r9
    lsr r18
    lsr r18
    lsr r18
    mov r22,r18
    mov r23,r18
    lsl r22
    lsl r22
    lsl r22
    lsl r22
    lsl r22
    lsr r23
    lsr r23
    lsr r23
    mov r19,r10
    lsr r19
    lsr r19
    lsr r19
    add r22,r19
    adc r23,r1
    subi r22,lo8(-(SPY_PPU_NAMETABLES))
    sbci r23,hi8(-(SPY_PPU_NAMETABLES))
    sbrc r14,0
    subi r23,lo8(-4)
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    call SpiRamReadU8
    ldi r18,32
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(SPY_STREAM_CHR_OFFSET))
    sbci r23,hi8(-(SPY_STREAM_CHR_OFFSET))
    sbrc r14,4
    subi r23,lo8(-0x20)
    clr r24
    ldi r20,lo8(BG_CHR)
    ldi r21,hi8(BG_CHR)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    clr r11
    sbrs r15,3
    rjmp .Lbg_visibility_ready
    mov r18,r10
    andi r18,248
    FAR_NE .Lbg_visible
    sbrs r15,1
    rjmp .Lbg_visibility_ready
.Lbg_visible:
    ldi r18,1
    mov r11,r18
.Lbg_visibility_ready:
    ldi r18,32
    mul r12,r18
    ldi r28,lo8(ram_tiles)
    ldi r29,hi8(ram_tiles)
    add r28,r0
    adc r29,r1
    clr r1
    ldi r16,lo8(BG_CHR)
    ldi r17,hi8(BG_CHR)
    clr r3
.Lbg_row:
    clr r7
    ldi r18,4
    mov r4,r18
.Lbg_pair:
    movw r26,r16
    ld r18,X+
    movw r16,r26
    mov r5,r18
    mov r6,r18
    swap r6
    ldi r18,3
    and r5,r18
    and r6,r18
    tst r11
    FAR_NE .Lbg_values
    clr r5
    clr r6
.Lbg_values:
    lsl r7
    tst r5
    FAR_EQ .Lbg_lo_zero
    inc r7
.Lbg_lo_zero:
    lsl r7
    tst r6
    FAR_EQ .Lbg_hi_zero
    inc r7
.Lbg_hi_zero:
    mov r24,r5
    rcall .Lbg_color
    tst r25
    FAR_NE .Lallocate_color_error
    mov r5,r24
    mov r24,r6
    rcall .Lbg_color
    tst r25
    FAR_NE .Lallocate_color_error
    swap r24
    or r24,r5
    st Y+,r24
    dec r4
    FAR_NE .Lbg_pair
    ldi r30,lo8(BG_MASK)
    ldi r31,hi8(BG_MASK)
    add r30,r3
    adc r31,r1
    st Z,r7
    inc r3
    ldi r18,8
    cp r3,r18
    FAR_NE .Lbg_row
    ldi r18,8
    mul r12,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(SPY_STREAM_BG_MASKS))
    sbci r23,hi8(-(SPY_STREAM_BG_MASKS))
    ldi r24,hh8(SPY_STREAM_BG_MASKS)
    ldi r20,lo8(BG_MASK)
    ldi r21,hi8(BG_MASK)
    ldi r18,8
    clr r19
    call SpiRamWriteFrom
    clr r24
    rjmp .Lallocate_return
.Lallocate_color_error:
    mov r24,r25
.Lallocate_return:
    .irp n,29,28,17,16,11,10,9,8,7,6,5,4,3
    pop r\n
    .endr
    ret
.Lbg_color:
    tst r24
    FAR_EQ .Lbg_universal
    mov r18,r8
    lsl r18
    lsl r18
    add r24,r18
.Lbg_universal:
    ldi r26,lo8(COLORS)
    ldi r27,hi8(COLORS)
    add r26,r24
    adc r27,r1
    ld r24,X
.Lcolor_slot:
    andi r24,63
    mov r20,r24
    ldi r26,lo8(FG_CODES)
    ldi r27,hi8(FG_CODES)
    clr r18
.Lfind_color:
    ld r19,X+
    cp r19,r20
    FAR_EQ .Lcolor_found
    cpi r19,255
    FAR_EQ .Lcolor_insert
    inc r18
    cpi r18,16
    FAR_LO .Lfind_color
    ldi r25,2
    ret
.Lcolor_insert:
    st -X,r20
.Lcolor_found:
    mov r24,r18
    clr r25
    ret

/* Bind original NES palette codes through the measured DAC conversion.
 * Scratch48 bytes on stack keeps source/FG colors alive while all five LUT
 * pages overwrite the composition scratch. Main iteration has finished. */
.Lbind_palettes:
    .rept 48
    push r1
    .endr
    in r28,0x3d
    in r29,0x3e
    adiw r28,1
    ldi r24,hh8(SPY_PPU_PALETTE)
    ldi r22,lo8(SPY_PPU_PALETTE)
    ldi r23,hi8(SPY_PPU_PALETTE)
    movw r20,r28
    ldi r18,32
    clr r19
    call SpiRamReadInto
    movw r30,r28
    adiw r30,32
    ldi r26,lo8(FG_CODES)
    ldi r27,hi8(FG_CODES)
    ldi r18,16
.Lsave_fg_codes:
    ld r19,X+
    st Z+,r19
    dec r18
    FAR_NE .Lsave_fg_codes
    movw r26,r28
    ldi r16,48
.Lconvert_colors:
    ld r18,X
    cpi r18,255
    FAR_EQ .Lunused_color
    andi r18,63
    ldi r30,lo8(spy_stream_dac)
    ldi r31,hi8(spy_stream_dac)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    rjmp .Lstore_dac
.Lunused_color:
    clr r18
.Lstore_dac:
    st X+,r18
    dec r16
    FAR_NE .Lconvert_colors
    ldi r18,lo8(spy_stream_bg_palettes)
    mov r6,r18
    ldi r18,hi8(spy_stream_bg_palettes)
    mov r7,r18
    clr r3
.Lpalette_page:
    clr r17
.Lpalette_byte:
    mov r18,r17
    andi r18,15
    ldi r30,lo8(spy_stream_bg_indices)
    ldi r31,hi8(spy_stream_bg_indices)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    tst r18
    FAR_EQ .Lpalette_universal
    mov r19,r3
    lsl r19
    lsl r19
    add r18,r19
.Lpalette_universal:
    movw r26,r28
    add r26,r18
    adc r27,r1
    ld r18,X
    movw r26,r6
    st X+,r18
    movw r6,r26
    inc r17
    FAR_NE .Lpalette_byte
    inc r3
    ldi r18,4
    cp r3,r18
    FAR_NE .Lpalette_page
    clr r17
.Lfg_palette_byte:
    ldi r30,lo8(spy_stream_fg_indices)
    ldi r31,hi8(spy_stream_fg_indices)
    add r30,r17
    adc r31,r1
    lpm r18,Z
    subi r18,lo8(-32)
    movw r26,r28
    add r26,r18
    adc r27,r1
    ld r18,X
    movw r26,r6
    st X+,r18
    movw r6,r26
    inc r17
    FAR_NE .Lfg_palette_byte
    ldd r18,Y+32
    sts spy_stream_fg_wrap,r18
    .rept 48
    pop r0
    .endr
    clr r24
    ret
