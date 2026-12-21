.include	"sys/cpu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; stats_score_hi_check - check top score status
	.export	stats_score_hi_check
stats_score_hi_check:
	lda	#0
	sta	score_action_negate
	clc
	lda	score_top_mask
	adc	#(1<<SCORE_TOP_ENTRY_BIT)
	and	#SCORE_TOP_ENTRY_MASK
	lsr	a
	lsr	a
	tay
	lda	score_top_mask
	and	#SCORE_COUNTER_MASK
	asl	a
	asl	a
	tax
	: ; for (score of scores) {
		lda	score_top_neg, y
		beq	top_check_counter_neg
		lda	score_counter_neg, x
		beq	top_check_top_is_neg
		top_check_no_neg: ; if (same_sign) {
			sec
			lda	score_top_ef, y
			sta	score_calc_base
			lda	score_counter_ef, x
			jsr	score_bcd_subtract
			lda	score_top_cd, y
			sta	score_calc_base
			lda	score_counter_cd, x
			jsr	score_bcd_subtract
			lda	score_top_ab, y
			sta	score_calc_base
			lda	score_counter_ab, x
			jsr	score_bcd_subtract
			bcs	top_check_top_neg
			lda	score_top_neg, y
			bne	top_check_top_neg_clc
		top_check_top_is_neg: ; } else {
			lda	#<-1
			sta	score_action_negate
			sec
		top_check_done: ; }

		tya
		bne	:++ ; if () {
			bcc	:+ ; if (score_action_negate) {
				lda	score_counter_neg, x
				sta	score_top_neg
				lda	score_counter_ab, x
				sta	score_top_ab
				lda	score_counter_cd, x
				sta	score_top_cd
				lda	score_counter_ef, x
				sta	score_top_ef
			: ; }

			lda	score_top_mask
			and	#SCORE_BOTH_MASK
			beq	:+ ; if ((this.mask & BOTH)) {
				dex
				dex
				dex
				dex
				bpl	:--
			; } else break;
		: ; } else break;
	; }

	rts
; ----------------------------------
top_check_counter_neg:
	lda	score_counter_neg, x
	beq	top_check_no_neg

top_check_top_neg:
	lda	score_top_neg, y
	bne	top_check_top_is_neg

top_check_top_neg_clc:
	clc
	bcc	top_check_done
