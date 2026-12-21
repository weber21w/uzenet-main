.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; cutscene_init - initialize cutscene mode
	.export cutscene_init
cutscene_init:
	jsr	game_mem_fill

	jsr	cutscene_actor_init
	lda	#1
	sta	cutscene_mode

	lda	game_phase
	cmp	#game_phases::no_09
	bcc	:++ ; if (game_phase > 9) {
		sty	slipice_allowed
		cmp	#game_phases::hi_01|game_phases::no_06
		bcc	:++ ; if (game_phase > 0x16) {
			jsr	lib_lsr_4
			cmp	#game_phases::hi_04>>4
			bcc	:+ ; if (game_phase > hi_04) {
				lda	#4
			: ; }
			sta	platform_disp_count
		; }
	: ; }

	lda	#0
	sta	course_actor_offset

	lda	cutscene_enemy
	cmp	#actor_enemies::ext_slipice
	bne	:++ ; if (enemy == slipice) {
		ldx	#<(ACTOR_SIZE-1)
		ldy	#<(ACTOR_SIZE-1)
		: ; for (field of actor) {
			lda	actor_cutscene_player_b, x
			sta	actor_player_a, x
			lda	actor_cutscene_slipice_a, x
			sta	actor_misc_a, x
			lda	actor_cutscene_slipice_b, x
			sta	actor_misc_b, x

			dex
			bpl	:-
		; }

		lda	#1
		sta	slipice_allowed
		sta	slipice_active
		lda	#2
		sta	game_actor_count
	jmp	:+++
	: ; } else {
		asl	a
		tay
		lda	actor_cutscene_enemies, y
		sta	cutscene_data_ptr
		lda	actor_cutscene_enemies+1, y
		sta	cutscene_data_ptr+1
		ldx	#<(ACTOR_SIZE-1)
		ldy	#<(ACTOR_SIZE-1)
		: ; for (field of actor) {
			lda	actor_cutscene_player_a, x
			sta	actor_player_a, x
			lda	(cutscene_data_ptr), y
			sta	actor_misc_a, x
			dey
			dex
			bpl	:-
		; }

		lda	#1
		sta	cutscene_mode

		lda	#0
		sta	slipice_allowed
		lda	#1
		sta	game_actor_count
	: ; }

	lda	#1
	sta	game_actor_moving_count
	sta	game_enemy_moving_count
	lda	#0
	sta	course_actor_offset
	sta	game_last_enemy
	lda	#1
	sta	timers_nmi+2

	inc	game_state
	rts
