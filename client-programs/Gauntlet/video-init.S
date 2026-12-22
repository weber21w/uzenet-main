#include <avr/io.h>
#include "monster-animation.h"
#if !GAUNTLET_TAS_COMPAT
.section .text.GameHurtVoice,"ax",@progbits
.global GameHurtVoice
.type GameHurtVoice,@function
/* Only the low three health bits select this voice. No word mask needed. */
GameHurtVoice:
    andi r24,7
    brne .Lhurt_voice_done
    ldi r24,2
    jmp SpeechStart
.Lhurt_voice_done:
    ret
.size GameHurtVoice,.-GameHurtVoice
#endif
/* avr-libc has cleared r1 and set the stack in .init2. Clear the NOLOAD
 * renderer workspace before any C/kernel initialization can use it. */
.section .init3,"ax",@progbits
    ldi r26,lo8(0x100)
    ldi r27,hi8(0x100)
    ldi r24,hi8(0xe00)
1:  st X+,r1
    cpi r26,lo8(0xe00)
    cpc r27,r24
    brne 1b
/* Startup sections fall through; there is intentionally no RET. */

/* Foreground descriptor refill. Palette conversion runs while SPI shifts the
 * next byte. Bank zero, nonzero byte count; caller holds s240_busy.
 * ABI: address r25:r24, destination r23:r22, count r20.
 * SPI runs at F_CPU/2; reads are separated by 18 cycles. */
.macro desc_wait cycles
    ldi r19, (\cycles)/3
1:  dec r19
    brne 1b
    .rept (\cycles)%3
    nop
    .endr
.endm
.section .text.ReadDescriptors,"ax",@progbits
.global ReadDescriptors
ReadDescriptors:
    rcall .Lread_start
    ldi r18,hi8(s240_lut)
2:  in r19,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    andi r19,3
    add r19,r18
    st X+,r19
    dec r20
    breq 3f
    desc_wait 9
    rjmp 2b
3:  desc_wait 12
    sbi _SFR_IO_ADDR(PORTA),4
    ret
/* ReadTile(ref r24,dst r23:r22,flash LUT r21:r20,phase r18). Decode each tile
 * byte during the next SPI transfer; no second SRAM traversal. */
.global ReadTile
ReadTile:
    mov r19,r18
    sbrs r24,7
    clr r19
    ldi r18,16
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,32
    tst r19
    breq .Ltile_base
    subi r24,lo8(32+2048-(MONSTER_ANIMATION_TILES-65536))
    sbci r25,hi8(32+2048-(MONSTER_ANIMATION_TILES-65536))
    ldi r19,1
    mov r0,r19
    rjmp .Ltile_start
.Ltile_base:
    clr r0
.Ltile_start:
    rcall .Lread_bank_start
4:  in r19,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    movw r30,r20
    add r30,r19
    adc r31,r1
    lpm r19,Z
    st X+,r19
    dec r18
    breq 5f
    desc_wait 6
    rjmp 4b
5:  desc_wait 6
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.Lread_start:
    clr r0
.Lread_bank_start:
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r19,3
    out _SFR_IO_ADDR(SPDR),r19
    desc_wait 18
    out _SFR_IO_ADDR(SPDR),r0
    desc_wait 18
    out _SFR_IO_ADDR(SPDR),r25
    desc_wait 18
    out _SFR_IO_ADDR(SPDR),r24
    desc_wait 18
    out _SFR_IO_ADDR(SPDR),r1
    movw r26,r22
    desc_wait 12
    ret

/* ExpandSpriteTile(raw r25:r24,palette r23:r22,cache r21:r20).
 * Two source bytes become four palette bytes per 256-byte cache row. */
.section .text.ExpandSpriteTile,"ax",@progbits
.global ExpandSpriteTile
ExpandSpriteTile:
    push r28
    push r29
    movw r26,r24
    movw r28,r20
    ldi r24,8
1:
    .rept 2
    ld r18,X+
    mov r19,r18
    swap r19
    andi r19,15
    movw r30,r22
    add r30,r19
    adc r31,r1
    ld r19,Z
    st Y+,r19
    andi r18,15
    movw r30,r22
    add r30,r18
    adc r31,r1
    ld r19,Z
    st Y+,r19
    .endr
    subi r28,lo8(-252)
    sbci r29,hi8(-252)
    dec r24
    brne 1b
    pop r29
    pop r28
    ret

/* Compose sixteen transparent pixels into the three prepared background slots.
 * source r25:r24, slots r23:r22, cache row r21:r20, fx r18, flash r16, source pair count r14.
 * A zero flash keeps source colors; bit7 enables a hurt color, including zero. No raster state or actor limits change. */
.section .text.ComposeHeroRow,"ax",@progbits
.global ComposeHeroRow
ComposeHeroRow:
#if !GAUNTLET_TAS_COMPAT
    clt
#endif
    push r14
    push r15
    push r28
    push r29
    mov r0,r14
    /* Y advances the source directly; slots remain in a preserved pair.
     * PairEncodeR22 owns Z, so source reads no longer shuttle through Z. */
    movw r28,r24
    movw r14,r22
    mov r23,r18
    andi r23,1
    lsr r18
    mov r25,r0
    add r25,r23
    clr r24
#if !GAUNTLET_TAS_COMPAT
    mov r0,r23
.Lhero_destination:
    movw r30,r14
    ld r23,Z+
    movw r14,r30
    cpi r23,254
    brsh .Lhero_pair
    mov r26,r23
    lsl r26
    lsl r26
    or r26,r18
    mov r27,r21
    add r26,r20
    adc r27,r1
#endif
.Lhero_pair:
#if GAUNTLET_TAS_COMPAT
    tst r23
#else
    tst r0
#endif
    breq .Lhero_even
    mov r19,r24
    swap r19
    andi r19,240
    cpi r25,1
    breq .Lhero_value
    ld r24,Y+
    mov r22,r24
    swap r22
    andi r22,15
    or r19,r22
    rjmp .Lhero_value
.Lhero_even:
    ld r19,Y+
.Lhero_value:
    tst r19
    brne .Lhero_nonzero
    rjmp .Lhero_next
.Lhero_nonzero:
#if GAUNTLET_TAS_COMPAT
    mov r22,r18
    lsr r22
    lsr r22
    movw r30,r14
    add r30,r22
    adc r31,r1
    ld r22,Z
    cpi r22,254
    brsh .Lhero_next
    lsl r22
    lsl r22
    /* Slot*4 and the pair offset have disjoint low bits. Combine them
     * before the sole 16-bit row addition, including unaligned row bases. */
    mov r26,r18
    andi r26,3
    or r26,r22
    mov r27,r21
    add r26,r20
    adc r27,r1
#else
    cpi r23,254
    brsh .Lhero_next
#endif
    mov r22,r19
    andi r22,15
    breq .Lhero_background
    /* With a nonzero low nibble, equality means the high pixel is clear. */
    cp r22,r19
    breq .Lhero_background
    mov r22,r19
    tst r16
    breq .Lhero_store
    mov r22,r16
    andi r22,15
    swap r22
    mov r19,r16
    andi r19,15
    or r22,r19
    rjmp .Lhero_store
.Lhero_background:
    ld r22,X
#if GAUNTLET_TAS_COMPAT
    ldi r30,lo8(pair_decode)
    ldi r31,hi8(pair_decode)
    add r30,r22
    adc r31,r1
#else
    mov r30,r22
    ldi r31,hi8(pair_decode)
#endif
    lpm r22,Z
#if !GAUNTLET_TAS_COMPAT
    /* This path has exactly one opaque pixel: zero pairs were skipped,
     * and pairs with both nibbles set went directly to the encoder. Keep
     * that source nibble intact instead of masking/testing both again. */
    cpi r19,16
    brlo .Lhero_low_only
    andi r22,15
    tst r16
    breq .Lhero_high_only
    mov r19,r16
    andi r19,15
    swap r19
.Lhero_high_only:
    or r22,r19
    rjmp .Lhero_store
.Lhero_low_only:
    andi r22,240
    tst r16
    breq .Lhero_low_color
    mov r19,r16
    andi r19,15
.Lhero_low_color:
    or r22,r19
#else
    mov r0,r19
    andi r19,240
    breq .Lhero_low
    andi r22,15
    tst r16
    breq .Lhero_high_color
    mov r19,r16
    andi r19,15
    swap r19
.Lhero_high_color:
    or r22,r19
.Lhero_low:
    mov r19,r0
    andi r19,15
    breq .Lhero_store
    andi r22,240
    tst r16
    breq .Lhero_low_color
    mov r19,r16
    andi r19,15
.Lhero_low_color:
    or r22,r19
#endif
.Lhero_store:
#if !GAUNTLET_TAS_COMPAT
    /* Inline the hot lookup, avoiding an RCALL/RET for each pixel pair. */
    mov r30,r22
    ldi r31,hi8(pair_encode)
    lpm r22,Z
#else
    call PairEncodeR22
#endif
    st X,r22
.Lhero_next:
#if GAUNTLET_TAS_COMPAT
    inc r18
    dec r25
    breq .Lhero_done
    rjmp .Lhero_pair
#else
    adiw r26,1
    dec r25
    breq .Lhero_done
    inc r18
    /* The pair offset is in 0..4: bit2 marks the next cache cell. */
    sbrs r18,2
    rjmp .Lhero_pair
.Lhero_next_destination:
    clr r18
    rjmp .Lhero_destination
#endif
.Lhero_done:
#if !GAUNTLET_TAS_COMPAT
    brts .Lhero_rows_next
#endif
    pop r29
    pop r28
    pop r15
    pop r14
    ret

#if !GAUNTLET_TAS_COMPAT
.section .text.ComposeHeroRows,"ax",@progbits
/* The common row kernel has no calls or BST/BLD instructions. SREG.T
 * selects this outer loop; interrupt handlers preserve the foreground SREG.
 * No I-bit change. Y is the source cursor across all sixteen/eight rows. */
.Lhero_rows_next:
    dec r12
    breq .Lhero_rows_done
    inc r13
    ldi r18,8
    cp r13,r18
    brlo .Lhero_rows_setup
    clr r13
    ldi r18,3
    add r10,r18
    adc r11,r1
    rjmp .Lhero_rows_setup
.Lhero_rows_done:
    in r28,0x3d
    in r29,0x3e
    ldi r30,10
    jmp __epilogue_restores__+16
.global ComposeHeroRows
.type ComposeHeroRows,@function
/* source r25:r24, slots r23:r22, fx r20, fy r18, flash r16, height r14.
 * Width remains sixteen pixels; all nine prepared background slots retain
 * their exact clipping/allocation semantics. Callee-saved inputs restored. */
ComposeHeroRows:
    tst r14
    brne .Lhero_rows_enter
    ret
.Lhero_rows_enter:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lhero_rows_saved))
    ldi r31,hi8(pm(.Lhero_rows_saved))
    jmp __prologue_saves__+16
.Lhero_rows_saved:
    mov r12,r14
    mov r13,r18
    mov r17,r20
    movw r10,r22
    movw r28,r24
    andi r20,1
    mov r0,r20
    set
.Lhero_rows_setup:
    movw r14,r10
    ldi r20,lo8(s240_cache)
    ldi r21,hi8(s240_cache)
    add r21,r13
    mov r18,r17
    lsr r18
    ldi r25,8
    add r25,r0
    clr r24
    rjmp .Lhero_destination
.size ComposeHeroRows,.-ComposeHeroRows
#endif

/* Foreground pair encoder: same 256-entry mapping as player_codec.h.
 * Custom ABI: r22 in/out; may clobber r0,r19,Z and flags; r1 is zero.
 * Default builds use the flash table. The TAS arithmetic starts row a at
 * a*(32-a), alternates orientation and rotates the final row's low nibble. */
.section .text.PairEncode,"ax",@progbits
.global PairEncode
PairEncode:
    mov r22,r24
    call PairEncodeR22
    mov r24,r22
    ret
.section .text.PairEncodeR22,"ax",@progbits
.global PairEncodeR22
PairEncodeR22:
#if !GAUNTLET_TAS_COMPAT
    mov r30,r22
    ldi r31,hi8(pair_encode)
    lpm r22,Z
    ret
#else
    mov r19,r22
    andi r19,15
    swap r22
    andi r22,15
    cpi r22,15
    brne .Lencode_normal
    subi r19,1
    brcc .Lencode_normal
    ldi r22,255
    ret
.Lencode_normal:
    cp r22,r19
    breq .Lencode_equal
    brlo .Lencode_upper
    sub r22,r19
    mov r30,r19
    lsl r22
    rjmp .Lencode_base
.Lencode_upper:
    sub r19,r22
    mov r30,r22
    lsl r19
    dec r19
    mov r22,r19
    rjmp .Lencode_base
.Lencode_equal:
    mov r30,r22
    clr r22
.Lencode_base:
    ldi r19,32
    sub r19,r30
    mul r19,r30
    add r22,r0
    clr r1
    ret
#endif

/* Triangular pair palette, with no per-entry index multiplication or SPI read. */
.section .text.PairLut,"ax",@progbits
.global PairLut
PairLut:
    push r28
    push r29
    movw r26,r24
    movw r28,r22
    ld r18,Y
    ldi r20,16
.Lpalette_outer:
    ld r19,Y+
    st X+,r19
    dec r20
    breq .Lpalette_done
    movw r30,r28
    mov r21,r20
.Lpalette_inner:
    st X+,r19
    ld r22,Z+
    st X+,r22
    dec r21
#if !GAUNTLET_TAS_COMPAT
    breq .Lpalette_outer
    st X+,r19
    ld r22,Z+
    st X+,r22
    dec r21
#endif
    brne .Lpalette_inner
    rjmp .Lpalette_outer
.Lpalette_done:
    st X,r18
    pop r29
    pop r28
    ret

/* Copy a still-uncomposited background tile, four bytes per cache row. */
.section .text.CopySpriteTile,"ax",@progbits
.global CopySpriteTile
CopySpriteTile:
    movw r26,r24
    movw r30,r22
    ldi r24,8
.Lcopy_tile:
    .rept 4
    ld r18,X+
    st Z+,r18
    .endr
    subi r26,lo8(-252)
    sbci r27,hi8(-252)
    subi r30,lo8(-252)
    sbci r31,hi8(-252)
    dec r24
    brne .Lcopy_tile
    ret

/* Foreground 8-row panorama stamp, preserving the original SPI writes.
 * address r25:r22, planar tile bytes r21:r20, width r18 (2/4),
 * mirror width r16 (0/2/4). Panorama stride134; mirrored columns at+128.
 * C calls this with scanout busy. Never changes interrupt/mixer state. */
.section .text.StampRows,"ax",@progbits
.global StampRows
StampRows:
    push r17
    movw r26,r20
    mov r20,r18
    ldi r17,8
.Lstamp_row:
    rcall .Lstamp_line
    tst r16
    breq .Lstamp_next
    subi r22,lo8(-128)
    sbci r23,hi8(-128)
    sbci r24,hh8(-128)
    mov r18,r16
    rcall .Lstamp_line
    mov r18,r20
    subi r22,lo8(128)
    sbci r23,hi8(128)
    sbci r24,hh8(128)
.Lstamp_next:
    adiw r26,2
    subi r22,lo8(-134)
    sbci r23,hi8(-134)
    sbci r24,hh8(-134)
    dec r17
    brne .Lstamp_row
    pop r17
    ret
.Lstamp_line:
    movw r30,r26
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r19,2
    out _SFR_IO_ADDR(SPDR),r19
    rcall .Lstamp_wait
    out _SFR_IO_ADDR(SPDR),r24
    rcall .Lstamp_wait
    out _SFR_IO_ADDR(SPDR),r23
    rcall .Lstamp_wait
    out _SFR_IO_ADDR(SPDR),r22
    rcall .Lstamp_wait
    mov r21,r18
.Lstamp_data:
    ld r19,Z+
    out _SFR_IO_ADDR(SPDR),r19
    /* Eight wait cycles plus count/source bookkeeping give at least sixteen
     * cycles between data writes at F_CPU/2. The final byte needs a tail wait
     * because it has no next iteration to supply those cycles. */
    desc_wait 12
    dec r21
    breq .Lstamp_end
    cpi r21,2
    brne .Lstamp_data
    adiw r30,14
    rjmp .Lstamp_data
.Lstamp_end:
    desc_wait 3
    sbi _SFR_IO_ADDR(PORTA),4
    ret

.Lstamp_wait:
    ldi r19,4
1:  dec r19
    brne 1b
    ret

/* Foreground memmove for the 30/31-byte descriptor rows. Both overlap
 * directions are valid; four-byte groups amortize the loop bookkeeping. */
.section .text.MoveDescriptors,"ax",@progbits
.global MoveDescriptors
MoveDescriptors:
    movw r26,r24
    movw r30,r22
    cp r26,r30
    cpc r27,r31
    brlo .Ldesc_forward
    add r26,r20
    adc r27,r1
    add r30,r20
    adc r31,r1
.Ldesc_reverse4:
    .rept 4
    ld r18,-Z
    st -X,r18
    .endr
    subi r20,4
    cpi r20,4
    brsh .Ldesc_reverse4
.Ldesc_reverse1:
    ld r18,-Z
    st -X,r18
    dec r20
    brne .Ldesc_reverse1
    ret
.Ldesc_forward:
    .rept 4
    ld r18,Z+
    st X+,r18
    .endr
    subi r20,4
    cpi r20,4
    brsh .Ldesc_forward
.Ldesc_forward1:
    ld r18,Z+
    st X+,r18
    dec r20
    brne .Ldesc_forward1
    ret

/* Which of two tiles contains nontransparent pixels in an eight-pixel row?
 * source r25:r24, fine X r22 (0..7), result r24 bits0/1. Packed nibbles.
 * This replaces shifted-pair probing; allocation still occurs left to right
 * on the first occupied row, before composition, including cache exhaustion. */
.section .text.ProjectileRowMask,"ax",@progbits
.global ProjectileRowMask
ProjectileRowMask:
    movw r30,r24
    ldi r18,8
    sub r18,r22
    ldi r20,4
    clr r24
.Lmask_pair:
    ld r19,Z+
    cpi r18,2
    brlo .Lmask_boundary
    subi r18,2
    tst r19
    breq .Lmask_next
    ori r24,1
    rjmp .Lmask_next
.Lmask_boundary:
    tst r18
    breq .Lmask_right
    clr r18
    mov r21,r19
    andi r21,240
    breq .Lmask_low
    ori r24,1
.Lmask_low:
    andi r19,15
.Lmask_right:
    tst r19
    breq .Lmask_next
    ori r24,2
.Lmask_next:
    dec r20
    brne .Lmask_pair
    ret

/* Restore the packed 12-bit sprite descriptor list. Cells r25:r24,
 * count r22 (1..26). Every cell is x:5, y:5, palette:2, low bits first.
 * Keep the shared middle byte for odd cells instead of recalculating offsets.
 * Only foreground descriptors change; cache pixels and the HUD are untouched. */
.section .text.RestoreSpriteCells,"ax",@progbits
.global RestoreSpriteCells
RestoreSpriteCells:
    movw r26,r24
    clr r21
.Lrestore_cell:
    tst r21
    brne .Lrestore_odd
    ld r18,X+
    ld r20,X+
    mov r19,r20
    andi r19,15
    rjmp .Lrestore_map
.Lrestore_odd:
    ld r19,X+
    mov r18,r19
    swap r18
    andi r18,240
    swap r20
    andi r20,15
    or r18,r20
    swap r19
    andi r19,15
.Lrestore_map:
    /* row-table byte offset = (cell >> 4) & 62 */
    mov r24,r18
    swap r24
    andi r24,14
    mov r25,r19
    swap r25
    andi r25,48
    or r24,r25
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r24
    adc r31,r1
    lpm r24,Z+
    lpm r25,Z
    movw r30,r24
    andi r18,31
    add r30,r18
    adc r31,r1
    lsr r19
    lsr r19
    ldi r24,hi8(s240_lut)
    add r19,r24
    st Z,r19
    ldi r24,1
    eor r21,r24
    dec r22
    brne .Lrestore_cell
    ret

/* Transfer 128 adjacent bytes in SPI bank1 to/from two 64-byte cache rows
 * separated by 256 bytes. address r25:r24, cache r23:r22, load r20.
 * Cache gaps contain live HUD/descriptor data and must never be written. */
.section .text.NesCachePair,"ax",@progbits
.global NesCachePair
NesCachePair:
    movw r26,r22
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r19,2
    tst r20
    breq 1f
    inc r19
1:  out _SFR_IO_ADDR(SPDR),r19
    desc_wait 18
    ldi r19,1
    out _SFR_IO_ADDR(SPDR),r19
    desc_wait 18
    out _SFR_IO_ADDR(SPDR),r25
    desc_wait 18
    out _SFR_IO_ADDR(SPDR),r24
    desc_wait 18
    ldi r18,64
    ldi r21,2
    tst r20
    breq .Lcache_write
    out _SFR_IO_ADDR(SPDR),r1
    desc_wait 18
.Lcache_read:
    in r19,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X+,r19
    dec r18
    breq .Lcache_read_gap
    desc_wait 12
    rjmp .Lcache_read
.Lcache_read_gap:
    dec r21
    breq .Lcache_end
    subi r26,lo8(-192)
    sbci r27,hi8(-192)
    ldi r18,64
    desc_wait 6
    rjmp .Lcache_read
.Lcache_write:
    ld r19,X+
    out _SFR_IO_ADDR(SPDR),r19
    dec r18
    breq .Lcache_write_gap
    desc_wait 12
    rjmp .Lcache_write
.Lcache_write_gap:
    dec r21
    breq .Lcache_end
    subi r26,lo8(-192)
    sbci r27,hi8(-192)
    ldi r18,64
    desc_wait 6
    rjmp .Lcache_write
.Lcache_end:
    desc_wait 12
    sbi _SFR_IO_ADDR(PORTA),4
    ret

/* Foreground ABI adapters; the kernel owns all SPI timing. */
.section .text.SpiReadSmall,"ax",@progbits
.global SpiReadSmall
SpiReadSmall:
    clr r19
    jmp SpiRamReadInto
.section .text.SpiWriteSmall,"ax",@progbits
.global SpiWriteSmall
SpiWriteSmall:
    clr r19
    jmp SpiRamWriteFrom

.section .text.SpiReadSmall0,"ax",@progbits
.global SpiReadSmall0
SpiReadSmall0:
    mov r18,r20
    clr r19
    movw r20,r22
    movw r22,r24
    ldi r24,0
    jmp SpiRamReadInto

.section .text.SpiReadSmall1,"ax",@progbits
.global SpiReadSmall1
SpiReadSmall1:
    mov r18,r20
    clr r19
    movw r20,r22
    movw r22,r24
    ldi r24,1
    jmp SpiRamReadInto

.section .text.SpiWriteSmall0,"ax",@progbits
.global SpiWriteSmall0
SpiWriteSmall0:
    mov r18,r20
    clr r19
    movw r20,r22
    movw r22,r24
    ldi r24,0
    jmp SpiRamWriteFrom

.section .text.SpiWriteSmall1,"ax",@progbits
.global SpiWriteSmall1
SpiWriteSmall1:
    mov r18,r20
    clr r19
    movw r20,r22
    movw r22,r24
    ldi r24,1
    jmp SpiRamWriteFrom

/* Low byte of 1<<bit, including zero for indices 8..255. */
.section .text.GameBit,"ax",@progbits
.global GameBit
GameBit:
    cpi r24,8
    brsh .Lbit_zero
    mov r18,r24
    ldi r24,1
    tst r18
    breq .Lbit_done
.Lbit_shift:
    lsl r24
    dec r18
    brne .Lbit_shift
.Lbit_done:
    ret
.Lbit_zero:
    clr r24
    ret

.section .text.SpiReadByte0,"ax",@progbits
.global SpiReadByte0
SpiReadByte0:
    movw r22,r24
    ldi r24,0
    jmp SpiRamReadU8

.section .text.SpiReadByte1,"ax",@progbits
.global SpiReadByte1
SpiReadByte1:
    movw r22,r24
    ldi r24,1
    jmp SpiRamReadU8

.section .text.SpiWriteByte0,"ax",@progbits
.global SpiWriteByte0
SpiWriteByte0:
    mov r20,r22
    movw r22,r24
    ldi r24,0
    jmp SpiRamWriteU8

.section .text.SpiWriteByte1,"ax",@progbits
.global SpiWriteByte1
SpiWriteByte1:
    mov r20,r22
    movw r22,r24
    ldi r24,1
    jmp SpiRamWriteU8
