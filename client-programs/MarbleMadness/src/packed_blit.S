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
 movw r22,r16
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
 add r30,r22
 adc r31,r23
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
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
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
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
 andi r18,240
 or r18,r19
 ldi r29,hi8(direct_pair_encode)
 rjmp .Lkey_ready
.Lhigh_transparent:
 cpi r18,255
 breq .Lpair_skip
 ld r28,X
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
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
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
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
 mov r28,r19
 ldi r29,hi8(direct_pair_keys)
 st Y,r18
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
 ldi r20,32
1:
 ld r18,X
 ldi r30,lo8(direct_glyph_decode)
 ldi r31,hi8(direct_glyph_decode)
 add r30,r18
 adc r31,r1
 lpm r0,Z
 st X+,r0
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
.Lencoded_opaque_pair:
#ifdef DIRECT_ODD_GLYPHS
 lpm r19,Z+
#else
 ld r19,Z+
#endif
 st X+,r19
 dec r20
 brne .Lencoded_opaque_pair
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
.size MmDirectBlitEncodedPart,.-MmDirectBlitEncodedPart
#endif
