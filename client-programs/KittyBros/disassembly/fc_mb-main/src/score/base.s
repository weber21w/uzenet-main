.include	"sys/cpu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; score_adjust - perform score mathematics
	.export	score_adjust
score_adjust:
	and	#SCORE_COUNTER_MASK
	asl	a
	asl	a
	tax
	lda	score_action_negate
	beq	:++
	lda	score_counter_neg, x
	beq	:+++
	: ; if (!(score_action_negate & this.counter_neg)) {
		clc
		lda	score_counter_ef, x
		sta	score_calc_base
		lda	score_digits_ef
		jsr	score_bcd_add
		sta	score_counter_ef, x
		lda	score_counter_cd, x
		sta	score_calc_base
		lda	score_digits_cd
		jsr	score_bcd_add
		sta	score_counter_cd, x
		lda	score_counter_ab, x
		sta	score_calc_base
		lda	score_digits_ab
		jsr	score_bcd_add
		sta	score_counter_ab, x

		rts
	: lda	score_counter_neg, x
	beq	:--
	: ; } else {
		sec
		lda	score_counter_ef, x
		sta	score_calc_base
		lda	score_digits_ef
		jsr	score_bcd_subtract
		sta	score_counter_ef, x
		lda	score_counter_cd, x
		sta	score_calc_base
		lda	score_digits_cd
		jsr	score_bcd_subtract
		sta	score_counter_cd, x
		lda	score_counter_ab, x
		sta	score_calc_base
		lda	score_digits_ab
		jsr	score_bcd_subtract
		sta	score_counter_ab, x
		lda	score_counter_ab, x
		bne	:+
		lda	score_counter_cd, x
		bne	:+
		lda	score_counter_ef, x
		beq	:++
		: bcs	:++ ; if () {
			; if () {
				lda	score_counter_neg, x
				eor	#<-1
			: ; }
			sta	score_counter_neg, x

			sec
			lda	#0
			sta	score_calc_base
			lda	score_counter_ef, x
			jsr	score_bcd_subtract
			sta	score_counter_ef, x
			lda	score_counter_cd, x
			jsr	score_bcd_subtract
			sta	score_counter_cd, x
			lda	score_counter_ab, x
			jsr	score_bcd_subtract
			sta	score_counter_ab, x
		: ; }

		rts
	; }
; ----------------------------------------------------------------------
; score_bcd_add - add BCD digits
	.export	score_bcd_add
score_bcd_add:
	jsr	score_bcd_decode
	adc	score_bcd_decode_digit_lo
	cmp	#10
	bcc	:+ ; if (score_calc_base.digit_lo + this.digit_lo >= 10) {
		adc	#5
	: ; }
	clc
	adc	score_bcd_decode_digit_hi
	sta	score_bcd_decode_digit_hi
	lda	score_calc_base
	and	#NIBBLE_MASK_HI
	adc	score_bcd_decode_digit_hi
	bcc	:++
	: ; if ((score_calc_base.digit_hi + this.digit_hi) >= 10) {
		adc	#(5<<4)|NIBBLE_MASK_LO
		sec
		rts
	: cmp	#(10<<4)
	bcs	:-- ; } else {
		rts
	; }
; ----------------------------------------------------------------------
; score_bcd_subtract - subtract BCD digits
	.export	score_bcd_subtract
score_bcd_subtract:
	jsr	score_bcd_decode
	sbc	score_bcd_decode_digit_lo
	sta	score_bcd_decode_digit_lo
	bcs	:+ ; if (score_calc_base.digit_lo < this.digit_lo) {
		adc	#10
		sta	score_bcd_decode_digit_lo
		lda	score_bcd_decode_digit_hi
		adc	#NIBBLE_MASK_LO
		sta	score_bcd_decode_digit_hi
	: ; }

	lda	score_calc_base
	and	#NIBBLE_MASK_HI
	sec
	sbc	score_bcd_decode_digit_hi
	bcs	:+ ; if (score_calc_base.digit_hi < this.digit_hi) {
		adc	#(10<<4)
		clc
	: ; }
	ora	score_bcd_decode_digit_lo
	rts
; ----------------
score_bcd_decode:
	pha
	and	#NIBBLE_MASK_LO
	sta	score_bcd_decode_digit_lo
	pla

	and	#NIBBLE_MASK_HI
	sta	score_bcd_decode_digit_hi

	lda	score_calc_base
	and	#NIBBLE_MASK_LO
	rts
; ----------------------------------------------------------------------
.if	!.defined(KT)
	.include	"./high_check.s"
.endif	; !KT
