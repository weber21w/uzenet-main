.include	"math.i"
.include	"mem.i"
.include	"joypad.i"
.include	"title.i"

.if	.defined(AC)
.if	.defined(OG_PAD)
	.res	$3FD0, $00
.endif	; OGPAD

; title_select_ac - title select for Animal Crossing version
	.export	title_select_ac
title_select_ac: 
	ldx	title_state
	bne	:+ ; if (title_state == render) {
		jmp	main_title_proc
	: ; } else {
		ldy	title_mode_sel
		iny
		cmp	#joypad_button::select
		beq	:+
		cmp	#joypad_button::down
		beq	:+
		dey
		dey
		cmp	#joypad_button::up
		beq	:+ ; if (button.not_in(select, down, up)) {
			jmp	title_button_check
		: cpx	#title_states::proc
		beq	:+ ; } else if (title.state != proc) {
			jmp	title_next_mode
		: lda	title_select_debounce
		beq	:+ ; } else if (title.select_debounce > 0) {
			jmp	title_timer_check
		: ; } else {
			tya
			and	#MOD_4
			tay
			jmp	title_set_mode_sel
		; }
	; }
.endif	; AC
