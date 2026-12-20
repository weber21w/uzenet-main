/* Native row-blit compositor, derived from mode13_sprites.S.
 * Original OAM/CHR -> Mode13 RAM tiles. Full256-pixel source width.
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
.Lrow_initialized: .skip 1
.global spy_frame_direct,spy_frame_damage_all
spy_frame_direct: .skip 1
spy_frame_damage_all: .skip 1
.section .text.spy_m13_sprites,"ax",@progbits
.global spy_m13_sprites
spy_m13_sprites:
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_begin
    ldi r24,1
    ldi r22,lo8(SPY_M13_SPRITE_MAP)
    ldi r23,hi8(SPY_M13_SPRITE_MAP)
    ldi r20,lo8(0xd8c)
    ldi r21,hi8(0xd8c)
    ldi r18,16
    clr r19
    call SpiRamReadInto
#endif
    call spy_native_chr_begin
    lds r6,spy_m13_bg_count
    lds r18,spy_frame_direct
    tst r18
    breq .Lpool_ready
    lds r6,spy_m13_count
    call spy_frame_pool_begin
.Lpool_ready:
    call spy_frame_damage_begin
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_retired_begin
    rjmp .Lflags_ready
#else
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
    clr r24
    call spy_frame_row_test
    tst r24
    breq .Lmark_clean_row
    mov r3,r10
.Lmark_tile:
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_read
#else
    rcall .Lflag_address
    ldi r24,1
    call SpiRamReadU8
#endif
    mov r20,r24
    ori r20,2
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_write
#else
    ldi r24,1
    call SpiRamWriteU8
#endif
    inc r3
    cp r11,r3
    M13_brsh .Lmark_tile
 .Lmark_clean_row:
    inc r2
    cp r12,r2
    M13_brsh .Lmark_tile_row
.Lmark_next:
    subi r16,lo8(-4)
    M13_brne .Lmark_oam
#endif
.Lflags_ready:
    ldi r18,1
    mov r2,r18
.Lsprite_tile_row:
#if SPY_FRAME_HEIGHT == 192
    /* Source rows2..13 and15..26 are the two complete room/HUD bands. */
    mov r18,r2
    cpi r18,1
    M13_breq .Lnext_tile_row
    cpi r18,14
    M13_breq .Lnext_tile_row
    cpi r18,27
    M13_brsh .Lsprites_done
#endif
    clr r24
    call spy_frame_row_test
    tst r24
    M13_breq .Lnext_tile_row
    sts .Ladmit_cached,r1
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_select
#endif
    clr r3
.Lsprite_cell:
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_cell
    mov r18,r24
    tst r18
    M13_breq .Lsprite_next
    mov r13,r18
#else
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
    mov r19,r18
    andi r19,3
    M13_breq .Lsprite_next
    mov r13,r18
    lsr r18
    andi r18,1
    st X,r18
#endif
    lds r18,spy_frame_damage_all
    tst r18
    brne .Ldamage_ready
    sbrs r13,2
    rjmp .Lsprite_next
.Ldamage_ready:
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
    lds r18,spy_frame_direct
    tst r18
    breq .Lcopy_ram_external
    ldi r18,32
    mul r12,r18
    movw r30,r0
    inc r31
    clr r1
    WP r26,r27,256
    ldi r18,32
.Lcopy_ram_resident:
    ld r19,Z+
    st X+,r19
    dec r18
    brne .Lcopy_ram_resident
    rjmp .Lcopy_bg_ready
.Lcopy_ram_external:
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
#if SPY_FRAME_HEIGHT != 192
    ldi r24,1
    ldi r22,lo8(SPY_M13_SPRITE_MAP)
    ldi r23,hi8(SPY_M13_SPRITE_MAP)
    WP r20,r21,304
    ldi r18,16
    clr r19
    call SpiRamReadInto
#endif
    push r12
    rcall .Lcompose_tile
    pop r12
    rcall .Lsame_background
    tst r24
    brne .Lchanged_cell
    mov r20,r12
    rjmp .Lstage_map
.Lchanged_cell:
    lds r18,spy_frame_direct
    tst r18
    M13_breq .Llegacy_changed
    rcall .Llive_tile
    cpi r24,64
    brsh .Lnew_ram_tile
    mov r14,r24
    ldi r18,32
    mul r24,r18
    movw r30,r0
    inc r31
    clr r1
    WP r26,r27,256
    ldi r18,32
.Lold_pixel:
    ld r19,Z+
    ld r20,X+
    cp r19,r20
    brne .Lnew_ram_tile
    dec r18
    brne .Lold_pixel
    rjmp .Lsprite_next
.Lnew_ram_tile:
#if SPY_FRAME_HEIGHT == 192
    mov r14,r24
    call spy_frame_pool_allocate
    cpi r24,255
    brne .Lfree_ram_tile
    mov r24,r14
#endif
    cpi r24,64
    brsh .Lallocate_tile
    lds r18,spy_m13_bg_count
    cp r24,r18
    brlo .Lallocate_tile
    /* Each non-background composite belongs to exactly this map cell.
     * Keep its ID and defer the changed bytes until the publication blank. */
    mov r14,r24
    call spy_frame_defer_tile
    rjmp .Lhigh_ready
.Lallocate_tile:
#if SPY_FRAME_HEIGHT == 192
    /* A changed earlier cell may have replaced a private old tile with a
     * fresh RAM tile or a ROM background. Reuse that retired ID via deferred
     * publication instead of throwing away the work and rebuilding the room. */
    call spy_frame_retired_allocate
    cpi r24,255
    breq .Lno_tile_room
    mov r14,r24
    call spy_frame_defer_tile
    rjmp .Lhigh_ready
.Lno_tile_room:
#else
    call spy_frame_pool_allocate
    cpi r24,255
    brne .Lfree_ram_tile
#endif
    ldi r24,4
    ret
.Lfree_ram_tile:
    mov r14,r24
    ldi r18,32
    mul r24,r18
    movw r30,r0
    inc r31
    clr r1
    WP r26,r27,256
    ldi r18,32
.global spy_frame_direct_pixel
.Ldirect_pixel:
spy_frame_direct_pixel:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Ldirect_pixel
.global spy_frame_direct_tile_ready
spy_frame_direct_tile_ready:
    inc r24
    cp r6,r24
    brsh .Lhigh_ready
    mov r6,r24
.Lhigh_ready:
    mov r20,r14
    rjmp .Lstage_map
.global spy_frame_spi_tile
.Llegacy_changed:
spy_frame_spi_tile:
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
    lds r18,spy_frame_direct
    tst r18
    breq .Lmap_changed
    rcall .Llive_tile
    cp r24,r20
    breq .Lsprite_next
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_retire_tile
#endif
.Lmap_changed:
    call spy_m13_map_address
    subi r22,lo8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    sbci r23,hi8(-(SPY_M13_STAGE_MAP-SPY_M13_BG_MAP))
    ldi r24,1
    call SpiRamWriteU8
    call spy_m13_dirty_row
.Lsprite_next:
#if SPY_FRAME_HEIGHT != 192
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
#endif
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
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_flush
#endif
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
    lds r18,spy_frame_direct
    tst r18
    breq .Lsame_external
    ldi r18,32
    mul r12,r18
    movw r30,r0
    inc r31
    clr r1
    WP r26,r27,256
    ldi r18,32
    rjmp .Lsame_ram_byte
.Lsame_external:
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
    M13_brne .Lensure_done
    ldi r24,2
    call spy_frame_row_test
    tst r24
    breq .Ladmission_build
    ldi r24,1
    call spy_frame_row_test
    tst r24
    brne .Ladmission_build
    rcall .Ladmission_address
    ldi r24,1
    WP r20,r21,336
    ldi r18,72
    clr r19
    call SpiRamReadInto
    rjmp .Ladmission_ready
.Ladmission_build:
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_build_admission
#else
    clr r7
.Lcache_row:
    rcall .Ladmit_row
    ldi r18,9
    mul r7,r18
    ldi r30,lo8(WORK+336)
    ldi r31,hi8(WORK+336)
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
#endif
    rcall .Ladmission_address
    ldi r24,1
    WP r20,r21,336
    ldi r18,72
    clr r19
    call SpiRamWriteFrom
    call spy_frame_row_valid
.Ladmission_ready:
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
    ldi r30,lo8(WORK+336)
    ldi r31,hi8(WORK+336)
    add r30,r0
    adc r31,r1
    clr r1
    ld r11,Z+
    movw r16,r30
    rjmp .Ladmitted
.Ladmit_uncached:
    rcall .Ladmit_row
    WP r16,r17,288
.Ladmitted:
    sts .Lrow_initialized,r1
.Lsprite_row:
    tst r11
    M13_breq .Lrow_done
    dec r11
    movw r26,r16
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
    /* An8-pixel sprite intersects at most its starting column and the next.
     * Compare columns directly; the next column32 is never wrapped to0. */
    mov r18,r14
    lsr r18
    lsr r18
    lsr r18
    cp r18,r3
    breq .Lsource_row
    inc r18
    cp r18,r3
    M13_brne .Lsprite_row
    mov r18,r14
    andi r18,7
    M13_breq .Lsprite_row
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
    call spy_native_chr_row
    lds r18,WORK+296
    lds r19,WORK+297
    or r18,r19
    lds r19,WORK+298
    or r18,r19
    lds r19,WORK+299
    or r18,r19
    tst r18
    breq .Ltransparent_row
    lds r18,.Lrow_initialized
    tst r18
    brne .Lrow_initialized_good
    call spy_native_row_begin
    ldi r18,1
    sts .Lrow_initialized,r18
.Lrow_initialized_good:
    call spy_native_row_blit
.Ltransparent_row:
    rjmp .Lsprite_row
.Lrow_done:
    lds r18,.Lrow_initialized
    tst r18
    breq .Lrow_not_modified
    call spy_native_row_end
.Lrow_not_modified:
    inc r7
    ldi r18,8
    cp r7,r18
    M13_brsh .Lcompose_done
    rjmp .Lcompose_row
.Lcompose_done:
    ret

/* Source row/column -> current physical tile ID. Preserve targetr20. */
.Llive_tile:
    mov r18,r2
#if SPY_FRAME_HEIGHT == 192
    subi r18,1
    cpi r18,14
    brlo .Llive_upper
    dec r18
.Llive_upper:
#endif
    dec r18
    ldi r19,33
    mul r18,r19
    movw r26,r0
    clr r1
    add r26,r3
    adc r27,r1
    ldi r18,lo8(vram)
    ldi r19,hi8(vram)
    add r26,r18
    adc r27,r19
    ld r24,X
    ret

.Ladmission_address:
    mov r18,r2
    dec r18
    ldi r19,72
    mul r18,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-0x19000)
    sbci r23,hi8(-0x19000)
    ret
