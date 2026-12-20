/* Original OAM/CHR -> Mode13 RAM tiles. Full256-pixel source width.
 * OAM resides in committed source-cache scratch. Each scanline admits the
 * first8 source records before clipping. Reverse admitted order implements
 * source sprite priority; behind-BG sprites restore the original BG pixel.
 * All results stage in SPI; scanout never sees intermediate sprite writes.
 */
#include "mode13_config.h"
#include "ppu_config.h"
#include "../data/stream/config.inc"
#define WORK SPY_M13_ZP
.macro M13_breq target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro M13_brne target
    breq .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro M13_brlo target
    brsh .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro M13_brsh target
    brlo .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro WP lo,hi,off
    ldi \lo,lo8(WORK+\off)
    ldi \hi,hi8(WORK+\off)
.endm
.section .bss
.Ladmit_cached: .skip 1
.section .text.spy_m13_sprites,"ax",@progbits
.global spy_m13_sprites
spy_m13_sprites:
    lds r6,spy_m13_bg_count
    sbrs r5,4
    rjmp .Lflags_ready
    clr r16
.Lmark_oam:
    WP r26,r27,0
    add r26,r16
    adc r27,r1
    ld r18,X+
    cpi r18,239
    M13_brsh .Lmark_next
    mov r19,r18
    inc r18
    cpi r18,232
    M13_brsh .Lmark_next
    cpi r18,8
    M13_brsh .Lmark_top
    ldi r18,8
.Lmark_top:
    lsr r18
    lsr r18
    lsr r18
    mov r2,r18
    ldi r18,8
    sbrc r4,5
    ldi r18,16
    add r19,r18
    cpi r19,232
    M13_brlo .Lmark_bottom
    ldi r19,231
.Lmark_bottom:
    lsr r19
    lsr r19
    lsr r19
    mov r12,r19
    adiw r26,2
    ld r18,X
    mov r19,r18
    ldi r20,7
    add r19,r20
    brcc .Lmark_right
    ldi r19,255
.Lmark_right:
    lsr r18
    lsr r18
    lsr r18
    mov r10,r18
    lsr r19
    lsr r19
    lsr r19
    mov r11,r19
.Lmark_tile_row:
    mov r3,r10
.Lmark_tile:
    rcall .Lflag_address
    ldi r24,1
    call SpiRamReadU8
    mov r20,r24
    ori r20,2
    ldi r24,1
    call SpiRamWriteU8
    inc r3
    cp r11,r3
    M13_brsh .Lmark_tile
    inc r2
    cp r12,r2
    M13_brsh .Lmark_tile_row
.Lmark_next:
    subi r16,lo8(-4)
    M13_brne .Lmark_oam
.Lflags_ready:
    ldi r18,1
    mov r2,r18
.Lsprite_tile_row:
    sts .Ladmit_cached,r1
    clr r3
.Lsprite_cell:
    mov r18,r3
    andi r18,15
    M13_brne .Lflags_loaded
    rcall .Lflag_address
    ldi r24,1
    WP r20,r21,320
    ldi r18,16
    clr r19
    call SpiRamReadInto
.Lflags_loaded:
    mov r18,r3
    andi r18,15
    WP r26,r27,320
    add r26,r18
    adc r27,r1
    ld r18,X
    tst r18
    M13_breq .Lsprite_next
    mov r13,r18
    lsr r18
    andi r18,1
    st X,r18
    call spy_m13_map_address
    ldi r24,1
    call SpiRamReadU8
    mov r12,r24
    sbrc r13,1
    rjmp .Lcompose_cell
    mov r20,r12
    rjmp .Lstage_map
.Lcompose_cell:
    mov r18,r12
    cpi r18,64
    brlo .Lcopy_ram_bg
    ldi r18,32
    mul r12,r18
    movw r30,r0
    inc r31
    clr r1
    WP r26,r27,256
    ldi r18,32
.Lcopy_rom_bg:
    lpm r19,Z+
    st X+,r19
    dec r18
    M13_brne .Lcopy_rom_bg
    rjmp .Lcopy_bg_ready
.Lcopy_ram_bg:
    mov r22,r12
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-SPY_M13_STAGE)
    sbci r23,hi8(-SPY_M13_STAGE)
    ldi r24,1
    WP r20,r21,256
    ldi r18,32
    clr r19
    call SpiRamReadInto
.Lcopy_bg_ready:
    rcall .Lensure_admission
    ldi r24,1
    ldi r22,lo8(SPY_M13_SPRITE_MAP)
    ldi r23,hi8(SPY_M13_SPRITE_MAP)
    WP r20,r21,304
    ldi r18,16
    clr r19
    call SpiRamReadInto
    push r12
    rcall .Lcompose_tile
    pop r12
    rcall .Lsame_background
    tst r24
    brne .Lchanged_cell
    mov r20,r12
    rjmp .Lstage_map
.Lchanged_cell:
    ldi r18,64
    cp r6,r18
    brlo .Lsprite_room
    ldi r24,2
    ret
.Lsprite_room:
    mov r22,r6
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-SPY_M13_STAGE)
    sbci r23,hi8(-SPY_M13_STAGE)
    ldi r24,1
    WP r20,r21,256
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    mov r20,r6
    inc r6
.Lstage_map:
    call spy_m13_map_address
    subi r22,lo8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    sbci r23,hi8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    ldi r24,1
    call SpiRamWriteU8
    call spy_m13_dirty_row
.Lsprite_next:
    mov r18,r3
    andi r18,15
    cpi r18,15
    M13_brne .Lnext_column
    push r3
    ldi r18,240
    and r3,r18
    rcall .Lflag_address
    pop r3
    ldi r24,1
    WP r20,r21,320
    ldi r18,16
    clr r19
    call SpiRamWriteFrom
.Lnext_column:
    inc r3
    ldi r18,32
    cp r3,r18
    M13_brsh .Lnext_tile_row
    rjmp .Lsprite_cell
.Lnext_tile_row:
    inc r2
    ldi r18,29
    cp r2,r18
    M13_brsh .Lsprites_done
    rjmp .Lsprite_tile_row
.Lsprites_done:
    sts spy_m13_count,r6
    clr r24
    ret
.Lsame_background:
    mov r18,r12
    cpi r18,64
    brlo .Lsame_ram
    ldi r18,32
    mul r12,r18
    movw r30,r0
    inc r31
    clr r1
    WP r26,r27,256
    ldi r18,32
.Lsame_rom_byte:
    lpm r19,Z+
    ld r20,X+
    cp r19,r20
    brne .Ldifferent
    dec r18
    brne .Lsame_rom_byte
    clr r24
    ret
.Lsame_ram:
    mov r22,r12
    clr r23
    .rept 5
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-SPY_M13_STAGE)
    sbci r23,hi8(-SPY_M13_STAGE)
    ldi r24,1
    WP r20,r21,288
    ldi r18,32
    clr r19
    call SpiRamReadInto
    WP r26,r27,256
    WP r30,r31,288
    ldi r18,32
.Lsame_ram_byte:
    ld r19,Z+
    ld r20,X+
    cp r19,r20
    brne .Ldifferent
    dec r18
    brne .Lsame_ram_byte
    clr r24
    ret
.Ldifferent:
    ldi r24,1
    ret
.Lflag_address:
    mov r22,r2
    dec r22
    ldi r18,32
    mul r22,r18
    movw r22,r0
    clr r1
    add r22,r3
    adc r23,r1
    subi r22,lo8(-SPY_M13_CELL_FLAGS)
    sbci r23,hi8(-SPY_M13_CELL_FLAGS)
    ret
.Lensure_admission:
    lds r18,.Ladmit_cached
    tst r18
    brne .Lensure_done
    lds r18,spy_m13_count
    cpi r18,61
    brsh .Lensure_fallback
    clr r7
.Lcache_row:
    rcall .Ladmit_row
    ldi r18,9
    mul r7,r18
    ldi r30,lo8(ram_tiles+60*32)
    ldi r31,hi8(ram_tiles+60*32)
    add r30,r0
    adc r31,r1
    clr r1
    st Z+,r11
    WP r26,r27,288
    .rept 8
    ld r18,X+
    st Z+,r18
    .endr
    inc r7
    ldi r18,8
    cp r7,r18
    brlo .Lcache_row
    ldi r18,1
    sts .Ladmit_cached,r18
    ret
.Lensure_fallback:
    ldi r18,2
    sts .Ladmit_cached,r18
.Lensure_done:
    ret
.Ladmit_row:
    ldi r18,8
    mul r2,r18
    mov r10,r0
    clr r1
    add r10,r7
    clr r11
    clr r16
    WP r26,r27,0
.Ladmit:
    ld r18,X
    adiw r26,4
    cp r18,r10
    M13_brsh .Ladmit_next
    mov r19,r10
    sub r19,r18
    ldi r18,9
    sbrc r4,5
    ldi r18,17
    cp r19,r18
    M13_brsh .Ladmit_next
    WP r30,r31,288
    add r30,r11
    adc r31,r1
    st Z,r16
    inc r11
    ldi r18,8
    cp r11,r18
    M13_brsh .Ladmit_done
.Ladmit_next:
    subi r16,lo8(-4)
    M13_brne .Ladmit
.Ladmit_done:
    ret
.Lcompose_tile:
    clr r7
.Lcompose_row:
    ldi r18,8
    mul r2,r18
    mov r10,r0
    clr r1
    add r10,r7
    lds r18,.Ladmit_cached
    cpi r18,1
    brne .Ladmit_uncached
    ldi r18,9
    mul r7,r18
    WP r30,r31,0
    ldi r30,lo8(ram_tiles+60*32)
    ldi r31,hi8(ram_tiles+60*32)
    add r30,r0
    adc r31,r1
    clr r1
    ld r11,Z+
    WP r26,r27,288
    .rept 8
    ld r18,Z+
    st X+,r18
    .endr
    rjmp .Ladmitted
.Ladmit_uncached:
    rcall .Ladmit_row
.Ladmitted:
    mov r18,r7
    lsl r18
    lsl r18
    WP r26,r27,256
    add r26,r18
    adc r27,r1
    WP r30,r31,300
    .rept 4
    ld r18,X+
    st Z+,r18
    .endr
.Lsprite_row:
    tst r11
    M13_breq .Lrow_done
    dec r11
    WP r26,r27,288
    add r26,r11
    adc r27,r1
    ld r18,X
    WP r26,r27,0
    add r26,r18
    adc r27,r1
    ld r15,X+
    ld r12,X+
    ld r13,X+
    ld r14,X
    /* Whole-cell horizontal rejection, without wrapping X+7. */
    ldi r18,8
    mul r3,r18
    mov r18,r0
    clr r1
    subi r18,lo8(-7)
    cp r18,r14
    M13_brlo .Lsprite_row
    mov r19,r0
    sub r19,r14
    cpi r19,8
    M13_brlo .Lsource_row
    /* If cell starts left of the sprite, its right edge still overlaps. */
    ldi r18,8
    mul r3,r18
    cp r0,r14
    clr r1
    M13_brsh .Lsprite_row
.Lsource_row:
    mov r8,r10
    sub r8,r15
    dec r8
    sbrs r13,7
    rjmp .Lsource_y
    ldi r18,7
    sbrc r4,5
    ldi r18,15
    sub r18,r8
    mov r8,r18
.Lsource_y:
    mov r22,r12
    clr r23
    sbrc r4,5
    rjmp .Ltall_source
    sbrc r4,3
    inc r23
    rjmp .Lsource_chr
.Ltall_source:
    sbrc r12,0
    inc r23
    andi r22,254
    sbrc r8,3
    inc r22
    ldi r18,7
    and r8,r18
.Lsource_chr:
    .rept 5
    lsl r22
    rol r23
    .endr
    mov r18,r8
    lsl r18
    lsl r18
    add r22,r18
    adc r23,r1
    subi r22,lo8(-SPY_STREAM_CHR_OFFSET)
    sbci r23,hi8(-SPY_STREAM_CHR_OFFSET)
    clr r24
    WP r20,r21,296
    ldi r18,4
    clr r19
    call SpiRamReadInto
    clr r17
.Lpixel:
    ldi r18,8
    mul r3,r18
    mov r18,r0
    clr r1
    add r18,r17
    tst r3
    M13_brne .Lpixel_mask_ok
    sbrs r5,2
    rjmp .Lpixel_next
.Lpixel_mask_ok:
    sub r18,r14
    cpi r18,8
    M13_brsh .Lpixel_next
    sbrs r13,6
    rjmp .Lpixel_x
    ldi r19,7
    sub r19,r18
    mov r18,r19
.Lpixel_x:
    mov r19,r18
    lsr r18
    WP r26,r27,296
    add r26,r18
    adc r27,r1
    ld r18,X
    sbrc r19,0
    swap r18
    andi r18,15
    M13_breq .Lpixel_next
    mov r19,r13
    andi r19,3
    lsl r19
    lsl r19
    add r19,r18
    WP r26,r27,304
    add r26,r19
    adc r27,r1
    ld r8,X
    sbrs r13,5
    rjmp .Ltarget_pixel
    mov r18,r17
    lsr r18
    WP r26,r27,300
    add r26,r18
    adc r27,r1
    ld r18,X
    ldi r30,lo8(spy_m13_vertices)
    ldi r31,hi8(spy_m13_vertices)
    add r30,r18
    adc r31,r1
    sbrc r17,0
    adiw r30,1
    lpm r18,Z
    tst r18
    M13_breq .Ltarget_pixel
    mov r8,r18
.Ltarget_pixel:
    mov r18,r7
    lsl r18
    lsl r18
    mov r19,r17
    lsr r19
    add r18,r19
    WP r26,r27,256
    add r26,r18
    adc r27,r1
    ld r18,X
    ldi r30,lo8(spy_m13_vertices)
    ldi r31,hi8(spy_m13_vertices)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    sbrc r17,0
    rjmp .Ltarget_odd
    mov r18,r8
    rjmp .Ltarget_encode
.Ltarget_odd:
    mov r19,r8
.Ltarget_encode:
    swap r19
    or r18,r19
    ldi r30,lo8(spy_m13_encode)
    ldi r31,hi8(spy_m13_encode)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    st X,r18
.Lpixel_next:
    inc r17
    cpi r17,8
    M13_brlo .Lpixel
    rjmp .Lsprite_row
.Lrow_done:
    inc r7
    ldi r18,8
    cp r7,r18
    M13_brsh .Lcompose_done
    rjmp .Lcompose_row
.Lcompose_done:
    ret
