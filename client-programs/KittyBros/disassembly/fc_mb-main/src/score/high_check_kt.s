.include	"const.i"
.include	"mem.i"

; ----------------------------------------------------------------------
	.export	stats_score_hi_check
stats_score_hi_check:
	lda	kt_high_score_a_passed
	bne	:+++ ; if (!kt_high_score_a_passed) {
		lda	score_counter_ab
		cmp	#^(SCORE_HIGH_A_BCD)
		bcc	:+ ; if (score_counter >= SCORE_HIGH_A_BCD) {
			inc	kt_high_score_a_passed
			lda	#0
		beq	:++
		: lda	score_counter_b_ab
		cmp	#^(SCORE_HIGH_A_BCD)
		bcc	:++ ; } else if (score_counter_b >= SCORE_HIGH_A_BCD) {
			inc	kt_high_score_a_passed
			lda	#1
		: ; }
		sta	kt_high_score_a_player_id
	: ; }
	
	lda	kt_high_score_b_passed
	bne	:+++ ; if (!kt_high_score_b_passed) {
		lda	score_counter_ab
		cmp	#^(SCORE_HIGH_B_BCD)
		bcc	:+ ; if (score_counter >= SCORE_HIGH_B_BCD) {
			inc	kt_high_score_b_passed
			lda	#0
		beq	:++
		: lda	score_counter_b_ab
		cmp	#^(SCORE_HIGH_B_BCD)
		bcc	:++ ; } else if (score_counter_b >= SCORE_HIGH_B_BCD) {
			inc	kt_high_score_b_passed
			lda	#1
		: ; }
		sta	kt_high_score_b_player_id
	: ; }

	rts
