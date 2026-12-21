.include	"sys/cpu.i"
.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"chr.i"
.include	"charmap.i"

; ----------------------------------------------------------------------
; disp_scores_print - prepare score display lists
	.export	disp_scores_print
disp_scores_print:
	lda	#1
	sta	nmi_displist_req

	ldx	disp_score_mask

	jsr	disp_score_print_do

	lda	disp_score_mask
	lsr	a
	lsr	a
	lsr	a
	lsr	a
	tax
; ----------------
; disp_score_print_do - prepare a single score display list
disp_score_print_do:
	inx
	txa
	and	#NIBBLE_MASK_LO
	.if	.defined(KT)
		beq	:+++
	.endif	; KT
	cmp	#9
	bcs	:+++ ; if ((!KT || ++x > 0) && x < 9) {
		asl	a
		asl	a
		tay
		sta	disp_score_print_do_cursor

		ldx	ppu_dlist_offset
		lda	disp_scores, y
		sta	ppu_dlist_data, x
		jsr	dlist_buffer_inc
		iny
		lda	disp_scores, y
		sta	ppu_dlist_data, x
		jsr	dlist_buffer_inc
		iny

		lda	disp_scores, y
		and	#SCORE_DIGITS_MASK
		sta	ppu_dlist_data, x
		sta	disp_score_print_do_digit_count
		txa
		sec
		adc	disp_score_print_do_digit_count
		jsr	dlist_buffer_clamp
		tax
		stx	ppu_dlist_offset

		lda	#'0'
		sta	ppu_dlist_data, x
		iny

		lda	disp_scores, y
		sta	disp_score_print_do_mods
		: ; for () {
			dex

			lda	score_base, y
			and	#NIBBLE_MASK_LO
			sta	ppu_dlist_data, x

			dec	disp_score_print_do_digit_count
			beq	:+ ; if (--this.digit_count > 0) {
				dex

				lda	score_base, y
				and	#NIBBLE_MASK_HI

				lsr	a
				lsr	a
				lsr	a
				lsr	a

				sta	ppu_dlist_data, x

				dey

				dec	disp_score_print_do_digit_count
				bne	:-
			; } else break;
		: ; }

		lda	disp_score_print_do_mods
		and	#SCORE_MOD_BIT_0
		beq	:+ ; if ((this.mods & SCORE_MOD_BIT_0)) {
			ldy	disp_score_print_do_cursor
			clc
			lda	score_base, y
			adc	#$37
			sta	ppu_dlist_data, x
		; }
	: ; }

	rts
