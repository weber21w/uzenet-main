/* RGB-exact packed sprite composition; SRAM encode/reverse maps avoid searches. */
#include "config.h"
.macro sprite_load target, increment=0
#if defined(MM_SPRITES_SPI) && !defined(DIRECT_RAW_FLASH_CACHE)
 .if \increment
 ld \target,Z+
 .else
 ld \target,Z
 .endif
#else
 .if \increment
 lpm \target,Z+
 .else
 lpm \target,Z
 .endif
#endif
.endm
#ifdef DIRECT_RGB_REVERSE
/* r28 is a pair code. Recover the preserved palette nibble from its RGB byte.
 * RGB xor its high nibble indexes a collision-free 32-byte flash table. */
.macro pair_palette target, high=0, save=22
 .if \high
 ori r28,1
 .endif
 ldi r29,hi8(direct_pair_lut)
 ld \target,Y
 movw r\save,r30
 mov r30,\target
 swap r30
 andi r30,15
 eor r30,\target
 andi r30,31
 ori r30,lo8(direct_rgb_indices)
 ldi r31,hi8(direct_rgb_indices)
 lpm \target,Z
 movw r30,r\save
 .if \high
 swap \target
 .endif
.endm
#endif
.section .text.MmDirectBlitPart,"ax",@progbits
.global MmDirectBlitPart
.type MmDirectBlitPart,@function
MmDirectBlitPart:
#ifdef MM_SPRITES_SPI
 push r9
 mov r9,r20
#endif
 push r10
 push r11
 push r12
 push r13
 push r15
 push r28
 push r29
 mov r13,r18
 ldi r29,hi8(direct_pair_encode)
 movw r26,r22
#ifndef DIRECT_RGB_REVERSE
 movw r22,r16
#endif
 bst r20,7
 clr r18
 bld r18,0
 mov r15,r18
#ifdef MM_SPRITES_SPI
 andi r20,63
#else
 andi r20,127
#endif
 add r18,r20
 lsr r18
 ldi r21,4
 sub r21,r18
.Lrow:
#ifdef MM_SPRITES_SPI
 mov r18,r24
 inc r24
#else
 movw r30,r24
 lpm r18,Z+
 movw r24,r30
#endif
 ldi r19,4
 mul r18,r19
 movw r30,r0
 clr r1
#ifdef DIRECT_RGB_REVERSE
 add r30,r16
 adc r31,r17
#else
 add r30,r22
 adc r31,r23
#endif
 mov r18,r14
 lsr r18
 add r30,r18
 adc r31,r1
 mov r18,r14
 andi r18,1
 mov r11,r18
 mov r10,r20
 tst r15
 breq .Lprefix_done
 sprite_load r18
 sbrc r11,0
 swap r18
 andi r18,15
 cpi r18,15
 breq .Lprefix_skip
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,0,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
#endif
 swap r18
 or r18,r19
 rcall .Lwrite_key
.Lprefix_skip:
 adiw r26,1
 sbrc r11,0
 adiw r30,1
 ldi r19,1
 eor r11,r19
 dec r10
.Lprefix_done:
 mov r12,r10
 lsr r12
#ifdef MM_SPRITES_SPI
 brne .Lhas_pairs
 rjmp .Lsuffix
.Lhas_pairs:
#else
 breq .Lsuffix
#endif
#ifdef MM_SPRITES_SPI
 sbrc r9,6
 rjmp .Lopaque_pair
#endif
 rjmp .Lpair
#ifdef MM_SPRITES_SPI
/* Every opaque source pair, at both pixel parities, is a fixed palette key. */
.Lopaque_pair:
 sprite_load r18,1
 sbrs r11,0
 rjmp .Lopaque_ready
 swap r18
 andi r18,15
 sprite_load r19
 swap r19
 andi r19,240
 or r18,r19
.Lopaque_ready:
 mov r28,r18
 ld r19,Y
 st X+,r19
 dec r12
 brne .Lopaque_pair
 rjmp .Lsuffix
#endif
.Llow_transparent:
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,0,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
#endif
 andi r18,240
 or r18,r19
 ldi r29,hi8(direct_pair_encode)
 rjmp .Lkey_ready
.Lhigh_transparent:
 cpi r18,255
 breq .Lpair_skip
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,1,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
#endif
 andi r18,15
 or r18,r19
 ldi r29,hi8(direct_pair_encode)
 rjmp .Lkey_ready
.Lpair_skip:
 adiw r26,1
 rjmp .Lpair_next
.Lpair:
 sprite_load r18,1
 sbrs r11,0
 rjmp .Lsource_ready
 swap r18
 andi r18,15
 sprite_load r19
 swap r19
 andi r19,240
 or r18,r19
.Lsource_ready:
 mov r28,r18
 ld r19,Y
 cpi r19,255
 brne .Lpair_store
 cpi r18,240
 brsh .Lhigh_transparent
 mov r19,r18
 andi r19,15
 cpi r19,15
 breq .Llow_transparent
 rcall .Lallocate
 rjmp .Lpair_store
.Lkey_ready:
 mov r28,r18
 ld r19,Y
 cpi r19,255
 breq .Lpair_new
.Lpair_store:
 st X+,r19
.Lpair_next:
 dec r12
 brne .Lpair
.Lsuffix:
 sbrs r10,0
 rjmp .Lrow_done
 sprite_load r18
 sbrc r11,0
 swap r18
 andi r18,15
 cpi r18,15
 breq .Lrow_done
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,1,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
#endif
 or r18,r19
 rcall .Lwrite_key
.Lrow_done:
 add r26,r21
 adc r27,r1
 dec r13
 breq .Ldone
 rjmp .Lrow
.Ldone:
 pop r29
 pop r28
 pop r15
 pop r13
 pop r12
 pop r11
 pop r10
#ifdef MM_SPRITES_SPI
 pop r9
#endif
 ret
.Lpair_new:
 rcall .Lallocate
 rjmp .Lpair_store
.Lwrite_key:
 mov r28,r18
 ldi r29,hi8(direct_pair_encode)
 ld r19,Y
 cpi r19,255
 brne .Ledge_store
 rcall .Lallocate
.Ledge_store:
 st X,r19
 ret
.Lallocate:
 lds r19,direct_pair_count
 cpi r19,128
 brlo .Ladmit
 ldi r19,1
 sts direct_overflow,r19
 clr r19
 ret
.Ladmit:
 mov r0,r19
 inc r0
 sts direct_pair_count,r0
 lsl r19
 st Y,r19
#ifndef DIRECT_RGB_REVERSE
 mov r28,r19
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 st Y,r18
#ifdef DIRECT_COMPACT_KEYS
 mov r28,r19
#endif
#else
 mov r28,r19
#endif
 ldi r29,hi8(direct_pair_lut)
 push r30
 push r31
 push r19
 mov r19,r18
 andi r19,15
 ldi r30,lo8(direct_color_palette)
 ldi r31,hi8(direct_color_palette)
 add r30,r19
 adc r31,r1
 lpm r0,Z
 st Y+,r0
 swap r18
 andi r18,15
 ldi r30,lo8(direct_color_palette)
 ldi r31,hi8(direct_color_palette)
 add r30,r18
 adc r31,r1
 lpm r0,Z
 st Y,r0
 pop r19
 pop r31
 pop r30
 ldi r29,hi8(direct_pair_encode)
 ret
.size MmDirectBlitPart,.-MmDirectBlitPart

#ifdef DIRECT_ENCODED_GLYPHS
.section .text.MmDirectDecodeTile,"ax",@progbits
.global MmDirectDecodeTile
.type MmDirectDecodeTile,@function
MmDirectDecodeTile:
 movw r26,r24
 ldi r20,16
1:
.rept 2
 ld r18,X
 ldi r30,lo8(direct_glyph_decode)
 ldi r31,hi8(direct_glyph_decode)
 add r30,r18
 adc r31,r1
 lpm r0,Z
 st X+,r0
.endr
 dec r20
 brne 1b
 ret
.size MmDirectDecodeTile,.-MmDirectDecodeTile
/* Even pixel boundaries admit direct opaque pair codes. Odd byte codes
   represent one transparent nibble (or63 for two); only those need merging.
   The renderer decodes to the general path for odd pixel boundaries. */
.section .text.MmDirectBlitEncodedPart,"ax",@progbits
.global MmDirectBlitEncodedPart
.type MmDirectBlitEncodedPart,@function
MmDirectBlitEncodedPart:
 push r12
 push r13
 push r28
 push r29
 mov r13,r18
 mov r25,r20
#ifdef DIRECT_ODD_GLYPHS
 andi r20,31
#else
 andi r20,63
#endif
 mov r12,r20
 lsr r12
 ldi r21,4
 sub r21,r12
 movw r26,r22
#ifndef DIRECT_ODD_GLYPHS
 mov r23,r25
#endif
#ifdef DIRECT_ODD_GLYPHS
 mov r23,r21
 sbrc r25,5
 inc r23
 mov r19,r24
#endif
 movw r30,r16
 lsl r24
 lsl r24
#ifdef DIRECT_ODD_GLYPHS
 sbrc r25,5
 add r24,r19
#endif
 add r30,r24
 adc r31,r1
 mov r18,r14
 lsr r18
 add r30,r18
 adc r31,r1
 ldi r29,hi8(direct_pair_encode)
 sbrc r25,6
 rjmp .Lencoded_opaque_row
.Lencoded_row:
 mov r20,r12
.Lencoded_pair:
#ifdef DIRECT_ODD_GLYPHS
 lpm r19,Z+
#else
 sbrc r23,7
 lpm r19,Z+
 sbrs r23,7
 ld r19,Z+
#endif
 sbrs r19,0
 rjmp .Lencoded_store
 cpi r19,63
 breq .Lencoded_skip
 mov r18,r19
 lsr r18
 lsr r18
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 sbrc r19,1
 ori r28,1
 pair_palette r28,0,24
 sbrs r19,1
 rjmp .Lencoded_low_transparent
 swap r28
 or r18,r28
 rjmp .Lencoded_key
.Lencoded_low_transparent:
 swap r18
 or r18,r28
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r25,Y
 sbrs r19,1
 rjmp .Lencoded_low_transparent
 andi r25,240
 or r18,r25
 rjmp .Lencoded_key
.Lencoded_low_transparent:
 swap r18
 andi r25,15
 or r18,r25
#endif
.Lencoded_key:
 mov r28,r18
 ldi r29,hi8(direct_pair_encode)
 ld r19,Y
 cpi r19,255
 brne .Lencoded_store
 rcall .Lallocate
.Lencoded_store:
 st X+,r19
.Lencoded_next:
 dec r20
 brne .Lencoded_pair
 add r26,r21
 adc r27,r1
#ifdef DIRECT_ODD_GLYPHS
 add r30,r23
#else
 add r30,r21
#endif
 adc r31,r1
 dec r13
 brne .Lencoded_row
.Lencoded_done:
 pop r29
 pop r28
 pop r13
 pop r12
 ret
.Lencoded_skip:
 adiw r26,1
 rjmp .Lencoded_next
.Lencoded_opaque_row:
 mov r20,r12
#ifndef DIRECT_ODD_GLYPHS
 sbrc r23,7
 rjmp .Lencoded_flash_opaque_pair
#endif
.Lencoded_opaque_pair:
#ifdef DIRECT_ODD_GLYPHS
 lpm r19,Z+
#else
 ld r19,Z+
#endif
 st X+,r19
 dec r20
 brne .Lencoded_opaque_pair
.Lencoded_opaque_advance:
 add r26,r21
 adc r27,r1
#ifdef DIRECT_ODD_GLYPHS
 add r30,r23
#else
 add r30,r21
#endif
 adc r31,r1
 dec r13
 brne .Lencoded_opaque_row
 rjmp .Lencoded_done
#ifndef DIRECT_ODD_GLYPHS
.Lencoded_flash_opaque_pair:
 lpm r19,Z+
 st X+,r19
 dec r20
 brne .Lencoded_flash_opaque_pair
 rjmp .Lencoded_opaque_advance
#endif
.size MmDirectBlitEncodedPart,.-MmDirectBlitEncodedPart
#endif

#ifdef DIRECT_FLASH_RAW_ROWS
/* Four-bit cached rows stay in FLASH at both pixel parities. Only the
 * eight row IDs and needed source bytes are read; no staging or decode. */
.section .text.MmDirectBlitFlashRowsPart,"ax",@progbits
.global MmDirectBlitFlashRowsPart
.type MmDirectBlitFlashRowsPart,@function
MmDirectBlitFlashRowsPart:
#ifdef MM_SPRITES_SPI
 push r9
 mov r9,r20
#endif
 push r10
 push r11
 push r12
 push r13
 push r15
 push r28
 push r29
 mov r13,r18
 ldi r29,hi8(direct_pair_encode)
 movw r26,r22
#ifndef DIRECT_RGB_REVERSE
 movw r22,r16
#endif
 bst r20,7
 clr r18
 bld r18,0
 mov r15,r18
#ifdef MM_SPRITES_SPI
 andi r20,31
#else
 andi r20,127
#endif
 add r18,r20
 lsr r18
 ldi r21,4
 sub r21,r18
.Lflash_row:
 /* r16 is the glyph's eight-byte row-ID sequence. */
 movw r30,r16
 add r30,r24
 adc r31,r1
 inc r24
 lpm r18,Z
 ldi r19,4
 mul r18,r19
 ldi r30,lo8(direct_flash_rows_a)
 ldi r31,hi8(direct_flash_rows_a)
 sbrs r9,5
 rjmp .Lflash_bank_ready
 ldi r30,lo8(direct_flash_rows_b)
 ldi r31,hi8(direct_flash_rows_b)
.Lflash_bank_ready:
 add r30,r0
 adc r31,r1
 clr r1
 mov r18,r14
 lsr r18
 add r30,r18
 adc r31,r1
 mov r18,r14
 andi r18,1
 mov r11,r18
 mov r10,r20
 tst r15
 breq .Lflash_prefix_done
 lpm r18,Z
 sbrc r11,0
 swap r18
 andi r18,15
 cpi r18,15
 breq .Lflash_prefix_skip
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,0,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
#endif
 swap r18
 or r18,r19
 rcall .Lflash_write_key
.Lflash_prefix_skip:
 adiw r26,1
 sbrc r11,0
 adiw r30,1
 ldi r19,1
 eor r11,r19
 dec r10
.Lflash_prefix_done:
 mov r12,r10
 lsr r12
#ifdef MM_SPRITES_SPI
 brne .Lflash_has_pairs
 rjmp .Lflash_suffix
.Lflash_has_pairs:
#else
 breq .Lflash_suffix
#endif
#ifdef MM_SPRITES_SPI
 sbrc r9,6
 rjmp .Lflash_opaque_pair
#endif
 rjmp .Lflash_pair
#ifdef MM_SPRITES_SPI
/* Every opaque source pair, at both pixel parities, is a fixed palette key. */
.Lflash_opaque_pair:
 lpm r18,Z+
 sbrs r11,0
 rjmp .Lflash_opaque_ready
 swap r18
 andi r18,15
 lpm r19,Z
 swap r19
 andi r19,240
 or r18,r19
.Lflash_opaque_ready:
 mov r28,r18
 ld r19,Y
 st X+,r19
 dec r12
 brne .Lflash_opaque_pair
 rjmp .Lflash_suffix
#endif
.Lflash_low_transparent:
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,0,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
#endif
 andi r18,240
 or r18,r19
 ldi r29,hi8(direct_pair_encode)
 rjmp .Lflash_key_ready
.Lflash_high_transparent:
 cpi r18,255
 breq .Lflash_pair_skip
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,1,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
#endif
 andi r18,15
 or r18,r19
 ldi r29,hi8(direct_pair_encode)
 rjmp .Lflash_key_ready
.Lflash_pair_skip:
 adiw r26,1
 rjmp .Lflash_pair_next
.Lflash_pair:
 lpm r18,Z+
 sbrs r11,0
 rjmp .Lflash_source_ready
 swap r18
 andi r18,15
 lpm r19,Z
 swap r19
 andi r19,240
 or r18,r19
.Lflash_source_ready:
 mov r28,r18
 ld r19,Y
 cpi r19,255
 brne .Lflash_pair_store
 cpi r18,240
 brsh .Lflash_high_transparent
 mov r19,r18
 andi r19,15
 cpi r19,15
 breq .Lflash_low_transparent
 rcall .Lallocate
 rjmp .Lflash_pair_store
.Lflash_key_ready:
 mov r28,r18
 ld r19,Y
 cpi r19,255
 breq .Lflash_pair_new
.Lflash_pair_store:
 st X+,r19
.Lflash_pair_next:
 dec r12
 brne .Lflash_pair
.Lflash_suffix:
 sbrs r10,0
 rjmp .Lflash_row_done
 lpm r18,Z
 sbrc r11,0
 swap r18
 andi r18,15
 cpi r18,15
 breq .Lflash_row_done
 ld r28,X
#ifdef DIRECT_RGB_REVERSE
 pair_palette r19,1,22
#else
#ifdef DIRECT_COMPACT_KEYS
 lsr r28
 ori r28,lo8(direct_pair_keys)
#endif
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
#endif
 or r18,r19
 rcall .Lflash_write_key
.Lflash_row_done:
 add r26,r21
 adc r27,r1
 dec r13
 breq .Lflash_done
 rjmp .Lflash_row
.Lflash_done:
 pop r29
 pop r28
 pop r15
 pop r13
 pop r12
 pop r11
 pop r10
#ifdef MM_SPRITES_SPI
 pop r9
#endif
 ret
.Lflash_pair_new:
 rcall .Lallocate
 rjmp .Lflash_pair_store
.Lflash_write_key:
 mov r28,r18
 ldi r29,hi8(direct_pair_encode)
 ld r19,Y
 cpi r19,255
 brne .Lflash_edge_store
 rcall .Lallocate
.Lflash_edge_store:
 st X,r19
 ret
.size MmDirectBlitFlashRowsPart,.-MmDirectBlitFlashRowsPart
#endif
