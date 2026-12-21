.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"slot.i"
.include	"fileids.i"
.include	"chr_ext.i"
.include	"charmap.slot.i"
.include	"sound.i"

.linecont	+

.segment	"PRG_SLOT_CODE"

	.export	kt_slot_proc
	.export	kt_slot_mode_tbl
	.export	kt_slot_mode_vec_00
	.export	kt_slot_mode_vec_01
	.export	kt_slot_mode_vec_02
	.export	kt_slot_mode_vec_03
	.export	kt_slot_mode_vec_04
	.export	kt_slot_mode_vec_05
	.export	kt_slot_mode_vec_06
	.export	kt_slot_mode_vec_07
	.export	kt_slot_mode_vec_08
	.export	kt_slot_mode_vec_09
	.export	kt_slot_mode_vec_0A
	.export	kt_slot_mode_vec_0B
kt_slot_proc:
	lda	kt_slot_mode
	jsr	fdsbios_tbljmp
kt_slot_mode_tbl:
kt_slot_mode_vec_00:	.addr	kt_slot_proc_init
kt_slot_mode_vec_01:	.addr	kt_slot_cursor_proc
kt_slot_mode_vec_02:	.addr	kt_slot_tap_reel
kt_slot_mode_vec_03:	.addr	kt_slot_prize_calc
kt_slot_mode_vec_04:	.addr	kt_slot_check_done
kt_slot_mode_vec_05:	.addr	kt_slot_presave_menu_init
kt_slot_mode_vec_06:	.addr	kt_slot_presave_menu_proc
kt_slot_mode_vec_07:	.addr	kt_slot_timer_cooldown
kt_slot_mode_vec_08:	.addr	kt_slot_save_menu_init
kt_slot_mode_vec_09:	.addr	kt_slot_save_menu_proc
kt_slot_mode_vec_0A:	.addr	kt_slot_mode_top_five
kt_slot_mode_vec_0B:	.addr	kt_slot_mode_select_next
kt_slot_mode_tbl_end:
; ----------------
	.assert	(((kt_slot_mode_tbl_end-kt_slot_mode_tbl)/WORD_SIZE)=kt_slot_modes::count)\
	,error\
	,"kt_slot_mode_tbl mis-sized"
; ----------------------------------------------------------------------
kt_slot_chr_count:	.byte	0
kt_slot_score_dec_wait:	.byte	0
; ----------------------------------------------------------------------
; kt_slot_proc_init - initialize slot screen
kt_slot_proc_init:
	lda	#0
	sta	kt_slot_saved_player_a
	sta	kt_slot_saved_player_b

	lda	kt_slot_mode_saveonly_req
	bne	:+
	lda	kt_player_count
	bne	:++
	: ; if (kt_slot_mode_saveonly_req || kt_player_count == 1) {
		lda	#kt_slot_modes::presave_menu_init
		sta	kt_slot_mode
	jmp	:++++
	: ; } else {
		lda	#ppu_ctlr0::int\
			|ppu_ctlr0::sprite_8\
			|ppu_ctlr0::bg_seg0\
			|ppu_ctlr0::obj_seg1\
			|ppu_ctlr0::inc_1\
			|ppu_ctlr0::bg1
		sta	ppu_ctlr0_b

		jsr	lib_disp_blk_on
		jsr	lib_disp_vblk_off

		jsr	oam_init_fds

		lda	ppu_ctlr1_b
		and	#<~ppu_ctlr1::objlblk_bit
		sta	ppu_ctlr1_b

		lda	score_counter_ef
		cmp	#$70
		bcc	:+ ; if (score_counter_ef >= 0x70) {
			inc	kt_slot_score_dec_wait
		: ; }
		cmp	#$40
		bcc	:+ ; if (score_counter_ef >= 0x40) {
			inc	kt_slot_score_dec_wait
		: ; }
		inc	kt_slot_score_dec_wait

		lda	#kt_fds_music_base::slot
		sta	kt_apu_music_base_req_b

		lda	#>chr_cge_obj
		ldy	#>PPU_VRAM_CHR1
		jsr	lib_chr_ram_write

		lda	#game_palette_reqs_kt::palette_f
		sta	game_palette_req_kt

		lda	#>PPU_VRAM_BG1
		ldx	#chr_slot_bg::blank_03
		ldy	#PPU_BG_COLOR_LINE_0_ALL
		jsr	fdsbios_ppu_fill

		jsr	fdsbios_ppu_displist_write
		.addr	dlist_slot_bg

		lda	#chr_slot_bg::dakuten_lo
		sta	lib_text_script_data_a_1
		lda	#chr_slot_bg::handakuten_lo
		sta	lib_text_script_data_a_2

		lda	#3
		sta	kt_slot_reels_moving
		sta	kt_slot_reel_count
		lda	#0
		sta	kt_slot_reel_results+0
		sta	kt_slot_reel_results+1
		sta	kt_slot_reel_results+2
		sta	kt_slot_reel_timer
		sta	kt_slot_actors_done

		jsr	kt_slot_place_result
		ldx	#OAM_PTR_A
		jsr	kt_slot_place_result
		ldx	#OAM_PTR_B
		jsr	kt_slot_place_result
		ldx	#OAM_PTR_C
		jsr	kt_slot_place_result

		jsr	kt_slot_reels_init

		lda	#4
		sta	kt_slot_chr_count

		lda	#79
		sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_V
		lda	#chr_cge_obj::cursor_down
		sta	oam_buffer+OAM_PTR_CURSOR+OBJ_CHR_NO
		lda	#obj_attr::color0
		sta	oam_buffer+OAM_PTR_CURSOR+OBJ_ATTR
		lda	#124
		sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_H

		lda	#79
		sta	kt_slot_cursor_pos_y
		lda	#1
		sta	kt_slot_cursor_on
		sta	kt_slot_cursor_debounce

		inc	kt_slot_mode

		jsr	lib_disp_vblk_on
		jsr	lib_disp_blk_off
	: ; }

	rts
; ----------------------------------------------------------------------
kt_slot_string_id:	.byte	kt_slot_strings::unfortunate
; ----------------------------------------------------------------------
; kt_slot_cursor_proc - blink the cursor until joypad A
kt_slot_cursor_proc:
	lda	joypad_p1_b
	and	#joypad_button::face_a
	beq	:+ ; if (joypad.a) {
		ldx	#kt_fds_sfx_wave::no_08
		stx	kt_apu_sfx_wave_req_b

		inc	kt_slot_mode

		lda	#240
		sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_V
	jmp	:++
	: ; } else {
		jsr	kt_slot_cursor_blink
	: ; }

	rts
; ----------------------------------------------------------------------
	.export	kt_slot_cursor_debounce
	.export	kt_slot_cursor_pos_y
kt_slot_cursor_debounce:	.byte	0
kt_slot_cursor_on:		.byte	0
kt_slot_cursor_pos_y:		.byte	0
; ----------------
; kt_slot_cursor_blink - blink the cursor
	.export	kt_slot_cursor_blink
kt_slot_cursor_blink:
	dec	kt_slot_cursor_debounce
	bne	:++ ; if (--debounce == 0) {
		lda	kt_slot_cursor_on
		eor	#1
		sta	kt_slot_cursor_on
		beq	:+ ; if (on) {
			lda	#16
			sta	kt_slot_cursor_debounce
			lda	kt_slot_cursor_pos_y
			sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_V
		jmp	:++
		: ; } else {
			lda	#7
			sta	kt_slot_cursor_debounce
			lda	#240
			sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_V
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
kt_slot_reel_count:	.byte	3
; ----------------
; kt_slot_tap_reel - handle tapping A to stop reels
kt_slot_tap_reel:
	lda	joypad_p1_b
	and	#joypad_button::face_a
	beq	:+++ ; if (joypad.a) {
		ldx	#kt_fds_sfx_wave::no_09
		stx	kt_apu_sfx_wave_req_b

		ldy	#2
		lda	kt_slot_reel_count
		cmp	#3
		bne	:+ ; if (L712D == 3) {
			sty	kt_slot_reel_timers+0
			dec	kt_slot_reel_count
		jmp	:+++
		: cmp	#2
		bne	:+ ; } else if (L712D == 2) {
			sty	kt_slot_reel_timers+1
			dec	kt_slot_reel_count
		jmp	:++
		: cmp	#1
		bne	:+ ; } else if (L712D == 1) {
			sty	kt_slot_reel_timers+2
			dec	kt_slot_reel_count
		; }
	: ; }

	lda	kt_slot_reels_moving
	cmp	#0
	bne	:+ ; if (kt_slot_reels_moving == 0) {
		inc	kt_slot_mode
	: ; }

	jmp	kt_slot_reel_stops
; ----------------------------------------------------------------------
; kt_slot_prize_calc_proc - calculate the prize for a slots win
kt_slot_prize_calc:
	lda	kt_slot_reel_results+0
	cmp	#2
	bne	:+++
	lda	kt_slot_reel_results+1
	cmp	#2
	beq	:+
	jmp	:+++++
	: lda	kt_slot_reel_results+2
	cmp	#2
	beq	:+
	jmp	:++++++++++
	: ; if (kt_reels = [ 2, 2, 2 ]) {
		lda	#kt_slot_strings::lives_4
		sta	kt_slot_string_id
		jsr	kt_slot_strings_write
		lda	#4
		jmp	:+++++++
	: ; }
	lda	kt_slot_reel_results+0
	bne	:+
	lda	kt_slot_reel_results+1
	cmp	#3
	bne	:+++
		lda	kt_slot_reel_results+2
		cmp	#1
		beq	:+++++
		cmp	#3
		beq	:+++++
		jmp	:++++
	: lda	kt_slot_reel_results+1
	cmp	#1
	bne	:+
		lda	kt_slot_reel_results+2
		bne	:+++
		jmp	:++++
	: lda	kt_slot_reel_results+1
	cmp	#3
	bne	:+
	lda	kt_slot_reel_results+2
	cmp	#1
	beq	:++
	cmp	#3
	beq	:++
	: lda	kt_slot_reel_results+1
	cmp	#1
	bne	:+++++
	lda	kt_slot_reel_results+2
	bne	:+++++ ; if (winner) {
		: ; if () {
			lda	#kt_slot_strings::lives_1
			sta	kt_slot_string_id
			jsr	kt_slot_strings_write
			lda	#1
		jmp	:++
		: ; } else {
			lda	#kt_slot_strings::lives_2
			sta	kt_slot_string_id
			jsr	kt_slot_strings_write
			lda	#2
		: ; }
		inc	kt_slot_mode_saveonly_req
		sta	kt_lives_count

		lda	#kt_fds_music_base::slot_winner
		sta	kt_apu_music_base_req_b

		lda	#1
		sta	kt_slot_finished

		inc	kt_slot_mode

		lda	#<kt_slot_oam_player_stand
		sta	lib_oam_list_ptr
		lda	#>kt_slot_oam_player_stand
		sta	lib_oam_list_ptr+1
		ldy	#OAM_PTR_D
		jsr	lib_oam_list_write

		lda	kt_lives_count
		cmp	#2
		bcc	:+ ; if (kt_lives_count >= 2) {
			ldy	#(OAM_PTR_D+(OAM_PTR_D_SIZE*1))
			jsr	lib_oam_list_write

			lda	kt_lives_count
			cmp	#4
			bcc	:+ ; if (kt_lives_count >= 4) {
				ldy	#(OAM_PTR_D+(OAM_PTR_D_SIZE*2))
				jsr	lib_oam_list_write

				ldy	#(OAM_PTR_D+(OAM_PTR_D_SIZE*3))
				jsr	lib_oam_list_write
			; }
		: ; }

		lda	#6
		sta	kt_slot_chr_count
	jmp	:++
	: ; } else {
		lda	#kt_fds_music_base::slot_loser
		sta	kt_apu_music_base_req_b

		dec	kt_slot_score_dec_wait
		bne	:++++ ; if (--dec_wait == 0) {
			lda	#kt_slot_strings::unfortunate
			sta	kt_slot_string_id
			jsr	kt_slot_strings_write

			lda	#0
			sta	kt_slot_finished

			inc	kt_slot_mode

			lda	#<kt_slot_oam_shellcreeper_basic
			sta	lib_oam_list_ptr
			lda	#>kt_slot_oam_shellcreeper_basic
			sta	lib_oam_list_ptr+1
			ldy	#OAM_PTR_D
			jsr	lib_oam_list_write
		; }
	: ; }

	; if (winner || dec_wait == 0) {
		lda	#16
		sta	kt_slot_actor_post_step_timers+0
		sta	kt_slot_actor_post_step_timers+1
		sta	kt_slot_actor_post_step_timers+2
		sta	kt_slot_actor_post_step_timers+3
		sta	kt_slot_actor_post_step_timers+4

		lda	#0
		ldy	#0
		: ; for (entry of kt_slot_actor_data_b) {
			sta	kt_slot_actor_ani_frame, y
			iny
			cpy	#<(kt_slot_actor_data_b_end-kt_slot_actor_ani_frame)
			bne	:-
		; }

		lda	#nmi_addr_kt_b::slot_window
		sta	nmi_buffer_ptr_fds_b

		ldy	#0
		: ; for (entry of kt_slot_actor_ids) {
			sta	kt_slot_actor_data_a, y
			iny
			cpy	#<(kt_slot_actor_data_a_end-kt_slot_actor_data_a)
			bne	:-
		; }

		rts
	: ; } else {
		lda	#kt_slot_strings::try_again
		sta	kt_slot_string_id
		jsr	kt_slot_strings_write

		lda	#kt_slot_modes::timer_cooldown
		sta	kt_slot_mode
		rts
	; }
; ----------------------------------------------------------------------
; kt_slot_timer_cooldown - await sound effects cooldown
kt_slot_timer_cooldown:
	lda	apu_sfx_timer_len
	bne	:+ ; if (sfx_timer_len == 0) {
		lda	#kt_slot_modes::cursor_proc
		sta	kt_slot_mode

		lda	#3
		sta	kt_slot_reels_moving
		sta	kt_slot_reel_count

		lda	#kt_fds_music_base::slot
		sta	kt_apu_music_base_req_b
	: ; }

	rts
; ----------------------------------------------------------------------
	.export	kt_slot_actors_done
kt_slot_finished:	.byte	0
kt_slot_actors_done:	.byte	0
; ----------------
; kt_slot_check_done - handle end of slots events
kt_slot_check_done:
	lda	kt_slot_finished
	bne	:+ ; if (!kt_slot_finished) {
		jsr	kt_slot_actor_proc
	jmp	:++
	: ; } else {
		jsr	kt_slot_actors_post
	: ; }
	
	lda	kt_slot_actors_done
	beq	:++ ; if (actors_done) {
		lda	#kt_fds_music_base::null
		sta	kt_apu_music_base_req_b

		lda	kt_slot_finished
		beq	:+ ; if (finished) {
			inc	kt_mode
		jmp	:++
		: ; } else {
			inc	kt_slot_mode
		; }
	: ; }
	
	rts
; ----------------------------------------------------------------------
; kt_slot_actors_post - secondary actor routines
kt_slot_actors_post:
	lda	#OAM_PTR_D
	sta	kt_slot_actor_id
	ldy	#1
	jsr	kt_slot_actor_load
	jsr	kt_slot_actor_post_step
	ldy	#1
	jsr	kt_slot_actor_store

	lda	kt_lives_count
	cmp	#2
	bcc	:+
	lda	kt_slot_actor_counter+1
	cmp	#16
	bcc	:+ ; if (kt_lives_count >= 2 && kt_slot_actor_ids[1] >= 16) {
		lda	#(OAM_PTR_D+(OAM_PTR_D_SIZE*1))
		sta	kt_slot_actor_id
		ldy	#2
		jsr	kt_slot_actor_load
		jsr	kt_slot_actor_post_step
		ldy	#2
		jsr	kt_slot_actor_store

		lda	kt_lives_count
		cmp	#4
		bcc	:+
		lda	kt_slot_actor_counter+2
		cmp	#16
		bcc	:+ ; if (kt_lives_count >= 4 && kt_slot_actor_ids[2] >= 16) {
			lda	#(OAM_PTR_D+(OAM_PTR_D_SIZE*2))
			sta	kt_slot_actor_id
			ldy	#3
			jsr	kt_slot_actor_load
			jsr	kt_slot_actor_post_step
			ldy	#3
			jsr	kt_slot_actor_store

			lda	kt_slot_actor_counter+3
			cmp	#16
			bcc	:+ ; if (kt_slot_actor_ids[3] >= 16) {
				lda	#(OAM_PTR_D+(OAM_PTR_D_SIZE*3))
				sta	kt_slot_actor_id
				ldy	#4
				jsr	kt_slot_actor_load
				jsr	kt_slot_actor_post_step
				ldy	#4
				jsr	kt_slot_actor_store
			; }
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_slot_actor_load - pull in the current actor
kt_slot_actor_load:
	lda	kt_slot_actor_post_step_timers, y
	sta	kt_slot_actor_post_step_timers+0

	lda	kt_slot_actor_counter, y
	sta	kt_slot_actor_counter
	cmp	#136
	bcs	:+ ; if (counter < 136) {
		lda	#0
		sta	kt_slot_actors_done
	: ; }

	lda	kt_slot_actor_ani_frame, y
	sta	kt_slot_actor_ani_frame
	lda	kt_slot_actor_ani_frame_spec, y
	sta	kt_slot_actor_ani_frame_spec
	rts
; ----------------------------------------------------------------------
; kt_slot_actor_store - write out the current actor
kt_slot_actor_store:
	lda	kt_slot_actor_post_step_timers+0
	sta	kt_slot_actor_post_step_timers, y

	lda	kt_slot_actor_counter
	sta	kt_slot_actor_counter, y
	cmp	#136
	bcc	:+ ; if (counter >= 136) {
		lda	#1
		sta	kt_slot_actors_done
	: ; }
	
	lda	kt_slot_actor_ani_frame
	sta	kt_slot_actor_ani_frame, y
	lda	kt_slot_actor_ani_frame_spec
	sta	kt_slot_actor_ani_frame_spec, y
	rts
; ----------------------------------------------------------------------
	.export	kt_slot_string_list
	.export	kt_slot_string_list_unfortunate
	.export	kt_slot_string_list_lives_1
	.export	kt_slot_string_list_lives_2
	.export	kt_slot_string_list_lives_4
	.export	kt_slot_string_list_try_again
kt_slot_string_list:
kt_slot_string_list_unfortunate: .addr	kt_slot_string_unfortunate, kt_slot_string_blank
kt_slot_string_list_lives_1:	.addr	kt_slot_string_congrats, kt_slot_string_lives_1
kt_slot_string_list_lives_2:	.addr	kt_slot_string_congrats, kt_slot_string_lives_2
kt_slot_string_list_lives_4:	.addr	kt_slot_string_congrats, kt_slot_string_lives_4
kt_slot_string_list_try_again:	.addr	kt_slot_string_unfortunate, kt_slot_string_try_again
; ----------------------------------------------------------------------
; kt_slot_strings_write - request two strings for the slot screen
kt_slot_strings_write:
	ldy	#2
	: ; for (y = 2; y > 0; y--) {
		tya

		pha
		lda	#3
		sta	lib_text_superscript_2_stage
		jsr	lib_core_loop
		jsr	lib_core_loop
		jsr	lib_core_loop
		lda	#0
		sta	lib_text_script_data_a_id
		jsr	kt_slot_string_write_do
		jsr	lib_core_loop
		inc	kt_slot_string_id
		pla

		tay
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
; kt_slot_string_write_do - step through a string for the slot screen
kt_slot_string_write_do:
	lda	kt_slot_string_id
	asl	a
	tay
	lda	kt_slot_string_list, y
	sta	kt_slot_string_ptr
	lda	kt_slot_string_list+1, y
	sta	kt_slot_string_ptr+1
	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
	sta	lib_text_ptr
	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_8)
	sta	lib_text_ptr+1
	ldy	#0
	: ; for (y = 0; kt_slot_string_ptr[y] != END; y++) {
		lda	(kt_slot_string_ptr), y
		cmp	#KT_SLOT_STRING_END
		beq	:++++ ; if (*string != KT_SLOT_STRING_END) {
			cmp	#chr_slot_bg::dakuten_lo
			bne	:+ ; if (*string == dakuten) {
				lda	#1
			jmp	:++
			: cmp	#chr_slot_bg::handakuten_lo
			bne	:++ ; } else if (*string == handakuten) {
				lda	#2
			: ; }
			; if (*string.in(dakuten, handakuten)) {
				sta	lib_text_script_data_a_id

				iny
				lda	(kt_slot_string_ptr), y
			: ; }
			sta	lib_text_script_data_b
			tya

			pha
			lda	#1
			sta	lib_text_req
			jsr	lib_core_loop
			inc	lib_text_ptr+1
			pla

			tay
			iny
			jmp	:----
		; } else break;
	: ; }

	rts
; ----------------------------------------------------------------------
kt_slot_result_positions:
kt_slot_result_a_pos:
	.byte	134, 64
	.byte	134, 72
	.byte	142, 64
	.byte	142, 72
	.byte	114, 64
	.byte	114, 72
	.byte	122, 64
	.byte	122, 72

kt_slot_result_b_pos:
	.byte	134, 120
	.byte	134, 128
	.byte	142, 120
	.byte	142, 128
	.byte	114, 120
	.byte	114, 128
	.byte	122, 120
	.byte	122, 128

kt_slot_result_c_pos:
	.byte	134, 176
	.byte	134, 184
	.byte	142, 176
	.byte	142, 184
	.byte	114, 176
	.byte	114, 184
	.byte	122, 176
	.byte	122, 184
; ----------------------------------------------------------------------
kt_slot_result_oam_idx:	.byte	0
; ----------------
; kt_slot_place_result - place the result sprite
kt_slot_place_result:
	cpx	#OAM_PTR_A
	bne	:+ ; if (obj == a) {
		ldy	#<(kt_slot_result_a_pos-kt_slot_result_positions)
	jmp	:+++
	: cpx	#OAM_PTR_B
	bne	:+ ; } else if (obj == b) {
		ldy	#<(kt_slot_result_b_pos-kt_slot_result_positions)
	jmp	:++
	: ; } else {
		ldy	#<(kt_slot_result_c_pos-kt_slot_result_positions)
	: ; }
	lda	#8
	sta	kt_slot_result_oam_idx
	: ; for (entry of kt_slot_result_positions) {
		lda	kt_slot_result_positions, y
		sta	oam_buffer+OBJ_POS_V, x
		inx
		inx
		inx
		iny
		lda	kt_slot_result_positions, y
		sta	oam_buffer+OBJ_POS_H-3, x
		inx
		iny
		dec	kt_slot_result_oam_idx
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
kt_slot_reel_current:	.byte	0
; ----------------
; kt_slot_reel_stops - step stop processes for reels
kt_slot_reel_stops:
	lda	kt_slot_reels_moving
	beq	:+++++++ ; if (kt_slot_reels_moving > 0) {
		cmp	#3
		bne	:++ ; if (kt_slot_reels_moving == 3) {
			lda	#<(kt_slot_reel_timer_a-kt_slot_reel_timers)
			sta	kt_slot_reel_current

			lda	kt_slot_reel_timers+0
			bne	:+ ; if (kt_slot_reel_timers[0] == 0) {
				jsr	kt_slot_reel_stop_proc
				jsr	kt_slot_reel_stop_proc
			: ; }

			jsr	kt_slot_reel_stop_proc
			jsr	kt_slot_reel_stop_proc
		jmp	:++
		: cmp	#2
		bne	:+++
		: ; if (kt_slot_reels_moving == 2) {
			lda	#<(kt_slot_reel_timer_b-kt_slot_reel_timers)
			sta	kt_slot_reel_current

			lda	kt_slot_reel_timers+1
			bne	:+ ; if (kt_slot_reel_timers[1] == 0) {
				jsr	kt_slot_reel_stop_proc
				jsr	kt_slot_reel_stop_proc
			: ; }
			
			jsr	kt_slot_reel_stop_proc
			jsr	kt_slot_reel_stop_proc
		: ; }

		lda	#<(kt_slot_reel_timer_c-kt_slot_reel_timers)
		sta	kt_slot_reel_current

		lda	kt_slot_reel_timers+2
		bne	:+ ; if (kt_slot_reel_timers[2] == 0) {
			jsr	kt_slot_reel_stop_proc
			jsr	kt_slot_reel_stop_proc
		: ; }

		jsr	kt_slot_reel_stop_proc
		jsr	kt_slot_reel_stop_proc
	: ; }

	rts
; ----------------------------------------------------------------------
kt_slot_oam_lists_logo_a:
	.addr	kt_slot_shortlist_player_a
	.addr	kt_slot_shortlist_logo_a
	.addr	kt_slot_shortlist_player_a
	.addr	kt_slot_shortlist_player_b

kt_slot_oam_lists_logo_b:
	.addr	kt_slot_shortlist_player_a
	.addr	kt_slot_shortlist_logo_b
	.addr	kt_slot_shortlist_player_b
	.addr	kt_slot_shortlist_shellcreeper_low

kt_slot_oam_lists_logo_c:
	.addr	kt_slot_shortlist_player_b
	.addr	kt_slot_shortlist_logo_c
	.addr	kt_slot_shortlist_player_b
	.addr	kt_slot_shortlist_player_a

kt_slot_reels_moving:	.byte	0

kt_slot_reel_results:
kt_slot_reel_result_a:	.byte	0
kt_slot_reel_result_b:	.byte	0
kt_slot_reel_result_c:	.byte	0
kt_slot_reel_results_end:
	.assert	((kt_slot_reel_results_end-kt_slot_reel_results)=(kt_slot_reel_timers_end-kt_slot_reel_timers))\
	,error\
	,"kt_slot_reel_results mis-sized"

kt_slot_reel_timer:	.byte	0

kt_slot_reel_timers:
kt_slot_reel_timer_a:	.byte	0
kt_slot_reel_timer_b:	.byte	0
kt_slot_reel_timer_c:	.byte	0
kt_slot_reel_timers_end:
; ----------------
; kt_slot_reel_stop_proc - process the stopping of a reel
kt_slot_reel_stop_proc:
	ldy	kt_slot_reel_current
	lda	kt_slot_reel_timers, y
	sta	kt_slot_reel_timer

	tya
	asl	a
	asl	a
	asl	a
	asl	a
	asl	a
	tax
	jsr	kt_slot_reel_roll_down

	ldx	kt_slot_reel_current
	lda	kt_slot_reel_timer
	sta	kt_slot_reel_timers, x

	bcc	:+++++ ; if (L755E(reel_current*(OBJ_SIZE*8))) {
		inc	kt_slot_reel_results, x
		lda	kt_slot_reel_results, x
		cmp	#4
		bne	:+ ; if (++kt_slot_reel_results[x] == 4) {
			lda	#0
			sta	kt_slot_reel_results, x
		: ; }
		lda	kt_slot_reel_results, x
		asl	a
		tay
		cpx	#(kt_slot_reel_result_a-kt_slot_reel_results)
		bne	:+ ; if (reel_current == a) {
			lda	kt_slot_oam_lists_logo_a, y
			sta	lib_oam_list_ptr
			lda	kt_slot_oam_lists_logo_a+1, y
			sta	lib_oam_list_ptr+1
			lda	#OAM_PTR_A

			pha
			ldx	#OAM_PTR_A+(OBJ_SIZE*4)
			jmp	:+++
		: dex
		bne	:+ ; } else if (reel_current == b) {
			lda	kt_slot_oam_lists_logo_b, y
			sta	lib_oam_list_ptr
			lda	kt_slot_oam_lists_logo_b+1, y
			sta	lib_oam_list_ptr+1
			lda	#OAM_PTR_B

			pha
			ldx	#OAM_PTR_B+(OBJ_SIZE*4)
			jmp	:++
		: ; } else {
			lda	kt_slot_oam_lists_logo_c, y
			sta	lib_oam_list_ptr
			lda	kt_slot_oam_lists_logo_c+1, y
			sta	lib_oam_list_ptr+1
			lda	#OAM_PTR_C

			pha
			ldx	#OAM_PTR_C+(OBJ_SIZE*4)
		: ; }

		jsr	kt_slot_oam_chr_shortlist_set
		pla

		tax
		jsr	kt_slot_place_result
	: ; }
		
	rts
; ----------------------------------------------------------------------
; kt_slot_reel_roll_down - roll down and stop reel
kt_slot_reel_roll_down:
	lda	oam_buffer+OBJ_POS_V, x
	cmp	#153
	beq	:++ ; if (obj.pos_y != 153) {
		ldy	#8
		: ; for (entry of sprite) {
			inc	oam_buffer+OBJ_POS_V, x
			inx
			inx
			inx
			inx
			dey
			bne	:-
		; }

		clc
	jmp	:++++
	: ; } else {
		lda	kt_slot_reel_timer
		beq	:+
		dec	kt_slot_reel_timer
		bne	:+ ; if (--kt_slot_reel_timer <= 0) {
			dec	kt_slot_reels_moving
		: ; }

		txa
		clc
		adc	#(OBJ_SIZE*4)
		tay
		lda	#(OBJ_SIZE*4)
		sta	kt_slot_oam_swap_count
		: ; for (entry of swap) {
			lda	oam_buffer, y
			sta	oam_buffer, x
			inx
			iny
			dec	kt_slot_oam_swap_count
			bne	:-
		; }

		sec
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_slot_reels_init - initialize the slot reels
kt_slot_reels_init:
	lda	#<kt_slot_shortlist_logo_a
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_logo_a
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_A
	jsr	kt_slot_oam_chr_shortlist_set

	lda	#<kt_slot_shortlist_logo_b
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_logo_b
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_B
	jsr	kt_slot_oam_chr_shortlist_set

	lda	#<kt_slot_shortlist_logo_c
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_logo_c
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_C
	jsr	kt_slot_oam_chr_shortlist_set

	lda	#<kt_slot_shortlist_player_a
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_player_a
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_A+(OBJ_SIZE*4)
	jsr	kt_slot_oam_chr_shortlist_set
	ldx	#OAM_PTR_B+(OBJ_SIZE*4)
	jsr	kt_slot_oam_chr_shortlist_set
	ldx	#OAM_PTR_C+(OBJ_SIZE*4)
	jsr	kt_slot_oam_chr_shortlist_set

	rts
; ----------------------------------------------------------------------
; kt_slot_oam_chr_shortlist_set - setup short (CHR, attr) object list
	.export	kt_slot_oam_chr_shortlist_set
kt_slot_oam_chr_shortlist_set:
	ldy	#0
	: ; for (chr of oam) {
		inx
		lda	(lib_oam_list_ptr), y
		sta	oam_buffer+OBJ_CHR_NO-1, x
		inx
		iny
		lda	(lib_oam_list_ptr), y
		sta	oam_buffer+OBJ_ATTR-2, x
		inx
		inx
		iny
		cpy	#8
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
; kt_slot_obj_pos_x_dec - decrement object horizontal (X) position
	.export	kt_slot_obj_pos_x_dec
kt_slot_obj_pos_x_dec:
	ldy	kt_slot_chr_count
	: ; for (chr of oam) {
		inx
		inx
		inx
		dec	oam_buffer+OBJ_POS_H-3, x
		inx
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
kt_slot_obj_unit:	.byte	0
; ----------------
; kt_slot_obj_pos_y_sub - subtract from object vertical (Y) position
	.export	kt_slot_obj_pos_y_sub
kt_slot_obj_pos_y_sub:
	sta	kt_slot_obj_unit

	ldy	kt_slot_chr_count
	: ; for (chr of oam) {
		lda	oam_buffer+OBJ_POS_V, x
		sec
		sbc	kt_slot_obj_unit
		sta	oam_buffer+OBJ_POS_V, x
		inx
		inx
		inx
		inx
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
; kt_slot_obj_pos_x_inc - increment object horizontal (X) position
	.export	kt_slot_obj_pos_x_inc
kt_slot_obj_pos_x_inc:
	ldy	kt_slot_chr_count
	: ; for (chr of oam) {
		inx
		inx
		inx
		inc	oam_buffer+OBJ_POS_H-3, x
		inx
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
; kt_slot_obj_pos_y_add - add to object vertical (Y) position
	.export	kt_slot_obj_pos_y_add
kt_slot_obj_pos_y_add:
	sta	kt_slot_obj_unit
	ldy	kt_slot_chr_count
	: ; for (chr of oam) {
		lda	oam_buffer+OBJ_POS_V, x
		clc
		adc	kt_slot_obj_unit
		sta	oam_buffer+OBJ_POS_V, x
		inx
		inx
		inx
		inx
		dey
		bne	:-
	; }

	rts
