; ============================================================================
; Ultra-Fast Mode 74 4bpp Sprite Compositor for Adventures of Lolo (ATmega644)
; Incorporates DigDug-inspired 4bpp blitter optimizations:
;   1. Lolo_BlitFreshAligned / FlipX : Single-pass fused ROM-BG + Sprite blit
;      (never reads BG Flash or SRAM for opaque sprite pixel pairs!)
;   2. Lolo_OverlayOddX              : Fast AVR ASM odd-X horizontal row blitter
;      (nibble-shift 4bpp rows in registers — ~8x faster than C pixel fallback!)
;   3. Lolo_VramRestoreAsm           : Tight reverse AVR ASM VRAM restore loop
;   4. Lolo_CopyBg32 / Lolo_Overlay32 / FlipX / Span : Reuse-tile fast paths
; ============================================================================

#include "../src/kconf.h"

.section .text

; ----------------------------------------------------------------------------
; void Lolo_VramRestoreAsm(uint8_t count)
;   r24 = count (1..M74_MAX_RAMTILES)
; Restores M74_VRAM[RT_VOFF[i]] = RT_ORIG[i] in reverse order (~11 cyc/tile).
; Uses only call-clobbered registers (r18..r27, r30..r31).
; ----------------------------------------------------------------------------
.global Lolo_VramRestoreAsm
Lolo_VramRestoreAsm:
	tst   r24
	breq  .Lvr_done
	; Z = &RT_ORIG[count] = M74_RTLIST_OFF + 2*M74_MAX_RAMTILES + count
	ldi   r30, lo8(M74_RTLIST_OFF + (M74_MAX_RAMTILES * 2))
	ldi   r31, hi8(M74_RTLIST_OFF + (M74_MAX_RAMTILES * 2))
	add   r30, r24
	adc   r31, r1
	; Y-free: use r23:r22 as pointer to &RT_VOFF[count] = M74_RTLIST_OFF + 2*count
	mov   r22, r24
	lsl   r22
	clr   r23
	subi  r22, lo8(-(M74_RTLIST_OFF))
	sbci  r23, hi8(-(M74_RTLIST_OFF))
.Lvr_loop:
	movw  r26, r22          ; X = &RT_VOFF[i+1]
	ld    r21, -X           ; hi(voff)
	ld    r20, -X           ; lo(voff)
	movw  r22, r26          ; save &RT_VOFF[i]
	movw  r26, r20          ; X = voff
	subi  r26, lo8(-(M74_VRAM_OFF))
	sbci  r27, hi8(-(M74_VRAM_OFF))
	ld    r18, -Z           ; orig tile
	st    X,   r18
	dec   r24
	brne  .Lvr_loop
.Lvr_done:
	ret

; ----------------------------------------------------------------------------
; void Lolo_CopyBg32(uint8_t *dst, const uint8_t *bg_progmem)
;   r25:r24 = dst (SRAM)
;   r23:r22 = bg  (PROGMEM)
; Copies 32 bytes (one 4bpp 8x8 tile) from Flash to SRAM in ~190 cycles.
; ----------------------------------------------------------------------------
.global Lolo_CopyBg32
Lolo_CopyBg32:
	movw  r26, r24          ; X = dst
	movw  r30, r22          ; Z = bg
	ldi   r18, 8
1:
	lpm   r0,  Z+
	st    X+,  r0
	lpm   r0,  Z+
	st    X+,  r0
	lpm   r0,  Z+
	st    X+,  r0
	lpm   r0,  Z+
	st    X+,  r0
	dec   r18
	brne  1b
	ret

.extern g_blit_remap

; ----------------------------------------------------------------------------
; Helper: remap nibbles of r18 using r0 = g_blit_remap (hi=from, lo=to).
; Entry .Lremap_r18 loads r0; entry .Lremap_r18_r0 assumes r0 already loaded != 0.
; Clobbers ONLY r0 and r19!
; ----------------------------------------------------------------------------
.Lremap_r18:
	lds   r0,  g_blit_remap
	tst   r0
	breq  .Lrm_done
.Lremap_r18_r0:
	mov   r19, r18
	eor   r19, r0
	andi  r19, 0xF0
	brne  .Lrm_lo
	andi  r18, 0x0F
	mov   r19, r0
	swap  r19
	andi  r19, 0xF0
	or    r18, r19
.Lrm_lo:
	mov   r19, r0
	swap  r19
	eor   r19, r18
	andi  r19, 0x0F
	brne  .Lrm_done
	andi  r18, 0xF0
	mov   r19, r0
	andi  r19, 0x0F
	or    r18, r19
.Lrm_done:
	ret

; ----------------------------------------------------------------------------
; void Lolo_BlitFreshAligned(uint8_t *dst, const uint8_t *bg, const uint8_t *sp)
;   r25:r24 = dst (SRAM, 32 B fresh RAM tile)
;   r23:r22 = bg  (PROGMEM 4bpp BG tile)
;   r21:r20 = sp  (PROGMEM 4bpp sprite tile)
; DigDug-style single-pass fused BG+Sprite blit: opaque pairs store directly
; without ever reading BG Flash or SRAM! (~380 cyc vs ~630 cyc two-pass!)
; ----------------------------------------------------------------------------
.global Lolo_BlitFreshAligned
Lolo_BlitFreshAligned:
	lds   r0,  g_blit_remap
	movw  r26, r24          ; X = dst
	sub   r22, r26          ; r23:r22 = bg - dst (constant address delta!)
	sbc   r23, r27
	movw  r30, r20          ; Z = sp
	ldi   r24, 32           ; 32 bytes
.Lbfa_loop:
	lpm   r18, Z+
	tst   r18
	breq  .Lbfa_bg          ; both transparent -> copy BG byte
	tst   r0
	breq  .+2
	rcall .Lremap_r18_r0
	cpi   r18, 0x10
	brcs  .Lbfa_hi0         ; hi transparent, lo opaque
	mov   r19, r18
	andi  r19, 0x0F
	breq  .Lbfa_lo0         ; hi opaque, lo transparent
	st    X+,  r18          ; both opaque -> direct store, zero BG read!
	dec   r24
	brne  .Lbfa_loop
	ret
.Lbfa_bg:
	movw  r20, r30          ; save sp
	movw  r30, r26
	add   r30, r22
	adc   r31, r23
	lpm   r18, Z
	movw  r30, r20          ; restore sp
	st    X+,  r18
	dec   r24
	brne  .Lbfa_loop
	ret
.Lbfa_hi0:
	movw  r20, r30
	movw  r30, r26
	add   r30, r22
	adc   r31, r23
	lpm   r19, Z
	movw  r30, r20
	andi  r19, 0xF0
	or    r18, r19
	st    X+,  r18
	dec   r24
	brne  .Lbfa_loop
	ret
.Lbfa_lo0:
	movw  r20, r30
	movw  r30, r26
	add   r30, r22
	adc   r31, r23
	lpm   r19, Z
	movw  r30, r20
	andi  r19, 0x0F
	or    r18, r19
	st    X+,  r18
	dec   r24
	brne  .Lbfa_loop
	ret

; ----------------------------------------------------------------------------
; void Lolo_BlitFreshAlignedFlipX(uint8_t *dst, const uint8_t *bg, const uint8_t *sp)
;   r25:r24 = dst (SRAM)
;   r23:r22 = bg  (PROGMEM)
;   r21:r20 = sp  (PROGMEM)
; Single-pass fused BG+Sprite horizontally flipped blit!
; ----------------------------------------------------------------------------
.global Lolo_BlitFreshAlignedFlipX
Lolo_BlitFreshAlignedFlipX:
	lds   r0,  g_blit_remap
	movw  r26, r24          ; X = dst
	sub   r22, r26          ; r23:r22 = bg - dst
	sbc   r23, r27
	movw  r24, r20          ; r25:r24 = sp row cursor
	adiw  r24, 4            ; point past end of row 0
	ldi   r20, 8            ; 8 rows
.Lbfx_row:
	ldi   r21, 4            ; 4 bytes/row
.Lbfx_byte:
	sbiw  r24, 1
	movw  r30, r24
	lpm   r18, Z
	tst   r18
	breq  .Lbfx_bg
	swap  r18               ; mirror left/right nibbles
	tst   r0
	breq  .+2
	rcall .Lremap_r18_r0
	cpi   r18, 0x10
	brcs  .Lbfx_hi0
	mov   r19, r18
	andi  r19, 0x0F
	breq  .Lbfx_lo0
	st    X+,  r18
	rjmp  .Lbfx_next
.Lbfx_bg:
	movw  r30, r26
	add   r30, r22
	adc   r31, r23
	lpm   r18, Z
	st    X+,  r18
	rjmp  .Lbfx_next
.Lbfx_hi0:
	movw  r30, r26
	add   r30, r22
	adc   r31, r23
	lpm   r19, Z
	andi  r19, 0xF0
	or    r18, r19
	st    X+,  r18
	rjmp  .Lbfx_next
.Lbfx_lo0:
	movw  r30, r26
	add   r30, r22
	adc   r31, r23
	lpm   r19, Z
	andi  r19, 0x0F
	or    r18, r19
	st    X+,  r18
.Lbfx_next:
	dec   r21
	brne  .Lbfx_byte
	adiw  r24, 8            ; next row end
	dec   r20
	brne  .Lbfx_row
	ret

; ----------------------------------------------------------------------------
; void Lolo_Overlay32(uint8_t *dst, const uint8_t *sp_progmem, uint8_t count)
;   r25:r24 = dst   (SRAM)
;   r23:r22 = sp    (PROGMEM)
;   r20     = count (1..32 bytes)
; Composites 4bpp sprite bytes (nibble 0 = transparent) over dst (~430 cyc/32B).
; ----------------------------------------------------------------------------
.global Lolo_Overlay32
Lolo_Overlay32:
	lds   r0,  g_blit_remap
	movw  r26, r24          ; X = dst
	movw  r30, r22          ; Z = sp
1:
	lpm   r18, Z+
	tst   r18
	breq  5f
	tst   r0
	breq  .+2
	rcall .Lremap_r18_r0
	cpi   r18, 0x10         ; hi nibble == 0 iff r18 < 0x10 (since r18 != 0)
	brcs  2f
	mov   r19, r18
	andi  r19, 0x0F
	breq  3f
	st    X+,  r18          ; both pixels opaque -> direct store!
	dec   r20
	brne  1b
	ret
2:                          ; hi transparent, lo opaque
	ld    r19, X
	andi  r19, 0xF0
	or    r18, r19
	st    X+,  r18
	dec   r20
	brne  1b
	ret
3:                          ; hi opaque, lo transparent
	ld    r19, X
	andi  r19, 0x0F
	or    r18, r19
	st    X+,  r18
	dec   r20
	brne  1b
	ret
5:                          ; both pixels transparent -> skip!
	adiw  r26, 1
	dec   r20
	brne  1b
	ret

; ----------------------------------------------------------------------------
; void Lolo_Overlay32FlipX(uint8_t *dst, const uint8_t *sp_progmem, uint8_t rows)
;   r25:r24 = dst  (SRAM)
;   r23:r22 = sp   (PROGMEM, start of first row)
;   r20     = rows (1..8)
; Composites horizontally flipped 4bpp sprite rows over dst (~510 cyc/8 rows).
; ----------------------------------------------------------------------------
.global Lolo_Overlay32FlipX
Lolo_Overlay32FlipX:
	lds   r0,  g_blit_remap
	movw  r26, r24          ; X = dst
	movw  r30, r22          ; Z = sp
	adiw  r30, 4            ; Z points just past end of row 0
	ldi   r21, 4            ; inner byte counter per row
1:
	sbiw  r30, 1
	lpm   r18, Z
	tst   r18
	breq  5f
	swap  r18               ; horizontal mirror swaps left/right pixel nibbles!
	tst   r0
	breq  .+2
	rcall .Lremap_r18_r0
	cpi   r18, 0x10
	brcs  2f
	mov   r19, r18
	andi  r19, 0x0F
	breq  3f
	st    X+,  r18
	rjmp  6f
2:
	ld    r19, X
	andi  r19, 0xF0
	or    r18, r19
	st    X+,  r18
	rjmp  6f
3:
	ld    r19, X
	andi  r19, 0x0F
	or    r18, r19
	st    X+,  r18
	rjmp  6f
5:
	adiw  r26, 1
6:
	dec   r21
	brne  1b
	adiw  r30, 8            ; advance from row start to end of next row (+4 +4)
	ldi   r21, 4
	dec   r20
	brne  1b
	ret

; ----------------------------------------------------------------------------
; void Lolo_OverlaySpan(uint8_t *dst, const uint8_t *sp_progmem, uint8_t nbytes, uint8_t flipx)
;   r25:r24 = dst    (SRAM, row start + byte offset)
;   r23:r22 = sp     (PROGMEM: left byte if !flipx, or rightmost byte if flipx)
;   r20     = nbytes (1..3 bytes per row across 8 rows, stride 4 in dst & sp)
;   r18     = flipx  (0 or 1)
; Fast byte-aligned horizontal shift overlay for all 8 rows (Path 3)!
; ----------------------------------------------------------------------------
.global Lolo_OverlaySpan
Lolo_OverlaySpan:
	push  r16
	push  r17
	lds   r0,  g_blit_remap
	movw  r26, r24          ; X = dst
	movw  r30, r22          ; Z = sp
	ldi   r16, 4
	sub   r16, r20          ; dst row advance = 4 - nbytes
	ldi   r17, 8            ; 8 rows
	tst   r18
	brne  fx_row

; --- Normal (non-flipped) 8 rows ---
nf_row:
	mov   r21, r20          ; byte count
nf_byte:
	lpm   r18, Z+
	tst   r18
	breq  nf_skip
	tst   r0
	breq  .+2
	rcall .Lremap_r18_r0
	cpi   r18, 0x10
	brcs  nf_hi0
	mov   r19, r18
	andi  r19, 0x0F
	breq  nf_lo0
	st    X+,  r18
	rjmp  nf_next
nf_hi0:
	ld    r19, X
	andi  r19, 0xF0
	or    r18, r19
	st    X+,  r18
	rjmp  nf_next
nf_lo0:
	ld    r19, X
	andi  r19, 0x0F
	or    r18, r19
	st    X+,  r18
	rjmp  nf_next
nf_skip:
	adiw  r26, 1
nf_next:
	dec   r21
	brne  nf_byte
	add   r26, r16          ; dst += (4 - nbytes)
	adc   r27, r1
	add   r30, r16          ; sp  += (4 - nbytes)
	adc   r31, r1
	dec   r17
	brne  nf_row
	pop   r17
	pop   r16
	ret

; --- Flipped-X 8 rows (sp starts on rightmost byte of span, walks backward) ---
fx_row:
	ldi   r22, 4
	add   r22, r20          ; sp advance from end of backward span to next row's rightmost byte
fx_row_loop:
	mov   r21, r20
fx_byte:
	lpm   r18, Z
	sbiw  r30, 1
	tst   r18
	breq  fx_skip
	swap  r18
	tst   r0
	breq  .+2
	rcall .Lremap_r18_r0
	cpi   r18, 0x10
	brcs  fx_hi0
	mov   r19, r18
	andi  r19, 0x0F
	breq  fx_lo0
	st    X+,  r18
	rjmp  fx_next
fx_hi0:
	ld    r19, X
	andi  r19, 0xF0
	or    r18, r19
	st    X+,  r18
	rjmp  fx_next
fx_lo0:
	ld    r19, X
	andi  r19, 0x0F
	or    r18, r19
	st    X+,  r18
	rjmp  fx_next
fx_skip:
	adiw  r26, 1
fx_next:
	dec   r21
	brne  fx_byte
	add   r26, r16          ; dst += (4 - nbytes)
	adc   r27, r1
	add   r30, r22          ; sp  += (4 + nbytes)
	adc   r31, r1
	dec   r17
	brne  fx_row_loop
	pop   r17
	pop   r16
	ret

; ----------------------------------------------------------------------------
; Helper: merge 4bpp byte r18 into *X and advance X+ (clobbers r19)
; ----------------------------------------------------------------------------
.Lmerge_x:
	tst   r18
	breq  .Lmx_skip
	rcall .Lremap_r18
	cpi   r18, 0x10
	brcs  .Lmx_hi0
	mov   r19, r18
	andi  r19, 0x0F
	breq  .Lmx_lo0
	st    X+,  r18
	ret
.Lmx_hi0:
	ld    r19, X
	andi  r19, 0xF0
	or    r18, r19
	st    X+,  r18
	ret
.Lmx_lo0:
	ld    r19, X
	andi  r19, 0x0F
	or    r18, r19
	st    X+,  r18
	ret
.Lmx_skip:
	adiw  r26, 1
	ret

; ----------------------------------------------------------------------------
; void Lolo_OverlayOddX(uint8_t *dst_l, uint8_t *dst_r, const uint8_t *sp,
;                       uint8_t bo_flags)
;   r25:r24 = dst_l    (SRAM left RAM tile, non-NULL)
;   r23:r22 = dst_r    (SRAM right RAM tile, non-NULL)
;   r21:r20 = sp       (PROGMEM 8x8 4bpp sprite tile)
;   r18     = bo_flags ((ox >> 1) in bits 0..1; flipx in bit 7)
; Fast AVR ASM nibble-shifted 4bpp horizontal blit across all 8 rows!
; Every row loads 4 sprite bytes (swapping if flipx), produces the 5 shifted
; 4bpp destination bytes [0,p0], [p1,p2], [p3,p4], [p5,p6], [p7,0], and
; merges them directly into dst_l[bo..3] and dst_r[0..bo]. (~8x faster than C!)
; ----------------------------------------------------------------------------
.global Lolo_OverlayOddX
Lolo_OverlayOddX:
	push  r12
	push  r13
	push  r14
	push  r15
	push  r16
	push  r17
	push  r28
	push  r29

	mov   r17, r18          ; r17 bit 7 = flipx
	andi  r18, 0x03         ; r18 = bo (0..3)
	; r29:r28 (Y) = dst_l + bo
	movw  r28, r24
	add   r28, r18
	adc   r29, r1
	; r15:r14 = dst_r
	movw  r14, r22
	; Z = sp
	movw  r30, r20
	; r20 = left_bytes = 4 - bo (1..4 bytes written to dst_l per row)
	ldi   r20, 4
	sub   r20, r18
	ldi   r25, 8            ; 8 rows

.Lox_row:
	; Load 4 logical row bytes into r12, r13, r22, r23 ([p0,p1]..[p6,p7])
	sbrs  r17, 7
	rjmp  .Lox_load_nf
	; Flipped-X: read reversed and swap nibbles!
	lpm   r23, Z+
	swap  r23
	lpm   r22, Z+
	swap  r22
	lpm   r13, Z+
	swap  r13
	lpm   r12, Z+
	swap  r12
	rjmp  .Lox_shift
.Lox_load_nf:
	lpm   r12, Z+
	lpm   r13, Z+
	lpm   r22, Z+
	lpm   r23, Z+

.Lox_shift:
	; Build 5 shifted bytes in registers:
	;   r0  = [0,  p0] = r12 >> 4
	;   r24 = [p1, p2] = ((r12 & 0x0F) << 4) | (r13 >> 4)
	;   r21 = [p3, p4] = ((r13 & 0x0F) << 4) | (r22 >> 4)
	;   r16 = [p5, p6] = ((r22 & 0x0F) << 4) | (r23 >> 4)
	;   r23 = [p7,  0] = (r23 & 0x0F) << 4
	mov   r18, r12
	swap  r18
	mov   r0,  r18
	andi  r18, 0xF0         ; [p1, 0]
	mov   r19, r13
	swap  r19
	mov   r24, r19
	andi  r24, 0x0F         ; [0, p2]
	or    r24, r18          ; r24 = [p1, p2]

	andi  r19, 0xF0         ; [p3, 0]
	mov   r18, r22
	swap  r18
	mov   r21, r18
	andi  r21, 0x0F         ; [0, p4]
	or    r21, r19          ; r21 = [p3, p4]

	andi  r18, 0xF0         ; [p5, 0]
	mov   r19, r23
	swap  r19
	mov   r16, r19
	andi  r16, 0x0F         ; [0, p6]
	or    r16, r18          ; r16 = [p5, p6]

	andi  r19, 0xF0         ; r19 = [p7, 0]
	mov   r23, r19

	; Prepare X = Y (dst_l + bo), remaining left bytes in r22 = r20
	movw  r26, r28
	mov   r22, r20

	; Byte 0: [0, p0]
	mov   r18, r0
	andi  r18, 0x0F
	rcall .Lmerge_x
	dec   r22
	brne  1f
	movw  r26, r14          ; switch to dst_r!
1:
	; Byte 1: [p1, p2]
	mov   r18, r24
	rcall .Lmerge_x
	dec   r22
	brne  2f
	movw  r26, r14
2:
	; Byte 2: [p3, p4]
	mov   r18, r21
	rcall .Lmerge_x
	dec   r22
	brne  3f
	movw  r26, r14
3:
	; Byte 3: [p5, p6]
	mov   r18, r16
	rcall .Lmerge_x
	dec   r22
	brne  4f
	movw  r26, r14
4:
	; Byte 4: [p7, 0]
	mov   r18, r23
	rcall .Lmerge_x

	; Advance dst_l (Y) and dst_r (r15:r14) by 4 bytes to next row
	adiw  r28, 4
	ldi   r18, 4
	add   r14, r18
	adc   r15, r1

	dec   r25
	breq  .Lox_done
	rjmp  .Lox_row

.Lox_done:
	pop   r29
	pop   r28
	pop   r17
	pop   r16
	pop   r15
	pop   r14
	pop   r13
	pop   r12
	ret
