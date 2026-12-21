.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"oshirase.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"
.include	"sound.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_mode_inc - unused mode increment
kt_mode_inc:
	inc	kt_mode
	rts
; ----------------------------------------------------------------------
; kt_mode_title_menu_render_set - unused mode set
kt_mode_title_menu_render_set:
	lda	#kt_modes::title_menu_render
	sta	kt_mode
	rts
; ----------------------------------------------------------------------
kt_flip_screen_data:
kt_flip_screen_player_state:	.byte	kt_flip_screen_player_proc::null
kt_flip_screen_sidestepper_state:	.byte	0
kt_flip_screen_script_state:	.byte	0
kt_flip_screen_sidestepper_frame:	.byte	0
kt_flip_screen_chr_idx:		.byte	(OBJ_SIZE*0)
kt_flip_screen_chr_count:	.byte	0
kt_flip_screen_player_step:	.byte	0
kt_flip_screen_sidestepper_step:	.byte	0
kt_flip_screen_drive_empty:	.byte	0
kt_flip_screen_sidestepper_motion_idx: .byte	0
kt_flip_screen_player_frame:	.byte	0
kt_flip_screen_player_shift_step: .byte	0
kt_flip_screen_player_motion_idx: .byte	0
kt_flip_screen_food_id:		.byte	0
kt_flip_screen_data_end:
; ----------------
kt_flip_screen_player_base_timer:	.byte	1
kt_flip_screen_sidestepper_base_timer:		.byte	1
kt_flip_screen_obj_units:	.byte	1
kt_flip_screen_sidestepper_timer:	.byte	1
kt_flip_screen_timer_reprime:	.byte	4
kt_flip_screen_player_timer:	.byte	4
; ----------------------------------------------------------------------
; kt_flip_screen_init - initialize flip disk screen
	.export	kt_flip_screen_init
kt_flip_screen_init:
	jsr	lib_disp_ppu_off

	ldx	#>PPU_VRAM_CHR_SIZE
	lda	#>PPU_VRAM_CHR0
	ldy	kt_load_screen_chr_bank
	jsr	lib_chr_swap

	jsr	oam_init_fds

	lda	#game_palette_reqs_kt::palette_e
	sta	game_palette_req_kt

	lda	#>PPU_VRAM_BG1
	ldx	#chr_title_bg::blank_00
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_flip_menu

	jsr	load_screen_name_print

	lda	#<kt_flip_screen_oam_list
	sta	lib_oam_list_ptr
	lda	#>kt_flip_screen_oam_list
	sta	lib_oam_list_ptr+1
	ldy	#(OBJ_SIZE*0)
	jsr	lib_oam_list_write

	lda	#0
	ldy	#(kt_flip_screen_data_end-kt_flip_screen_data)
	: ; for () {
		sta	kt_flip_screen_data, y
		dey
		bne	:-
	; }
	sta	lib_text_script_req
	lda	#1
	sta	kt_flip_screen_player_base_timer
        sta     kt_flip_screen_sidestepper_base_timer
        sta     kt_flip_screen_obj_units
        sta     kt_flip_screen_sidestepper_timer
        sta     kt_flip_screen_player_shift_step
        lda     #4
	sta	kt_flip_screen_timer_reprime
	sta	kt_flip_screen_player_timer

	lda	#chr_title_bg::dakuten_lo
	sta	lib_text_script_data_a_1
	lda	#chr_title_bg::blank_02
	sta	lib_text_script_data_a_3
	lda	#chr_title_bg::handakuten_lo
	sta	lib_text_script_data_a_2

	lda	#0
	sta	kt_slot_mode_saveonly_req

	lda	#kt_fds_music_base::info
	sta	kt_apu_music_base_req_b

	inc	kt_mode

	jsr	lib_disp_vblk_on
	jmp	lib_disp_blk_off
; ----------------
kt_flip_screen_oam_list:
	.byte	183, chr_title_obj::player_a+0, obj_attr::priority_low|obj_attr::color0, 208
	.byte	183, chr_title_obj::player_a+1, obj_attr::priority_low|obj_attr::color0, 216
	.byte	191, chr_title_obj::player_a+2, obj_attr::priority_low|obj_attr::color0, 208
	.byte	191, chr_title_obj::player_a+3, obj_attr::priority_low|obj_attr::color0, 216
	.byte	199, chr_title_obj::player_a+4, obj_attr::priority_low|obj_attr::color0, 208
	.byte	199, chr_title_obj::player_a+5, obj_attr::priority_low|obj_attr::color0, 216
	.byte	189, chr_title_obj::sidestepper_a+0, obj_attr::priority_low|obj_attr::color2, 24
	.byte	189, chr_title_obj::sidestepper_a+1, obj_attr::priority_low|obj_attr::color2, 32
	.byte	197, chr_title_obj::sidestepper_b+0, obj_attr::priority_low|obj_attr::color2, 24
	.byte	197, chr_title_obj::sidestepper_b+1, obj_attr::priority_low|obj_attr::color2, 32
	.byte	OAM_LIST_END
; ----------------------------------------------------------------------
; kt_menu_frame_count_clamp - get current clamped frame count value
kt_menu_frame_count_clamp:
	lda	kt_frame_count
	: ; while ((frame_count -= 5) >= 5) {
		cmp	#5
		bcc	:+
		sbc	#5
		jmp	:-
	: ; }

	rts
; ----------------------------------------------------------------------
	.export	kt_title_select_frame
kt_title_select_frame:	.byte	0
; ----------------
; kt_menu_select_frame_clamp - get current clamped select frame value
kt_menu_select_frame_clamp:
	lda	kt_title_select_frame
	: ; while ((select_frame -= 20) >= 20) {
		cmp	#20
		bcc	:+
		sbc	#20
		jmp	:-
	: ; }

	rts
; ----------------------------------------------------------------------
kt_flip_screen_player_states:
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::ani_g
	.byte	kt_flip_screen_player_proc::script_a
	.byte	kt_flip_screen_player_proc::shift_down
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::script_a
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::pos_y_dec2
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::pos_set
	.byte	kt_flip_screen_player_proc::color_flip
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::priority_flip
	.byte	kt_flip_screen_player_proc::player_motion
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::veloc_x_shift
	.byte	kt_flip_screen_player_proc::ani_g
	.byte	kt_flip_screen_player_proc::script_a
	.byte	kt_flip_screen_player_proc::shift_down
	.byte	kt_flip_screen_player_proc::script_a
	.byte	kt_flip_screen_player_proc::shift_down
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::script_a
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::script_a
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::script_a
	.byte	kt_flip_screen_player_proc::pos_y_dec2
	.byte	kt_flip_screen_player_proc::priority_flip
	.byte	kt_flip_screen_player_proc::move_left
	.byte	kt_flip_screen_player_proc::none_c

	.byte	kt_flip_screen_player_proc::null

kt_flip_screen_player_timers:
	.byte	80
	.byte	24
	.byte	0
	.byte	9
	.byte	7
	.byte	0
	.byte	47
	.byte	1
	.byte	16
	.byte	1
	.byte	0
	.byte	16
	.byte	0
	.byte	28
	.byte	20
	.byte	0
	.byte	9
	.byte	0
	.byte	8
	.byte	0
	.byte	16
	.byte	8
	.byte	0
	.byte	16
	.byte	0
	.byte	16
	.byte	48
	.byte	0
	.byte	1
	.byte	0
	.byte	16
	.byte	32
; ----------------------------------------------------------------------
; kt_flip_screen_proc - disk flip screen process
	.export	kt_flip_screen_proc
kt_flip_screen_proc:
	lda	kt_flip_screen_drive_empty
	bne	:+ ; if (!kt_flip_screen_drive_empty) {
		lda	FDS_DISK_SR
		lsr	a
		bcc	:++ ; if (drive_empty) {
			inc	kt_flip_screen_drive_empty
		jmp	:++
		; }
	: ; } else {
		lda	FDS_DISK_SR
		lsr	a
		bcc	kt_flip_screen_disk_set
	: ; }

	; if (!kt_flip_screen_drive_empty || drive_empty) {
		jsr	kt_flip_screen_player_loop
		jsr	kt_flip_screen_sidestepper_loop
		jsr	lib_text_script_proc
		rts
	; }
; ----------------------------------------------------------------------
fds_load_mario_wait_b:	jmp	fds_load_mario_wait
; ----------------------------------------------------------------------
; kt_flip_screen_disk_set - acknowledge disk entry and load game
kt_flip_screen_disk_set:
	dec	kt_flip_screen_drive_empty
	jmp	disk_load_mario
; ----------------------------------------------------------------------
; kt_flip_screen_player_loop - loop on player action
kt_flip_screen_player_loop:
	dec	kt_flip_screen_player_base_timer
	bne	:++
	: ; while (--timer >= 0) {
		; if (timer == 0) {
			ldy	kt_flip_screen_player_step
			lda	kt_flip_screen_player_states, y
			beq	fds_load_mario_wait_b ; if (states[step] != 0) {
				sta	kt_flip_screen_player_state
				lda	kt_flip_screen_player_timers, y
				sta	kt_flip_screen_player_base_timer

				inc	kt_flip_screen_player_step
			; } else fds_load_mario_wait();
		: ; }

		lda	#(OBJ_SIZE*0)
		sta	kt_flip_screen_chr_idx
		lda	#6
		sta	kt_flip_screen_chr_count

		jsr	kt_flip_screen_player_proc

		lda	kt_flip_screen_player_base_timer
		beq	:--
	; }

kt_flip_screen_rts:
	rts
; ----------------------------------------------------------------------
; kt_flip_screen_sidestepper_loop - loop on sidestepper action
kt_flip_screen_sidestepper_loop:
	dec	kt_flip_screen_sidestepper_base_timer
	bne	:++
	: ; while (--timer >= 0) {
		; if (timer == 0) {
			ldy	kt_flip_screen_sidestepper_step
			lda	kt_flip_screen_sidestepper_states, y
			sta	kt_flip_screen_sidestepper_state
			lda	kt_flip_screen_sidestepper_timers, y
			sta	kt_flip_screen_sidestepper_base_timer
			inc	kt_flip_screen_sidestepper_step
		: ; }

		lda	#(OBJ_SIZE*6)
		sta	kt_flip_screen_chr_idx
		lda	#4
		sta	kt_flip_screen_chr_count

		jsr	kt_flip_screen_sidestepper_proc

		lda	kt_flip_screen_player_base_timer
		beq	:--
	; }

	rts
; ----------------------------------------------------------------------
; kt_flip_screen_player_proc - player processing
kt_flip_screen_player_proc:
	ldy	kt_flip_screen_player_state
	dey
	tya
	jsr	fdsbios_tbljmp
	.export	kt_flip_screen_player_proc_tbl
	.export	kt_flip_screen_player_proc_vec_00
	.export	kt_flip_screen_player_proc_vec_01
	.export	kt_flip_screen_player_proc_vec_02
	.export	kt_flip_screen_player_proc_vec_03
	.export	kt_flip_screen_player_proc_vec_04
	.export	kt_flip_screen_player_proc_vec_05
	.export	kt_flip_screen_player_proc_vec_06
	.export	kt_flip_screen_player_proc_vec_07
	.export	kt_flip_screen_player_proc_vec_08
	.export	kt_flip_screen_player_proc_vec_09
	.export	kt_flip_screen_player_proc_vec_0A
	.export	kt_flip_screen_player_proc_vec_0B
	.export	kt_flip_screen_player_proc_vec_0C
	.export	kt_flip_screen_player_proc_vec_0D
	.export	kt_flip_screen_player_proc_vec_0E
	.export	kt_flip_screen_player_proc_vec_0F
	.export	kt_flip_screen_player_proc_vec_10
	.export	kt_flip_screen_player_proc_vec_11
kt_flip_screen_player_proc_tbl:
kt_flip_screen_player_proc_vec_00:	.addr	kt_flip_screen_player_move_left
kt_flip_screen_player_proc_vec_01:	.addr	kt_flip_screen_player_move_right
kt_flip_screen_player_proc_vec_02:	.addr	kt_flip_screen_rts
kt_flip_screen_player_proc_vec_03:	.addr	kt_flip_screen_player_motion
kt_flip_screen_player_proc_vec_04:	.addr	kt_flip_screen_priority_flip
kt_flip_screen_player_proc_vec_05:	.addr	kt_flip_screen_player_pos_set
kt_flip_screen_player_proc_vec_06:	.addr	kt_flip_screen_rts
kt_flip_screen_player_proc_vec_07:	.addr	kt_flip_screen_player_ani_h
kt_flip_screen_player_proc_vec_08:	.addr	kt_flip_screen_player_ani_g
kt_flip_screen_player_proc_vec_09:	.addr	kt_flip_screen_player_shift_down
kt_flip_screen_player_proc_vec_0A:	.addr	kt_flip_screen_color_flip
kt_flip_screen_player_proc_vec_0B:	.addr	kt_flip_screen_script_proc
kt_flip_screen_player_proc_vec_0C:	.addr	kt_flip_screen_script_proc
kt_flip_screen_player_proc_vec_0D:	.addr	kt_flip_screen_script_proc
kt_flip_screen_player_proc_vec_0E:	.addr	kt_flip_screen_rts
kt_flip_screen_player_proc_vec_0F:	.addr	kt_flip_screen_units_reset
kt_flip_screen_player_proc_vec_10:	.addr	kt_flip_screen_obj_pos_y_dec2
kt_flip_screen_player_proc_vec_11:	.addr	kt_flip_screen_veloc_x_shift
kt_flip_screen_player_proc_tbl_end:
	.assert	(((kt_flip_screen_player_proc_tbl_end-kt_flip_screen_player_proc_tbl)/WORD_SIZE)=kt_flip_screen_player_proc::count)\
	,error\
	,"kt_flip_screen_player_proc_tbl mis-sized"
; ----------------------------------------------------------------------
kt_flip_screen_sidestepper_states:
	.byte	kt_flip_screen_sidestepper_proc::move_right
	.byte	kt_flip_screen_sidestepper_proc::pos_y_inc2
	.byte	kt_flip_screen_sidestepper_proc::move_right
	.byte	kt_flip_screen_sidestepper_proc::pos_y_dec2
	.byte	kt_flip_screen_sidestepper_proc::move_right
	.byte	kt_flip_screen_sidestepper_proc::render_b
	.byte	kt_flip_screen_sidestepper_proc::none_a
	.byte	kt_flip_screen_sidestepper_proc::move_left
	.byte	kt_flip_screen_sidestepper_proc::pos_y_inc2
	.byte	kt_flip_screen_sidestepper_proc::move_left
	.byte	kt_flip_screen_sidestepper_proc::motion
	.byte	kt_flip_screen_sidestepper_proc::move_left
	.byte	kt_flip_screen_sidestepper_proc::pos_y_dec2
	.byte	kt_flip_screen_sidestepper_proc::move_left
	.byte	kt_flip_screen_sidestepper_proc::none_a
	.byte	kt_flip_screen_sidestepper_proc::none_a

kt_flip_screen_sidestepper_timers:
	.byte	16
	.byte	1
	.byte	160
	.byte	1
	.byte	16
	.byte	1
	.byte	32
	.byte	16
	.byte	1
	.byte	48
	.byte	17
	.byte	96
	.byte	2
	.byte	16
	.byte	255
	.byte	255
; ----------------------------------------------------------------------
; kt_flip_screen_sidestepper_proc - sidestepper processing
kt_flip_screen_sidestepper_proc:
	ldy	kt_flip_screen_sidestepper_state
	dey
	tya
	jsr	fdsbios_tbljmp
	.export	kt_flip_screen_sidestepper_proc_tbl
	.export	kt_flip_screen_sidestepper_proc_vec_00
	.export	kt_flip_screen_sidestepper_proc_vec_01
	.export	kt_flip_screen_sidestepper_proc_vec_02
	.export	kt_flip_screen_sidestepper_proc_vec_03
	.export	kt_flip_screen_sidestepper_proc_vec_04
	.export	kt_flip_screen_sidestepper_proc_vec_05
	.export	kt_flip_screen_sidestepper_proc_vec_06
kt_flip_screen_sidestepper_proc_tbl:
kt_flip_screen_sidestepper_proc_vec_00:	.addr	kt_flip_screen_sidestepper_move_left
kt_flip_screen_sidestepper_proc_vec_01:	.addr	kt_flip_screen_sidestepper_move_right
kt_flip_screen_sidestepper_proc_vec_02:	.addr	kt_flip_screen_obj_pos_y_inc2
kt_flip_screen_sidestepper_proc_vec_03:	.addr	kt_flip_screen_obj_pos_y_dec2
kt_flip_screen_sidestepper_proc_vec_04:	.addr	kt_flip_screen_rts
kt_flip_screen_sidestepper_proc_vec_05:	.addr	kt_flip_screen_sidestepper_render_b
kt_flip_screen_sidestepper_proc_vec_06:	.addr	kt_flip_screen_sidestepper_motion
kt_flip_screen_sidestepper_proc_tbl_end:
	.assert	(((kt_flip_screen_sidestepper_proc_tbl_end-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)=kt_flip_screen_sidestepper_proc::count)\
	,error\
	,"kt_flip_screen_sidestepper_proc_tbl mis-sized"
; ----------------------------------------------------------------------
; kt_flip_screen_veloc_x_shift - update horizontal (X) velocity value
kt_flip_screen_veloc_x_shift:
	lda	#15
	sta	kt_flip_screen_player_shifts
	rts
; ----------------------------------------------------------------------
kt_flip_screen_sidestepper_oam_list:
	.addr	kt_flip_screen_sidestepper_chr_a
	.addr	kt_flip_screen_sidestepper_chr_b
	.addr	kt_flip_screen_sidestepper_chr_c
; ----------------------------------------------------------------------
; kt_flip_screen_sidestepper_move_left - move the sidestepper left
kt_flip_screen_sidestepper_move_left:
	lda	kt_flip_screen_obj_units
	jsr	kt_flip_screen_obj_pos_x_sub
	jmp	kt_flip_screen_sidestepper_do
; ----------------------------------------------------------------------
; kt_flip_screen_sidestepper_move_right - move the sidestepper right
kt_flip_screen_sidestepper_move_right:
	lda	kt_flip_screen_obj_units
	jsr	kt_flip_screen_obj6_pos_x_add
; ----------------
; kt_flip_screen_sidestepper_do - process the sidestepper and render
kt_flip_screen_sidestepper_do:
	jsr	kt_flip_screen_sidestepper_tick
	bcc	:+ ; if (tick()) {
		lda	kt_flip_screen_sidestepper_oam_list, y
		sta	lib_oam_list_ptr
		lda	kt_flip_screen_sidestepper_oam_list+1, y
		sta	lib_oam_list_ptr+1
		jsr	kt_flip_screen_oam_list_write
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_flip_screen_sidestepper_step - tick sidestepper process
kt_flip_screen_sidestepper_tick:
	dec	kt_flip_screen_sidestepper_timer
	bne	:++ ; if (--timer == 0) {
		lda	kt_flip_screen_sidestepper_frame
		cmp	#2
		bne	:+ ; if (frame == 2) {
			lda	#<-1
			sta	kt_flip_screen_sidestepper_frame
		: ; }
		inc	kt_flip_screen_sidestepper_frame
		lda	kt_flip_screen_sidestepper_frame
		asl	a
		tay
		lda	kt_flip_screen_timer_reprime
		sta	kt_flip_screen_sidestepper_timer
		sec
		rts
	: ; } else {
		clc
		rts
	; }
; ----------------------------------------------------------------------
kt_flip_screen_sidestepper_oam_b:
	.byte	133, chr_title_obj::sidestepper_a+0, obj_attr::priority_low|obj_attr::color2, 200
	.byte	133, chr_title_obj::sidestepper_a+1, obj_attr::priority_low|obj_attr::color2, 208
	.byte	141, chr_title_obj::sidestepper_b+0, obj_attr::priority_low|obj_attr::color2, 200
	.byte	141, chr_title_obj::sidestepper_b+1, obj_attr::priority_low|obj_attr::color2, 208
	.byte	OAM_LIST_END
; ----------------
; kt_flip_screen_sidestepper_render_b - render sidestepper left side
kt_flip_screen_sidestepper_render_b:
	lda	#<kt_flip_screen_sidestepper_oam_b
	sta	lib_oam_list_ptr
	lda	#>kt_flip_screen_sidestepper_oam_b
	sta	lib_oam_list_ptr+1
	ldy	#(OBJ_SIZE*6)
	jsr	lib_oam_list_write
	rts
; ----------------------------------------------------------------------
kt_flip_screen_sidestepper_motion_tbl:
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	4
	.byte	4
	.byte	4
	.byte	5
	.byte	5
	.byte	5
	.byte	5
	.byte	6
; ----------------
; kt_flip_screen_sidestepper_motion - various sidestepper motion
kt_flip_screen_sidestepper_motion:
	ldy	kt_flip_screen_sidestepper_motion_idx
	lda	kt_flip_screen_sidestepper_motion_tbl, y
	jsr	kt_flip_screen_obj_pos_y_add
	inc	kt_flip_screen_sidestepper_motion_idx
	lda	#1
	jmp	kt_flip_screen_obj_pos_x_sub
; ----------------------------------------------------------------------
kt_flip_screen_player_left_oam_list:
	.addr	kt_flip_screen_player_chr_a
	.addr	kt_flip_screen_player_chr_b
	.addr	kt_flip_screen_player_chr_c

kt_flip_screen_player_right_oam_list:
	.addr	kt_flip_screen_player_chr_d
	.addr	kt_flip_screen_player_chr_e
	.addr	kt_flip_screen_player_chr_f
; ----------------
; kt_flip_screen_player_render_left - move player left
kt_flip_screen_player_move_left:
	lda	kt_flip_screen_obj_units
	jsr	kt_flip_screen_obj_pos_x_sub
	jsr	kt_flip_screen_player_tick
	bcc	kt_flip_screen_player_render_rts ; if (tick()) {
		lda	kt_flip_screen_player_left_oam_list, y
		sta	lib_oam_list_ptr
		lda	kt_flip_screen_player_left_oam_list+1, y
		sta	lib_oam_list_ptr+1
		jmp	kt_flip_screen_player_render
	; } else rts;
; ----------------
; kt_flip_screen_player_render_right - move player right
kt_flip_screen_player_move_right:
	lda	kt_flip_screen_obj_units
	jsr	kt_flip_screen_obj6_pos_x_add
	jsr	kt_flip_screen_player_tick
	bcc	kt_flip_screen_player_render_rts ; if (tick()) {
		lda	kt_flip_screen_player_right_oam_list, y
		sta	lib_oam_list_ptr
		lda	kt_flip_screen_player_right_oam_list+1, y
		sta	lib_oam_list_ptr+1
	; } else rts;
; ----------------
; kt_flip_screen_player_render - render player sprites
kt_flip_screen_player_render:
	jsr	kt_flip_screen_oam_list_write

kt_flip_screen_player_render_rts:
	rts
; ----------------------------------------------------------------------
; kt_flip_screen_units_reset - set standard units for objects
kt_flip_screen_units_reset:
	lda	#2
	sta	kt_flip_screen_timer_reprime
	sta	kt_flip_screen_obj_units
	rts
; ----------------------------------------------------------------------
; kt_flip_screen_player_tick - step player process
kt_flip_screen_player_tick:
	dec	kt_flip_screen_player_timer
	bne	:++ ; if (--timer == 0) {
		lda	kt_flip_screen_player_frame
		cmp	#2
		bne	:+ ; if (frame == 2) {
			lda	#<-1
			sta	kt_flip_screen_player_frame
		: ; }

		inc	kt_flip_screen_player_frame
		lda	kt_flip_screen_player_frame
		asl	a
		tay
		lda	kt_flip_screen_timer_reprime
		sta	kt_flip_screen_player_timer
		sec
		rts
	: ; } else {
		clc
		rts
	; }
; ----------------------------------------------------------------------
kt_flip_screen_player_shifts:
	.byte	9
	.byte	7
	.byte	5
	.byte	5
	.byte	5
	.byte	4
	.byte	4
	.byte	4
	.byte	4
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	0
	.byte	0
; ----------------------------------------------------------------------
; kt_flip_screen_player_ani_g - player animation g
kt_flip_screen_player_ani_g:
	lda	#<kt_flip_screen_player_chr_g
	sta	lib_oam_list_ptr
	lda	#>kt_flip_screen_player_chr_g
	sta	lib_oam_list_ptr+1
	jsr	kt_flip_screen_oam_list_write
	lda	#1
	jsr	kt_flip_screen_obj_pos_x_sub
	jmp	kt_flip_screen_player_shift_up
; ----------------------------------------------------------------------
; kt_flip_screen_player_ani_h - player animation h
kt_flip_screen_player_ani_h:
	lda	#<kt_flip_screen_player_chr_h
	sta	lib_oam_list_ptr
	lda	#>kt_flip_screen_player_chr_h
	sta	lib_oam_list_ptr+1
	jsr	kt_flip_screen_oam_list_write
; ----------------
; kt_flip_screen_player_shift_up - shift player up
kt_flip_screen_player_shift_up:
	ldy	kt_flip_screen_player_shift_step
	lda	kt_flip_screen_player_shifts, y
	jsr	kt_flip_screen_obj_pos_y_sub
	inc	kt_flip_screen_player_shift_step
	jmp	kt_flip_screen_player_ani_rts
; ----------------------------------------------------------------------
; kt_flip_screen_player_shift_down - shift player down
kt_flip_screen_player_shift_down:
	dec	kt_flip_screen_player_shift_step
	ldy	kt_flip_screen_player_shift_step
	lda	kt_flip_screen_player_shifts, y
	jsr	kt_flip_screen_obj_pos_y_add
	lda	#1
	jsr	kt_flip_screen_obj_pos_x_sub

kt_flip_screen_player_ani_rts:
	rts
; ----------------------------------------------------------------------
kt_flip_screen_player_pos_yx:
	.byte	14, 224
	.byte	14, 232
	.byte	22, 224
	.byte	22, 232
	.byte	30, 224
	.byte	30, 232
	.byte	16, 0
	.byte	175, 8
	.byte	183, 0
	.byte	183, 8
	.byte	191, 0
	.byte	191, 8
; ----------------
; kt_flip_screen_player_pos_set - set player position
kt_flip_screen_player_pos_set:
	ldx	kt_flip_screen_chr_idx
	lda	#6
	sta	kt_flip_screen_chr_count_b
	ldy	#0
	: ; for (i = 6; i > 0 ; i--) {
		lda	kt_flip_screen_player_pos_yx, y
		sta	oam_buffer+OBJ_POS_V, x
		iny
		inx
		inx
		inx
		lda	kt_flip_screen_player_pos_yx, y
		sta	oam_buffer+OBJ_POS_H-3, x

		iny
		inx
		dec	kt_flip_screen_chr_count_b
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
; kt_flip_screen_priority_flip - update sprite priority
kt_flip_screen_priority_flip:
	lda	#obj_attr::priority_bit
	sta	kt_flip_screen_obj_unit
	jmp	kt_flip_screen_obj_attr_set
; ----------------
; kt_flip_screen_color_flip - update color parity
kt_flip_screen_color_flip:
	lda	#obj_attr::color1
	sta	kt_flip_screen_obj_unit
; ----------------
; kt_flip_screen_obj_attr_set - set object attributes
kt_flip_screen_obj_attr_set:
	ldx	kt_flip_screen_chr_idx
	ldy	kt_flip_screen_chr_count
	: ; for (entry of oam) {
		inx
		inx
		lda	oam_buffer+OBJ_ATTR-2, x
		eor	kt_flip_screen_obj_unit
		sta	oam_buffer+OBJ_ATTR-2, x
		inx
		inx
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
kt_flip_screen_player_motion_tbl:
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	4
	.byte	4
	.byte	4
	.byte	4
	.byte	5
	.byte	5
	.byte	5
	.byte	6
	.byte	6
	.byte	7
	.byte	7
	.byte	7
	.byte	8
	.byte	8
	.byte	8
; ----------------
; kt_flip_screen_player_motion - do misc player motion
kt_flip_screen_player_motion:
	ldy	kt_flip_screen_player_motion_idx
	lda	kt_flip_screen_player_motion_tbl, y
	jsr	kt_flip_screen_obj_pos_y_add
	inc	kt_flip_screen_player_motion_idx
	lda	#1
	jmp	kt_flip_screen_obj_pos_x_sub

	ldx	kt_flip_screen_chr_idx
	ldy	#3
	: ; for (entry of oam) {
		inx
		lda	oam_buffer+OBJ_CHR_NO-1, x
		sta	kt_flip_screen_player_a_chr
		stx	kt_flip_screen_player_a_idx
		inx
		lda	oam_buffer+OBJ_ATTR-2, x
		eor	#obj_attr::h_flip
		sta	oam_buffer+OBJ_ATTR-2, x
		inx
		inx
		inx
		lda	oam_buffer+OBJ_CHR_NO-1, x
		stx	kt_flip_screen_player_b_idx
		ldx	kt_flip_screen_player_a_idx
		sta	oam_buffer+OBJ_CHR_NO-1, x
		ldx	kt_flip_screen_player_b_idx
		lda	kt_flip_screen_player_a_chr
		sta	oam_buffer+OBJ_CHR_NO-1, x
		inx
		lda	oam_buffer+OBJ_ATTR-2, x
		eor	#obj_attr::h_flip
		sta	oam_buffer+OBJ_ATTR-2, x
		inx
		inx
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
kt_flip_scripts_yummy:
	.addr	kt_flip_script_eat_up
	.addr	kt_flip_script_fluttering
	.addr	kt_flip_script_smooth_delicious
	.addr	kt_flip_script_munch_munch
	.addr	kt_flip_script_munching

kt_flip_scripts_messages:
	.addr	kt_flip_script_return_from_school
	.addr	kt_flip_script_three_refills
	.addr	kt_flip_script_love_mario_too
	.addr	kt_flip_script_flatter_me_sis
	.addr	kt_flip_script_finish_homework

kt_flip_scripts_good_stuff:
	.addr	kt_flip_script_delicious_secret
	.addr	kt_flip_script_all_deliciousness
	.addr	kt_flip_script_had_to_smile
	.addr	kt_flip_script_quick_easy
	.addr	kt_flip_script_together_family

kt_flip_scripts_food:
	.addr	kt_flip_script_player_curry
	.addr	kt_flip_script_player_furikake
	.addr	kt_flip_script_ochazuke_nori
	.addr	kt_flip_script_par_fried_rice
	.addr	kt_flip_script_sushi_tarou

kt_flip_scripts_challenge:
	.addr	kt_flip_script_good_luck
	.addr	kt_flip_script_excitement
	.addr	kt_flip_script_lets_go
	.addr	kt_flip_script_hooray
	.addr	kt_flip_script_aim
	.addr	kt_flip_script_now_challenge
	.addr	kt_flip_script_fight
	.addr	kt_flip_script_attack
	.addr	kt_flip_script_lets_try
	.addr	kt_flip_script_aim_20_million
	.addr	kt_flip_script_go_go
	.addr	kt_flip_script_take_it_easy
	.addr	kt_flip_script_shoubuda
	.addr	kt_flip_script_hello_nipponichi
	.addr	kt_flip_script_now_the_challenge
	.addr	kt_flip_script_mario_master
	.addr	kt_flip_script_leave_it_to_you
	.addr	kt_flip_script_hawaiian
	.addr	kt_flip_script_fire
	.addr	kt_flip_script_do_not_rush
; ----------------------------------------------------------------------
; kt_flip_screen_script_proc - display challenge scripts
kt_flip_screen_script_proc:
	inc	kt_flip_screen_script_state
	lda	kt_flip_screen_script_state
	jsr	fdsbios_tbljmp
	.addr	kt_flip_screen_rts
	.addr	kt_flip_script_msg_misc_req
	.addr	kt_flip_script_food_req
	.addr	kt_flip_script_name_a_req
	.addr	kt_flip_script_name_a_gender_req
	.addr	kt_flip_script_name_b_req
	.addr	kt_flip_script_name_b_gender_req
	.addr	kt_flip_script_challenge_req
; ----------------------------------------------------------------------
; kt_flip_script_msg_misc_req - request misc message
kt_flip_script_msg_misc_req:
	jsr	kt_menu_frame_count_clamp
	asl	a
	pha
	lda	kt_name_a_number
	cmp	#7
	bcs	:+ ; if (name_a_number < 7) {
		pla
		sta	kt_flip_screen_food_id
		tay
		lda	kt_flip_scripts_yummy, y
		sta	lib_text_script_ptr
		iny
		lda	kt_flip_scripts_yummy, y
		sta	lib_text_script_ptr+1
	jmp	:+++
	: cmp	#13
	bcs	:+ ; } else if (name_a_number < 13) {
		pla
		sta	kt_flip_screen_food_id
		tay
		lda	kt_flip_scripts_messages, y
		sta	lib_text_script_ptr
		iny
		lda	kt_flip_scripts_messages, y
		sta	lib_text_script_ptr+1
	jmp	:++
	: ; } else {
		pla
		sta	kt_flip_screen_food_id
		tay
		lda	kt_flip_scripts_good_stuff, y
		sta	lib_text_script_ptr
		iny
		lda	kt_flip_scripts_good_stuff, y
		sta	lib_text_script_ptr+1
	: ; }
	
	jmp	kt_flip_script_render_req
; ----------------------------------------------------------------------
; kt_flip_script_food_req - request food-related strings
kt_flip_script_food_req:
	lda	kt_flip_screen_food_id
	tay
	lda	kt_flip_scripts_food, y
	sta	lib_text_script_ptr
	iny
	lda	kt_flip_scripts_food, y
	sta	lib_text_script_ptr+1
	jmp	kt_flip_script_render_req
; ----------------------------------------------------------------------
; kt_flip_script_name_a_req - request name for player 1
kt_flip_script_name_a_req:
	lda	#<kt_name_a
	sta	lib_text_script_ptr
	lda	#>kt_name_a
	sta	lib_text_script_ptr+1
	jmp	kt_flip_script_render_req
; ----------------------------------------------------------------------
; kt_flip_script_name_a_gender_req - request gender honorific for player 1
kt_flip_script_name_a_gender_req:
	lda	kt_name_a_gender
	jsr	kt_flip_screen_gender_setup
	jmp	kt_flip_script_render_req
; ----------------------------------------------------------------------
; kt_flip_script_name_b_req - request name for player 2
kt_flip_script_name_b_req:
	lda	title_mode_sel_fds
	beq	kt_flip_script_render_rts ; if (title_mode_sel > 0) {
		lda	#<kt_name_b
		sta	lib_text_script_ptr
		lda	#>kt_name_b
		sta	lib_text_script_ptr+1
		jmp	kt_flip_script_render_req
	; }
; ----------------------------------------------------------------------
; kt_flip_script_name_b_gender_req - request gender honorific for player 2
kt_flip_script_name_b_gender_req:
	lda	title_mode_sel_fds
	beq	kt_flip_script_render_rts ; if (title_mode_sel > 0) {
		lda	kt_name_b_gender
		jsr	kt_flip_screen_gender_setup_base
		jmp	kt_flip_script_render_req
	; }
; ----------------------------------------------------------------------
; kt_flip_script_challenge_req - load challenge-related strings
kt_flip_script_challenge_req:
	jsr	kt_menu_select_frame_clamp
	asl	a
	tay
	lda	kt_flip_scripts_challenge, y
	sta	lib_text_script_ptr
	iny
	lda	kt_flip_scripts_challenge, y
	sta	lib_text_script_ptr+1
; ----------------
; kt_flip_script_render_req - request text string rendering
kt_flip_script_render_req:
	lda	#1
	sta	lib_text_script_req

kt_flip_script_render_rts:
	rts
; ----------------------------------------------------------------------
kt_flip_screen_gender_ptr_base:	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_20
; ----------------
; kt_flip_screen_gender_setup_base - setup default gender honorific rendering
kt_flip_screen_gender_setup_base:
	pha
	lda	kt_flip_screen_gender_ptr_base
	sta	kt_flip_screen_gender_ptr_m
	sta	kt_flip_screen_gender_ptr_f
	lda	kt_flip_screen_gender_ptr_base+1
	sta	kt_flip_screen_gender_ptr_m+1
	sta	kt_flip_screen_gender_ptr_f+1
	pla
; ----------------
; kt_flip_screen_gender_setup - setup gender honorific rendering
kt_flip_screen_gender_setup:
	cmp	#NAME_GENDER_X
	bne	:+ ; if (gender == GENDER_X)
		lda	#NAME_GENDER_M
	: ; }
	cmp	#NAME_GENDER_M
	bne	:+ ; if (gender == GENDER_M) {
		lda	#<kt_flip_screen_gender_ptr_m
		sta	lib_text_script_ptr
		lda	#>kt_flip_screen_gender_ptr_m
		sta	lib_text_script_ptr+1
	jmp	:++
	: ; } else {
		lda	#<kt_flip_screen_gender_ptr_f
		sta	lib_text_script_ptr
		lda	#>kt_flip_screen_gender_ptr_f
		sta	lib_text_script_ptr+1
	: ; }
	lda	#1
	sta	lib_text_script_req
	rts
; ----------------------------------------------------------------------
; kt_flip_screen_oam_list_write - setup CHR entries for flip objects
kt_flip_screen_oam_list_write:
	ldx	kt_flip_screen_chr_idx
	ldy	#0
	: ; for (y = 0; y < count; y++) {
		inx
		lda	(lib_oam_list_ptr), y
		sta	oam_buffer+OBJ_CHR_NO-1, x

		iny
		inx
		inx
		inx
		cpy	kt_flip_screen_chr_count
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
; kt_flip_screen_obj_pos_x_sub - subtract from object horizontal (x) position
kt_flip_screen_obj_pos_x_sub:
	ldx	kt_flip_screen_chr_idx
	sta	kt_flip_screen_obj_unit
	ldy	kt_flip_screen_chr_count
	: ; for (y = count; y > 0; y--) {
		inx
		inx
		inx
		lda	oam_buffer+OBJ_POS_H-3, x
		sec
		sbc	kt_flip_screen_obj_unit
		sta	oam_buffer+OBJ_POS_H-3, x

		inx
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
; kt_flip_screen_obj6_pos_x_add - add to horizontal (x) position for 6-sprite object
kt_flip_screen_obj6_pos_x_add:
	ldx	kt_flip_screen_chr_idx
	sta	kt_flip_screen_obj_unit

	ldy	#6
	: ; for (y = 6; y > 0; y--) {
		inx
		inx
		inx
		lda	oam_buffer+OBJ_POS_H-3, x
		clc
		adc	kt_flip_screen_obj_unit
		sta	oam_buffer+OBJ_POS_H-3, x

		inx
		dey
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
kt_flip_screen_obj_unit:	.byte	0
; ----------------
; kt_flip_screen_obj_pos_y_dec2 - subtract 2 from object vertical (Y) position
kt_flip_screen_obj_pos_y_dec2:
	lda	#2
; ----------------
; kt_flip_screen_obj_pos_y_sub - subtract from object vertical (Y) position
kt_flip_screen_obj_pos_y_sub:
	ldx	kt_flip_screen_chr_idx
	sta	kt_flip_screen_obj_unit

	ldy	kt_flip_screen_chr_count
	: ; for (y = count; y > 0; y--) {
		lda	oam_buffer+OBJ_POS_V, x
		sec
		sbc	kt_flip_screen_obj_unit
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
; kt_flip_screen_obj_pos_y_inc2 - add 2 to object vertical (Y) position
kt_flip_screen_obj_pos_y_inc2:
	lda	#2
; ----------------
; kt_flip_screen_obj_pos_y_add - add to object vertical (Y) position
kt_flip_screen_obj_pos_y_add:
	ldx	kt_flip_screen_chr_idx
	sta	kt_flip_screen_obj_unit

	ldy	kt_flip_screen_chr_count
	: ; for (y = count; y > 0; y--) {
		lda	oam_buffer+OBJ_POS_V, x
		clc
		adc	kt_flip_screen_obj_unit
		sta	oam_buffer+OBJ_POS_V, x

		inx
		inx
		inx
		inx
		dey
		bne	:-
	; }

	rts
