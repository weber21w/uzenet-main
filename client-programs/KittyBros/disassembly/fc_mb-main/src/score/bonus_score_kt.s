.include        "const.i"
.include        "mem.i"
.include        "mem_low.i"
.include	"title.i"

; ----------------------------------------------------------------------
	.export	bonus_score_calc_kt
bonus_score_calc_kt:
	jsr	stats_score_hi_check

	lda	#$F0
	sta	disp_score_mask
	jsr	disp_scores_print

	lda	title_mode_sel
	cmp	#kt_title_modes::nakatanien_single
	bcc	:+ ; if (title_mode_sel >= nakatanien_single) {
		lda	#$F1
		sta	disp_score_mask
		jsr	disp_scores_print
	: ; }

	lda	#16
	jmp	course_load_swap
