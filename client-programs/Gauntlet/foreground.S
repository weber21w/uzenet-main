#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT
/* ROM-tile HUD reads glyph IDs directly from s240_hud_map (no RAM tile cache). */
#define HUD_TEXT_BASE s240_hud_map
#else
#define HUD_TEXT_BASE s240_pair_lut
#endif
/* Foreground-only AVR helpers. Interrupts stay enabled; r1 stays zero.
 * No scanline, SPI protocol, actor capacity, or scheduling changes. */
#include <avr/io.h>
.section .text.RenderDeadline,"ax",@progbits
.global RenderDeadline
.type RenderDeadline,@function
/* Reserve in whole HSYNC periods, including publication cleanup. Stable
 * phase/pulse sampling leaves interrupts enabled. Foreground cannot run in
 * active scanout: low pulse values are the generous post-visible interval.
 * The raster first runs at 252-first_render_line, after the next decrement.
 * Ignoring the current partial line makes the whole-line budget conservative. */
RenderDeadline:
    lds r18,s240_enabled
    cpi r18,1
    brne .Ldeadline_safe
.Ldeadline_sample:
    lds r18,sync_pulse
    lds r19,sync_phase
    lds r20,sync_pulse
    cp r18,r20
    brne .Ldeadline_sample
    tst r19
    breq .Ldeadline_safe
    ldi r20,252
    lds r19,first_render_line
    sub r20,r19
    sub r18,r20
    brcs .Ldeadline_safe
    breq .Ldeadline_late
    dec r18
    cp r18,r24
    brsh .Ldeadline_safe
.Ldeadline_late:
    ldi r24,1
    ret
.Ldeadline_safe:
    clr r24
    ret
.size RenderDeadline,.-RenderDeadline

#if GAUNTLET_TAS_COMPAT
.section .text.HudGlyph,"ax",@progbits
.global HudGlyph
.type HudGlyph,@function
/* c r24,slot r22. Glyphs0..19 use SPI font,20..45 are flash letters,
 *46 is percent. The kernel bulk reader preserves r0 (slot) and r1=0.
 * Scratch48..55 and byte-wrapped slot*4 offsets are the original layout.
 * No saved registers or local frame; MonoTile receives a tail call. */
HudGlyph:
    mov r0,r22
    cpi r24,20
    brsh .Lglyph_flash
    mov r22,r24
    lsl r22
    lsl r22
    lsl r22
    ldi r23,0
    subi r22,lo8(-130690)
    sbci r23,hi8(-130690)
    ldi r20,lo8(s240_pair_lut+48)
    ldi r21,hi8(s240_pair_lut+48)
    ldi r24,1
    ldi r18,8
    ldi r19,0
    call SpiRamReadInto
    rjmp .Lglyph_expand
.Lglyph_flash:
    ldi r26,lo8(s240_pair_lut+48)
    ldi r27,hi8(s240_pair_lut+48)
    cpi r24,46
    breq .Lglyph_percent
    subi r24,20
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    ldi r18,5
#else
    ldi r18,7
#endif
    mul r24,r18
    movw r30,r0
    clr r1
    mov r0,r22
    subi r30,lo8(-(error_font))
    sbci r31,hi8(-(error_font))
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    ldi r23,1
    call FontRows
#else
.Lglyph_letter_row:
    lpm r24,Z+
    lsl r24
    lsl r24
    st X+,r24
    dec r18
    brne .Lglyph_letter_row
#endif
    st X,r1
    rjmp .Lglyph_expand
.Lglyph_percent:
    ldi r30,lo8(.Lglyph_percent_bits)
    ldi r31,hi8(.Lglyph_percent_bits)
    ldi r18,8
.Lglyph_percent_row:
    lpm r24,Z+
    st X+,r24
    dec r18
    brne .Lglyph_percent_row
.Lglyph_expand:
    mov r22,r0
    lsl r22
    lsl r22
    ldi r23,0
    subi r22,lo8(-(s240_cache+104))
    sbci r23,hi8(-(s240_cache+104))
    ldi r24,lo8(s240_pair_lut+48)
    ldi r25,hi8(s240_pair_lut+48)
    ldi r20,0
    ldi r21,1
    ldi r18,lo8(hud_pair)
    ldi r19,hi8(hud_pair)
    jmp MonoTile
.Lglyph_percent_bits:
    .byte 0x62,0x64,0x08,0x10,0x20,0x4c,0x8c,0
.size HudGlyph,.-HudGlyph
#endif

.section .text.LevelMonster,"ax",@progbits
.global LevelMonster
.type LevelMonster,@function
/* x r24,y r22,kind r20,direction r18. MonsterArt returns five bytes.
 * Its palette byte becomes pal[0] after ORing the current CHR phase;
 * refs[4] + pal[4] share an eight-byte frame. r16/r17 retain x/y. */
LevelMonster:
    ldi r26,8
    ldi r27,0
    ldi r30,lo8(pm(.Lmonster_draw_start))
    ldi r31,hi8(pm(.Lmonster_draw_start))
    jmp __prologue_saves__+28
.Lmonster_draw_start:
    mov r16,r24
    mov r17,r22
    mov r24,r20
    mov r22,r18
    movw r20,r28
    subi r20,-1
    sbci r21,-1
#if GAUNTLET_TAS_COMPAT
    call MonsterArt
#else
    call MonsterArt
#endif
    ldd r24,Y+5
    lds r18,monster_animation_phase
    or r24,r18
    std Y+5,r24
    std Y+6,r24
    std Y+7,r24
    std Y+8,r24
    mov r24,r16
    mov r22,r17
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    movw r18,r28
    subi r18,-5
    sbci r19,-1
    ldi r16,15
#if GAUNTLET_COLOR_WORDS
    call FullColorWordNativeStamp
#elif GAUNTLET_TAS_COMPAT
    call Stamp
#else
    call Stamp
#endif
    adiw r28,8
    ldi r30,4
    jmp __epilogue_restores__+28
.size LevelMonster,.-LevelMonster

.section .text.PlayerSpritesRestore,"ax",@progbits
.global PlayerSpritesRestore
.type PlayerSpritesRestore,@function
/* Restore the packed cells before clearing the global count, including
 * leaving the zero-count path free of calls. No local frame or saves. */
PlayerSpritesRestore:
#if GAUNTLET_COLOR_WORDS
    jmp FullColorWordSceneRestore
#else
    lds r22,sprite_count
    tst r22
    breq .Lsprites_restore_done
#if !GAUNTLET_TAS_COMPAT
    mov r18,r22
    lsl r18
    lsl r18
    mov r19,r18
    subi r19,NES_CACHE_LOW
    brcs .Lsprites_low_done
    cpi r19,64
    brlo 1f
    ldi r19,64
1:  lds r24,nes_cache_low_prefix
    cp r24,r19
    brsh .Lsprites_low_done
    sts nes_cache_low_prefix,r19
.Lsprites_low_done:
    lds r24,nes_cache_prefix
    subi r18,NES_CACHE_LINKS
    brcs .Lsprites_restore_cells
    cp r24,r18
    brsh .Lsprites_restore_cells
    sts nes_cache_prefix,r18
.Lsprites_restore_cells:
#endif
    ldi r24,lo8(sprite_cells)
    ldi r25,hi8(sprite_cells)
#if GAUNTLET_TAS_COMPAT
    call RestoreSpriteCells
#else
    call RestoreSpriteCells
#endif
    sts sprite_count,r1
.Lsprites_restore_done:
    ret
#endif
.size PlayerSpritesRestore,.-PlayerSpritesRestore

.section .text.LevelObject,"ax",@progbits
.global LevelObject
.type LevelObject,@function
/* Permanent replacements bypass cosmetic visibility clipping. */
LevelObject:
    ldi r18,2
    rjmp .Lflash_enter
.size LevelObject,.-LevelObject

.section .text.LevelFloorFlash,"ax",@progbits
.global LevelFloorFlash
.type LevelFloorFlash,@function
/* x r24,y r22,kind r20,visible r18. r12:r13 cell,r14/r15 x/y,
 * r16 mode,r17 mask; art[5],pal[4] are the nine local bytes.
 * Preserve clipping's word-sized Y arithmetic and full-byte mode semantics. */
LevelFloorFlash:
    cpi r18,2
    breq .Lflash_enter
    lds r19,cached_x
    mov r21,r24
    sub r21,r19
    andi r21,63
    cpi r21,31
    brlo .Lflash_clip_y
    cpi r21,63
    brne .Lflash_clipped
.Lflash_clip_y:
    lds r19,cached_y
    mov r26,r22
    ldi r27,0
    adiw r26,1
    cp r26,r19
    cpc r27,r1
    brlo .Lflash_clipped
    mov r26,r19
    ldi r27,0
    adiw r26,25
    cp r22,r26
    cpc r1,r27
    brlo .Lflash_enter
.Lflash_clipped:
    ret
.Lflash_enter:
    ldi r26,9
    ldi r27,0
    ldi r30,lo8(pm(.Lflash_start))
    ldi r31,hi8(pm(.Lflash_start))
    jmp __prologue_saves__+20
.Lflash_start:
    mov r14,r24
    mov r15,r22
    mov r16,r18
    tst r16
    brne .Lflash_kind
    clr r20
.Lflash_kind:
    ldi r18,5
    mul r20,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-107424)
    sbci r23,hi8(-107424)
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    ldi r24,1
    ldi r19,0
    call SpiRamReadInto
    ldd r24,Y+5
    std Y+6,r24
    std Y+7,r24
    std Y+8,r24
    std Y+9,r24
    ldi r18,64
    mul r15,r18
    movw r12,r0
    clr r1
    add r12,r14
    adc r13,r1
    clr r17
    cpi r16,2
    breq .Lflash_first_write
    movw r24,r12
#if GAUNTLET_TAS_COMPAT
    call FloorVisibleMask
#else
    call FloorVisibleMask
#endif
    mov r17,r24
.Lflash_first_write:
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    rcall .Lflash_backing_row
    ldi r24,64
    add r12,r24
    adc r13,r1
    cpi r16,2
    breq .Lflash_second_write
    movw r24,r12
#if GAUNTLET_TAS_COMPAT
    call FloorVisibleMask
#else
    call FloorVisibleMask
#endif
    lsl r24
    lsl r24
    or r17,r24
.Lflash_second_write:
    movw r20,r28
    subi r20,-3
    sbci r21,-1
    rcall .Lflash_backing_row
    mov r24,r14
    mov r22,r15
    cpi r16,2
    brne .Lflash_cosmetic
    call LevelRestore
    rjmp .Lflash_done
.Lflash_cosmetic:
    tst r17
    breq .Lflash_done
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    movw r18,r28
    subi r18,-6
    sbci r19,-1
    mov r16,r17
#if GAUNTLET_TAS_COMPAT
    call Stamp
#else
    call Stamp
#endif
.Lflash_done:
    adiw r28,9
    ldi r30,8
    jmp __epilogue_restores__+20
.Lflash_backing_row:
    movw r22,r12
    subi r22,lo8(-80704)
    sbci r23,hi8(-80704)
    ldi r24,1
    ldi r18,2
    ldi r19,0
    call SpiRamWriteFrom
    subi r22,lo8(-(84544-80704))
    sbci r23,hi8(-(84544-80704))
    movw r20,r28
    subi r20,-6
    sbci r21,-1
    ldi r18,2
    ldi r19,0
    jmp SpiRamWriteFrom
.size LevelFloorFlash,.-LevelFloorFlash

.section .text.LevelWallRemoved,"ax",@progbits
.global LevelWallRemoved
.type LevelWallRemoved,@function
/* x r24,y r22: bitmap read/clear/write, then queue {raw x,raw y,8}.
 * Do not mask coordinates as WallPresent does: the original bitmap uses
 * (y>>1)*4+(x>>4) while only the bit index wraps to eight positions.
 * Kernel byte operations preserve r18/r22:r23; bulk writes preserve r24.
 * Three stack bytes are the queue itself; no saved-register frame. */
LevelWallRemoved:
    ldi r25,8
    push r25
    push r22
    push r24
    mov r18,r24
    lsr r22
    ldi r20,4
    mul r22,r20
    movw r22,r0
    clr r1
    mov r20,r18
    swap r20
    andi r20,15
    add r22,r20
    adc r23,r1
    subi r22,lo8(-(97088+0x300))
    sbci r23,hi8(-(97088+0x300))
    ldi r24,1
    call SpiRamReadU8
    lsr r18
    andi r18,7
    ldi r20,1
    rjmp .Lremoved_bit_test
.Lremoved_bit_shift:
    lsl r20
.Lremoved_bit_test:
    dec r18
    brpl .Lremoved_bit_shift
    com r20
    and r20,r24
    ldi r24,1
    call SpiRamWriteU8
    in r20,0x3d
    in r21,0x3e
    subi r20,-1
    sbci r21,-1
    ldi r22,lo8(120236)
    ldi r23,hi8(120236)
    ldi r18,3
    ldi r19,0
    call SpiRamWriteFrom
    pop r18
    pop r18
    pop r18
    ret
.size LevelWallRemoved,.-LevelWallRemoved

.section .text.Stamp,"ax",@progbits
.global Stamp
.type Stamp,@function
/* x r24,y r22,refs r21:r20,pal r19:r18,mask r16. Four decoded tiles,
 * then row-major metadata and panorama writes. Attribute bit2 is CHR phase.
 * r6/r7 x/y,r8:r9 refs,r10:r11 pal,r12 mask,r13 index/row,
 * r14 bit/row offset,r15 ref/column,r16 palette/mirror,r17 count.
 * Y is the tile cursor, then the metadata cell; no local frame. */
Stamp:
#if GAUNTLET_COLOR_WORDS
    jmp FullColorWordStamp
.size Stamp,.-Stamp
/* GLZ1 omits the native panorama. Its cold whole-image CRC still needs the
 * original reconstruction before the color scene replaces that storage. */
.global LegacyStamp
.type LegacyStamp,@function
LegacyStamp:
#endif
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lstamp_start))
    ldi r31,hi8(pm(.Lstamp_start))
    jmp __prologue_saves__+8
.Lstamp_start:
#if !GAUNTLET_TAS_COMPAT
    /* Stamp owns s240_pair_lut+80..223 as an 8-slot decoded-tile cache
     * whenever pair_lut_dirty == 2; any other scratch user sets 0 or 1.
     * Leaves +0..63 (active 2x2), +64..71 (LinkRebuildWorld refs/attrs),
     * and +224..255 (PackedLoad/DrawShots) completely untouched. */
    lds r26,pair_lut_dirty
    cpi r26,2
    breq .Lstamp_cache_ready
    ldi r26,2
    sts pair_lut_dirty,r26
    sts s240_pair_lut+208,r1
    sts s240_pair_lut+209,r1
    sts s240_pair_lut+210,r1
    sts s240_pair_lut+211,r1
    sts s240_pair_lut+212,r1
    sts s240_pair_lut+213,r1
    sts s240_pair_lut+214,r1
    sts s240_pair_lut+215,r1
.Lstamp_cache_ready:
#else
    ldi r26,1
    sts pair_lut_dirty,r26
#endif
    mov r6,r24
    mov r7,r22
    movw r8,r20
    movw r10,r18
    mov r12,r16
    cpi r24,63
    brne .Lstamp_tiles_start
    andi r16,10
    breq .Lstamp_tiles_start
    lsr r16
    subi r20,-1
    sbci r21,-1
    subi r18,-1
    sbci r19,-1
    ldi r24,0
#if GAUNTLET_COLOR_WORDS
    call LegacyStamp
#elif GAUNTLET_TAS_COMPAT
    call Stamp
#else
    call Stamp
#endif
    ldi r24,5
    and r12,r24
.Lstamp_tiles_start:
    ldi r28,lo8(s240_pair_lut)
    ldi r29,hi8(s240_pair_lut)
    clr r13
    clr r14
    inc r14
.Lstamp_tile:
    mov r24,r12
    and r24,r14
    brne .Lstamp_tile_selected
    rjmp .Lstamp_tile_next
.Lstamp_tile_selected:
    movw r30,r8
    add r30,r13
    adc r31,r1
    ld r15,Z
#if !GAUNTLET_TAS_COMPAT
    movw r30,r10
    add r30,r13
    adc r31,r1
    ld r16,Z
    /* Direct-mapped 8-slot decoded-tile cache indexed by ref & 7. */
    ldi r18,1
    sbrs r15,7
    rjmp 1f
    sbrs r16,2
    rjmp 1f
    ldi r18,5
1:  mov r24,r15
    andi r24,7
    ldi r30,lo8(s240_pair_lut+208)
    ldi r31,hi8(s240_pair_lut+208)
    add r30,r24
    ld r19,Z
    cp r19,r18
    brne .Lstamp_cache_miss
    ldd r19,Z+8
    cp r19,r15
    brne .Lstamp_cache_miss
    /* Cache HIT: copy 16 bytes from s240_pair_lut+80+slot*16 to Y. */
    swap r24
    subi r24,lo8(-(s240_pair_lut+80))
    mov r30,r24
    movw r26,r28
    rjmp .Lstamp_copy16
.Lstamp_cache_miss:
    st Z,r18
    std Z+8,r15
    mov r18,r16
    andi r18,4
    ldi r20,lo8(bg_encode)
    ldi r21,hi8(bg_encode)
    movw r22,r28
    mov r24,r15
    call ReadTile
    mov r26,r15
    andi r26,7
    swap r26
    subi r26,lo8(-(s240_pair_lut+80))
    ldi r27,hi8(s240_pair_lut+80)
    movw r30,r28
.Lstamp_copy16:
    ldi r17,4
.Lstamp_copy:
    .rept 4
    ld r0,Z+
    st X+,r0
    .endr
    dec r17
    brne .Lstamp_copy
#else
    mov r18,r14
    lsr r18
    and r18,r12
    breq .Lstamp_decode
    sbiw r30,1
    ld r18,Z
    cp r18,r15
    brne .Lstamp_decode
    movw r30,r10
    add r30,r13
    adc r31,r1
    ld r16,Z
    sbiw r30,1
    ld r18,Z
    eor r18,r16
    sbrc r18,2
    rjmp .Lstamp_decode
    movw r30,r28
    sbiw r30,16
    movw r26,r28
    ldi r17,16
.Lstamp_copy:
    ld r0,Z+
    st X+,r0
    dec r17
    brne .Lstamp_copy
    rjmp .Lstamp_descriptor
.Lstamp_decode:
    movw r30,r10
    add r30,r13
    adc r31,r1
    ld r16,Z
    mov r18,r16
    andi r18,4
    ldi r20,lo8(bg_encode)
    ldi r21,hi8(bg_encode)
    movw r22,r28
    mov r24,r15
    call ReadTile
#endif
.Lstamp_descriptor:
    mov r24,r13
    andi r24,1
    add r24,r6
    mov r22,r13
    lsr r22
    add r22,r7
    mov r20,r16
#if GAUNTLET_TAS_COMPAT
    call Descriptor
#else
    call Descriptor
#endif
.Lstamp_tile_next:
    adiw r28,16
    inc r13
    lsl r14
    mov r24,r13
    cpi r24,4
    brsh .Lstamp_rows_start
    rjmp .Lstamp_tile
.Lstamp_rows_start:
    clr r13
.Lstamp_row_meta:
    mov r24,r12
    andi r24,3
    brne .Lstamp_row_selected
    rjmp .Lstamp_row_next
.Lstamp_row_selected:
    ldi r17,1
    cpi r24,3
    brne .Lstamp_count_ready
    inc r17
.Lstamp_count_ready:
    clr r14
    cpi r24,2
    brne .Lstamp_left_ready
    inc r14
.Lstamp_left_ready:
    mov r15,r6
    add r15,r14
    mov r24,r13
    lsl r24
    add r14,r24
    ldi r18,64
    mul r7,r18
    movw r28,r0
    clr r1
    tst r13
    breq .Lstamp_cell_column
    subi r28,-64
    sbci r29,-1
.Lstamp_cell_column:
    add r28,r15
    adc r29,r1
    movw r22,r28
    subi r22,lo8(-4128)
    sbci r23,hi8(-4128)
    movw r20,r8
    add r20,r14
    adc r21,r1
    ldi r24,0
    mov r18,r17
    ldi r19,0
    call SpiRamWriteFrom
    subi r22,lo8(-(7968-4128))
    sbci r23,hi8(-(7968-4128))
    movw r20,r10
    add r20,r14
    adc r21,r1
    mov r18,r17
    ldi r19,0
    call SpiRamWriteFrom
#if !GAUNTLET_TAS_COMPAT
    /* A byte Y times 134 plus one row still fits a 16-bit word,
     * including y+row=256. Widen only for the multiply by eight. */
    ldi r18,134
    mul r7,r18
    movw r22,r0
    clr r1
    tst r13
    breq 1f
    subi r22,lo8(-134)
    sbci r23,hi8(-134)
1:  clr r24
#else
    /* Full 32-bit C product: (y+row)*8*134, including y+row=256. */
    mov r24,r7
    ldi r25,0
    add r24,r13
    adc r25,r1
    ldi r18,134
    mul r24,r18
    movw r22,r0
    clr r24
    mul r25,r18
    add r23,r0
    adc r24,r1
    clr r1
#endif
    .rept 3
    lsl r22
    rol r23
    rol r24
    .endr
    subi r22,lo8(-16384)
    sbci r23,hi8(-16384)
    sbci r24,hh8(-16384)
    mov r18,r15
    ldi r19,0
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    adc r24,r1
    ldi r25,0
    clr r16
    mov r18,r15
    cpi r18,3
    brsh .Lstamp_mirror_ready
    mov r16,r17
    add r18,r17
    cpi r18,4
    brne .Lstamp_mirror_ready
    dec r16
.Lstamp_mirror_ready:
    lsl r16
    ldi r18,16
    mul r14,r18
    movw r20,r0
    clr r1
    subi r20,lo8(-(s240_pair_lut))
    sbci r21,hi8(-(s240_pair_lut))
    mov r18,r17
    lsl r18
#if GAUNTLET_TAS_COMPAT
    call StampRows
#else
    call StampRows
#endif
#if GAUNTLET_DIAGNOSTICS
    lds r24,monster_tiles
    lds r25,monster_tiles+1
    add r24,r17
    adc r25,r1
    sts monster_tiles+1,r25
    sts monster_tiles,r24
#endif
.Lstamp_row_next:
    lsr r12
    lsr r12
    inc r13
    mov r24,r13
    cpi r24,2
    brsh .Lstamp_done
    rjmp .Lstamp_row_meta
.Lstamp_done:
    in r28,0x3d
    in r29,0x3e
    ldi r30,14
    jmp __epilogue_restores__+8
#if GAUNTLET_COLOR_WORDS
.size LegacyStamp,.-LegacyStamp
#else
.size Stamp,.-Stamp
#endif

.section .text.BootFsAvailable,"ax",@progbits
.global BootFsAvailable
.type BootFsAvailable,@function
/* Exact resident signature and unsigned version >= 0x5006. */
BootFsAvailable:
    ldi r30,lo8(0xf002)
    ldi r31,hi8(0xf002)
    clr r24
    lpm r18,Z+
    lpm r19,Z+
    cpi r18,0xb0
    sbci r19,0x07
    brne .Lbl_available_done
    lpm r18,Z+
    lpm r19,Z+
    cpi r18,0x10
    sbci r19,0xad
    brne .Lbl_available_done
    lpm r18,Z+
    cpi r18,0x50
    brlo .Lbl_available_done
    brne .Lbl_available_yes
    lpm r18,Z
    cpi r18,6
    brlo .Lbl_available_done
.Lbl_available_yes:
    inc r24
.Lbl_available_done:
    ret
.size BootFsAvailable,.-BootFsAvailable

.section .text.BootFsSpiSpeed,"ax",@progbits
.global BootFsSpiSpeed
.type BootFsSpiSpeed,@function
/* Nonzero r24 selects SD F_CPU/8; zero restores SPI RAM F_CPU/2.
 * Deselect both devices first. Only DDRB's SCK/MOSI/MISO bits change. */
BootFsSpiSpeed:
    sbi _SFR_IO_ADDR(PORTA),4
    sbi _SFR_IO_ADDR(DDRA),4
    sbi _SFR_IO_ADDR(PORTD),6
    sbi _SFR_IO_ADDR(DDRD),6
    in r18,_SFR_IO_ADDR(DDRB)
    ori r18,(1<<7)|(1<<5)
    andi r18,255-(1<<6)
    out _SFR_IO_ADDR(DDRB),r18
    ldi r18,(1<<SPE)|(1<<MSTR)
    tst r24
    breq .Lbl_spi_clock
    ori r18,(1<<SPR0)
.Lbl_spi_clock:
    out _SFR_IO_ADDR(SPCR),r18
    ldi r18,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r18
    ret
.size BootFsSpiSpeed,.-BootFsSpiSpeed

.section .text.LevelRestorePart,"ax",@progbits
.global LevelRestorePart
.type LevelRestorePart,@function
/* x r24, y r22, mask r20. Preserve all four row reads even for mask zero.
 * ReadWorldRow handles the original column-63 split. The second cell is the
 * first plus 64, retaining y+1=256 when y=255. No repeated widened shifts.
 * r12:r13 cell, r14/r15 x/y, r16 mask, r17 array offset; eight local bytes.
 * Experimental full color returns 0 success, 1 unavailable bank pattern;
 * the four-cell publication is atomic on error. Its game callers still need
 * error handling and complete bank coverage before enabling a playable build. */
LevelRestorePart:
    ldi r26,8
    ldi r27,0
    ldi r30,lo8(pm(.Lrestore_part_start))
    ldi r31,hi8(pm(.Lrestore_part_start))
    jmp __prologue_saves__+20
.Lrestore_part_start:
    mov r14,r24
    mov r15,r22
    mov r16,r20
    ldi r18,64
    mul r22,r18
    movw r12,r0
    clr r1
    add r12,r24
    adc r13,r1
    clr r17
.Lrestore_part_row:
#if !GAUNTLET_TAS_COMPAT
    /* Stamp never consumes refs/palette entries for an unselected row. */
    mov r24,r16
    tst r17
    breq .Lrestore_part_bits
    lsr r24
    lsr r24
.Lrestore_part_bits:
    andi r24,3
    breq .Lrestore_part_next_row
#endif
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    add r20,r17
    adc r21,r1
    movw r22,r12
    ldi r24,lo8(80704)
    ldi r25,hi8(80704)
    ldi r18,2
    call ReadWorldRow
    movw r20,r28
    subi r20,-5
    sbci r21,-1
    add r20,r17
    adc r21,r1
    movw r22,r12
    ldi r24,lo8(84544)
    ldi r25,hi8(84544)
    ldi r18,2
    call ReadWorldRow
.Lrestore_part_next_row:
    subi r17,-2
    cpi r17,4
    brsh .Lrestore_part_stamp
    ldi r18,64
    add r12,r18
    adc r13,r1
    rjmp .Lrestore_part_row
.Lrestore_part_stamp:
    mov r24,r14
    mov r22,r15
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    movw r18,r28
    subi r18,-5
    sbci r19,-1
#if GAUNTLET_FULL_COLOR
    call FullColorTerrainStamp
#else
    call Stamp
#endif
    adiw r28,8
    ldi r30,8
    jmp __epilogue_restores__+20
.size LevelRestorePart,.-LevelRestorePart

.section .text.LevelWallTick,"ax",@progbits
.global LevelWallTick
.type LevelWallTick,@function
/* Original queued joins: search in descending queue order, persist the queue,
 * skip stamping y>=60, then probe all eight neighbors in ascending order.
 * r16/r17=x/y, r14=mask/index/palette offset, r15=iteration, r12:r13=cell.
 * Eight shared register saves, 11 local bytes: q[3], refs[4], pal[4]. */
LevelWallTick:
    ldi r26,11
    ldi r27,0
    ldi r30,lo8(pm(.Lwall_tick_start))
    ldi r31,hi8(pm(.Lwall_tick_start))
    jmp __prologue_saves__+20
.Lwall_tick_start:
    ldi r22,lo8(120236)
    ldi r23,hi8(120236)
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    ldi r18,3
    ldi r19,0
    ldi r24,1
    call SpiRamReadInto
    ldd r15,Y+3
    tst r15
    brne .Lwall_tick_search
    rjmp .Lwall_tick_no
.Lwall_tick_search:
    tst r15
    breq .Lwall_tick_drained
    dec r15
    std Y+3,r15
    mov r30,r15
    clr r31
    subi r30,lo8(-(wall_dx))
    sbci r31,hi8(-(wall_dx))
    lpm r24,Z
    ldd r16,Y+1
    add r16,r24
    andi r16,63
    mov r30,r15
    clr r31
    subi r30,lo8(-(wall_dy))
    sbci r31,hi8(-(wall_dy))
    lpm r22,Z
    ldd r17,Y+2
    add r17,r22
    mov r24,r16
    mov r22,r17
#if GAUNTLET_TAS_COMPAT
    call WallPresent
#else
    call WallPresent
#endif
    tst r24
    breq .Lwall_tick_search
    rcall .Lwall_tick_queue
    cpi r17,60
    brlo .Lwall_tick_neighbors
    rjmp .Lwall_tick_yes
.Lwall_tick_drained:
    rcall .Lwall_tick_queue
    rjmp .Lwall_tick_no
.Lwall_tick_neighbors:
    clr r14
    clr r15
.Lwall_tick_neighbor:
    mov r30,r15
    clr r31
    subi r30,lo8(-(wall_dx))
    sbci r31,hi8(-(wall_dx))
    lpm r24,Z
    add r24,r16
    mov r30,r15
    clr r31
    subi r30,lo8(-(wall_dy))
    sbci r31,hi8(-(wall_dy))
    lpm r22,Z
    add r22,r17
#if GAUNTLET_TAS_COMPAT
    call WallPresent
#else
    call WallPresent
#endif
    lsl r14
    tst r24
    breq .Lwall_tick_neighbor_next
    inc r14
.Lwall_tick_neighbor_next:
    inc r15
    ldi r18,8
    cp r15,r18
    brlo .Lwall_tick_neighbor
    mov r30,r14
    lsr r30
    lsr r30
    lsr r30
    clr r31
    subi r30,lo8(-(wall_shape_rows))
    sbci r31,hi8(-(wall_shape_rows))
    lpm r18,Z
    mov r30,r14
    andi r30,7
    add r30,r18
    clr r31
    subi r30,lo8(-(wall_shape))
    sbci r31,hi8(-(wall_shape))
    lpm r14,Z
    ldi r18,64
    mul r17,r18
    movw r12,r0
    clr r1
    add r12,r16
    adc r13,r1
    movw r22,r12
    subi r22,lo8(-11840)
    sbci r23,hi8(-11840)
    ldi r24,0
    call SpiRamReadU8
    tst r24
    breq .Lwall_tick_art
    cpi r24,129
    brsh .Lwall_tick_art
    mov r22,r24
    clr r23
    subi r22,lo8(-(15808-1))
    sbci r23,hi8(-(15808-1))
    ldi r24,0
    call SpiRamReadU8
    cpi r24,5
    brne .Lwall_tick_art
    ldi r18,47
    add r14,r18
.Lwall_tick_art:
    ldi r18,4
    mul r14,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-107804)
    sbci r23,hi8(-107804)
    movw r20,r28
    subi r20,-4
    sbci r21,-1
    ldi r18,4
    ldi r19,0
    ldi r24,1
    call SpiRamReadInto
    ldi r18,8
    mov r14,r18
    ldi r18,2
    mov r15,r18
.Lwall_tick_row:
    movw r22,r12
    subi r22,lo8(-84544)
    sbci r23,hi8(-84544)
    movw r20,r28
    add r20,r14
    adc r21,r1
    ldi r18,2
    ldi r19,0
    ldi r24,1
    call SpiRamReadInto
    subi r22,lo8(84544-80704)
    sbci r23,hi8(84544-80704)
    subi r20,4
    sbci r21,0
    ldi r18,2
    ldi r19,0
    ldi r24,1
    call SpiRamWriteFrom
    inc r14
    inc r14
    ldi r18,64
    add r12,r18
    adc r13,r1
    dec r15
    brne .Lwall_tick_row
    mov r24,r16
    mov r22,r17
    movw r20,r28
    subi r20,-4
    sbci r21,-1
    movw r18,r28
    subi r18,-8
    sbci r19,-1
    ldi r16,15
#if GAUNTLET_TAS_COMPAT
    call Stamp
#else
    call Stamp
#endif
.Lwall_tick_yes:
    ldi r24,1
    rjmp .Lwall_tick_done
.Lwall_tick_no:
    clr r24
.Lwall_tick_done:
    adiw r28,11
    ldi r30,8
    jmp __epilogue_restores__+20
.Lwall_tick_queue:
    ldi r22,lo8(120236)
    ldi r23,hi8(120236)
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    ldi r18,3
    ldi r19,0
    ldi r24,1
    jmp SpiRamWriteFrom
.size LevelWallTick,.-LevelWallTick

.section .text.WallPresent,"ax",@progbits
.global WallPresent
.type WallPresent,@function
/* NES $adac/$adc9: bitmap wraps to even coordinates in 0..62. Room flag
 * bit 7 skips permanent terrain, but still checks removable kinds 4/5/7..9.
 * The kernel byte reader preserves every register except return r24:r25.
 * Keep x/y in r18/r19 across reads; no saves, local frame or new SPI reads. */
WallPresent:
    andi r24,62
    mov r18,r24
    andi r22,62
    mov r19,r22
    ldi r22,lo8(97088+0xc6)
    ldi r23,hi8(97088+0xc6)
    ldi r24,1
    call SpiRamReadU8
    sbrc r24,7
    rjmp .Lwall_object
    mov r22,r19
    lsl r22
    mov r20,r18
    swap r20
    andi r20,3
    add r22,r20
    clr r23
    subi r22,lo8(-(97088+0x300))
    sbci r23,hi8(-(97088+0x300))
    ldi r24,1
    call SpiRamReadU8
    mov r20,r18
    lsr r20
    andi r20,7
    rjmp .Lwall_bit_test
.Lwall_bit_shift:
    lsr r24
.Lwall_bit_test:
    dec r20
    brpl .Lwall_bit_shift
    sbrc r24,0
    rjmp .Lwall_yes
.Lwall_object:
    ldi r20,64
    mul r19,r20
    movw r22,r0
    clr r1
    add r22,r18
    adc r23,r1
    subi r22,lo8(-11840)
    sbci r23,hi8(-11840)
    ldi r24,0
    call SpiRamReadU8
    tst r24
    breq .Lwall_done
    cpi r24,129
    brsh .Lwall_done
    mov r22,r24
    clr r23
    subi r22,lo8(-(15808-1))
    sbci r23,hi8(-(15808-1))
    ldi r24,0
    call SpiRamReadU8
    subi r24,4
    cpi r24,2
    brlo .Lwall_yes
    subi r24,3
    cpi r24,3
    brlo .Lwall_yes
    clr r24
.Lwall_done:
    ret
.Lwall_yes:
    ldi r24,1
    ret
.size WallPresent,.-WallPresent

.section .text.PlayerGuide,"ax",@progbits
.global PlayerGuide
.type PlayerGuide,@function
/* NES $8bbb: try side -1 then +1, unit clearance before diagonal speed.
 * PlayerClear(...,0) only tests PlayerObstruction; call that directly.
 * r12/r13 signed guide axes, r14 unsigned speed, r15 side, r16/r17 inputs.
 * Six saved registers, no local frame. Original C is in tests/reference. */
PlayerGuide:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r16,r24
    mov r17,r22
    ldi r18,255
    mov r15,r18
.Lguide_side:
    mov r12,r16
    tst r12
    brne .Lguide_x
    mov r12,r15
.Lguide_x:
    mov r13,r17
    tst r13
    brne .Lguide_y
    mov r13,r15
.Lguide_y:
    ldi r18,1
    mov r14,r18
    rcall .Lguide_probe
    or r24,r25
    breq .Lguide_speed
    neg r15
    brpl .Lguide_side
    clr r24
    rjmp .Lguide_done
.Lguide_speed:
    lds r30,player_upgrades
    andi r30,4
    lds r18,player_class
    or r30,r18
    clr r31
    subi r30,lo8(-(hero_diagonal))
    sbci r31,hi8(-(hero_diagonal))
    lpm r14,Z
.Lguide_sweep:
    ldi r18,2
    cp r14,r18
    brlo .Lguide_move
    rcall .Lguide_probe
    or r24,r25
    breq .Lguide_move
    dec r14
    rjmp .Lguide_sweep
.Lguide_move:
    rcall .Lguide_coordinates
    sts player_px,r24
    sts player_px+1,r25
    sts player_py,r22
    sts player_py+1,r23
    lds r24,player_moves
    lds r25,player_moves+1
    add r24,r14
    adc r25,r1
    add r24,r14
    adc r25,r1
    sts player_moves,r24
    sts player_moves+1,r25
    sts player_attack,r1
    ldi r24,5
    cp r1,r13
    brge .Lguide_up
    ldi r24,7
.Lguide_up:
    cp r1,r12
    brge .Lguide_facing
    neg r24
    subi r24,-8
.Lguide_facing:
    sts player_direction,r24
    ldi r24,1
.Lguide_done:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.Lguide_probe:
    rcall .Lguide_coordinates
    jmp PlayerObstruction
.Lguide_coordinates:
    mov r19,r14
    mov r18,r12
    mulsu r18,r19
    lds r24,player_px
    lds r25,player_px+1
    add r24,r0
    adc r25,r1
    mov r18,r13
    mulsu r18,r19
    lds r22,player_py
    lds r23,player_py+1
    add r22,r0
    adc r23,r1
    clr r1
    ret
.size PlayerGuide,.-PlayerGuide

.section .text.DescriptorWindow,"ax",@progbits
.global DescriptorWindow
.type DescriptorWindow,@function
.macro window_pointer index,low,high
    mov r30,\index
    clr r31
    lsl r30
    subi r30,lo8(-(s240_map_rows))
    sbci r31,hi8(-(s240_map_rows))
    lpm \low,Z+
    lpm \high,Z
.endm
/* Changed camera origin tx r24 (0..63), ty r22. Keep the original 25-row
 * traversal, overlap copy order, clamped speculative rows and seam reads.
 * r8 tx, r9 ty, r10 dx, r11 dy, r12 reuse, r13 iteration, r14:r15 SPI row
 * base, r16 count/edge, r17 row index, Y destination. No local frame. */
DescriptorWindow:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lwindow_start))
    ldi r31,hi8(pm(.Lwindow_start))
    jmp __prologue_saves__+12
.Lwindow_start:
    mov r8,r24
    mov r9,r22
    lds r18,cached_x
    sub r24,r18
    subi r24,-32
    andi r24,63
    subi r24,32
    mov r10,r24
    clr r12
    cpi r18,255
    breq .Lwindow_no_reuse
    subi r24,-1
    cpi r24,3
    brsh .Lwindow_no_reuse
    lds r18,cached_y
    mov r24,r9
    clr r25
    sub r24,r18
    sbc r25,r1
    mov r11,r24
    adiw r24,1
    tst r25
    brne .Lwindow_no_reuse
    cpi r24,3
    brsh .Lwindow_no_reuse
    inc r12
.Lwindow_no_reuse:
    clr r13
.Lwindow_row:
    mov r17,r13
    tst r12
    breq .Lwindow_row_index
    sbrs r11,7
    rjmp .Lwindow_row_index
    ldi r17,24
    sub r17,r13
.Lwindow_row_index:
    window_pointer r17,r28,r29
    mov r24,r9
    add r24,r17
    cpi r24,60
    brlo .Lwindow_world_y
    ldi r24,59
.Lwindow_world_y:
    ldi r18,64
    mul r24,r18
    movw r14,r0
    clr r1
    ldi r18,lo8(7968)
    ldi r19,hi8(7968)
    add r14,r18
    adc r15,r19
    tst r12
    breq .Lwindow_refill
    mov r24,r17
    add r24,r11
    cpi r24,25
    brsh .Lwindow_refill
    window_pointer r24,r22,r23
    tst r10
    breq .Lwindow_move_args
    sbrc r10,7
    rjmp .Lwindow_move_args
    subi r22,-1
    sbci r23,-1
.Lwindow_move_args:
    movw r24,r28
    sbrs r10,7
    rjmp .Lwindow_move_count
    adiw r24,1
.Lwindow_move_count:
    ldi r20,31
    tst r10
    breq .Lwindow_move
    dec r20
.Lwindow_move:
#if GAUNTLET_TAS_COMPAT
    call MoveDescriptors
#else
    call MoveDescriptors
#endif
    tst r10
    breq .Lwindow_next
    ldi r16,0
    sbrs r10,7
    ldi r16,30
    mov r18,r8
    add r18,r16
#if GAUNTLET_WRAP_PROBE || GAUNTLET_WRAP_RENDERER
    andi r18,63
#else
    cpi r18,64
    brlo .Lwindow_edge_x
    ldi r18,63
.Lwindow_edge_x:
#endif
    movw r24,r14
    add r24,r18
    adc r25,r1
    movw r22,r28
    add r22,r16
    adc r23,r1
    ldi r20,1
#if GAUNTLET_TAS_COMPAT
    call ReadDescriptors
#else
    call ReadDescriptors
#endif
    rjmp .Lwindow_next
.Lwindow_refill:
    ldi r16,64
    sub r16,r8
    cpi r16,32
    brlo .Lwindow_count
    ldi r16,31
.Lwindow_count:
    movw r24,r14
    add r24,r8
    adc r25,r1
    movw r22,r28
    mov r20,r16
#if GAUNTLET_TAS_COMPAT
    call ReadDescriptors
#else
    call ReadDescriptors
#endif
    cpi r16,31
    breq .Lwindow_next
#if GAUNTLET_WRAP_PROBE || GAUNTLET_WRAP_RENDERER
    movw r24,r14
    movw r22,r28
    add r22,r16
    adc r23,r1
    ldi r20,31
    sub r20,r16
#if GAUNTLET_TAS_COMPAT
    call ReadDescriptors
#else
    call ReadDescriptors
#endif
#else
    movw r30,r28
    add r30,r16
    adc r31,r1
    ld r18,-Z
    std Y+30,r18
#endif
.Lwindow_next:
    inc r13
    ldi r18,25
    cp r13,r18
    breq .Lwindow_complete
    rjmp .Lwindow_row
.Lwindow_complete:
    sts cached_x,r8
    sts cached_y,r9
#if GAUNTLET_DIAGNOSTICS
    lds r24,gauntlet_vram_updates
    lds r25,gauntlet_vram_updates+1
    adiw r24,1
    sts gauntlet_vram_updates+1,r25
    sts gauntlet_vram_updates,r24
#endif
    lds r24,s240_busy
    tst r24
    breq .Lwindow_done
    ldi r24,2
    sts s240_busy,r24
.Lwindow_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,12
    jmp __epilogue_restores__+12
.purgem window_pointer
.size DescriptorWindow,.-DescriptorWindow

.section .text.PlayerAxis,"ax",@progbits
.global PlayerAxis
.type PlayerAxis,@function
/* x r24, y r22, speed r20, guide r18, prior_work r16.
 * Keep full signed-byte multiplication and 16-bit coordinate wrapping.
 * Endpoint snapshots become signed axis deltas after a blocked endpoint. */
PlayerAxis:
    /* Same contiguous register-save ABI used by -mcall-prologues. r15 is
     * included to share the entry/exit rather than emit private saves. */
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Laxis_start))
    ldi r31,hi8(pm(.Laxis_start))
    jmp __prologue_saves__+16
.Laxis_start:
    mov r10,r24
    mov r11,r22
    mov r12,r20
    mov r13,r18
    mov r14,r16
    mov r18,r24
    mov r19,r20
    mulsu r18,r19
    movw r16,r0
    clr r1
    lds r24,player_px
    lds r25,player_px+1
    add r16,r24
    adc r17,r25
    mov r18,r11
    mulsu r18,r19
    movw r28,r0
    clr r1
    lds r22,player_py
    lds r23,player_py+1
    add r28,r22
    adc r29,r23
    movw r24,r16
    movw r22,r28
    call PlayerObstruction
    or r24,r25
    brne .Laxis_blocked
    sts player_px+1,r17
    sts player_px,r16
    sts player_py+1,r29
    sts player_py,r28
    lds r24,player_moves
    lds r25,player_moves+1
    add r24,r12
    adc r25,r1
    rjmp .Laxis_moved
.Laxis_blocked:
    mov r16,r10
    clr r17
    sbrc r10,7
    com r17
    mov r28,r11
    clr r29
    sbrc r11,7
    com r29
    rcall .Laxis_adjacent
    call PlayerObstruction
    sbrs r25,0
    rjmp .Laxis_object
    call BumpMonster
    rjmp .Laxis_done
.Laxis_object:
    sbrs r25,1
    rjmp .Laxis_guide
    call BumpObject
    rjmp .Laxis_done
.Laxis_guide:
    or r24,r25
    breq .Laxis_partial
    lds r24,interaction_work
    cp r24,r14
    brne .Laxis_partial
    tst r13
    breq .Laxis_partial
    mov r24,r10
    mov r22,r11
#if GAUNTLET_TAS_COMPAT
    call PlayerGuide
#else
    call PlayerGuide
#endif
    tst r24
    brne .Laxis_done
.Laxis_partial:
    mov r13,r12
.Laxis_step:
    tst r13
    breq .Laxis_done
    lds r24,player_transition
    tst r24
    brne .Laxis_done
    lds r24,interaction_work
    cp r24,r14
    brne .Laxis_done
    rcall .Laxis_adjacent
    call PlayerObstruction
    or r24,r25
    brne .Laxis_step_next
    /* Read coordinates again after obstruction, as PlayerStep did. */
    rcall .Laxis_adjacent
    sts player_px+1,r25
    sts player_px,r24
    sts player_py+1,r23
    sts player_py,r22
    lds r24,player_moves
    lds r25,player_moves+1
    adiw r24,1
    sts player_moves+1,r25
    sts player_moves,r24
    sts player_attack,r1
.Laxis_step_next:
    dec r13
    rjmp .Laxis_step
.Laxis_moved:
    sts player_moves+1,r25
    sts player_moves,r24
    sts player_attack,r1
.Laxis_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,10
    jmp __epilogue_restores__+16
.Laxis_adjacent:
    lds r24,player_px
    lds r25,player_px+1
    add r24,r16
    adc r25,r17
    lds r22,player_py
    lds r23,player_py+1
    add r22,r28
    adc r23,r29
    ret
.size PlayerAxis,.-PlayerAxis

.section .text.GameEffectDecode,"ax",@progbits
.global GameEffectDecode
.type GameEffectDecode,@function
/* EffectByte clobbers r22:r25 and Z only (its SPI tail reader clobbers
 * r24:r25). X holds the stream cursor, r18/r19 channel/data masks,
 * r20 the byte count, r21 the channel countdown, Y the state destination.
 * Channels 0..2 share state[0..3]; channel 3 writes state[4..7]. */
GameEffectDecode:
    push r28
    push r29
    lds r26,effect
    lds r27,effect+1
    movw r24,r26
#if GAUNTLET_TAS_COMPAT
    call EffectByte
#else
    call EffectByte
#endif
    adiw r26,1
    sts effect_wait,r24
    movw r24,r26
#if GAUNTLET_TAS_COMPAT
    call EffectByte
#else
    call EffectByte
#endif
    adiw r26,1
    mov r19,r24
    lds r18,effect_mask
    ldi r21,4
.Leffect_channel:
    sbrs r19,0
    rjmp .Leffect_next_channel
    sbrs r18,0
    rjmp .Leffect_skip_bytes
    ldi r28,lo8(effect_state)
    ldi r29,hi8(effect_state)
    ldi r24,4
    sub r24,r21
    lsl r24
    lsl r24
    add r28,r24
    adc r29,r1
.Leffect_copy_start:
    ldi r20,4
.Leffect_copy:
    movw r24,r26
#if GAUNTLET_TAS_COMPAT
    call EffectByte
#else
    call EffectByte
#endif
    st Y+,r24
    adiw r26,1
    dec r20
    brne .Leffect_copy
    rjmp .Leffect_next_channel
.Leffect_skip_bytes:
    adiw r26,4
.Leffect_next_channel:
    lsr r19
    lsr r18
    dec r21
    brne .Leffect_channel
    sts effect,r26
    sts effect+1,r27
    pop r29
    pop r28
    ret
.size GameEffectDecode,.-GameEffectDecode

.section .text.FloorVisibleMask,"ax",@progbits
.global FloorVisibleMask
.type FloorVisibleMask,@function
/* cell r25:r24 = (y+row)*64+x, range 0..16639 for byte coordinates.
 * Bit c is set iff both backing and visible tile/palette byte c match.
 * The kernel word reader preserves all registers except r24:r25, including
 * its address in r23:r22. Keep the original four-read order, without arrays. */
FloorVisibleMask:
    movw r22,r24
    subi r22,lo8(-(80704-65536))
    sbci r23,hi8(-(80704-65536))
    ldi r24,1
    call SpiRamReadU16
    movw r18,r24
    subi r22,lo8((80704-65536)-4128)
    sbci r23,hi8((80704-65536)-4128)
    ldi r24,0
    call SpiRamReadU16
    ldi r20,3
    cp r18,r24
    breq .Lfloor_tile_low
    andi r20,254
.Lfloor_tile_low:
    cp r19,r25
    breq .Lfloor_tile_high
    andi r20,253
.Lfloor_tile_high:
    subi r22,lo8(-((84544-65536)-4128))
    sbci r23,hi8(-((84544-65536)-4128))
    ldi r24,1
    call SpiRamReadU16
    movw r18,r24
    subi r22,lo8((84544-65536)-7968)
    sbci r23,hi8((84544-65536)-7968)
    ldi r24,0
    call SpiRamReadU16
    cp r18,r24
    breq .Lfloor_palette_low
    andi r20,254
.Lfloor_palette_low:
    cp r19,r25
    breq .Lfloor_palette_high
    andi r20,253
.Lfloor_palette_high:
    mov r24,r20
    ret
.size FloorVisibleMask,.-FloorVisibleMask

.section .text.MonsterArt,"ax",@progbits
.global MonsterArt
.type MonsterArt,@function
/* kind r24, direction r22, destination r21:r20. All art ranges stay in
 * their respective 64K SPI bank even for the full byte input domain. */
MonsterArt:
    cpi r24,26
    breq .Lmonster_art_portal
    mov r18,r24
    ldi r19,5
    mul r22,r19
    movw r22,r0
    clr r1
    ldi r24,1
    ldi r30,lo8(107424-65536)
    ldi r31,hi8(107424-65536)
    cpi r18,3
    breq .Lmonster_art_object
    cpi r18,21
    breq .Lmonster_art_object
    ldi r30,lo8(97408-65536)
    ldi r31,hi8(97408-65536)
    cpi r18,72
    breq .Lmonster_art_read
    ldi r30,lo8(108180-65536)
    ldi r31,hi8(108180-65536)
    cpi r18,25
    breq .Lmonster_art_read
    ldi r30,lo8(107384-65536)
    ldi r31,hi8(107384-65536)
    cpi r18,22
    breq .Lmonster_art_read
    clr r24
    cpi r18,24
    brne .Lmonster_art_sorcerer_alias
    ldi r18,21
.Lmonster_art_sorcerer_alias:
    cpi r18,23
    brne .Lmonster_art_family
    ldi r18,19
.Lmonster_art_family:
    ldi r19,40
    mul r18,r19
    add r22,r0
    adc r23,r1
    clr r1
    ldi r30,lo8(16192-18*40)
    ldi r31,hi8(16192-18*40)
    rjmp .Lmonster_art_read
.Lmonster_art_object:
    mul r18,r19
    movw r22,r0
    clr r1
.Lmonster_art_read:
    add r22,r30
    adc r23,r31
    ldi r18,5
#if GAUNTLET_TAS_COMPAT
    jmp SpiReadSmall
#else
    jmp SpiReadSmall
#endif
.Lmonster_art_portal:
    push r16
    push r28
    push r29
    mov r16,r22
    movw r28,r20
    ldi r24,lo8(11821)
    ldi r25,hi8(11821)
    movw r22,r28
    ldi r20,2
#if GAUNTLET_TAS_COMPAT
    call SpiReadSmall0
#else
    call SpiReadSmall0
#endif
    ldd r18,Y+1
    std Y+4,r18
    ld r24,Y
    clr r18
    tst r24
    breq .Lmonster_art_portal_fill
    lsl r16
    lsl r16
    add r24,r16
    inc r18
.Lmonster_art_portal_fill:
    st Y,r24
    add r24,r18
    std Y+1,r24
    add r24,r18
    std Y+2,r24
    add r24,r18
    std Y+3,r24
    pop r29
    pop r28
    pop r16
    ret
.size MonsterArt,.-MonsterArt

.section .text.HudInventoryText,"ax",@progbits
.global HudInventoryText
.type HudInventoryText,@function
/* Snapshot health r25:r24, treasure r23:r22. The private decimal loop takes
 * Z=end, r23:r22=value, r20=count, r18=bias; Z retreats by the digit count.
 * The default multiply divider owns r0/r19, so keep treasure on the stack
 * until its formatting call. TAS retains the old register-only holding. */
HudInventoryText:
#if !GAUNTLET_TAS_COMPAT
    lds r18,player_count
    cpi r18,1
    breq .Lhud_1p
    rjmp .Lhud_multi
.Lhud_1p:
    lds r18,hero_colors+5
    sts hud_fg_colors,r18
    push r22
    push r23
#else
    mov r0,r22
    mov r19,r23
#endif
    ldi r30,lo8(HUD_TEXT_BASE)
    ldi r31,hi8(HUD_TEXT_BASE)
    ldi r18,13
    st Z,r18
    ldi r18,12
    std Z+5,r18
    std Z+9,r18
    std Z+13,r18
#if !GAUNTLET_TAS_COMPAT
    /* Only units are displayed for consumables; never generate padding
     * glyphs that would later be discarded (or exceed the 14-tile HUD). */
    std Z+7,r18
    std Z+11,r18
#endif
    ldi r18,10
    std Z+6,r18
    ldi r18,14
    std Z+10,r18
    ldi r18,11
    std Z+14,r18
    movw r22,r24
    adiw r30,5
    clr r18
    ldi r20,4
#if GAUNTLET_TAS_COMPAT
    call .Ldecimal_digit
#else
    rcall .Ldecimal_digit
#endif
    adiw r30,8
    lds r22,player_keys
    clr r23
#if !GAUNTLET_TAS_COMPAT
    ldi r20,1
#else
    ldi r20,2
#endif
#if GAUNTLET_TAS_COMPAT
    call .Ldecimal_digit
#else
    rcall .Ldecimal_digit
#endif
#if !GAUNTLET_TAS_COMPAT
    adiw r30,5
#else
    adiw r30,6
#endif
    lds r22,player_bombs
    clr r23
#if !GAUNTLET_TAS_COMPAT
    ldi r20,1
#else
    ldi r20,2
#endif
#if GAUNTLET_TAS_COMPAT
    call .Ldecimal_digit
#else
    rcall .Ldecimal_digit
#endif
#if !GAUNTLET_TAS_COMPAT
    adiw r30,6
    pop r23
    pop r22
#else
    adiw r30,7
    mov r23,r19
    mov r22,r0
#endif
    ldi r20,3
#if GAUNTLET_TAS_COMPAT
    call .Ldecimal_digit
#else
    rcall .Ldecimal_digit
#endif
.Lhud_text_done:
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_FULL_COLOR && !GAUNTLET_COLOR_WORDS
    ldi r30,lo8(s240_hud_map+18)
    ldi r31,hi8(s240_hud_map+18)
    ldi r18,12
    ldi r19,13
1:  st Z+,r18
    dec r19
    brne 1b
#endif
    ret
#if !GAUNTLET_TAS_COMPAT
/* 2P..4P color-coded 30-tile ROM HUD:
 *   cols  0.. 5: Seat 0 "W#### " (hud_fg_colors[0])
 *   cols  6..11: Seat 1 "V#### " (bit-7 step -> hud_fg_colors[1])
 *   cols 12..17: Seat 2 "Z#### " (bit-7 step -> hud_fg_colors[2])
 *   cols 18..23: Seat 3 "E#### " (bit-7 step -> hud_fg_colors[3])
 *   cols 24..29: Viewer " K# B#" (bit-7 step -> hud_fg_colors[4] white) */
.Lhud_multi:
    push r16
    push r17
    push r28
    push r29
    ldi r28,lo8(s240_hud_map)
    ldi r29,hi8(s240_hud_map)
    lds r17,player_mask
    clr r16
.Lhud_4p_seat:
    lsr r17
    brcc .Lhud_4p_blank
    /* Locate seat r16's live health & class (view_player is swapped into primary). */
    lds r18,view_player
    cp r16,r18
    brne .Lhud_4p_other
    lds r22,player_health
    lds r23,player_health+1
    lds r24,player_class
    rjmp .Lhud_4p_fmt
.Lhud_4p_other:
    mov r24,r16
    tst r24
    brne 1f
    mov r24,r18
1:  dec r24
    swap r24
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r24
    adc r31,r1
    ldd r22,Z+4
    ldd r23,Z+5
    ldd r24,Z+11
.Lhud_4p_fmt:
    ldi r30,lo8(.Lhud_class_colors)
    ldi r31,hi8(.Lhud_class_colors)
    add r30,r24
    adc r31,r1
    lpm r25,Z
    ldi r26,lo8(hud_fg_colors)
    ldi r27,hi8(hud_fg_colors)
    add r26,r16
    adc r27,r1
    st X,r25
    ldi r30,lo8(.Lhud_class_glyphs)
    ldi r31,hi8(.Lhud_class_glyphs)
    add r30,r24
    adc r31,r1
    lpm r25,Z
    tst r16
    breq 2f
    ori r25,128
2:  st Y,r25
    ldi r18,12
    std Y+5,r18
    movw r30,r28
    adiw r30,5
    clr r18
    ldi r20,4
    rcall .Ldecimal_digit
    rjmp .Lhud_4p_next
.Lhud_4p_blank:
    ldi r18,12
    mov r19,r18
    tst r16
    breq 1f
    ori r19,128
1:  st Y,r19
    std Y+1,r18
    std Y+2,r18
    std Y+3,r18
    std Y+4,r18
    std Y+5,r18
.Lhud_4p_next:
    adiw r28,6
    inc r16
    cpi r16,4
    brsh 1f
    rjmp .Lhud_4p_seat
1:
    /* Trailing 6 tiles (cols 24..29): " K# B#" in white (hud_fg_colors[4]). */
    lds r18,hero_colors+5
    sts hud_fg_colors+4,r18
    ldi r18,12+128
    st Y,r18
    ldi r18,10
    std Y+1,r18
    lds r24,player_keys
    cpi r24,10
    brlo 1f
    ldi r24,9
1:  std Y+2,r24
    ldi r18,12
    std Y+3,r18
    ldi r19,14
    std Y+4,r19
    lds r24,player_bombs
    cpi r24,10
    brlo 2f
    ldi r24,9
2:  std Y+5,r24
    std Y+6,r18
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lhud_class_glyphs:
    .byte 42,41,45,24
.Lhud_class_colors:
    .byte 0x0f,0xf8,0x3f,0x38
    .balign 2
#endif
.size HudInventoryText,.-HudInventoryText

.section .text.DrawShots,"ax",@progbits
.global DrawShots
.type DrawShots,@function
/* Remaining enemy drawing budget r24. Player shots always precede rotating,
 * parity-selected enemy shots. Temporary Shot occupies scratch 248..253;
 * budget/art-ready bytes 254/255 survive composition. Directions are 0..7. */
#if GAUNTLET_TAS_COMPAT
#define SHOT_FIRST r14
#define SHOT_DRAW r15
#else
#define SHOT_FIRST r2
#define SHOT_DRAW r3
#endif
DrawShots:
#if !GAUNTLET_TAS_COMPAT
    /* Keep one save frame across all shots. The private prepare/compose
     * leaves borrow r6..r17; rotation and iteration stay in r2/r3. */
    clr r26
    clr r27
    ldi r30,lo8(pm(.Lshots_saved))
    ldi r31,hi8(pm(.Lshots_saved))
    jmp __prologue_saves__
.Lshots_saved:
#else
    push r14
    push r15
    push r16
    push r28
    push r29
#endif
    sts s240_pair_lut+254,r24
    sts s240_pair_lut+255,r1
    lds r24,monster_tick
    lds r25,monster_tick+1
#if !GAUNTLET_TAS_COMPAT
#if GAUNTLET_TAS_COMPAT
    call DivideByTen
#else
    call DivideByTen
#endif
#else
    ldi r22,10
    clr r23
    call __udivmodhi4
#endif
    mov SHOT_FIRST,r24
    clr SHOT_DRAW
.Lshots_next:
    mov r16,SHOT_DRAW
    cpi r16,4
    brlo .Lshots_player
    add r16,SHOT_FIRST
    cpi r16,14
    brlo .Lshots_parity
    subi r16,10
.Lshots_parity:
    lds r18,monster_tick
    eor r18,r16
    sbrc r18,0
    rjmp .Lshots_advance
    lds r18,s240_pair_lut+254
    tst r18
#if GAUNTLET_TAS_COMPAT
    breq .Lshots_advance
#else
    brne 1f
    /* All four player slots are done; no later enemy can use a zero budget. */
    rjmp .Lshots_done
1:
#endif
    ldi r28,lo8(s240_pair_lut+248)
    ldi r29,hi8(s240_pair_lut+248)
    mov r24,r16
    subi r24,4
    movw r22,r28
#if GAUNTLET_TAS_COMPAT
    call FireballGet
#else
    call FireballGet
#endif
    rjmp .Lshots_life
.Lshots_player:
    ldi r18,6
    mul r16,r18
    movw r28,r0
    clr r1
    subi r28,lo8(-(shots))
    sbci r29,hi8(-(shots))
.Lshots_life:
    ldd r18,Y+5
    tst r18
    breq .Lshots_advance
    cpi r16,4
#if GAUNTLET_TAS_COMPAT
    brlo .Lshots_arrow
#else
    brlo .Lshots_prepare
#endif
    lds r18,s240_pair_lut+254
    dec r18
    sts s240_pair_lut+254,r18
#if !GAUNTLET_TAS_COMPAT
.Lshots_prepare:
    /* Preserve budget/parity selection even when no cell is visible. */
    ld r24,Y
    ldd r25,Y+1
    ldd r22,Y+2
    ldd r23,Y+3
    subi r24,2
    sbci r25,0
    subi r22,2
    sbci r23,0
    call ProjectilePrepare
    brtc .Lshots_advance
    cpi r16,4
    brlo .Lshots_arrow
#endif
    lds r18,s240_pair_lut+255
    tst r18
    brne .Lshots_compose
    call FireballArt
    ldi r18,1
    sts s240_pair_lut+255,r18
    rjmp .Lshots_compose
.Lshots_arrow:
    /* DrawPlayerView swapped view_player into primary globals.
     * Map shot slot r16 (0..3) to its live class location:
     *   r16 == view_player -> player_class
     *   r16 == 0           -> other[(view_player - 1) * 16 + 11]
     *   else               -> other[(r16 - 1) * 16 + 11] */
    lds r19,view_player
    lds r18,player_class
    cp r16,r19
    breq .Lshots_arrow_class
    mov r18,r16
    tst r18
    brne 1f
    mov r18,r19
1:  dec r18
    swap r18
    ldi r30,lo8(other+11)
    ldi r31,hi8(other+11)
    add r30,r18
    adc r31,r1
    ld r18,Z
.Lshots_arrow_class:
    ldd r24,Y+4
    ldi r19,32
    mul r24,r19
    movw r24,r0
    clr r1
    add r25,r18
.Lshots_arrow_address:
    subi r24,lo8(-(129536-65536))
    sbci r25,hi8(-(129536-65536))
    ldi r22,lo8(s240_pair_lut)
    ldi r23,hi8(s240_pair_lut)
    ldi r20,32
#if GAUNTLET_TAS_COMPAT
    call SpiReadSmall1
#else
    call SpiReadSmall1
#endif
.Lshots_compose:
#if GAUNTLET_TAS_COMPAT
    ld r24,Y
    ldd r25,Y+1
    ldd r22,Y+2
    ldd r23,Y+3
    subi r24,2
    sbci r25,0
    subi r22,2
    sbci r23,0
    call ComposeProjectile
#else
    call ProjectileCompose
#endif
.Lshots_advance:
    inc SHOT_DRAW
    ldi r18,14
    cp SHOT_DRAW,r18
    brsh .Lshots_done
    rjmp .Lshots_next
.Lshots_done:
#if !GAUNTLET_TAS_COMPAT
    in r28,0x3d
    in r29,0x3e
    ldi r30,18
    jmp __epilogue_restores__
#else
    pop r29
    pop r28
    pop r16
    pop r15
    pop r14
    ret
#endif
.size DrawShots,.-DrawShots
#undef SHOT_FIRST
#undef SHOT_DRAW

.section .text.ComposeProjectile,"ax",@progbits
.global ComposeProjectile
.type ComposeProjectile,@function
/* Signed pixel origin r25:r24,r23:r22. Art and slots occupy the existing
 * pair-LUT scratch. Keep the original lazy, row-major allocation and limit. */
ComposeProjectile:
#if !GAUNTLET_TAS_COMPAT
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lprojectile_saved))
    ldi r31,hi8(pm(.Lprojectile_saved))
    jmp __prologue_saves__+8
.Lprojectile_saved:
#else
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
#endif
#if !GAUNTLET_TAS_COMPAT
    call ProjectilePrepare
    call ProjectileCompose
    in r28,0x3d
    in r29,0x3e
    ldi r30,14
    jmp __epilogue_restores__+8
.size ComposeProjectile,.-ComposeProjectile

/* Private leaves: DrawShots owns the r2..r17/Y save frame. Prepare retains
 * the caller's shot pointer in Y and index in r16. T reports any visible
 * cell; art loading may then borrow scratch0..143 before Compose runs. */
.section .text.ProjectilePrepare,"ax",@progbits
.global ProjectilePrepare
.type ProjectilePrepare,@function
ProjectilePrepare:
#endif
    mov r18,r24
    andi r18,7
    mov r6,r18
    mov r18,r22
    andi r18,7
    mov r7,r18
    andi r25,1
    ldi r18,3
.Lprojectile_origins:
    lsr r25
    ror r24
    asr r23
    ror r22
    dec r18
    brne .Lprojectile_origins
    mov r8,r24
    mov r9,r22
    ldi r20,lo8(s240_pair_lut+144)
    ldi r21,hi8(s240_pair_lut+144)
    movw r10,r20
#if GAUNTLET_TAS_COMPAT
    call ProjectileSlots
#else
    jmp ProjectileSlots
.size ProjectilePrepare,.-ProjectilePrepare

.section .text.ProjectileCompose,"ax",@progbits
.global ProjectileCompose
.type ProjectileCompose,@function
ProjectileCompose:
#endif
    ldi r28,lo8(s240_pair_lut)
    ldi r29,hi8(s240_pair_lut)
    ldi r18,8
    mov r12,r18
.Lprojectile_row:
#if !GAUNTLET_TAS_COMPAT
    ld r18,Y
    ldd r19,Y+1
    or r18,r19
    ldd r19,Y+2
    or r18,r19
    ldd r19,Y+3
    or r18,r19
    brne .Lprojectile_nonempty
    adiw r28,4
    rjmp .Lprojectile_next_row
.Lprojectile_nonempty:
#endif
    movw r30,r10
    ld r18,Z
    ldd r19,Z+1
    cpi r18,254
    breq .Lprojectile_allocate
    cpi r19,254
    brne .Lprojectile_compose
.Lprojectile_allocate:
    movw r24,r28
    mov r22,r6
    call ProjectileRowMask
    mov r13,r24
    clr r15
.Lprojectile_column:
    sbrs r13,0
    rjmp .Lprojectile_next_column
    movw r30,r10
    add r30,r15
    adc r31,r1
    ld r18,Z
    cpi r18,254
    brne .Lprojectile_next_column
    lds r18,sprite_count
#if GAUNTLET_TAS_COMPAT
    cpi r18,26
#else
    cpi r18,40
#endif
    brlo .Lprojectile_background
    ldi r18,255
    st Z,r18
    rjmp .Lprojectile_next_column
.Lprojectile_background:
    mov r17,r8
    add r17,r15
    andi r17,63
    lds r18,cached_y
    mov r19,r9
    sub r19,r18
    lsl r19
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r19
    adc r31,r1
    lpm r26,Z+
    lpm r27,Z
    lds r18,cached_x
    mov r19,r17
    sub r19,r18
    andi r19,63
    add r26,r19
    adc r27,r1
    ld r20,X
    subi r20,hi8(s240_lut)
    mov r24,r17
    mov r22,r9
#if GAUNTLET_TAS_COMPAT
    call SpriteBackground
#else
    call SpriteBackground
#endif
    movw r30,r10
    add r30,r15
    adc r31,r1
    st Z,r24
    sts s240_pair_lut+155,r1
.Lprojectile_next_column:
    lsr r13
    inc r15
    ldi r18,2
    cp r15,r18
    brlo .Lprojectile_column
.Lprojectile_compose:
#if !GAUNTLET_TAS_COMPAT
    call ComposeProjRow
.Lprojectile_next_row:
#else
    movw r24,r28
    movw r22,r10
    ldi r20,lo8(s240_cache)
    ldi r21,hi8(s240_cache)
    add r21,r7
    mov r18,r6
    clr r16
    ldi r19,4
    mov r14,r19
    call ComposeHeroRow
    adiw r28,4
#endif
    dec r12
    breq .Lprojectile_done
    inc r7
    ldi r18,8
    cp r7,r18
    brlo .Lprojectile_repeat
    clr r7
    inc r9
    ldi r18,3
    add r10,r18
    adc r11,r1
.Lprojectile_repeat:
    rjmp .Lprojectile_row
.Lprojectile_done:
#if GAUNTLET_TAS_COMPAT
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    ret
.size ComposeProjectile,.-ComposeProjectile
#else
    ret
.size ProjectileCompose,.-ProjectileCompose
#endif

.section .text.HeroSlots,"ax",@progbits
.global HeroSlots,HeroSlotsMasked
.type HeroSlots,@function
/* px r25:r24, py r23:r22, height r20 (8 or 16), slots r19:r18.
 * Visible player/timer coordinates have byte-sized tile bounds. Keep the
 * destination cursor and row base across SpriteBackground's ordinary ABI.
 * Allocation remains immediate, in the original row-major order. */
#if !GAUNTLET_TAS_COMPAT
HeroSlotsMasked:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lhero_slots_masked))
    ldi r31,hi8(pm(.Lhero_slots_masked))
    jmp __prologue_saves__+12
#endif
HeroSlots:
#if !GAUNTLET_TAS_COMPAT
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lhero_slots_saved))
    ldi r31,hi8(pm(.Lhero_slots_saved))
    jmp __prologue_saves__+12
.Lhero_slots_saved:
    ldi r16,255
    ldi r17,255
.Lhero_slots_masked:
    movw r8,r16
#else
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
#endif
    movw r28,r18
    movw r26,r18
    ldi r18,9
    cpi r20,24
    brne 1f
    ldi r18,12
1:  ldi r19,255
.Lhero_slots_clear:
    st X+,r19
    dec r18
    brne .Lhero_slots_clear
    /* Aligned actors cover two columns, leaving one slot to skip per row. */
    clr r15
    mov r18,r24
    andi r18,7
    brne .Lhero_slots_width
    inc r15
.Lhero_slots_width:
    /* Shift both origins together. A 16-pixel span ends left+2 except
     * when aligned; height is 8/16, so bottom is top+height/8 minus one
     * only when vertically aligned. Avoid shifting two extra endpoints. */
    mov r19,r22
    andi r19,7
    ldi r18,3
.Lhero_slots_origins:
    lsr r25
    ror r24
    lsr r23
    ror r22
    dec r18
    brne .Lhero_slots_origins
    mov r10,r24
    mov r11,r24
    inc r11
    inc r11
    sub r11,r15
    mov r12,r22
    mov r13,r22
    lsr r20
    lsr r20
    lsr r20
    add r13,r20
    tst r19
    brne .Lhero_slots_row
    dec r13
.Lhero_slots_row:
#if !GAUNTLET_TAS_COMPAT
    mov r24,r8
    andi r24,7
    breq .Lhero_slots_do_skip
#endif
    lds r18,cached_y
    mov r24,r12
    sub r24,r18
    brcs .Lhero_slots_do_skip
    breq .Lhero_slots_do_skip
    cpi r24,25
    brlo .Lhero_slots_row_vis
.Lhero_slots_do_skip:
    rjmp .Lhero_slots_skip_row
.Lhero_slots_row_vis:
    lsl r24
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r24
    adc r31,r1
    lpm r16,Z+
    lpm r17,Z
#if !GAUNTLET_TAS_COMPAT
    /* When >=2 masked-on columns on this row are unallocated (<96 in map)
     * and don't wrap the 64-tile row edge, burst-read LEVEL_MAP in one SPI call. */
    sts s240_pair_lut+243,r1
    lds r24,sprite_count
    cpi r24,40
    brsh .Lhero_slots_col_start
    mov r24,r10
    andi r24,63
    cpi r24,62
    brsh .Lhero_slots_col_start
    mov r18,r8
    andi r18,7
    tst r15
    breq 1f
    andi r18,3
1:  cpi r18,3
    brlo .Lhero_slots_col_start
    cpi r18,4
    breq .Lhero_slots_col_start
    /* Check that >=2 masked-on visible columns are actually unallocated (<96). */
    lds r19,cached_x
    mov r20,r10
    sub r20,r19
    andi r20,63
    cpi r20,29
    brsh .Lhero_slots_do_burst
    movw r30,r16
    add r30,r20
    adc r31,r1
    clr r19
    sbrs r18,0
    rjmp 2f
    ld r20,Z
    cpi r20,96
    brsh 2f
    inc r19
2:  sbrs r18,1
    rjmp 3f
    ldd r20,Z+1
    cpi r20,96
    brsh 3f
    inc r19
3:  sbrs r18,2
    rjmp 4f
    ldd r20,Z+2
    cpi r20,96
    brsh 4f
    inc r19
4:  cpi r19,2
    brlo .Lhero_slots_col_start
.Lhero_slots_do_burst:
    ldi r18,64
    mul r12,r18
    or r0,r24
    movw r24,r0
    clr r1
    subi r24,lo8(-4128)
    sbci r25,hi8(-4128)
    ldi r22,lo8(s240_pair_lut+240)
    ldi r23,hi8(s240_pair_lut+240)
    ldi r20,3
    sub r20,r15
    call SpiReadSmall0
    ldi r24,1
    sts s240_pair_lut+243,r24
.Lhero_slots_col_start:
#endif
    mov r14,r10
.Lhero_slots_column:
#if !GAUNTLET_TAS_COMPAT
    sbrs r8,0
    rjmp .Lhero_slots_next_column
#endif
    lds r18,cached_x
    mov r24,r14
    sub r24,r18
    andi r24,63
    cpi r24,31
    brsh .Lhero_slots_next_column
    movw r30,r16
    add r30,r24
    adc r31,r1
    ld r20,Z
    mov r24,r20
    subi r24,96
    brcs .Lhero_slots_background
    lsr r24
    lsr r24
    rjmp .Lhero_slots_store
.Lhero_slots_background:
    lds r24,sprite_count
#if GAUNTLET_TAS_COMPAT
    cpi r24,26
#else
    cpi r24,40
#endif
    brsh .Lhero_slots_next_column
    subi r20,hi8(s240_lut)
    mov r24,r14
    mov r22,r12
#if !GAUNTLET_TAS_COMPAT
    lds r18,s240_pair_lut+243
    tst r18
    breq 1f
    mov r30,r14
    sub r30,r10
    subi r30,lo8(-(s240_pair_lut+240))
    ldi r31,hi8(s240_pair_lut+240)
    ld r18,Z
    call SpriteBackgroundRef
    rjmp .Lhero_slots_store
1:
#endif
    call SpriteBackground
.Lhero_slots_store:
    st Y,r24
.Lhero_slots_next_column:
#if !GAUNTLET_TAS_COMPAT
    lsr r9
    ror r8
#endif
    adiw r28,1
    inc r14
    cp r11,r14
    brsh .Lhero_slots_column
#if !GAUNTLET_TAS_COMPAT
    tst r15
    breq 1f
    lsr r9
    ror r8
1:
#endif
    add r28,r15
    adc r29,r1
    rjmp .Lhero_slots_next_row
.Lhero_slots_skip_row:
#if !GAUNTLET_TAS_COMPAT
    .rept 3
    lsr r9
    ror r8
    .endr
#endif
    adiw r28,3
.Lhero_slots_next_row:
    inc r12
    cp r13,r12
    brlo .Lhero_slots_done
    rjmp .Lhero_slots_row
.Lhero_slots_done:
#if !GAUNTLET_TAS_COMPAT
    in r28,0x3d
    in r29,0x3e
    ldi r30,12
    jmp __epilogue_restores__+12
#else
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    ret
#endif
.size HeroSlots,.-HeroSlots

.section .text.ProjectileSlots,"ax",@progbits
.global ProjectileSlots
.type ProjectileSlots,@function
/* left r24, signed top r23:r22, six-byte slots r21:r20. Resolve the
 * same two-by-two map footprint; keep the third slot of each row clipped.
 * 254 requests lazy background allocation, 255 clips. No saved registers.
 * Normal builds also return any-visible in SREG.T; IRQs preserve SREG. */
ProjectileSlots:
#if !GAUNTLET_TAS_COMPAT
    clt
#endif
    movw r26,r20
    mov r20,r24
    ldi r18,6
    ldi r24,255
.Lslots_clear:
    st X+,r24
    dec r18
    brne .Lslots_clear
    sbiw r26,6
    lds r19,cached_x
    lds r25,cached_y
    ldi r18,2
.Lslots_row:
    tst r23
    brne .Lslots_skip_row
    cpi r22,60
    brsh .Lslots_skip_row
    mov r24,r22
    sub r24,r25
    brcs .Lslots_skip_row
    breq .Lslots_skip_row
    cpi r24,25
    brsh .Lslots_skip_row
    lsl r24
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r24
    adc r31,r1
    lpm r0,Z+
    lpm r31,Z
    mov r30,r0
    clr r21
.Lslots_column:
    mov r24,r20
    add r24,r21
    sub r24,r19
    andi r24,63
    cpi r24,31
    brsh .Lslots_skip_column
    add r30,r24
    adc r31,r1
    ld r0,Z
    sub r30,r24
    sbc r31,r1
    mov r24,r0
    subi r24,96
    brcs .Lslots_background
    lsr r24
    lsr r24
    rjmp .Lslots_store
.Lslots_background:
    ldi r24,254
.Lslots_store:
#if !GAUNTLET_TAS_COMPAT
    set
#endif
    st X,r24
.Lslots_skip_column:
    adiw r26,1
    inc r21
    cpi r21,2
    brlo .Lslots_column
    adiw r26,1
    rjmp .Lslots_next_row
.Lslots_skip_row:
    adiw r26,3
.Lslots_next_row:
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    dec r18
    brne .Lslots_row
    ret
.size ProjectileSlots,.-ProjectileSlots

.section .text.Decimal,"ax",@progbits
.global Decimal
.global DecimalAscii
.type Decimal,@function
.type DecimalAscii,@function
/* end r25:r24, value r23:r22, count r20. Emit least-significant digits
 * backwards, preserving the HUD's truncation. Both divider paths return
 * quotient in r23:r22, remainder in r25:r24 and preserve r18,r20,Z. */
Decimal:
    clr r18
    rjmp .Ldecimal_start
DecimalAscii:
    ldi r18,48
.Ldecimal_start:
    movw r30,r24
.Ldecimal_digit:
    movw r24,r22
#if !GAUNTLET_TAS_COMPAT
#if GAUNTLET_TAS_COMPAT
    call DivideByTen
#else
    call DivideByTen
#endif
#else
    ldi r22,10
    clr r23
    call __udivmodhi4
#endif
    add r24,r18
    st -Z,r24
    dec r20
    brne .Ldecimal_digit
    ret
.size DecimalAscii,.-DecimalAscii
.size Decimal,.-Decimal

#if !GAUNTLET_TAS_COMPAT
.section .text.DivideByTen,"ax",@progbits
.global DivideByTen
.type DivideByTen,@function
/* Exact unsigned word / 10 using (n * 0xcccd) >> 19. Same result pairs
 * as libgcc: quotient r23:r22, remainder r25:r24. Preserve Decimal's
 * count r20, ASCII offset r18 and destination Z; r21/r26 are scratch.
 * Discard only product byte zero, retaining every middle-byte carry. */
DivideByTen:
    ldi r19,205
    mul r24,r19
    mov r21,r1
    dec r19
    mul r25,r19
    movw r22,r0
    clr r26
    mul r24,r19
    add r21,r0
    adc r22,r1
    adc r23,r26
    inc r19
    mul r25,r19
    add r21,r0
    adc r22,r1
    adc r23,r26
    .rept 3
    lsr r23
    ror r22
    .endr
    ldi r19,10
    mul r22,r19
    sub r24,r0
    clr r25
    clr r1
    ret
.size DivideByTen,.-DivideByTen
#endif

.section .text.GeneratorFamily,"ax",@progbits
.global GeneratorFamily
.type GeneratorFamily,@function
/* (u8)(((int)kind-28)/3), including C truncation toward zero for kind<28.
 * floor(n/3) = high(n*171)>>1 for all unsigned byte n. */
GeneratorFamily:
    subi r24,28
    brcc .Lgenerator_positive
    neg r24
    rcall .Lgenerator_positive
    neg r24
    ret
.Lgenerator_positive:
    ldi r18,171
    mul r24,r18
    mov r24,r1
    clr r1
    lsr r24
    ret
.size GeneratorFamily,.-GeneratorFamily

.section .text.Descriptor,"ax",@progbits
.global Descriptor
.type Descriptor,@function
/* x r24, y r22, palette r20. Preserve unsigned C clipping: subtracting
 * cached_y must not underflow, even when cached_y+25 exceeds 255. */
Descriptor:
    lds r18,cached_x
    cpi r18,255
    breq .Ldescriptor_done
    sub r24,r18
    andi r24,63
    cpi r24,31
    brsh .Ldescriptor_done
    lds r18,cached_y
    sub r22,r18
    brcs .Ldescriptor_done
    cpi r22,25
    brsh .Ldescriptor_done
    lsl r22
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r22
    adc r31,r1
    lpm r26,Z+
    lpm r27,Z
    add r26,r24
    adc r27,r1
    andi r20,3
    ldi r18,hi8(s240_lut)
    add r20,r18
    st X,r20
.Ldescriptor_done:
    ret
.size Descriptor,.-Descriptor

.section .text.HeroTables,"ax",@progbits
.global HeroTables
.type HeroTables,@function
/* tables r25:r24, map r23:r22. PairEncodeR22's private ABI clobbers
 * only r0,r1,r19,r22,r30; keep the loop in its preserved call-clobbered regs. */
HeroTables:
    movw r26,r24
    movw r24,r22
    clr r20
.Lhero_table:
    mov r18,r20
    lsr r18
    lsr r18
    movw r30,r24
    add r30,r18
    adc r31,r1
    ld r22,Z
    swap r22
    andi r18,12
    mov r21,r20
    andi r21,3
    or r18,r21
    movw r30,r24
    add r30,r18
    adc r31,r1
    ld r18,Z
    or r22,r18
    call PairEncodeR22
    st X+,r22
    inc r20
    cpi r20,64
    brlo .Lhero_table
    ret
.size HeroTables,.-HeroTables

.section .text.EffectByte,"ax",@progbits
.global EffectByte
.type EffectByte,@function
/* Below $7000 is flash; $80xx tags the bank-zero arrow stream.
 * All remaining tagged addresses are direct bank-one offsets. */
EffectByte:
    cpi r25,0x70
    brsh .Leffect_spi
    movw r30,r24
    lpm r24,Z
    ret
.Leffect_spi:
    movw r22,r24
    ldi r24,1
    cpi r23,0x80
    brne .Leffect_read
    clr r24
    subi r22,lo8(0x8000-16064)
    sbci r23,hi8(0x8000-16064)
.Leffect_read:
    jmp SpiRamReadU8
.size EffectByte,.-EffectByte

.section .text.GameMusicDecode,"ax",@progbits
.global GameMusicDecode
.type GameMusicDecode,@function
/* block r25:r24, state r23:r22, frontend r20. Return consumed byte count.
 * Menu masks select four-byte channels; game masks select individual bytes.
 * Only call-clobbered registers; no stack or interrupt masking. */
GameMusicDecode:
    movw r30,r24
    movw r26,r22
    adiw r30,1
    ld r18,Z+
    tst r20
    breq .Lmusic_bytes
    ldi r24,2
    ldi r20,4
.Lmusic_channel:
    lsr r18
    brcc .Lmusic_skip_channel
    ldi r21,4
.Lmusic_channel_copy:
    ld r0,Z+
    st X+,r0
    inc r24
    dec r21
    brne .Lmusic_channel_copy
    rjmp .Lmusic_next_channel
.Lmusic_skip_channel:
    adiw r26,4
.Lmusic_next_channel:
    dec r20
    brne .Lmusic_channel
    ret
.Lmusic_bytes:
    ld r19,Z+
    ldi r24,3
    ldi r20,16
.Lmusic_byte:
    lsr r19
    ror r18
    brcc .Lmusic_skip_byte
    ld r0,Z+
    st X,r0
    inc r24
.Lmusic_skip_byte:
    adiw r26,1
    dec r20
    brne .Lmusic_byte
    ret
.size GameMusicDecode,.-GameMusicDecode

.section .text.FireballGet,"ax",@progbits
.global FireballGet
.type FireballGet,@function
/* slot r24, Shot* r23:r22. Ordinary shots need no saved registers.
 * Lobber reads retain NES slot reversal and their original SPI read order. */
FireballGet:
    cpi r24,6
    brsh .Lshot_lobber
#if !GAUNTLET_TAS_COMPAT
    lds r19,fireball_active_mask
    ldi r18,1
    mov r20,r24
    rjmp 2f
1:  lsl r18
2:  dec r20
    brpl 1b
    and r19,r18
    brne .Lshot_flat_spi
    movw r30,r22
    std Z+5,r1
    ret
.Lshot_flat_spi:
#endif
    ldi r20,6
    mul r24,r20
    movw r24,r0
    clr r1
    subi r24,lo8(-(120160-65536))
    sbci r25,hi8(-(120160-65536))
    jmp SpiReadSmall1
.Lshot_lobber:
#if !GAUNTLET_TAS_COMPAT
    lds r19,nes_cache_live
    tst r19
    breq .Lshot_lobber_spi
    /* Direct SRAM read from NES_CACHE_LOB ($1f..$5e) when NesCache is live. */
    movw r30,r22
    std Z+5,r1
    ldi r18,9
    sub r18,r24
    ldi r27,hi8(s240_cache+NES_CACHE_LOB)
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x39-0x1f))
    add r26,r18
    ld r24,X
    sbrc r24,7
    ret
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x43-0x1f))
    add r26,r18
    ld r19,X
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x57-0x1f))
    add r26,r18
    ld r24,X
    lsl r24
    rol r19
    clr r24
    rol r24
    st Z+,r19
    st Z+,r24
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x4d-0x1f))
    add r26,r18
    ld r19,X
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x5b-0x1f))
    add r26,r18
    ld r24,X
    lsl r24
    rol r19
    clr r24
    rol r24
    st Z+,r19
    st Z+,r24
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x25-0x1f))
    add r26,r18
    ld r24,X
    lsr r24
    lsr r24
    st Z+,r24
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x2f-0x1f))
    add r26,r18
    ld r24,X
    inc r24
    st Z,r24
    ret
.Lshot_lobber_spi:
#endif
#if GAUNTLET_TAS_COMPAT
#define LOB_SLOT r16
#define LOB_PIXEL r17
#define LOB_DEST_LO r28
#define LOB_DEST_HI r29
#define LOB_DEST Y
    push r16
    push r17
    push r28
    push r29
#else
/* Native byte SPI reads preserve r18:r21 and Z. No saved-register frame. */
#define LOB_SLOT r18
#define LOB_PIXEL r19
#define LOB_DEST_LO r30
#define LOB_DEST_HI r31
#define LOB_DEST Z
#endif
    mov LOB_SLOT,r24
    movw LOB_DEST_LO,r22
    std LOB_DEST+5,r1
    ldi r24,0x42
    rcall .Lshot_read
    sbrc r24,7
    rjmp .Lshot_done
    ldi r24,0x4c
    rcall .Lshot_read
    mov LOB_PIXEL,r24
    ldi r24,0x60
    rcall .Lshot_coordinate
    ldi r24,0x56
    rcall .Lshot_read
    mov LOB_PIXEL,r24
    ldi r24,0x64
    rcall .Lshot_coordinate
    ldi r24,0x2e
    rcall .Lshot_read
    lsr r24
    lsr r24
    st LOB_DEST+,r24
    ldi r24,0x38
    rcall .Lshot_read
    inc r24
    st LOB_DEST,r24
.Lshot_done:
#if GAUNTLET_TAS_COMPAT
    pop LOB_DEST_HI
    pop LOB_DEST_LO
    pop LOB_PIXEL
    pop LOB_SLOT
#endif
    ret
.Lshot_coordinate:
    rcall .Lshot_read
    /* Fraction bit 7 becomes the low bit; position bit 7 the high byte. */
    lsl r24
    rol LOB_PIXEL
    clr r24
    rol r24
    st LOB_DEST+,LOB_PIXEL
    st LOB_DEST+,r24
    ret
.Lshot_read:
    sub r24,LOB_SLOT
#undef LOB_SLOT
#undef LOB_PIXEL
#undef LOB_DEST_LO
#undef LOB_DEST_HI
#undef LOB_DEST
.size FireballGet,.-FireballGet
/* Also the shared C lobber-byte reader. The internal path falls through. */
.global LobRead
.type LobRead,@function
LobRead:
#if !GAUNTLET_TAS_COMPAT
    lds r25,nes_cache_live
    tst r25
    breq .Llob_read_spi
    mov r25,r24
    subi r25,0x1f
    cpi r25,64
    brsh .Llob_read_spi
    push r30
    push r31
    ldi r30,lo8(s240_cache+NES_CACHE_LOB)
    ldi r31,hi8(s240_cache+NES_CACHE_LOB)
    add r30,r25
    adc r31,r1
    ld r24,Z
    pop r31
    pop r30
    ret
.Llob_read_spi:
#endif
    ldi r25,0
    subi r24,lo8(-(97088-65536))
    sbci r25,hi8(-(97088-65536))
    jmp SpiReadByte1
.size LobRead,.-LobRead

.section .text.GameAudioApply,"ax",@progbits
.global GameAudioApply
.type GameAudioApply,@function
/* music r25:r24, effect r23:r22, enabled effect channels r20.
 * State buffers are foreground-owned. Fetch before CLI, then commit one
 * channel atomically, retaining pulse/triangle/noise write order. */
GameAudioApply:
    clr r21
.Laudio_channel:
    movw r26,r24
    sbrs r20,0
    rjmp .Laudio_source
    movw r26,r22
    mov r18,r21
    lsl r18
    lsl r18
    add r26,r18
    adc r27,r1
.Laudio_source:
    ld r18,X+
    ld r19,X+
    ld r30,X+
    ld r31,X
    /* Resolve the channel before entering the bounded atomic store. */
    cpi r21,0
    breq .Laudio_pulse1
    cpi r21,1
    breq .Laudio_pulse2
    cpi r21,2
    breq .Laudio_triangle
    tst r19
    breq .Laudio_noise_mode
    ldi r19,1
.Laudio_noise_mode:
    tst r30
    brne .Laudio_noise_reload
    ldi r30,1
.Laudio_noise_reload:
    in r0,_SFR_IO_ADDR(SREG)
    cli
    sts ApuNoiseAmp,r18
    sts ApuNoiseMode,r19
    sts ApuNoiseReload8,r30
    rjmp .Laudio_committed
.Laudio_pulse1:
    in r0,_SFR_IO_ADDR(SREG)
    cli
    sts ApuPulse1Amp,r18
    sts ApuPulse1DutyLimit,r19
    sts ApuPulse1StepLo,r30
    sts ApuPulse1StepHi,r31
    rjmp .Laudio_committed
.Laudio_pulse2:
    in r0,_SFR_IO_ADDR(SREG)
    cli
    sts ApuPulse2Amp,r18
    sts ApuPulse2DutyLimit,r19
    sts ApuPulse2StepLo,r30
    sts ApuPulse2StepHi,r31
    rjmp .Laudio_committed
.Laudio_triangle:
    in r0,_SFR_IO_ADDR(SREG)
    cli
    sts ApuTriAmp,r18
    sts ApuTriStepLo,r30
    sts ApuTriStepHi,r31
.Laudio_committed:
    out _SFR_IO_ADDR(SREG),r0
    adiw r24,4
    lsr r20
    inc r21
    cpi r21,4
    brsh .Laudio_done
    rjmp .Laudio_channel
.Laudio_done:
    ret
.size GameAudioApply,.-GameAudioApply

.section .text.LinkPacket,"ax",@progbits
.global LinkPacket
.type LinkPacket,@function
/* Existing row-gap layout: 93,94,255 in each 256-byte workspace page.
 * Packet indices are 0..9, so division takes at most three subtractions. */
LinkPacket:
    clr r25
.Lpacket_page:
    subi r24,3
    brcs .Lpacket_remainder
    inc r25
    rjmp .Lpacket_page
.Lpacket_remainder:
    subi r24,lo8(-3)
    cpi r24,2
    breq .Lpacket_last
    subi r24,lo8(-93)
    rjmp .Lpacket_address
.Lpacket_last:
    ldi r24,255
.Lpacket_address:
    subi r24,lo8(-(s240_workspace))
    sbci r25,hi8(-(s240_workspace))
    ret
.size LinkPacket,.-LinkPacket

#if GAUNTLET_TAS_COMPAT
.section .text.HeroRemap,"ax",@progbits
.global HeroRemap
.type HeroRemap,@function
/* 512 packed-nibble bytes, in place; map r23:r22, block r25:r24. */
HeroRemap:
    movw r26,r24
    ldi r24,0
    ldi r25,2
.Lremap_byte:
    ld r18,X
    mov r19,r18
    swap r19
    andi r19,15
    movw r30,r22
    add r30,r19
    adc r31,r1
    ld r19,Z
    swap r19
    andi r19,240
    andi r18,15
    movw r30,r22
    add r30,r18
    adc r31,r1
    ld r18,Z
    or r18,r19
    st X+,r18
    sbiw r24,1
    brne .Lremap_byte
    ret
.size HeroRemap,.-HeroRemap
#else
.section .text.HeroPack2bpp,"ax",@progbits
.global HeroPack2bpp
.type HeroPack2bpp,@function
/* Pack 512 4bpp bytes (nibbles 0..3) in place into 256 2bpp bytes. */
HeroPack2bpp:
    movw r26,r24
    movw r30,r24
    clr r20
.Lpack_2bpp:
    ld r18,X+
    mov r19,r18
    andi r19,3
    swap r19
    andi r18,0x30
    lsl r18
    lsl r18
    or r18,r19
    ld r19,X+
    mov r21,r19
    andi r21,3
    lsr r19
    lsr r19
    andi r19,0x0c
    or r18,r19
    or r18,r21
    st Z+,r18
    dec r20
    brne .Lpack_2bpp
    ret
.size HeroPack2bpp,.-HeroPack2bpp
#endif

.section .text.ArrowExpand,"ax",@progbits
.global ArrowExpand
.type ArrowExpand,@function
/* Backwards in-place expansion: 128 2bpp bytes become 256 4bpp bytes. */
ArrowExpand:
    push r28
    push r29
    movw r26,r24
    subi r26,lo8(-128)
    sbci r27,hi8(-128)
    movw r28,r24
    inc r29
    ldi r20,128
.Larrow_byte:
    ld r18,-X
    ldi r21,2
.Larrow_pair:
    mov r19,r18
    andi r19,3
    movw r30,r22
    add r30,r19
    adc r31,r1
    ld r19,Z
    lsr r18
    lsr r18
    mov r24,r18
    andi r24,3
    movw r30,r22
    add r30,r24
    adc r31,r1
    ld r24,Z
    swap r24
    andi r24,240
    or r24,r19
    st -Y,r24
    lsr r18
    lsr r18
    dec r21
    brne .Larrow_pair
    dec r20
    brne .Larrow_byte
    pop r29
    pop r28
    ret
.size ArrowExpand,.-ArrowExpand

.section .text.NearTarget,"ax",@progbits
.global NearTarget
.type NearTarget,@function
/* Monster begins with x,y bytes. Two axes share the exact same comparison.
 * Gameplay wraps half-pixel deltas to signed bytes; fallback must not wrap. */
NearTarget:
    movw r30,r24
    ldi r24,2
    lds r18,player_enabled
    tst r18
    breq .Lnear_tiles
    lds r20,player_px
    lds r21,player_px+1
    lsr r21
    ror r20
    lds r22,player_py
    lds r23,player_py+1
    lsr r23
    ror r22
.Lnear_pixel_axis:
    ld r18,Z+
    lsl r18
    lsl r18
    sub r18,r20
    subi r18,lo8(-9)
    cpi r18,19
    brsh .Lnear_no
    mov r20,r22
    dec r24
    brne .Lnear_pixel_axis
    rjmp .Lnear_yes
.Lnear_tiles:
    lds r20,player_x
    lds r22,player_y
.Lnear_tile_axis:
    ld r18,Z+
    clr r19
    sub r18,r20
    sbc r19,r1
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    cpi r18,3
    cpc r19,r1
    brsh .Lnear_no
    mov r20,r22
    dec r24
    brne .Lnear_tile_axis
.Lnear_yes:
    ldi r24,1
    ret
.Lnear_no:
    clr r24
    ret
.size NearTarget,.-NearTarget

.section .text.CameraUpdate,"ax",@progbits
.global CameraUpdate
.type CameraUpdate,@function
/* smooth r24: zero snaps at load, otherwise takes the original three steps.
 * Cached NES $c4 is page 2 offset 52. It alone permits horizontal wrapping.
 * Keep the load's unsigned Y clamp and gameplay's signed Y clamp distinct. */
CameraUpdate:
    mov r20,r24
    lds r24,player_px
    lds r25,player_px+1
    subi r24,112
    sbci r25,0
    lds r18,s240_cache+NES_CACHE_ZERO+52
    sbrc r18,5
    rjmp .Lcamera_x_mask
    sbrs r25,7
    rjmp .Lcamera_x_upper
    clr r24
    clr r25
.Lcamera_x_upper:
    ldi r18,1
    cpi r24,17
    cpc r25,r18
    brlo .Lcamera_x_mask
    ldi r24,16
    ldi r25,1
.Lcamera_x_mask:
    andi r25,1
    lds r22,player_py
    lds r23,player_py+1
    subi r22,88
    sbci r23,0
    /* In snap mode, subtraction borrow means py<88. */
    tst r20
    brne .Lcamera_y_signed
    /* TST preserves C. */
    brcs .Lcamera_y_zero
    rjmp .Lcamera_y_upper
.Lcamera_y_signed:
    sbrs r23,7
    rjmp .Lcamera_y_upper
.Lcamera_y_zero:
    clr r22
    clr r23
.Lcamera_y_upper:
    ldi r18,1
    cpi r22,33
    cpc r23,r18
    brlo .Lcamera_targets
    ldi r22,32
    ldi r23,1
.Lcamera_targets:
    tst r20
    brne .Lcamera_smooth
    sts s240_x,r24
    sts s240_x+1,r25
    sts s240_y,r22
    sts s240_y+1,r23
    ret
.Lcamera_smooth:
    /* Collapse three identical one-pixel steps into a bounded delta.
     * The shortest wrapped X delta is signed nine-bit; -256 stays left. */
    lds r26,s240_x
    lds r27,s240_x+1
    movw r30,r24
    sub r30,r26
    sbc r31,r27
    andi r31,1
    sbrc r31,0
    rjmp .Lcamera_left
    cpi r30,3
    brlo .Lcamera_snap_x
    adiw r26,3
    rjmp .Lcamera_store_x
.Lcamera_left:
    cpi r30,254
    brsh .Lcamera_snap_x
    sbiw r26,3
    rjmp .Lcamera_store_x
.Lcamera_snap_x:
    movw r26,r24
.Lcamera_store_x:
    andi r27,1
    sts s240_x,r26
    sts s240_x+1,r27
    lds r26,s240_y
    lds r27,s240_y+1
    movw r30,r26
    sub r30,r22
    sbc r31,r23
    brlo .Lcamera_down
    cpi r30,3
    cpc r31,r1
    brlo .Lcamera_snap_y
    sbiw r26,3
    rjmp .Lcamera_store_y
.Lcamera_down:
    /* Negative distance -1/-2 snaps; all others advance three pixels. */
    cpi r30,254
    ldi r18,255
    cpc r31,r18
    brsh .Lcamera_snap_y
    adiw r26,3
    rjmp .Lcamera_store_y
.Lcamera_snap_y:
    movw r26,r22
.Lcamera_store_y:
    sts s240_y,r26
    sts s240_y+1,r27
    ret
.size CameraUpdate,.-CameraUpdate

.section .text.ClearDirection,"ax",@progbits
.global ClearDirection
.type ClearDirection,@function
/* free r24, desired direction r22 (0..7). Keep all desired probes if
 * available, otherwise return the highest cardinal bit or 8 for blocked. */
ClearDirection:
    ldi r30,lo8(ClearDirectionMasks)
    ldi r31,hi8(ClearDirectionMasks)
    add r30,r22
    adc r31,r1
    lpm r18,Z
    and r24,r18
    cp r24,r18
    breq .Ldirection_desired
    andi r24,0x55
    breq .Ldirection_blocked
    ldi r22,255
.Ldirection_bit:
    inc r22
    lsr r24
    brne .Ldirection_bit
.Ldirection_desired:
    mov r24,r22
    ret
.Ldirection_blocked:
    ldi r24,8
    ret
.size ClearDirection,.-ClearDirection
.section .progmem.direction_masks,"a",@progbits
.global ClearDirectionMasks
ClearDirectionMasks:
    .byte 1,7,4,28,16,112,64,193

.section .text.DiagonalClearance,"ax",@progbits
.global DiagonalClearance
.type DiagonalClearance,@function
/* a r24:r25, b r22:r23. Preserve signed clearance and byte return. */
DiagonalClearance:
    clr r18
    clr r19
    cpi r22,9
    cpc r23,r1
    brlt .Lclear_corner
    movw r18,r22
    subi r18,8
    sbci r19,0
.Lclear_corner:
    movw r20,r24
    add r20,r18
    adc r21,r19
    subi r20,16
    sbci r21,0
    sbrc r21,7
    rjmp .Lclear_full
    subi r22,lo8(-23)
    sbci r23,hi8(-23)
    sub r22,r24
    sbc r23,r25
    cpi r22,32
    cpc r23,r1
    brsh .Lclear_full
    lsl r18
    rol r19
    cp r20,r18
    cpc r21,r19
    brge .Lclear_axis
    lsr r21
    ror r20
    movw r24,r20
    rjmp .Lclear_cap
.Lclear_axis:
    sbiw r24,16
.Lclear_cap:
    cpi r24,16
    cpc r25,r1
    brlt .Lclear_return
.Lclear_full:
    ldi r24,16
.Lclear_return:
    ret
.size DiagonalClearance,.-DiagonalClearance

.section .text.HealthLimit,"ax",@progbits
.global HealthLimit
.type HealthLimit,@function
/* Character 0..3, rank saturated to 8, then ROM progression capped at 80
 * units of 20 HP. Hardware multiply avoids C's widened intermediates. */
HealthLimit:
    lds r22,player_rank
    cpi r22,9
    brlo .Lhealth_rank
    ldi r22,8
.Lhealth_rank:
    lds r24,player_class
.global HeroHealth
.type HeroHealth,@function
HeroHealth:
    lsl r24
    ldi r30,lo8(hero_health_progression)
    ldi r31,hi8(hero_health_progression)
    add r30,r24
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    mul r22,r19
    add r18,r0
    cpi r18,81
    brlo .Lhealth_units
    ldi r18,80
.Lhealth_units:
    ldi r24,20
    mul r18,r24
    movw r24,r0
    clr r1
    ret
.size HealthLimit,.-HealthLimit

.section .text.GameCrc16,"ax",@progbits
.global GameCrc16
.type GameCrc16,@function
/* avr-libc's reflected CRC16 byte update. Private clobber contract with
 * BlockCrc: r0, r22, r24:r25 only; X and Z remain live. */
GameCrc16:
    eor r24,r22
    mov r22,r24
    swap r22
    eor r22,r24
    mov r0,r22
    lsr r22
    lsr r22
    eor r22,r0
    mov r0,r22
    lsr r22
    eor r22,r0
    andi r22,7
    mov r0,r24
    mov r24,r25
    lsr r22
    ror r0
    ror r22
    mov r25,r0
    eor r24,r22
    lsr r0
    ror r22
    eor r25,r0
    eor r24,r22
    ret
.size GameCrc16,.-GameCrc16
.section .text.BlockCrc,"ax",@progbits
.global BlockCrc
.type BlockCrc,@function
BlockCrc:
    movw r26,r22
    movw r30,r20
.Lcrc_byte:
    sbiw r30,1
    brcs .Lcrc_done
    ld r22,X+
#if GAUNTLET_TAS_COMPAT
    call GameCrc16
#else
    call GameCrc16
#endif
    rjmp .Lcrc_byte
.Lcrc_done:
    ret
.size BlockCrc,.-BlockCrc
.section .text.MovingX,"ax",@progbits
.global MovingX
.type MovingX,@function
/* slot r24, kind r22; retain the original native/static actor distinction. */
MovingX:
    cpi r22,3
    breq .Lmoving_native
    subi r22,18
    cpi r22,10
    brlo .Lmoving_native
    jmp ObjectX
.Lmoving_native:
    ldi r18,8
    mul r24,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-96064)
    sbci r25,hi8(-96064)
    call SpiReadByte1
    lsl r24
    lsl r24
    ret
.size MovingX,.-MovingX

 .section .text.MonoTile,"ax",@progbits
.global MonoTile
.type MonoTile,@function
/* Eight 1bpp rows -> four packed pairs per row. Caller supplies the flash
 * pair codec and 16-bit destination stride (8 timer, 256 HUD cache). */
MonoTile:
    movw r26,r22
    ldi r23,8
.Lmono_row:
    movw r30,r24
    ld r0,Z+
    movw r24,r30
    ldi r22,4
.Lmono_pair:
    clr r30
    lsl r0
    rol r30
    lsl r0
    rol r30
    ldi r31,0
    add r30,r18
    adc r31,r19
    lpm r30,Z
    st X+,r30
    dec r22
    brne .Lmono_pair
    sbiw r26,4
    add r26,r20
    adc r27,r21
    dec r23
    brne .Lmono_row
    ret
.size MonoTile,.-MonoTile

#if GAUNTLET_TAS_COMPAT
#define HUD_COUNT r14
.section .text.HudDraw,"ax",@progbits
.global HudDraw
.type HudDraw,@function
HudDraw:
    push HUD_COUNT
    push r15
    push r16
    push r28
    clr HUD_COUNT
    clr r15
    mov r16,r24
.Lhud_column:
    ldi r24,12
    cp r15,r16
    brsh .Lhud_find
    ldi r30,lo8(s240_pair_lut)
    ldi r31,hi8(s240_pair_lut)
    add r30,r15
    adc r31,r1
    ld r24,Z
.Lhud_find:
    ldi r30,lo8(s240_pair_lut+32)
    ldi r31,hi8(s240_pair_lut+32)
    clr r28
.Lhud_search:
    cp r28,HUD_COUNT
    breq .Lhud_new
    ld r18,Z+
    cp r18,r24
    breq .Lhud_map
    inc r28
    rjmp .Lhud_search
.Lhud_new:
    st Z,r24
    inc HUD_COUNT
    mov r22,r28
    call HudGlyph
.Lhud_map:
    mov r18,r28
    lsl r18
    lsl r18
    subi r18,-200
    ldi r30,lo8(s240_hud_map)
    ldi r31,hi8(s240_hud_map)
    add r30,r15
    adc r31,r1
    st Z,r18
    inc r15
    ldi r18,31
    cp r15,r18
    brne .Lhud_column
    pop r28
    pop r16
    pop r15
    pop HUD_COUNT
    ret
.size HudDraw,.-HudDraw
#undef HUD_COUNT
#else
.section .text.HudDraw,"ax",@progbits
.global HudDraw
.type HudDraw,@function
/* ROM-tile HUD: copy r24 glyph IDs from s240_pair_lut into s240_hud_map
 * and pad the remainder of the 31-byte row with blank glyph 12. */
HudDraw:
#if GAUNTLET_COLOR_WORDS
    jmp FullColorWordText
#elif GAUNTLET_FULL_COLOR
    jmp FullColorHudDraw
#else
    ldi r18,255
    sts hud_fg_colors,r18
    ldi r26,lo8(s240_pair_lut)
    ldi r27,hi8(s240_pair_lut)
    ldi r30,lo8(s240_hud_map)
    ldi r31,hi8(s240_hud_map)
    ldi r19,31
.Lhud_copy:
    ldi r18,12
    tst r24
    breq 1f
    ld r18,X+
    dec r24
1:  st Z+,r18
    dec r19
    brne .Lhud_copy
    ret
#endif
.size HudDraw,.-HudDraw
#endif
.section .text.SpriteCell,"ax",@progbits
.global SpriteCell
.type SpriteCell,@function
/* x r24, y r22, palette r20, slot r18. Pack two 12-bit descriptors. */
SpriteCell:
    mov r19,r22
    lsl r19
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r19
    adc r31,r1
    lpm r26,Z+
    lpm r27,Z
    add r26,r24
    adc r27,r1
    lsl r18
    lsl r18
    subi r18,-96
    st X,r18
    lds r25,sprite_count
    mov r30,r25
    lsr r30
    add r30,r25
    ldi r31,0
    subi r30,lo8(-(sprite_cells))
    sbci r31,hi8(-(sprite_cells))
    sbrs r25,0
    rjmp .Lcell_even
    ld r18,Z
    andi r18,15
    mov r19,r24
    swap r19
    andi r19,240
    or r18,r19
    st Z+,r18
    swap r24
    andi r24,15
    lsl r22
    or r24,r22
    swap r20
    lsl r20
    lsl r20
    or r24,r20
    st Z,r24
    rjmp .Lcell_done
.Lcell_even:
    mov r18,r22
    swap r18
    lsl r18
    andi r18,224
    or r24,r18
    st Z+,r24
    lsr r22
    lsr r22
    lsr r22
    lsl r20
    lsl r20
    or r22,r20
    st Z,r22
.Lcell_done:
    inc r25
    sts sprite_count,r25
    ret
.size SpriteCell,.-SpriteCell

.section .text.FireballPixels,"ax",@progbits
.global FireballPixels
.type FireballPixels,@function
/* Decode NES planes to packed bright-red pixels. Low plane wins (14),
 * high-only is 15, transparent is zero; two pixels per output byte. */
FireballPixels:
#if !GAUNTLET_TAS_COMPAT
    push r28
    push r29
    movw r28,r24
    movw r26,r22
    ldi r25,8
.Lfire_row:
    ldd r19,Y+8
    ld r18,Y+
    mov r20,r18
    or r20,r19
    brne .Lfire_decode
    st X+,r1
    st X+,r1
    st X+,r1
    st X+,r1
    dec r25
    breq 2f
    rjmp .Lfire_row
2:  pop r29
    pop r28
    ret
.Lfire_decode:
    ldi r24,4
.Lfire_pair:
    clr r20
    lsl r19
    rol r20
    lsl r19
    rol r20
    lsl r18
    rol r20
    lsl r18
    rol r20
    breq 1f
    ldi r30,lo8(.Lfire_lut)
    ldi r31,hi8(.Lfire_lut)
    add r30,r20
    adc r31,r1
    lpm r20,Z
1:  st X+,r20
    dec r24
    brne .Lfire_pair
    dec r25
    brne .Lfire_row
    pop r29
    pop r28
    ret
.Lfire_lut:
    .byte 0x00,0x0e,0xe0,0xee,0x0f,0x0e,0xef,0xee
    .byte 0xf0,0xfe,0xe0,0xee,0xff,0xfe,0xef,0xee
    .balign 2
#else
    movw r30,r24
    movw r26,r22
    ldi r25,8
.Lfire_row:
    ldd r19,Z+8
    ld r18,Z+
    ldi r24,4
.Lfire_pair:
    clr r20
    sbrc r19,7
    ldi r20,240
    sbrc r18,7
    ldi r20,224
    lsl r18
    lsl r19
    clr r21
    sbrc r19,7
    ldi r21,15
    sbrc r18,7
    ldi r21,14
    or r20,r21
    st X+,r20
    lsl r18
    lsl r19
    dec r24
    brne .Lfire_pair
    dec r25
    brne .Lfire_row
    ret
#endif
.size FireballPixels,.-FireballPixels

.section .text.ActorOverlap,"ax",@progbits
.global ActorOverlap
.type ActorOverlap,@function
/* pos r25:r24 (tile coordinates), x r23:r22, y r21:r20 (pixels).
 * Horizontal world is 512 pixels; vertical coordinates do not wrap. */
ActorOverlap:
#if !GAUNTLET_TAS_COMPAT
    movw r26,r24
.global ActorOverlapX
/* Private collision entry: position in X, retained across both overlap tests. */
ActorOverlapX:
    movw r30,r26
#else
    movw r30,r24
#endif
    ldi r25,8
    ld r18,Z+
    mul r18,r25
    sub r0,r22
    sbc r1,r23
    movw r22,r0
    clr r1
    andi r23,1
    breq .Loverlap_xpositive
#if GAUNTLET_TAS_COMPAT
    ldi r23,0
    neg r22
    sbci r23,-1
#else
    neg r22
    sbci r23,0
#endif
.Loverlap_xpositive:
    cpi r22,16
    cpc r23,r1
    brsh .Loverlap_no
    ld r18,Z
    mul r18,r25
    sub r0,r20
    sbc r1,r21
    movw r20,r0
    clr r1
    sbrs r21,7
    rjmp .Loverlap_ypositive
    com r21
    neg r20
    sbci r21,-1
.Loverlap_ypositive:
    cpi r20,16
    cpc r21,r1
    brsh .Loverlap_no
    add r22,r20
    ldi r24,1
    cpi r22,24
    brlo .Loverlap_done
.Loverlap_no:
    ldi r24,0
.Loverlap_done:
    ret
.size ActorOverlap,.-ActorOverlap

.section .text.ActorTimers,"ax",@progbits
.global ActorTimers
.type ActorTimers,@function
/* NES $9824: saturating decrement of all 128 timers in two cache bands.
 * Shrinks each band's active upper bound and updates dirty writeback [lo..hi). */
ActorTimers:
#if !GAUNTLET_TAS_COMPAT
    lds r24,timers_max0
    tst r24
    breq .Ltimers_b1
    ldi r30,lo8(s240_cache+NES_CACHE_TIMERS)
    ldi r31,hi8(s240_cache+NES_CACHE_TIMERS)
    lds r22,timers_lo0
    lds r23,timers_hi0
    rcall .Ltimers_scan
    sts timers_max0,r20
    sts timers_lo0,r22
    sts timers_hi0,r23
.Ltimers_b1:
    lds r24,timers_max1
    tst r24
    breq .Ltimers_ret
    ldi r30,lo8(s240_cache+NES_CACHE_TIMERS+256)
    ldi r31,hi8(s240_cache+NES_CACHE_TIMERS+256)
    lds r22,timers_lo1
    lds r23,timers_hi1
    rcall .Ltimers_scan
    sts timers_max1,r20
    sts timers_lo1,r22
    sts timers_hi1,r23
.Ltimers_ret:
    ret
.Ltimers_scan:
    /* r24=old_max (1..64), Z=band base (lo8=0xC0). Returns r20=new_max,
     * r22=updated lo, r23=updated hi. */
    subi r24,lo8(-(s240_cache+NES_CACHE_TIMERS))
    clr r20
.Ltimers_loop:
    ld r18,Z+
    tst r18
    breq .Ltimers_chk
    dec r18
    st -Z,r18
    inc r30
    mov r21,r30
    subi r21,lo8(s240_cache+NES_CACHE_TIMERS)
    tst r18
    breq 1f
    mov r20,r21
1:  cp r23,r21
    brsh 2f
    mov r23,r21
2:  dec r21
    cp r21,r22
    brsh .Ltimers_chk
    mov r22,r21
.Ltimers_chk:
    cp r30,r24
    brne .Ltimers_loop
    ret
#else
    ldi r30,lo8(s240_cache+NES_CACHE_TIMERS)
    ldi r31,hi8(s240_cache+NES_CACHE_TIMERS)
    ldi r25,2
.Ltimers_band:
    ldi r24,64
.Ltimers_byte:
    ld r18,Z
    cpse r18,r1
    dec r18
    st Z+,r18
    dec r24
    brne .Ltimers_byte
    subi r30,lo8(-192)
    sbci r31,hi8(-192)
    dec r25
    brne .Ltimers_band
    ret
#endif
.size ActorTimers,.-ActorTimers

.section .text.SpriteBackground,"ax",@progbits
.global SpriteBackground
.type SpriteBackground,@function
#if !GAUNTLET_TAS_COMPAT
/* Fast entry when LEVEL_MAP ref was pre-read by a row burst (ref in r18).
 * Skips the per-tile LEVEL_MAP SpiRamReadU8; reads LEVEL_ATTR only if ref>=128. */
.global SpriteBackgroundRef
SpriteBackgroundRef:
    push r14
    push r15
    push r16
    push r17
    mov r14,r24
    mov r15,r22
    mov r16,r20
    lds r17,sprite_count
    mov r24,r18
    clr r25
    sbrs r24,7
    rjmp .Lbg_phase_ready
    mov r19,r24
    ldi r18,64
    mul r15,r18
    mov r24,r14
    andi r24,63
    or r0,r24
    movw r22,r0
    clr r1
    subi r22,lo8(-7968)
    sbci r23,hi8(-7968)
    ldi r24,0
    call SpiRamReadU8
    andi r24,4
    mov r25,r24
    mov r24,r19
    rjmp .Lbg_phase_ready
#endif
/* World tile at x r24, y r22, palette r20. Same raw/expanded cache
 * lifetime as C; use bank-zero 16-bit addresses instead of 32-bit setup.
 * LEVEL_TILES=32, LEVEL_MAP=4128; guarded by C layout assertions. */
SpriteBackground:
    push r14
    push r15
    push r16
    push r17
    mov r14,r24
    mov r15,r22
    mov r16,r20
    lds r17,sprite_count
    ldi r18,64
    mul r22,r18
    movw r22,r0
    clr r1
    andi r24,63
    add r22,r24
    adc r23,r1
    subi r22,lo8(-4128)
    sbci r23,hi8(-4128)
    ldi r24,0
    call SpiRamReadU8
    /* Visible attributes retain the phase that produced the panorama.
     * A blocked actor may not have reached its next cosmetic refresh yet. */
    clr r25
    sbrs r24,7
    rjmp .Lbg_phase_ready
    mov r19,r24
    subi r22,lo8(-(7968-4128))
    sbci r23,hi8(-(7968-4128))
    ldi r24,0
    call SpiRamReadU8
    andi r24,4
    mov r25,r24
    mov r24,r19
.Lbg_phase_ready:
    ldi r18,1
    or r18,r25
    lds r19,s240_pair_lut+153
    cp r19,r18
    brne .Lbg_load
    lds r18,s240_pair_lut+154
    cp r18,r24
    breq .Lbg_ready
    /* Restore the desired phase after the reference comparison. */
    ldi r18,1
    or r18,r25
.Lbg_load:
    sts s240_pair_lut+153,r18
    sts s240_pair_lut+154,r24
    mov r19,r18
    sbrs r24,7
    clr r19
    ldi r18,16
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-32)
    sbci r23,hi8(-32)
    ldi r24,0
    sbrs r19,2
    rjmp .Lbg_tile_address
    subi r22,lo8(32+2048-(127258-65536))
    sbci r23,hi8(32+2048-(127258-65536))
    ldi r24,1
.Lbg_tile_address:
#if !GAUNTLET_TAS_COMPAT
    /* Fused SPI read + palette expansion directly into s240_cache, while
     * storing raw tile at s240_pair_lut+128..143 for CopySpriteTile reuse. */
    ldi r18,4
    mul r17,r18
    movw r20,r0
    subi r20,lo8(-(s240_cache))
    sbci r21,hi8(-(s240_cache))
    ldi r18,16
    mul r16,r18
    movw r18,r0
    clr r1
    subi r18,lo8(-(s240_pair_lut+160))
    sbci r19,hi8(-(s240_pair_lut+160))
    call ReadExpandSpriteTile
    rjmp .Lbg_composed
#else
    ldi r20,lo8(s240_pair_lut+128)
    ldi r21,hi8(s240_pair_lut+128)
    ldi r19,0
    call SpiRamReadInto
    sts s240_pair_lut+155,r1
#endif
.Lbg_ready:
    ldi r18,4
    mul r17,r18
    movw r20,r0
    clr r1
    subi r20,lo8(-(s240_cache))
    sbci r21,hi8(-(s240_cache))
    lds r24,s240_pair_lut+155
    tst r24
    breq .Lbg_expand
    lds r18,s240_pair_lut+156
    cp r18,r16
    brne .Lbg_expand
    dec r24
    ldi r18,4
    mul r24,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-(s240_cache))
    sbci r25,hi8(-(s240_cache))
    movw r22,r20
    call CopySpriteTile
    rjmp .Lbg_composed
.Lbg_expand:
    ldi r18,16
    mul r16,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(s240_pair_lut+160))
    sbci r23,hi8(-(s240_pair_lut+160))
    ldi r24,lo8(s240_pair_lut+128)
    ldi r25,hi8(s240_pair_lut+128)
    call ExpandSpriteTile
.Lbg_composed:
    mov r24,r17
    inc r24
    sts s240_pair_lut+155,r24
    sts s240_pair_lut+156,r16
    lds r18,cached_x
    mov r24,r14
    sub r24,r18
    andi r24,63
    lds r18,cached_y
    mov r22,r15
    sub r22,r18
    mov r20,r16
    mov r18,r17
#if GAUNTLET_TAS_COMPAT
    call SpriteCell
#else
    call SpriteCell
#endif
    mov r24,r17
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size SpriteBackground,.-SpriteBackground

.section .text.PlayerActorSwap,"ax",@progbits
.global PlayerActorSwap
.type PlayerActorSwap,@function
/* Move/Slime/Teleporter and their helpers use these thirteen hot SRAM bytes.
 * who r24: 0 = no-op, 1..3 = swap with other[(who - 1) * 16]. Zero SPI! */
PlayerActorSwap:
    tst r24
    brne 1f
    ret
1:  ldi r30,lo8(.Lactor_fields)
    ldi r31,hi8(.Lactor_fields)
    ldi r18,10
    rjmp .Lsubset_start
.size PlayerActorSwap,.-PlayerActorSwap
.Lactor_fields:
    .word player_px
    .byte 128+0
    .word player_py
    .byte 128+2
    .word player_health
    .byte 128+4
    .word player_x
    .byte 6
    .word player_y
    .byte 7
    .word player_invulnerable
    .byte 9
    .word player_class
    .byte 11
    .word player_upgrades
    .byte 12
    .word player_repellent
    .byte 13
    .word player_effects
    .byte 15
    .balign 2

.section .text.PlayerRenderSwap,"ax",@progbits
.global PlayerRenderSwap
.type PlayerRenderSwap,@function
PlayerRenderSwap:
    tst r24
    brne 1f
    ret
1:  ldi r30,lo8(.Lrender_fields)
    ldi r31,hi8(.Lrender_fields)
    ldi r18,7
.Lsubset_start:
    push r28
    push r29
    dec r24
    swap r24
    mov r22,r24
/* Offset bit7 tags a word; the low seven bits address the 16-byte other_hot slot. */
.Lsubset_field:
    lpm r26,Z+
    lpm r27,Z+
    lpm r19,Z+
    ldi r28,lo8(other)
    ldi r29,hi8(other)
    mov r20,r19
    andi r20,127
    add r20,r22
    add r28,r20
    adc r29,r1
    sbrs r19,7
    rjmp .Lsubset_byte
    ld r20,X
    ld r21,Y
    st X+,r21
    st Y+,r20
.Lsubset_byte:
    ld r20,X
    ld r21,Y
    st X+,r21
    st Y+,r20
    dec r18
    brne .Lsubset_field
    pop r29
    pop r28
    ret
.size PlayerRenderSwap,.-PlayerRenderSwap
.Lrender_fields:
    .word player_px
    .byte 128+0
    .word player_py
    .byte 128+2
    .word player_health
    .byte 128+4
    .word player_pose
    .byte 8
    .word player_invulnerable
    .byte 9
    .word player_exit
    .byte 10
    .word player_class
    .byte 11
    .balign 2
