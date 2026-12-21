.include	"const.i"
.include	"mem.i"
.include	"sound.i"
.include	"actor.i"

; ---------------------------------------------------------------------
; cutscene_dlist_init - prepare the base display list
	.export cutscene_dlist_init
cutscene_dlist_init:
	jsr	lib_ppuctlr1_blk_on
	jsr	nt_init_bg1
	jsr	oam_init

	lda	cutscene_enemy
	asl	a
	tay
	lda	dlists_cutscene_base, y
	tax
	lda	dlists_cutscene_base+1, y
	tay
	jsr	ppu_displist_write_xy

	jsr	score_top_label_render

	inc	game_state
	rts
; ---------------------------------------------------------------------
; cutscene_script_init - prepare the scripted object engine
	.export cutscene_script_init
cutscene_script_init:
	jsr	game_snd_silence

	lda	#0
	sta	demo_joypad_idx_a
	sta	demo_joypad_timer_a
	sta	demo_joypad_idx_b
	sta	demo_joypad_timer_b
	sta	player_game_over_load_a
	sta	player_game_over_load_b
	sta	course_clear
	sta	game_last_enemy
	sta	actor_pipe_left
	sta	actor_pipe_right
	sta	pos_y_game
	sta	pos_x_game
	sta	cutscene_msg_timer
	sta	cutscene_msg_step
	sta	pow_block_timer
	ldx	#<((platform_props_all_end-platform_props)-1)
	: ; for (entry of platform_props) {
		sta	platform_props, x
		dex
		bpl	:-
	; }

	jsr	course_lives_init
	jsr	course_lives_init_a
	jsr	course_lives_init_b

	lda	#4
	sta	timers_nmi+2

	; if (cutscene_enemy > shellcreeper) {
		lda	#music_base::cutscene_ctd
		ldy	#0
	ldx	cutscene_enemy
	bne	:+ ; } else {
		ldy	#23
		lda	#music_base::start_game
	: ; }
	sta	apu_music_base_req
	sty	timers_nmi+2

	inc	game_state

	lda	#1
	sta	game_palette_req

	jsr	lib_ppuctlr1_blk_off

	lda	cutscene_enemy
	cmp	#actor_enemies::ext_slipice
	bne	:+ ; if (enemy == slipice) {
		lda	#16
		sta	timers_nmi+2
		lda	#game_states::cutscene_proc_render
		sta	game_state
		jsr	cutscene_proc_full
	: ; }

	rts
