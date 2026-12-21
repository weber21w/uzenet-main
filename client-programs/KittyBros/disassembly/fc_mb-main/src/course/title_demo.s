.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"sound.i"
.include	"title.i"
.include	"actor_base.i"

; ----------------------------------------------------------------------
.if	!.defined(V2)
	.include	"../game/cooldown.s"
	.include	"../game/state_reload.s"
.endif	; V2
; ----------------------------------------------------------------------
; title_proc - apply a title selection
	.export	title_proc
title_proc:
	ldy	timers_nmi+2
	beq	:++ ; if (timers[2] > 0) {
		cpy	#75
		bne	:+ ; if (timers[2] == 75) {
		.if	!.defined(V2)
			lda	#music_base::title
			sta	apu_music_base_req
		.endif	; V2

			ldy	#72
			sty	timers_nmi+2
		: ; }
		rts
	: ; } else {
		inc	title_state
		rts
	; }
; ----------------------------------------------------------------------
; game_demo_course_setup - perform course setup for cutscene mode
	.export	game_demo_course_setup
game_demo_course_setup:
	inc	title_state
	jmp	course_setup
; ----------------------------------------------------------------------
; game_demo_course_load - load the cutscene mode course
	.export	game_demo_course_load
game_demo_course_load:
	inc	title_state
	jmp	course_load
; ----------------------------------------------------------------------
; game_demo_course_render - render the cutscene mode course
	.export	game_demo_course_render
game_demo_course_render:
	inc	title_state
	jmp	course_render
; ----------------------------------------------------------------------
; game_demo_gameplay_init - prepare for cutscene mode gameplay
	.export	game_demo_gameplay_init
game_demo_gameplay_init:
	inc	title_state
	lda	#0
	sta	demo_joypad_idx_a
	sta	demo_joypad_timer_a
	sta	demo_joypad_idx_b
	sta	demo_joypad_timer_b
	jmp	course_gameplay_init
; ----------------------------------------------------------------------
; game_demo_proc - process demo controls and course process
	.export	game_demo_proc
game_demo_proc:
	ldy	demo_joypad_timer_a
	bne	:+
	ldx	demo_joypad_idx_a
	lda	demo_joypad_a, x
	cmp	#LIST_END
	beq	:+++++ ; if (demo_joypad_timer_a != 0 || *demo_joypad_a != LIST_END) {
		; if (demo_joypad_timer_a == 0) {
			sta	joypad_p1h
			inx
			lda	demo_joypad_a, x
			sta	demo_joypad_timer_a
			inx
			stx	demo_joypad_idx_a
		jmp	:++
		: ; } else {
			dey
			sty	demo_joypad_timer_a
			lda	actor_player_a+actor_fields::joypad
			and	#joypad_button::left|joypad_button::right
			sta	joypad_p1h
		: ; }

		ldy	demo_joypad_timer_b
		bne	:+ ; if (demo_joypad_timer_b == 0) {
			ldx	demo_joypad_idx_b
			lda	demo_joypad_b, x
			sta	joypad_p2h
			inx
			lda	demo_joypad_b, x
			sta	demo_joypad_timer_b
			inx
			stx	demo_joypad_idx_b
		jmp	:++
		: ; } else {
			dey
			sty	demo_joypad_timer_b
			lda	actor_player_b+actor_fields::joypad
			and	#joypad_button::left|joypad_button::right
			sta	joypad_p2h
		: ; }

		jmp	course_proc
	: ; } else {
		lda	#5
		sta	timers_nmi+2
		inc	title_state
	
	.if	!.defined(V2)
		.include	"../apu/silence.s"
	.else
		jmp	game_snd_silence
	.endif	; V2
	; }
