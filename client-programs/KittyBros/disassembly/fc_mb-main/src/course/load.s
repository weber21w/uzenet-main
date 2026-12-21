.include "actor.i"
.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"actor_base.i"

.linecont	+

; ----------------------------------------------------------------------
.if	.defined(CLS)
course_cutscene_enemy_phases:
	.byte	game_phases::no_00
	.byte	game_phases::no_04
	.byte	game_phases::no_06
	.byte	game_phases::no_09
course_cutscene_enemy_phases_end:
	.assert	((course_cutscene_enemy_phases_end-course_cutscene_enemy_phases)=actor_enemies::ext_count)\
	,error\
	,"course_cutscene_enemy_phases mis-sized"

.if	.defined(OG_PAD)
	.byte	$FF
.endif	; OG_PAD

.endif	; CLS
; ----------------
; course_load - load in the course description
	.export	course_load
course_load:
	.if	.defined(CLS)
	lda	title_running
	bne	:+
	ldy	cutscene_enemy
	lda	course_cutscene_enemy_phases, y
	cmp	game_phase
	bne	:+ ; if (!title && phase == cutscene_enemy) {
		lda	#game_states::cutscene_init
		sta	game_state
		rts
	.endif	; CLS
	: ; }

	.if	.defined(KT)
		lda	game_load_prop_idx
		sta	game_load_prop_idx_b
		lda	game_phase
		sta	game_phase_b
	.endif	; KT

	jsr	game_mem_fill

	ldx	game_load_prop_idx
	: ; while (course_offsets[x] == COURSE_LIST_END) {
		lda	course_offsets, x
		cmp	#COURSE_BONUS
		bne	:++ ; if (course_offsets[x] == COURSE_BONUS) {
			inx
			lda	course_offsets, x

			.if	.defined(V2)
				pha
				and	#%01111111
			.endif	; V2
			sta	game_platform_type
			.if	.defined(V2)
				pla

				and	#%10000000
				sta	game_platform_pal_id
			.endif	; V2

			inx
			lda	course_offsets, x
			sta	bonus_time_hi
			inx
			stx	game_load_prop_idx

			.if	.defined(V2)
				pha
				jsr	lib_lsr_4
				sta	dlist_bonus_score
				pla

				and	#NIBBLE_MASK_LO
				sta	dlist_bonus_score+1
			.endif	; V2

			lda	game_phase
			cmp	#game_phases::no_07
			bcc	:+ ; if (game_phase >= no_07) {
				lda	#POW_HITS_MAX
				sta	pow_block_hits
			: ; }
			
			lda	#COURSE_ACTOR_OFFSET_SPEC_B
			sta	course_actor_offset
			jsr	player_data_load
			lda	#(OBJ_SIZE*0)
			sta	actor_player_a+actor_fields::oam_ptr
			lda	#(OBJ_SIZE*6)
			sta	actor_player_b+actor_fields::oam_ptr
			lda	#bonus_modes::init
			sta	bonus_mode
		bne	:++++
		: ; }

		cmp	#COURSE_LIST_END
		bne	:+
		ldx	#<(course_offsets_hard-course_offsets)
		bne	:---
	: ; }
	
	; if (course_offsets[x] != COURSE_BONUS) {
		lda	course_offsets, x
		sta	actor_level
		inx
		lda	course_offsets, x
		sta	game_platform_type
		inx
		ldy	#1
		lda	game_phase
		cmp	#GAME_slipice_PHASE
		bcc	:+ ; if (game.phase == GAME_slipice_PHASE) {
			sty	slipice_allowed

			.if	.defined(V2)
			cmp	#game_phases::hi_01|game_phases::no_06
			bcc	:+ ; if (V2 && game_phase >= no_06 && game_phase_hi) {
				jsr	lib_lsr_4
				cmp	#game_phases::hi_04>>4
				bcc	course_clamp_4 ; if (game_phase >= hi_40) {
					lda	#game_phases::hi_04>>4
				course_clamp_4: ; }
				sta	platform_disp_count
			; }
			.endif	; V2
		: ; }
		
		lda	course_offsets, x
		sta	fireball_a_spawn_debounce
		inx
		lda	course_offsets, x
		sta	fireball_b_spawn_debounce
		inx
		stx	game_load_prop_idx

		lda	#0
		sta	course_actor_offset

		jsr	fireball_timers_load
		jsr	player_data_load
		jsr	actor_data_load
	: ; }

	jsr	game_phase_inc
	jsr	course_render

	lda	#game_states::course_render
	bne	course_state_set
; ----------------------------------
; course_load_check_game_over - apply game over if player is awaiting one
	.export	course_load_check_game_over
course_load_check_game_over:
	lda	course_actor_offset
	cmp	#COURSE_ACTOR_OFFSET_SPEC
	bne	course_load_rts
	lda	game_actor_moving_count
	bne	course_load_rts
	lda	timers_nmi+2
	bne	course_load_rts ; if (course_actor_offset == COURSE_ACTOR_OFFSET_SPEC && game_actor_moving_count == 0 && timers[2] == 0) {
		ldy	#<-1

		lda	player_game_over_load_a
		beq	:+ ; if (player[0].game_over_load) {
			sty	player_game_over_a
		: ; }
		
		lda	player_game_over_load_b
		beq	:+ ; if (player[1].game_over_load) {
			sty	player_game_over_b
		: ; }
		
		lda	#COURSE_GAMEOVER_TIMER
	; } else rts;
; ----------------
; course_load_swap - set the timer for the course load
	.export	course_load_swap
course_load_swap:
	sta	timers_nmi+2
	lda	#game_states::course_load
	sta	game_state_b
	lda	#game_states::state_restore
; ----------------------------------
course_state_set:
	sta	game_state

course_load_rts:
	rts
