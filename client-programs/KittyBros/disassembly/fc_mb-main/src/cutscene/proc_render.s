.include	"const.i"
.include	"mem.i"
.include	"joypad.i"

; ---------------------------------------------------------------------
; cutscene_proc_render - run cutscene mode rendering
	.export cutscene_proc_render
cutscene_proc_render:
	jsr	game_score_calc

	lda	joypad_p1
	ora	joypad_p2
	cmp	#joypad_button::face_b
	bne	:+++ ; if (joypad.b) {
		lda	cutscene_enemy
		bne	:+
		lda	timers_nmi+2
		beq	:++
		: ; if (enemy == shellcreeper && timers[2] > 0) {
			lda	#1
			sta	cutscene_ready
		: ; }

		jmp	cutscene_finish
	: ; } else {
		lda	timers_nmi+2
		bne	:+ ; if (timers[2] == 0) {
			lda	#game_states::cutscene_proc_full
			sta	game_state
		: ; }

		jsr	cutscene_actor_render
		rts
	; }
