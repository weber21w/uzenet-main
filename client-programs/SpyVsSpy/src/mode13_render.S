/* Full-width ROM/RAM tile presentation. The caller pauses source execution,
 * commits its336-byte hot cache, then lends that cache as renderer workspace.
 * The raster never touches that workspace or SPI. All new tiles/maps stage in
 * SPI and publish together in a complete physical blank interval.
 * Source NT/CHR/OAM and palettes are the only image inputs.
 */
#include <avr/io.h>
#include <defines.h>
#include "mode13_config.h"
#include "ppu_config.h"
#include "source_abi.h"
#include "sparse_config.h"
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
.macro READ address,dest,length
    ldi r24,hh8(\address)
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    ldi r20,lo8(WORK+\dest)
    ldi r21,hi8(WORK+\dest)
    ldi r18,lo8(\length)
    ldi r19,hi8(\length)
    call SpiRamReadInto
.endm
.macro WRITE address,source,length
    ldi r24,hh8(\address)
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    ldi r20,lo8(WORK+\source)
    ldi r21,hi8(WORK+\source)
    ldi r18,lo8(\length)
    ldi r19,hi8(\length)
    call SpiRamWriteFrom
.endm
.section .spy_rom_tiles,"a",@progbits
.global spy_m13_rom_tiles
spy_m13_rom_tiles: .incbin "../data/mode13/rom-tiles.bin"
.section .spy_m13_low,"a",@progbits
.Lkeys: .incbin "../data/mode13/rom-keys.bin"
.Ldac: .incbin "../data/stream/nes-dac.bin"
.section .progmem.spy_m13_tables,"a",@progbits
 .Lbg_ids: .incbin "../data/mode13/bg-identities.bin"
.Lmasks: .incbin "../data/mode13/rom-masks.bin"
.Lencode: .incbin "../data/mode13/encode.bin"
.Lvertices: .incbin "../data/mode13/vertices.bin"
.section .bss
.global spy_m13_valid,spy_m13_bg_dirty,spy_m13_status,spy_m13_bg_count,spy_m13_count
spy_m13_valid: .skip 1
spy_m13_bg_dirty: .skip 1
spy_m13_status: .skip 1
.Lbg_changed: .skip 1
.Lpal_dirty: .skip 1
.global spy_m13_commit_active,spy_m13_map_dirty
spy_m13_commit_active: .skip 1
spy_m13_map_dirty: .skip 4
spy_m13_bg_count: .skip 1
spy_m13_count: .skip 1
.Lcontrol: .skip 1
.Lmask: .skip 1
.Lused: .skip 2
.section .text.spy_m13_render,"ax",@progbits
.global spy_m13_render
/* r24=source control, r22=source mask. */
spy_m13_render:
    SPARSE_ENTER
    mov r4,r24
    mov r5,r22
    sts .Lbg_changed,r1
    sts .Lpal_dirty,r1
    sts spy_m13_map_dirty,r1
    sts spy_m13_map_dirty+1,r1
    sts spy_m13_map_dirty+2,r1
    sts spy_m13_map_dirty+3,r1
    mov r18,r5
    andi r18,224
    M13_breq .Lsupported
    ldi r24,1
    rjmp .Lreturn
.Lsupported:
    lds r18,spy_m13_valid
    tst r18
    M13_breq .Lcold
    lds r18,.Lcontrol
    cp r18,r4
    M13_brne .Lcold
    lds r18,.Lmask
    cp r18,r5
    M13_brne .Lcold
    lds r18,spy_m13_bg_dirty
    tst r18
    M13_breq .Lbg_ready
.Lcold:
    ldi r18,1
    sts .Lbg_changed,r18
    ldi r18,255
    sts spy_m13_map_dirty,r18
    sts spy_m13_map_dirty+1,r18
    sts spy_m13_map_dirty+2,r18
    sts spy_m13_map_dirty+3,r18
    rcall .Lbackground
    tst r24
    M13_breq .Lbg_ready
    rjmp .Lreturn
.Lbg_ready:
    lds r18,.Lbg_changed
    tst r18
    brne .Lnew_palette
    READ SPY_PPU_PALETTE,0,32
    READ SPY_M13_PALETTE,32,32
    WP r26,r27,0
    WP r30,r31,32
    ldi r18,32
.Lcompare_palette:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Lnew_palette
    dec r18
    brne .Lcompare_palette
    rjmp .Lpalette_ready
.Lnew_palette:
    ldi r18,1
    sts .Lpal_dirty,r18
    rcall .Lpalette
    tst r24
    M13_breq .Lpalette_ready
    rjmp .Lreturn
.Lpalette_ready:
    /* All OAM bytes are actual published source output. */
    READ SPY_PPU_REGISTERS+4,0,256
    lds r18,.Lbg_changed
    lds r19,.Lpal_dirty
    or r18,r19
    brne .Lnew_sprites
    clr r16
.Lcompare_oam:
    ldi r24,1
    mov r22,r16
    ldi r23,hi8(SPY_M13_PREV_OAM)
    WP r20,r21,256
    ldi r18,32
    clr r19
    call SpiRamReadInto
    WP r26,r27,0
    add r26,r16
    adc r27,r1
    WP r30,r31,256
    ldi r18,32
.Lcompare_oam_byte:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Lnew_sprites
    dec r18
    brne .Lcompare_oam_byte
    subi r16,lo8(-32)
    brne .Lcompare_oam
    clr r24
    rjmp .Lreturn
.Lnew_sprites:
    READ SPY_M13_SPRITE_MAP,304,16
    call spy_m13_sprites
    tst r24
    M13_brne .Lreturn
    WRITE SPY_M13_PREV_OAM,0,256
    READ SPY_PPU_PALETTE,256,32
    WRITE SPY_M13_PALETTE,256,32
    rcall .Lpublish
    ldi r18,1
    sts spy_m13_valid,r18
    sts .Lcontrol,r4
    sts .Lmask,r5
    sts spy_m13_bg_dirty,r1
    clr r24
.Lreturn:
    sts spy_m13_status,r24
    SPARSE_LEAVE
/* Direct original CHR/palette key lookup, with duplicate pattern aliases. */
.global spy_m13_find_rom
spy_m13_find_rom:
    ldi r30,lo8(.Lkeys)
    ldi r31,hi8(.Lkeys)
    add r30,r8
    adc r31,r9
    lpm r16,Z
    cpi r16,255
    breq .Lnot_rom
    mov r30,r16
    subi r30,64
    clr r31
    lsl r30
    rol r31
    ldi r20,lo8(.Lmasks)
    ldi r21,hi8(.Lmasks)
    add r30,r20
    adc r31,r21
    lpm r20,Z+
    lpm r21,Z
    rcall .Ladd_used
    mov r24,r16
    ret
.Lnot_rom:
    clr r24
    ret
.Ladd_used:
    lds r18,.Lused
    or r18,r20
    sts .Lused,r18
    lds r18,.Lused+1
    or r18,r21
    sts .Lused+1,r18
    ret
.Lbackground:
    clr r6
    sts .Lused,r1
    sts .Lused+1,r1
    ldi r18,1
    mov r2,r18
.Lbg_row:
    mov r22,r2
    clr r23
    ldi r18,32
    mul r22,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-SPY_PPU_NAMETABLES)
    sbci r23,hi8(-SPY_PPU_NAMETABLES)
    sbrc r4,0
    subi r23,lo8(-4)
    ldi r24,1
    WP r20,r21,64
    ldi r18,32
    clr r19
    call SpiRamReadInto
    mov r22,r2
    lsr r22
    lsr r22
    lsl r22
    lsl r22
    lsl r22
    clr r23
    subi r22,lo8(-(SPY_PPU_NAMETABLES+960))
    sbci r23,hi8(-(SPY_PPU_NAMETABLES+960))
    sbrc r4,0
    subi r23,lo8(-4)
    ldi r24,1
    WP r20,r21,96
    ldi r18,8
    clr r19
    call SpiRamReadInto
    clr r3
.Lbg_cell:
    WP r26,r27,64
    add r26,r3
    adc r27,r1
    ld r8,X
    clr r9
    sbrc r4,4
    inc r9
    lsl r8
    rol r9
    lsl r8
    rol r9
    mov r18,r3
    lsr r18
    lsr r18
    WP r26,r27,96
    add r26,r18
    adc r27,r1
    ld r7,X
    sbrc r2,1
    swap r7
    sbrs r3,1
    rjmp .Lbg_pal
    lsr r7
    lsr r7
.Lbg_pal:
    ldi r18,3
    and r7,r18
    or r8,r7
    /* Rendering disabled means a universal-background cell. */
    sbrs r5,3
    rjmp .Lbg_blank
    tst r3
    M13_brne .Lbg_key
    sbrc r5,1
    rjmp .Lbg_key
.Lbg_blank:
    rcall .Lblank_tile
    rjmp .Lbg_mapped
.Lbg_key:
    rcall spy_m13_find_rom
    tst r24
    M13_brne .Lbg_mapped
    rcall .Lram_background
    tst r25
    M13_breq .Lbg_mapped
    mov r24,r25
    ret
.Lbg_mapped:
    mov r12,r24
    rcall .Lmap_address
    mov r20,r12
    ldi r24,1
    call SpiRamWriteU8
    subi r22,lo8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    sbci r23,hi8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    call SpiRamWriteU8
    inc r3
    ldi r18,32
    cp r3,r18
    M13_brlo .Lbg_cell
    ldi r20,255
    rcall .Lmap_address
    ldi r24,1
    call SpiRamWriteU8
    subi r22,lo8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    sbci r23,hi8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    call SpiRamWriteU8
    inc r2
    ldi r18,29
    cp r2,r18
    M13_brsh .Lbg_done
    rjmp .Lbg_row
.Lbg_done:
    sts spy_m13_bg_count,r6
    /* Clear both previous/new sprite coverage. */
    WP r26,r27,0
    ldi r18,32
.Lclear32:
    st X+,r1
    dec r18
    M13_brne .Lclear32
    ldi r16,28
    ldi r22,lo8(SPY_M13_CELL_FLAGS)
    ldi r23,hi8(SPY_M13_CELL_FLAGS)
.Lclear_flags:
    ldi r24,1
    WP r20,r21,0
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    subi r22,lo8(-32)
    sbci r23,hi8(-32)
    dec r16
    M13_brne .Lclear_flags
    clr r24
    ret
/* Source tile row r2=1..28, columnr3=0..32 -> BG map address. */
.global spy_m13_map_address
spy_m13_map_address:
.Lmap_address:
    mov r22,r2
    dec r22
    ldi r18,33
    mul r22,r18
    movw r22,r0
    clr r1
    add r22,r3
    adc r23,r1
    subi r22,lo8(-SPY_M13_BG_MAP)
    sbci r23,hi8(-SPY_M13_BG_MAP)
    ret
.Lblank_tile:
    /* Canonical all-zero CHR key; obtain one RAM tile independent of art. */
    ldi r18,255
    mov r8,r18
    mov r9,r18
    clr r7
    rjmp .Lram_background
.Lram_background:
    clr r17
.Lram_key_search:
    cp r17,r6
    M13_brsh .Lram_new
    mov r22,r17
    clr r23
    lsl r22
    rol r23
    subi r22,lo8(-SPY_M13_KEYS)
    sbci r23,hi8(-SPY_M13_KEYS)
    ldi r24,1
    WP r20,r21,288
    ldi r18,2
    clr r19
    call SpiRamReadInto
    lds r18,WORK+288
    lds r19,WORK+289
    cp r18,r8
    cpc r19,r9
    M13_breq .Lram_result
    inc r17
    rjmp .Lram_key_search
.Lram_new:
    ldi r18,64
    cp r6,r18
    M13_brlo .Lram_room
    ldi r25,2
    ret
.Lram_room:
    mov r17,r6
    /* key=(CHR tile*4)|palette; decoded source tile is32 bytes. */
    /* Correct shift: (key&~3)*8 = tile*32. */
    mov r22,r8
    mov r23,r9
    andi r22,252
    .rept 3
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-SPY_STREAM_CHR_OFFSET)
    sbci r23,hi8(-SPY_STREAM_CHR_OFFSET)
    ldi r18,255
    cp r9,r18
    brne .Lram_read_source
    WP r26,r27,256
    ldi r18,32
.Lram_blank:
    st X+,r1
    dec r18
    brne .Lram_blank
    rjmp .Lram_source_ready
.Lram_read_source:
    clr r24
    WP r20,r21,256
    ldi r18,32
    clr r19
    call SpiRamReadInto
 .Lram_source_ready:
    WP r28,r29,256
    ldi r16,32
.Lconvert_bg:
    ld r18,Y
    mov r10,r18
    andi r18,15
    rcall .Lbg_identity
    mov r11,r18
    mov r18,r10
    swap r18
    andi r18,15
    rcall .Lbg_identity
    swap r18
    or r18,r11
    ldi r30,lo8(.Lencode)
    ldi r31,hi8(.Lencode)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    st Y+,r18
    dec r16
    M13_brne .Lconvert_bg
    /* Different source keys can produce the same canonical background
     * pattern. Keep one RAM copy, exactly as the ROM atlas does. */
    clr r12
.Ldedup_slot:
    cp r12,r6
    brsh .Ldedup_new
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
.Ldedup_byte:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Ldedup_next
    dec r18
    brne .Ldedup_byte
    mov r17,r12
    rjmp .Lram_result
.Ldedup_next:
    inc r12
    rjmp .Ldedup_slot
.Ldedup_new:
    mov r22,r17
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
    sts WORK+288,r8
    sts WORK+289,r9
    mov r22,r17
    clr r23
    lsl r22
    rol r23
    subi r22,lo8(-SPY_M13_KEYS)
    sbci r23,hi8(-SPY_M13_KEYS)
    ldi r24,1
    WP r20,r21,288
    ldi r18,2
    clr r19
    call SpiRamWriteFrom
    inc r6
.Lram_result:
    mov r24,r17
    /* RAM tile IDs are0..63. */
    clr r25
    ret
.Lbg_identity:
    ldi r19,255
    cp r9,r19
    breq .Lbg_zero
    mov r19,r7
    lsl r19
    lsl r19
    or r18,r19
    ldi r30,lo8(.Lbg_ids)
    ldi r31,hi8(.Lbg_ids)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    rjmp .Lbg_id_used
.Lbg_zero:
    clr r18
.Lbg_id_used:
    push r18
    ldi r20,1
    clr r21
.Lbg_id_shift:
    tst r18
    M13_breq .Lbg_id_mark
    lsl r20
    rol r21
    dec r18
    rjmp .Lbg_id_shift
.Lbg_id_mark:
    rcall .Ladd_used
    pop r18
    ret
.Lpalette:
    READ SPY_PPU_PALETTE,0,32
    /* Original gameplay palettes share their white entries and the first
     * two third-color entries. Validate before using the canonical atlas. */
    lds r18,WORK+2
    lds r19,WORK+6
    cp r18,r19
    brne .Lpalette_incompatible
    lds r19,WORK+10
    cp r18,r19
    brne .Lpalette_incompatible
    lds r19,WORK+14
    cp r18,r19
    brne .Lpalette_incompatible
    lds r18,WORK+3
    lds r19,WORK+7
    cp r18,r19
    breq .Lpalette_compatible
.Lpalette_incompatible:
    ldi r24,3
    ret
.Lpalette_compatible:
    .irp slot,0,1,2,3,5,9,11,13,15
    lds r18,WORK+\slot
    sts WORK+32+(.Lpalette_slot_\slot),r18
    .endr
    rjmp .Lbg_colors_done
    .set .Lpalette_slot_0,0
    .set .Lpalette_slot_1,1
    .set .Lpalette_slot_2,2
    .set .Lpalette_slot_3,3
    .set .Lpalette_slot_5,4
    .set .Lpalette_slot_9,5
    .set .Lpalette_slot_11,6
    .set .Lpalette_slot_13,7
    .set .Lpalette_slot_15,8
.Lbg_colors_done:
    WP r26,r27,41
    ldi r18,6
.Lclear_extra_colors:
    st X+,r1
    dec r18
    brne .Lclear_extra_colors
    lds r10,.Lused
    lds r11,.Lused+1
    ldi r17,16
.Lsprite_color:
    WP r26,r27,0
    add r26,r17
    adc r27,r1
    ld r12,X
    mov r18,r17
    andi r18,3
    M13_breq .Lsprite_transparent
    clr r16
.Lfind_color:
    WP r26,r27,32
    add r26,r16
    adc r27,r1
    ld r18,X
    cp r18,r12
    M13_breq .Lcolor_found
    inc r16
    cpi r16,15
    M13_brlo .Lfind_color
    clr r16
.Lfind_free:
    ldi r20,1
    clr r21
    mov r18,r16
.Lfree_shift:
    tst r18
    M13_breq .Lfree_test
    lsl r20
    rol r21
    dec r18
    rjmp .Lfree_shift
.Lfree_test:
    mov r18,r10
    mov r19,r11
    and r18,r20
    and r19,r21
    or r18,r19
    M13_breq .Lfree_found
    inc r16
    cpi r16,15
    M13_brlo .Lfind_free
    ldi r24,3
    ret
.Lfree_found:
    WP r26,r27,32
    add r26,r16
    adc r27,r1
    st X,r12
.Lcolor_found:
    /* Every assigned sprite color becomes unavailable for a later color. */
    ldi r20,1
    clr r21
    mov r18,r16
.Lcolor_mark_shift:
    tst r18
    M13_breq .Lcolor_mark
    lsl r20
    rol r21
    dec r18
    rjmp .Lcolor_mark_shift
.Lcolor_mark:
    or r10,r20
    or r11,r21
    rjmp .Lcolor_store
.Lsprite_transparent:
    clr r16
.Lcolor_store:
    WP r26,r27,48-16
    add r26,r17
    adc r27,r1
    st X,r16
    inc r17
    cpi r17,32
    M13_brlo .Lsprite_color
    WRITE SPY_M13_SPRITE_MAP,48,16
    clr r16
    WP r28,r29,64
.Llut:
    ldi r30,lo8(.Lvertices)
    ldi r31,hi8(.Lvertices)
    add r30,r16
    adc r31,r1
    lpm r18,Z
    WP r26,r27,32
    add r26,r18
    adc r27,r1
    ld r18,X
    andi r18,63
    sbrc r5,0
    andi r18,48
    ldi r30,lo8(.Ldac)
    ldi r31,hi8(.Ldac)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    cpi r16,254
    M13_brlo .Llut_color
    clr r18
.Llut_color:
    st Y+,r18
    mov r18,r16
    andi r18,31
    cpi r18,31
    M13_brne .Llut_next
    ldi r24,1
    mov r22,r16
    andi r22,224
    ldi r23,hi8(SPY_M13_STAGE+2048)
    WP r20,r21,64
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    WP r28,r29,64
.Llut_next:
    inc r16
    M13_brne .Llut
    clr r24
    ret
/* Publish only live tile bytes, a changed LUT and affected VRAM rows. */
.Lpublish:
    lds r18,render_lines_count
    tst r18
    breq .Lcommit
.Lwait_blank:
    lds r18,sync_phase
    cpi r18,1
    brne .Lwait_blank
    lds r18,sync_pulse
    cpi r18,10
    brsh .Lwait_blank
    cpi r18,3
    brlo .Lwait_blank
.Lcommit:
    ldi r18,1
    sts spy_m13_commit_active,r18
    lds r16,spy_m13_bg_count
    lds r18,.Lbg_changed
    tst r18
    breq .Lcopy_sprite_tiles
    clr r16
.Lcopy_sprite_tiles:
    lds r17,spy_m13_count
    sub r17,r16
    breq .Lcommit_palette
    ldi r18,32
    mul r16,r18
    movw r22,r0
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    add r20,r0
    adc r21,r1
    clr r1
    subi r22,lo8(-SPY_M13_STAGE)
    sbci r23,hi8(-SPY_M13_STAGE)
    ldi r24,1
    mul r17,r18
    movw r18,r0
    clr r1
    call SpiRamReadInto
.Lcommit_palette:
    lds r18,.Lpal_dirty
    tst r18
    breq .Lcommit_rows
    ldi r24,1
    ldi r22,lo8(SPY_M13_STAGE+2048)
    ldi r23,hi8(SPY_M13_STAGE+2048)
    ldi r20,lo8(palette)
    ldi r21,hi8(palette)
    clr r18
    ldi r19,1
    call SpiRamReadInto
.Lcommit_rows:
    clr r16
.Lcommit_row:
    mov r18,r16
    lsr r18
    lsr r18
    lsr r18
    ldi r26,lo8(spy_m13_map_dirty)
    ldi r27,hi8(spy_m13_map_dirty)
    add r26,r18
    adc r27,r1
    ld r19,X
    mov r18,r16
    andi r18,7
    ldi r20,1
.Lcommit_bit:
    tst r18
    breq .Lcommit_test
    lsl r20
    dec r18
    rjmp .Lcommit_bit
.Lcommit_test:
    and r20,r19
    breq .Lcommit_next
    ldi r18,33
    mul r16,r18
    movw r22,r0
    ldi r20,lo8(vram)
    ldi r21,hi8(vram)
    add r20,r0
    adc r21,r1
    clr r1
    subi r22,lo8(-SPY_M13_STAGE_MAP)
    sbci r23,hi8(-SPY_M13_STAGE_MAP)
    ldi r24,1
    ldi r18,33
    clr r19
    call SpiRamReadInto
.Lcommit_next:
    inc r16
    cpi r16,28
    brlo .Lcommit_row
    sts spy_m13_commit_active,r1
    clr r24
    ret
.global spy_m13_dirty_row
spy_m13_dirty_row:
    mov r18,r2
    dec r18
    mov r19,r18
    lsr r18
    lsr r18
    lsr r18
    ldi r26,lo8(spy_m13_map_dirty)
    ldi r27,hi8(spy_m13_map_dirty)
    add r26,r18
    adc r27,r1
    andi r19,7
    ldi r18,1
.Ldirty_bit:
    tst r19
    breq .Ldirty_mark
    lsl r18
    dec r19
    rjmp .Ldirty_bit
.Ldirty_mark:
    ld r19,X
    or r19,r18
    st X,r19
    ret
/* Shared tile decode/encode tables for the sprite producer. */
.global spy_m13_encode,spy_m13_vertices
.set spy_m13_encode,.Lencode
.set spy_m13_vertices,.Lvertices
