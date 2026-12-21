.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; game_score_calc - perform score requests
	.export	game_score_calc
game_score_calc:
	lda	nmi_displist_req
	bne	:+++
	lda	slipice_platform_flag
	bne	:+++ ; if (!nmi_displist_req && !slipice_platform_flag) {
		ldy	#0
		lda	game_score_update_req_a
		beq	:++ ; if (game_score_update_req_a) {
			sty	game_score_update_req_a
			lda	#$F0
		: ; }

		sta	disp_score_mask
		jmp	disp_scores_print

		: lda	game_score_update_req_b
		beq	:+ ; } else if (game_score_update_req_b) {
			sty	game_score_update_req_b
			lda	#$F1
		bne	:-- ; }
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
.if	.defined(KT)
	.include	"../score/high_check_kt.s"
.endif	; KT
; ----------------------------------------------------------------------
; game_player_one_up - perform a one up
	.export	game_player_one_up
game_player_one_up:
.if	!.defined(KT)
	lda	#SCORE_TOP_ENTRY_MASK|SCORE_BOTH_MASK|1
	sta	score_top_mask
.endif	; KT
	jsr	stats_score_hi_check

.if	.defined(CLS)
	lda	cutscene_mode
	beq	:+
	rts
	:
.endif	; CLS
	; if (!cutscene) {
		lda	player_one_up_a
		bne	:+
		lda	player_game_over_a
		bne	:+
		lda	score_counter_ab
		cmp	#^(SCORE_ONE_UP_BCD)
		bcc	:+ ; if (!player[0].one_up && !player[0].game_over && player[0].score >= SCORE_ONE_UP_BCD) {
			inc	player_one_up_a
			inc	player_lives_a
			jsr	course_lives_init_a
			jmp	:++
		: ; }
		lda	player_one_up_b
		bne	:++++
		lda	player_game_over_b
		bne	:++++
		lda	score_counter_b_ab
		cmp	#^(SCORE_ONE_UP_BCD)
		bcc	:++++ ; } else if (!player[1].one_up && !player[1].game_over && player[1].score >= SCORE_ONE_UP_BCD) {
			inc	player_one_up_b
			inc	player_lives_b
			jsr	course_lives_init_b
		; }

		: ; if (one_up) {
			lda	timers_nmi+2
			beq	:+ ; if (timers[2] > 0) {
				lda	#1
				sta	player_one_up_sfx
				bne	:++
			: ; } else {
				lda	apu_music_base_req
				ora	#music_base::pause
				sta	apu_music_base_req
			: ; }

			rts
		: ; } else {
			lda	timers_nmi+2
			bne	:--
			lda	player_one_up_sfx
			beq	:-- ; if (timers[2] == 0 && player_one_up_sfx) {
				lda	#0
				sta	player_one_up_sfx
				beq	:---
			; }
		; }
	; }
; ----------------------------------------------------------------------
.if	!.defined(FDS)
GAME_OVER_NEXT_STATE	= game_states::title_enter
.else
GAME_OVER_NEXT_STATE	= game_states::title_check
.endif;
; game_over_proc - perform game over
	.export	game_over_proc
game_over_proc:
	lda	player_game_over_a
	beq	:--
	lda	player_game_over_b
	beq	:-- ; if (player_game_over_a && player_game_over_b) {
		lda	#0
		sta	title_demo_counter

		jsr	game_snd_silence
		lda	#music_base::game_over
		sta	apu_music_base_req

		lda	#32
		sta	timers_nmi+2

		lda	#GAME_OVER_NEXT_STATE
		sta	game_state
		jmp	oam_init
	; }
