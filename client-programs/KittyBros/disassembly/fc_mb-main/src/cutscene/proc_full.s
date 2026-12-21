.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"sound.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; cutscene_proc_full - run the full cutscene mode
	.export cutscene_proc_full
cutscene_proc_full:
	lda	joypad_p1
	ora	joypad_p2
	cmp	#joypad_button::face_b
	bne	:+++ ; if (joypad.b) {
		lda	cutscene_enemy
		bne	:+
		lda	timers_nmi+2
		beq	:++
		: ; if (enemy == shellcreeper && timers_nmi[2] > 0) {
			lda	#1
			sta	cutscene_ready
		: ; }

		jmp	cutscene_finish
	: ; } else {
		ldy	demo_joypad_timer_a
		bne	:++ ; if (timer == 0) {
			lda	cutscene_enemy
			asl	a
			tay
			lda	cutscene_enemy_scripts, y
			sta	cutscene_data_ptr
			lda	cutscene_enemy_scripts+1, y
			sta	cutscene_data_ptr+1
			ldy	demo_joypad_idx_a
			lda	(cutscene_data_ptr), y
			cmp	#LIST_END
			beq	cutscene_finish ; if (*cutscene_data_ptr != LIST_END) {
				sta	joypad_p1h

				iny
				lda	(cutscene_data_ptr), y
				sta	demo_joypad_timer_a
				iny
				sty	demo_joypad_idx_a
				lda	cutscene_enemy
				cmp	#actor_enemies::ext_slipice
				bne	:+
				lda	demo_joypad_idx_a
				cmp	#6
				bne	:+ ; if (enemy == slipice && joypad_idx == 6) {
					lda	#music_base::empty
					sta	apu_music_base_req
				: ; }
			; } else cutscene_finish();
		jmp	:++
		: ; } else {
			dey
			sty	demo_joypad_timer_a
			lda	actor_player_a+actor_fields::joypad
			and	#joypad_button::left|joypad_button::right
			sta	joypad_p1h
		; }
	: ; }

	; if (!finish) {
		lda	#0
		sta	slipice_spawn_timer

		.if	.defined(PAL)
			jsr	pal_timing_counter_proc
		.endif	; PAL

		.if	.defined(V2)
			jsr	oam_reset
		.endif	; V2

		jsr	platform_bump_check

		jsr	player_proc

		.if	.defined(V2)
			jsr	actor_render_b_init
			jsr	actor_v2_motion
			jsr	actor_v2_init_plus_proc
		.endif	; V2

		jsr	actor_proc

		jsr	cutscene_disable_coin_b
		jsr	cutscene_script_render

		jsr	platform_actor_count_backup
		jsr	fireball_b_proc
		jsr	fireball_a_proc
		jsr	slipice_proc

		jsr	game_player_one_up
		jsr	game_score_calc

		jsr	game_over_render
		jsr	course_load_check_game_over
		jsr	game_over_proc

		jsr	actor_timers_tick
		jsr	actor_score_timer_tick

		.if	.defined(V2)
			jsr	oam_object_swap
		.endif	; V2

		jsr	cutscene_actor_render
		jsr	cutscene_slipice_mask

		lda	#1
		sta	course_proc_ran
		rts
	; } else {
		.export	cutscene_finish
	cutscene_finish:
		inc	cutscene_enemy
		lda	cutscene_enemy
		cmp	#actor_enemies::ext_count
		bne	:+ ; if (++cutscene_enemy == ext_count) {
			lda	#actor_enemies::shellcreeper
			sta	cutscene_enemy
		: ; }
		
		lda	#4
		sta	timers_nmi+2
		lda	#0
		sta	cutscene_mode
		lda	#game_states::course_load
		sta	game_state
		jmp	game_snd_silence
	; }
