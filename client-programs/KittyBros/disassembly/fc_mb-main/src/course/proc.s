.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"actor_base.i"

; ----------------------------------------------------------------------
; course_proc - main course process steps
	.export	course_proc
course_proc:
	.if	.defined(PAL)
		jsr	pal_timing_counter_proc
	.endif	; PAL

	.if	.defined(V2)
		jsr	oam_reset
		jsr	game_platform_pal_set
	.endif	; V2

	jsr	actor_init_check

	jsr	platform_bump_check

	jsr	pow_block_quake

	jsr	player_proc

	.if	.defined(V2)
		jsr	actor_render_b_init
		jsr	actor_v2_motion
		jsr	actor_v2_init_plus_proc
	.endif	; V2

	jsr	actor_proc

	jsr	platform_actor_count_backup
	jsr	fireball_b_proc
	jsr	fireball_a_proc
	jsr	slipice_proc

	jsr	sys_bonus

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

	lda	#1
	sta	course_proc_ran
	: rts
; ----------------------------------------------------------------------
.if	.defined(PAL)
; pal_timing_counter_proc - handles the timer offset for PAL adjustments
	.export	pal_timing_counter_proc
pal_timing_counter_proc:
	dec	pal_timing_counter
	bpl	:+ ; if (--pal_timing_counter < 0) {
		lda	#4-1
		sta	pal_timing_counter
	: ; }

	rts
.endif	; PAL
; ----------------------------------------------------------------------
.if	.defined(V2)
; actor_ani_b_check - secondary actor animations for enhanced engine
	.export	actor_ani_b_check
actor_ani_b_check:
	lda	course_actor_offset
	cmp	#ACTOR_ANI_REQ_B
	.if	!.defined(CLS)
		ANI_B_CHECK_RTS	= :-
	.else
		ANI_B_CHECK_RTS	= :+
	.endif	; CLS
	beq	ANI_B_CHECK_RTS ; if (course_actor_offset != ani_req_b) {
		jsr	oam_reset
		jsr	actor_v2_render_proc
		jsr	actor_render_b_init
		jsr	actor_v2_init_proc
		jsr	actor_v2_render_b_proc
		jsr	actor_v2_fireball_render
	.if	!.defined(CLS)
		jmp	oam_object_swap
	.else
		jsr	oam_object_swap
		: rts
	.endif	; CLS
	; }
.endif	; V2
; ----------------------------------------------------------------------
