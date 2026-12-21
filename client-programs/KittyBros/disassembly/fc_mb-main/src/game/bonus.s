.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"
.include	"charmap.i"
.include	"chr.i"
.include	"actor.i"

.linecont	+

; ----------------------------------------------------------------------
; sys_bonus - bonus mode processing
	.export	sys_bonus
sys_bonus:
	lda	bonus_mode
	bne	:+
	rts
	: cmp	#bonus_modes::init
	bne	bonus_proc ; if (bonus_mode == init) {
		lda	#<actor_bonus_coin
		sta	course_scenery_data
		lda	#>actor_bonus_coin
		sta	course_scenery_data+1
		lda	#<PPU_VRAM_COLUMN_COUNT
		sta	course_scenery_offset
		lda	#>PPU_VRAM_COLUMN_COUNT
		sta	course_scenery_offset+1
		lda	#BONUS_COIN_MAX
		sta	course_scenery_idx
		ldx	#0
		lda	#(OBJ_SIZE*12)
		sta	oam_ptr_bonus
		: ; for (i = 10; i > 0; i--) {
			ldy	#actor_fields::active
			: ; for (field of actor) {
				lda	actor_coin_data, y
				cpy	#actor_fields::oam_ptr
				bne	:+ ; if (field == oam_ptr) {
					lda	oam_ptr_bonus
					pha
					clc
					adc	#(OBJ_SIZE*4)
					sta	oam_ptr_bonus
					pla
				jmp	:++++
				: cpy	#actor_fields::pos_x
				bne	:+ ; } else if (field == pos_x) {
					lda	bonus_coin_props, x
				bne	:+++
				: cpy	#actor_fields::pos_y
				bne	:+ ; } else if (field == pos_y) {
					lda	bonus_coin_props+1, x
				bne	:++
				: cpy	#actor_fields::ani_frame
				bne	:+ ; } else if (field == ani_frame) {
					lda	bonus_coin_props+2, x
				: ; }
				sta	(course_scenery_data), y

				iny
				cpy	#ACTOR_SIZE
				bne	:-----
			; }

			inx
			inx
			inx
			jsr	lib_ppu_add_offset_nt
			dec	course_scenery_idx
			bne	:------
		; }

		lda	#0
		sta	bonus_coin_a
		sta	bonus_coin_b
		lda	#$40
		sta	bonus_time_lo
		lda	#$01
		sta	bonus_time_mid
		lda	#BONUS_COIN_MAX
		sta	bonus_coin_total
		inc	bonus_mode
		rts
	; } else if (bonus_mode == proc) bonus_proc();
; ----------------------------------
; bonus_proc - main bonus processing
bonus_proc:
	lda	bonus_time_mid
	bne	bonus_tick_mid
	lda	bonus_time_hi
	bne	bonus_tick_hi
; ----------------
; bonus_finish - complete bonus stage
bonus_finish:
	lda	#1
	sta	course_clear

	lda	#bonus_modes::off|APU_NULL
	sta	bonus_mode
	sta	apu_sfx_triangle_req
	sta	bonus_stats_state

	lda	#16
	sta	timers_nmi+2
	lda	#game_states::bonus_stats
	sta	game_state_b
	lda	#game_states::state_restore
	sta	game_state
	rts
; ----------------
	.assert	(bonus_modes::off=0)\
	,error\
	,"bonus_modes 0 assumed"
	.assert	(APU_NULL=0)\
	,error\
	,"APU_NULL 0 assumed"
; ----------------
; bonus_tick_hi - secondary bonus tick
bonus_tick_hi:
	sta	score_calc_base
	cmp	#$18
	beq	:+
	cmp	#$13
	bne	:++
	: ; if (bonus_time_hi.in(0x18, 0x13)) {
		lda	#sfx_triangle::timer
		sta	apu_sfx_triangle_req
	: ; }

	lda	#$01
	sec
	jsr	score_bcd_subtract
	sta	bonus_time_hi
	lda	#$09
	sta	bonus_time_mid
	bne	bonus_tick
; ----------------
; bonus_tick_mid - primary bonus tick
bonus_tick_mid:
	dec	bonus_time_lo
	bne	bonus_proc_coin
	dec	bonus_time_mid
; ----------------
; bonus_tick - common bonus tick
bonus_tick:
	lda	#BONUS_TICK_LO
	sta	bonus_time_lo
	lda	#$14
	sta	ppu_read_buffer_bup
	lda	bonus_time_hi
	lsr	a
	lsr	a
	lsr	a
	lsr	a
	sta	ppu_read_buffer_bup+1
	lda	bonus_time_hi
	and	#NIBBLE_MASK_LO
	sta	ppu_read_buffer_bup+2
	lda	#$66
	sta	ppu_read_buffer_bup+3
	lda	bonus_time_mid
	sta	ppu_read_buffer_bup+4
	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_14)
	sta	dlist_buffer_update_dest
	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_14)
	sta	dlist_buffer_update_dest+1
	lda	#<ppu_read_buffer_bup
	sta	dlist_buffer_update_src
	lda	#>ppu_read_buffer_bup
	sta	dlist_buffer_update_src+1
	jsr	dlist_buffer_update
; ----------------
; bonus_proc_coin - coin handling
bonus_proc_coin:
	; if (!(timer_extra_a % 2)) {
		ldx	#<actor_bonus_coin
		ldy	#>actor_bonus_coin
	lda	timer_extra_a
	lsr	a
	bcc	:+ ; } else {
		ldx	#<actor_misc_e
		ldy	#>actor_misc_e
	: ; }
	stx	course_scenery_data_b
	sty	course_scenery_data_b+1

	lda	#5
	sta	course_scenery_idx
	lda	#0
	sta	course_scenery_offset_b
	: ; for (i = 5; i > 0; i--) {
		jsr	course_actor_load
		lda	actor_working+actor_fields::active
		beq	:++
		lda	actor_working+actor_fields::col
		bne	bonus_proc_coin_pickup
		lda	actor_working+actor_fields::timer
		bne	:+ ; if (actor.active && actor.col == none) {
			; if (actor.timer == 0) {
				lda	actor_working+actor_fields::timer_reprime
				sta	actor_working+actor_fields::timer
				jsr	ani_actor_check_a

			bonus_proc_coin_cycle:
				jsr	actor_render
			: ; }

		bonus_proc_coin_store:
			jsr	course_actor_store
		: ; }

	bonus_proc_coin_next:
		jsr	course_scenery_skip_page
		dec	course_scenery_idx
		bne	:---
	; }

	lda	bonus_coin_total
	bne	:+ ; if (bonus_coin_total == 0) {
		jmp	bonus_finish
	: ; } else {
		rts
	; }
; ----------------
.if	!.defined(V2)
BONUS_COIN_RENDER_TYPE	= actor_render_types::x8_y8
BONUS_COIN_POOF_CHR	= chr_obj::poof+3
.else
BONUS_COIN_RENDER_TYPE	= 7
BONUS_COIN_POOF_CHR	= actor_render_frames::sparkle_a
.endif	; V2
; bonus_proc_coin_pickup - coin collision handling
bonus_proc_coin_pickup:
	cmp	#actor_cols::coin_poof
	beq	:+++ ; if (actor.col != coin_poof) {
		cmp	#actor_cols::coin_touch
		bne	:+ ; if (actor.col == coin_touch) {
			inc	bonus_coin_a
		bne	:++
		: ; } else {
			inc	bonus_coin_b
		: ; }

		lda	#<actor_coin_b_ani
		sta	actor_working+actor_fields::data_ptr
		lda	#>actor_coin_b_ani
		sta	actor_working+actor_fields::data_ptr+1
		lda	#BONUS_COIN_RENDER_TYPE
		sta	actor_working+actor_fields::render_type
		ldy	#2
		jsr	oam_alloc
		lda	#actor_cols::coin_poof
		sta	actor_working+actor_fields::col
		lda	#BONUS_COIN_POOF_CHR
		sta	actor_working+actor_fields::chr_no
	bne	bonus_proc_coin_store
	; } else {
		: ; for () {
			jsr	actor_scenery_getchar
			cmp	#ACTOR_ANI_RENDER_TYPE
			beq	:+
			cmp	#ACTOR_ANI_CHR_NEXT
			beq	:++
			cmp	#ACTOR_ANI_END
			beq	:+++
			bne	bonus_proc_coin_cycle
			: ; if (char == spec_c) {
				jsr	actor_scenery_getchar
				sta	actor_working+actor_fields::render_type
				cmp	#ACTOR_RENDER_TYPE_X8_Y16
				bne	:-- ; if (actor.render_type == x8_y16) {
					ldy	#4
					jsr	oam_alloc
				; }
			jmp	:--
			; } else bonus_proc_coin_cycle();
		; }

		: ; if (char == spec_d) {
			jsr	actor_scenery_getchar
			sta	actor_working+actor_fields::chr_no
			jmp	bonus_proc_coin_cycle
		: ; } else {
			dec	bonus_coin_total

			ldy	#4
			jsr	oam_alloc

			jmp	bonus_proc_coin_next
		; }
	; }
; ----------------------------------------------------------------------
.if	!.defined(V2)
	.include	"./bonus_stats.s"
.endif	; V2
; ----------------------------------------------------------------------
; bonus_stats_init - initialize the stats header
	.export	bonus_stats_init
bonus_stats_init:
.if	.defined(V2)
	lda	#game_palette_reqs::game
	sta	game_palette_req
.endif	; V2

	jsr	lib_ppuctlr1_blk_on
	jsr	nt_init_bg1
	jsr	game_platform_attr_load
	jsr	oam_init

	jsr	score_top_label_render
	jsr	course_lives_init
	jsr	course_lives_init_a
	jsr	course_lives_init_b

	jsr	lib_ppuctlr1_blk_off

	lda	#0
	sta	bonus_stats_player_state
	sta	timers_nmi+0
	inc	bonus_stats_state
	: rts
; ----------------------------------------------------------------------
; bonus_stats_player_a - handle player a stats
	.export	bonus_stats_player_a
bonus_stats_player_a:
	lda	timers_nmi+0
	bne	:- ; if (timers[0] == 0) {
		lda	bonus_stats_player_state
		jsr	tbljmp
		.addr	bonus_stats_player_render_a
		.addr	bonus_stats_coin_render_a
		.addr	bonus_stats_multi_render_a
	; }
; ----------------------------------------------------------------------
; bonus_stats_player_b - handle player b stats
	.export	bonus_stats_player_b
bonus_stats_player_b:
	lda	timers_nmi+0
	bne	:- ; if (timers[0] == 0) {
		lda	bonus_stats_player_state
		jsr	tbljmp
		.addr	bonus_stats_player_render_b
		.addr	bonus_stats_coin_render_b
		.addr	bonus_stats_multi_render_b
	; }
; ----------------------------------------------------------------------
.if	!.defined(V2)
BONUS_STATS_PHASE	= game_phases::no_07
.else
BONUS_STATS_PHASE	= game_phases::no_08
.endif	; V2
; bonus_stats_points - grant bonus points
	.export	bonus_stats_points
bonus_stats_points:
	lda	bonus_coin_a
	clc
	adc	bonus_coin_b ; if ((bonus_coin_a + bonus_coin_b) != 10) {
		ldx	#<dlist_bonus_no_bonus
		ldy	#>dlist_bonus_no_bonus
	cmp	#10
	bne	:+++++ ; } else {
		ldx	#<dlist_bonus_5000pts
		ldy	#>dlist_bonus_5000pts
		lda	game_phase
		cmp	#BONUS_STATS_PHASE
		bcs	:+ ; if () {
			ldx	#<dlist_bonus_3000pts
			ldy	#>dlist_bonus_3000pts
			lda	#$30
		bne	:++
		: ; } else {
			lda	#$50
		: ; }
		sta	bonus_stats_score_cd
		stx	dlist_buffer_update_src
		sty	dlist_buffer_update_src+1
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_16)
		sta	dlist_buffer_update_dest
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_16)
		sta	dlist_buffer_update_dest+1
		jsr	dlist_buffer_update

		lda	bonus_stats_score_cd
		sta	score_adjust_value
		lda	player_game_over_a
		bne	:+ ; if (!player[0].game_over) {
			lda	#SCORE_MID_DIGIT_MASK|0
			sta	score_adjust_flags
			jsr	player_score_add
		: ; }

		lda	player_game_over_b
		bne	:+ ; if (!player[1].game_over) {
			lda	bonus_stats_score_cd
			sta	score_adjust_value
			lda	#SCORE_MID_DIGIT_MASK|1
			sta	score_adjust_flags
			jsr	player_score_add
		: ; }
		
		ldx	#<dlist_perfect
		ldy	#>dlist_perfect

		lda	apu_music_base_req
		ora	#music_base::perfect
		sta	apu_music_base_req
	: ; }

	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_7)
	sta	dlist_buffer_update_dest
	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_7)
	sta	dlist_buffer_update_dest+1
	stx	dlist_buffer_update_src
	sty	dlist_buffer_update_src+1
	jsr	dlist_buffer_update

.if	!.defined(KT)
	lda	#16
	jmp	course_load_swap
.else
	lda	#game_states::bonus_score_calc
	sta	game_state
	rts
.endif	; KT
; ----------------------------------------------------------------------
; bonus_stats_player_render_a - render the player a icon for stats
bonus_stats_player_render_a:
	lda	player_game_over_a
	beq	:+ ; if (player[0].game_over) {
	bonus_stats_player_render_finish:
		inc	bonus_stats_state
		rts
	: ; } else {
		lda	#<((bonus_oam_player_a_end-bonus_oam_player)-1)
		sta	bonus_stats_oam_count
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7)
		sta	dlist_buffer_update_dest
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7)
		ldx	#<rlist_player_name_a
		ldy	#>rlist_player_name_a
	; }
; ----------------
; bonus_stats_player_render - render the player icon for stats
bonus_stats_player_render:
	sta	dlist_buffer_update_dest+1
	stx	dlist_buffer_update_src
	sty	dlist_buffer_update_src+1
	jsr	dlist_buffer_update
	ldx	bonus_stats_oam_count
	ldy	#<((bonus_oam_player_a_end-bonus_oam_player_a)-1)
	: ; for (entry of bonus_oam_player_a) {
		lda	bonus_oam_player, x
		sta	oam_buffer, x
		dex
		dey
		bpl	:-
	; }

	inc	bonus_stats_player_state
	lda	#0
	sta	bonus_coin_inv
	lda	#16
	sta	timers_nmi+0
	rts
; ----------------------------------
; bonus_stats_player_render_b - render the player b icon for stats
bonus_stats_player_render_b:
	lda	player_game_over_b
	bne	bonus_stats_player_render_finish ; if (!player[1].game_over) {
		lda	#<((bonus_oam_player_b_end-bonus_oam_player)-1)
		sta	bonus_stats_oam_count
		lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_7)
		sta	dlist_buffer_update_dest
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_7)
		ldx	#<rlist_player_name_b
		ldy	#>rlist_player_name_b
		bne	bonus_stats_player_render
	; } else bonus_stats_player_render_finish();
; ----------------------------------------------------------------------
.if	!.defined(KT)
	.include	"../../data/bonus_data.s"
.endif	; KT
; ----------------------------------------------------------------------
; bonus_stats_coin_render_a - draw the coin icon for player a
bonus_stats_coin_render_a:
	lda	bonus_coin_a
	beq	:+++ ; if (bonus_coin_a > 0) {
		cmp	bonus_coin_inv
		beq	:++ ; if (bonus_coin_a != bonus_coin_inv) {
			lda	bonus_coin_inv
			asl	a
			asl	a
			asl	a
			tax ; if (bonus_coin < 6) {
				ldy	#65
			lda	bonus_coin_a
			cmp	#6
			lda	bonus_coin_inv
			bcc	:+ ; } else if (bonus_coin >= 6) {
				ldy	#56
			cmp	#5
			bcc	:+ ; } else if (bonus_coin_inv >= 5) {
				ldy	#74

			bonus_stats_coin_float:
				sec
				sbc	#5
			: ; }

		; bonus_stats_coin_render - draw the coin icon
		bonus_stats_coin_render:
			sty	bonus_coin_pos_y

			asl	a
			asl	a
			sta	bonus_coin_pos_x
			asl	a
			clc
			adc	bonus_coin_pos_x
			adc	#112
			sta	oam_buffer+(OBJ_SIZE*12)+OBJ_POS_H, x
			sta	oam_buffer+(OBJ_SIZE*13)+OBJ_POS_H, x
			lda	#obj_attr::color2
			sta	oam_buffer+(OBJ_SIZE*12)+OBJ_ATTR, x
			sta	oam_buffer+(OBJ_SIZE*13)+OBJ_ATTR, x
			lda	#chr_obj::coin+5
			sta	oam_buffer+(OBJ_SIZE*12)+OBJ_CHR_NO, x
			lda	#chr_obj::coin+6
			sta	oam_buffer+(OBJ_SIZE*13)+OBJ_CHR_NO, x
			lda	bonus_coin_pos_y
			sta	oam_buffer+(OBJ_SIZE*12)+OBJ_POS_V, x
			clc
			adc	#PPU_CHR_HEIGHT_PX
			sta	oam_buffer+(OBJ_SIZE*13)+OBJ_POS_V, x
			inc	bonus_coin_inv

			lda	#10
			sta	timers_nmi+0

			lda	#music_base::coin_count
			sta	apu_music_base_req
			rts
		: ; } else {
			inc	bonus_stats_player_state

			lda	#16
			sta	timers_nmi+0
			rts
		; }
	: ; } else {
		lda	#0
		sta	bonus_stats_player_state
		inc	bonus_stats_state

		lda	#16
		sta	timers_nmi+0
		rts
	; }
; ----------------------------------
; bonus_stats_coin_render_b - draw the coin icon for player b
bonus_stats_coin_render_b:
	lda	bonus_coin_b
	beq	:-
	cmp	bonus_coin_inv
	beq	:-- ; if (bonus_coin_b != bonus_coin_inv) {
		lda	bonus_coin_inv
		asl	a
		asl	a
		asl	a

		clc
		adc	#$50
		tax ; if (bonus_coin < 6) {
			ldy	#121
		lda	bonus_coin_b
		cmp	#6
		lda	bonus_coin_inv
		bcc	bonus_stats_coin_render ; } else if (bonus_coin >= 6) {
			ldy	#112
		cmp	#5
		bcc	bonus_stats_coin_render ; } else if (bonus_coin_inv >= 5) {
			ldy	#130
		bcs	bonus_stats_coin_float ; }
	; }
; ----------------------------------------------------------------------
; bonus_stats_multi_render_a - render coin multiplier value for player a
bonus_stats_multi_render_a:
.if	.defined(KT)
	lda	#$01
	sta	game_score_update_req_a
.endif	; KT

	lda	#0
	sta	bonus_score_adjust_flags
	ldx	#<(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_23)
	ldy	#>(PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_23)
	lda	bonus_coin_a
; ----------------
; bonus_stats_multi_render - render coin multiplier value
bonus_stats_multi_render:
	sta	bonus_coin_count
	stx	dlist_buffer_update_dest
	sty	dlist_buffer_update_dest+1
	lda	#<rlist_bonus_coin_multi
	sta	dlist_buffer_update_src
	lda	#>rlist_bonus_coin_multi
	sta	dlist_buffer_update_src+1
	jsr	dlist_buffer_update

	lda	#0
	sta	score_action_negate
	sta	score_digits_ab
	sta	score_digits_ef

	ldy	#$08
	sty	score_calc_base
	: ; if () {
		clc
		jsr	score_bcd_add
		bcc	:+ ; if () {
			inc	score_digits_ab
		: ; }
		dec	bonus_coin_count
		bne	:--
	; }
	sta	score_digits_cd

	lda	bonus_score_adjust_flags
	jsr	score_adjust
	lda	#32
	sta	timers_nmi+0
	lda	#0
	sta	bonus_stats_player_state
	inc	bonus_stats_state
	rts
; ----------------------------------
; bonus_stats_multi_render_b - render coin multiplier value for player b
bonus_stats_multi_render_b:
	lda	#1
.if	.defined(KT)
	sta	game_score_update_req_b
.endif	; KT
	sta	bonus_score_adjust_flags
	ldx	#<(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_23)
	ldy	#>(PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_23)
	lda	bonus_coin_b
	bne	bonus_stats_multi_render
; ----------------------------------------------------------------------
.if	!.defined(KT)
	.include	"../../data/actor/defs/coin.s"
	.include	"../../data/bonus_props.s"
.endif	; !KT
