.include	"sys/cpu.i"
.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; dlist_buffer_update - add data to the dynamic display list
	.export	dlist_buffer_update_b
dlist_buffer_update_b:
	.if	.defined(V2)
		lda	dlist_buffer_addr_ppu
		sta	dlist_buffer_addr_cpu
		lda	dlist_buffer_addr_ppu+1
		ora	#>((v2_score_base_b&~(PPU_ADDR_MASK))|DLIST_SCORE_ADDR_MASK)
		sta	dlist_buffer_addr_cpu+1
		lda	ppu_read_buffer_bup

		pha
		and	#NIBBLE_MASK_LO
		sta	dlist_buffer_width
		pla

		jsr	lib_lsr_4
		sta	dlist_buffer_height
		ldx	#0
		: ; for () {
			ldy	#0
			: ; for () {
				lda	ppu_read_buffer_bup+1, x
				.if	.defined(FDS)
					sta	(dlist_buffer_addr_cpu), y
				.endif
				inx
				iny
				cpx	dlist_buffer_width
				bne	:-
			; }

			lda	dlist_buffer_addr_cpu
			clc
			adc	#PPU_VRAM_COLUMN_COUNT
			sta	dlist_buffer_addr_cpu
			asl	dlist_buffer_width
			dec	dlist_buffer_height
			bne	:--
		; }

		lda	#<ppu_read_buffer_bup
		sta	dlist_buffer_update_src
		lda	#>ppu_read_buffer_bup
		sta	dlist_buffer_update_src+1
	.endif	; V2

	.export	dlist_buffer_update
dlist_buffer_update:
	lda	#1
	sta	nmi_displist_req

	ldy	#0
	lda	(dlist_buffer_update_src), y
	and	#NIBBLE_MASK_LO
	sta	dlist_buffer_update_width
	lda	(dlist_buffer_update_src), y
	lsr	a
	lsr	a
	lsr	a
	lsr	a
	sta	dlist_buffer_update_height
	ldx	ppu_dlist_offset
	: ; for (i = width; i > 0; i--) {
		lda	dlist_buffer_update_dest+1
		sta	ppu_dlist_data, x
		jsr	dlist_buffer_inc
		lda	dlist_buffer_update_dest
		sta	ppu_dlist_data, x
		jsr	dlist_buffer_inc
		lda	dlist_buffer_update_width
		sta	dlist_buffer_update_cursor
		sta	ppu_dlist_data, x
		: ; for (j = height; j > 0; j--) {
			jsr	dlist_buffer_inc
			iny
			lda	(dlist_buffer_update_src), y
			sta	ppu_dlist_data, x
			dec	dlist_buffer_update_cursor
			bne	:-
		; }

		jsr	dlist_buffer_inc
		stx	ppu_dlist_offset
		clc
		lda	#<PPU_VRAM_COLUMN_COUNT
		adc	dlist_buffer_update_dest
		sta	dlist_buffer_update_dest
		lda	#>PPU_VRAM_COLUMN_COUNT
		adc	dlist_buffer_update_dest+1
		sta	dlist_buffer_update_dest+1
		dec	dlist_buffer_update_height
		bne	:--
	; }

	lda	#NMI_LIST_END
	sta	ppu_dlist_data, x
	rts
; ----------------------------------------------------------------------
; dlist_buffer_inc - increment the display list pointer
	.export	dlist_buffer_inc
dlist_buffer_inc:
	inx
	txa
; ----------------------------------
; dlist_buffer_clamp - clamp the display list to used backgrounds
	.export	dlist_buffer_clamp
dlist_buffer_clamp:
	cmp	#>(PPU_VRAM_BG4+PPU_BG_ROW_24)
	bcc	:+ ; if (a >= bg[3].row[24]) {
		ldx	ppu_dlist_offset
		lda	#0
		sta	ppu_dlist_data, x
		pla
		pla
	: ; }
	
	rts
