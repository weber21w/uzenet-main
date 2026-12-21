.include	"sys/ppu.i"

.include	"mem.i"
.include	"joypad.i"
.include	"title.i"
.include	"sound.i"

.if	!.defined(V2)
MAIN_STATE_A	= game_states::null
.else
MAIN_STATE_A	= game_states::ani_b
.endif	; V2

; ----------------------------------------------------------------------
; main - the main execution loop
	.export	main
main:
	.if	!.defined(FDS)
	lda	title_running
	bne	:+++++++ ; if (!title_running) {
	.endif	; !FDS
		lda	joypad_p1
		.if	.defined(CLS)
		ora	joypad_p2
		.endif	; CLS
		and	#joypad_button::start
		beq	:+++++
		ldy	pause_debounce
		bne	:++++++
		iny
		sty	pause_debounce
		ldy	game_state
		cpy	#MAIN_STATE_A
		beq	:+++
		cpy	#game_states::course_proc
		beq	:+
		cpy	#game_states::bonus_stats
		bne	:++++++ ; if (joypad[0].start && pause_debounce++ == 0 && game_state.in(course_proc, null, no_06)) {
			: ; if (game_state.in(course_proc, no_06)) {
				ldx	#(timers_end-timers)-1
				: ; for (timer of timers) {
					lda	timers, x
					sta	timers_b, x
					dex
					bpl	:-
				; }
				
				.if	!.defined(V2)
					lda	ppu_ctlr1_b
					and	#<~(ppu_ctlr1::objblk_bit|ppu_ctlr1::emph|ppu_ctlr1::monotone_bit)
					sta	PPU_CTLR1
					sta	ppu_ctlr1_b
				.endif	; !V2

				sty	game_state_b
				lda	#MAIN_STATE_A
				sta	game_state

				.if	.defined(CLS)
					lda	apu_sfx_triangle_req
					sta	apu_sfx_triangle_req_b
				.endif	; CLS

				lda	#APU_NULL
				sta	apu_sfx_pulse_1_req
				sta	apu_sfx_pulse_2_req
				sta	apu_sfx_triangle_req
			beq	:++
			: ; } else {
				lda	#20
				sta	timers_nmi+0
				lda	#game_states::state_reload
				sta	game_state
			: ; }

			lda	#music_base::pause
			sta	apu_music_base_req
			bne	:++
		: ; } else {
			lda	#0
			sta	pause_debounce
		: ; }

		lda	game_state
		jsr	tbljmp
		.export	game_state_tbl
		.export	game_state_tbl_vec_00
		.export	game_state_tbl_vec_01
		.export	game_state_tbl_vec_02
		.export	game_state_tbl_vec_03
		.export	game_state_tbl_vec_04
		.export	game_state_tbl_vec_05
		.export	game_state_tbl_vec_06
		.export	game_state_tbl_vec_07
		.export	game_state_tbl_vec_08
		.export	game_state_tbl_vec_09
		.export	game_state_tbl_vec_0A
		.export	game_state_tbl_vec_0B
	game_state_tbl:
	game_state_tbl_vec_00:	.addr	course_setup
	game_state_tbl_vec_01:	.addr	course_load
	game_state_tbl_vec_02:	.addr	course_render
	game_state_tbl_vec_03:	.addr	course_gameplay_init
	game_state_tbl_vec_04:	.addr	course_proc

	game_state_tbl_vec_05:
	.if	!.defined(V2)
		.addr	nmi_wait_rts
	.else
		.addr	actor_ani_b_check
	.endif	; V2

	game_state_tbl_vec_06:	.addr	bonus_stats
	game_state_tbl_vec_07:	.addr	nmi_wait_rts
	game_state_tbl_vec_08:	.addr	game_state_cooldown
	game_state_tbl_vec_09:	.addr	game_state_restore
	game_state_tbl_vec_0A:	.addr	game_state_reload

	game_state_tbl_vec_0B:
	.if	!.defined(FDS)
		.addr	game_title_enter
	.else
		.addr	game_title_check
	.endif	; FDS

	.if	.defined(KT)
		.export	game_state_tbl_vec_0C
	game_state_tbl_vec_0C:
		.addr	bonus_score_calc_kt
	.endif	; KT

	.if	.defined(CLS)
		.export	game_state_tbl_vec_0C
		.export	game_state_tbl_vec_0D
		.export	game_state_tbl_vec_0E
		.export	game_state_tbl_vec_0F
		.export	game_state_tbl_vec_10
		.export	game_state_tbl_vec_11
	game_state_tbl_vec_0C:	.addr	cutscene_init
	game_state_tbl_vec_0D:	.addr	cutscene_dlist_init
	game_state_tbl_vec_0E:	.addr	cutscene_script_init
	game_state_tbl_vec_0F:	.addr	cutscene_proc_full
	game_state_tbl_vec_10:	.addr	cutscene_proc_render
	game_state_tbl_vec_11:	.addr	cutscene_dlist_init
	.endif	; CLS

	game_state_tbl_end:
		.assert	(((game_state_tbl_end-game_state_tbl)/WORD_SIZE)=game_states::count)\
		,error\
		,"game_state_tbl mis-sized"
	.if	!.defined(FDS)
	: ; } else {
		.if	!.defined(V2)
			lda	joypad_p1
		.else
			lda	joypad_p1_inv
			eor	#<-1
			and	joypad_p1
			sta	title_select_debounce
			lda	joypad_p1
			sta	joypad_p1_inv
			lda	title_select_debounce
		.endif ; V2
		and	#TITLE_BUTTON_MASK
		cmp	#joypad_button::start
		bne	:+ ; if (joypad.start) {
			.if	.defined(V2)
				ldx	title_state
				beq	main_title_proc
				lda	title_state
				cmp	#title_states::proc
				bne	title_next_mode
			.endif	; V2

			; if (title_state == proc) {
				lda	#game_states::course_setup
				sta	title_running
				sta	game_state
				jsr	game_snd_silence
				jsr	lib_ppuctlr1_blk_on

				lda	#2
				sta	timer_nmi_tick
				sta	timers_nmi+2
				rts
			; }
		: ; } else {
		.if	!.defined(AC)
			ldx	title_state
			beq	:+++++++ ; if (title.state != render) {
		.else
			jmp	title_select_ac
			nop
		.endif	; AC
			.if	.defined(V2)
				cmp	#joypad_button::down
				beq	main_down
				cmp	#joypad_button::up
				bne	main_not_up_down ; } else if () {
					ldy	title_mode_sel
					dey
					bpl	main_up_down_nowrap ; if (--title_mode_sel < 0) {
						ldy	#title_game_modes::count-1
					main_up_down_nowrap: ; }
					jmp	title_set_mode_sel
				main_not_up_down: ; }
			.endif	; V2
				cmp	#joypad_button::select
				bne	title_button_check
				.if	!.defined(V2)
				cpx	#title_states::proc
				bne	:++
				lda	title_select_debounce
				bne	:+++++ ; if (!joypad.select && title.state == proc && !title.select_debounce) {
				.else
			main_down:
				cpx	#joypad_button::right
				bne	title_next_mode ; if () {
				.endif	; V2
					; if (++title.mode_sel != count) {
						ldy	title_mode_sel
						iny
					cpy	#title_game_modes::count
					bne	:+ ; } else {
						ldy	#0
					: ; }

				; title_set_mode_sel - set the mode select for the titlescreen
					.export	title_set_mode_sel
				title_set_mode_sel:
					sty	title_mode_sel
				jmp	:+++
				: ; } else {
				; title_next_mode - set the next
					.export	title_next_mode
				title_next_mode:
					; if (!joypad.select && title.state > proc) {
						jsr	game_snd_silence
						.if	.defined(V2)
							lda	#title_states::render
						.endif	; V2
						sta	title_state
						beq	:+++++
					: ; }

				; title_button_check - checks the button pressed on the title screen
					.export	title_button_check
				title_button_check:
					cmp	#joypad_button::none
					bne	:+ ; if (joypad.none) {
						.if	!.defined(V2)
						sta	title_select_debounce
						.endif	; !V2
						beq	:+++
					; }
				: ; }

				.if	!.defined(V2)
				; if (joypad.select || title.state > proc || !title.select_debounce) {
					lda	#1
					sta	title_select_debounce
				.endif	; !V2
				: ; }

			; title_timer_check - check if selection debounce is timed out
				.export	title_timer_check
			title_timer_check:
				lda	timers_nmi+2
				cmp	#37
				bcs	:+ ; if (timers[2] < 37) {
					lda	#37
					sta	timers_nmi+2
				: ; }
				cpx	#title_states::proc
				bne	:+ ; if (title.state == proc) {
					lda	title_mode_sel
					asl	a
					asl	a
					asl	a
					asl	a
					clc
					adc	#TITLE_CHOICE_POS_Y_BASE
					sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_V
				; }
			: ; }

		; main_title_proc - the main title process handler
			.export	main_title_proc
		main_title_proc:
			lda	title_state
			jsr	tbljmp

			.export	title_state_tbl
			.export	title_state_tbl_vec_00
			.export	title_state_tbl_vec_01
			.export	title_state_tbl_vec_02
			.export	title_state_tbl_vec_03
			.export	title_state_tbl_vec_04
			.export	title_state_tbl_vec_05
			.export	title_state_tbl_vec_06
			.export	title_state_tbl_vec_07
		title_state_tbl:
		title_state_tbl_vec_00:	.addr	title_render
		title_state_tbl_vec_01:	.addr	title_proc
		title_state_tbl_vec_02:	.addr	game_demo_course_setup
		title_state_tbl_vec_03:	.addr	game_demo_course_load
		title_state_tbl_vec_04:	.addr	game_demo_course_render
		title_state_tbl_vec_05:	.addr	game_demo_gameplay_init
		title_state_tbl_vec_06:	.addr	game_demo_proc
		title_state_tbl_vec_07:	.addr	title_state_restart
		title_state_tbl_end:
			.assert	(((title_state_tbl_end-title_state_tbl)/WORD_SIZE)=title_states::count)\
			,error\
			,"title_state_tbl mis-sized"
		; }
	; }
	.endif	; !FDS
; ----------------
	.assert	(game_states::course_setup=0)\
	,error\
	,"game_states 0 assumed"
