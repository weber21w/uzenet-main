.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"fileids.i"
.include        "oshirase.i"
.include        "slot.i"
.include	"chr_ext.i"
.include	"sound.i"

.linecont	+

.segment	"PRG_SLOT_CODE"

; ----------------------------------------------------------------------
        .export kt_slot_saved_player_a
        .export kt_slot_saved_player_b
kt_save_player_id:	.byte	0
kt_slot_saved_player_a:	.byte	0
kt_slot_saved_player_b:	.byte	0
; ----------------------------------------------------------------------
; kt_slot_presave_menu_init - prepare the various options
        .export kt_slot_presave_menu_init
kt_slot_presave_menu_init:
	jsr	lib_disp_ppu_off

	lda	#>chr_cge_obj
	ldy	#>PPU_VRAM_CHR1
	jsr	lib_chr_ram_write

	lda	#0
	sta	kt_slot_mode_saveonly_req
	sta	kt_save_player_id

	jsr	oam_init_fds

	lda	#>PPU_VRAM_BG1
	ldx	#chr_slot_bg::blank
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_slot_menu

	lda	#game_palette_reqs_kt::palette_k
	sta	game_palette_req_kt

	jsr	kt_presave_menu_selection_update

	inc	kt_slot_mode

	lda	#<(kt_scor_val_02-kt_scor_vals)
	sta	kt_scor_val_idx
	lda	#0
	sta	kt_presave_menu_selection

	lda	#ppu_ctlr0::int\
		|ppu_ctlr0::sprite_8\
		|ppu_ctlr0::bg_seg0\
		|ppu_ctlr0::obj_seg1\
		|ppu_ctlr0::inc_1\
		|ppu_ctlr0::bg1
	sta	ppu_ctlr0_b

	lda	#kt_fds_music_base::saving
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_ppu_on
	rts
; ----------------------------------------------------------------------
kt_presave_menu_selection:
	.byte	0

kt_presave_menu_obj_pos_y:
	.byte	95, 111, 127

kt_presave_menu_oam:
	.byte	0, chr_cge_obj::cursor_right, obj_attr::color0, 80
kt_presave_menu_oam_end:
; ----------------
; kt_slot_presave_menu_proc - handle the various options
        .export kt_slot_presave_menu_proc
kt_slot_presave_menu_proc:
	lda	joypad_p1_b
	and	#joypad_button::face_a
	beq	:+++ ; if (joypad.a) {
		lda	kt_presave_menu_selection
		bne	:+ ; if (selection == 0) {
			lda	#0
			sta	kt_lives_count
			sta	kt_save_player_id
			sta	kt_slot_saved_player_a
			sta	kt_slot_saved_player_b

			inc	kt_mode

			lda	#kt_fds_music_base::null
			sta	kt_apu_music_base_req_b
		jmp	:+++++++
		: cmp	#1
		bne	:+
		lda	kt_presave_menu_selection
		beq	:- ; } else if (selection == 1) {
			lda	#0
			sta	kt_save_player_id
			sta	kt_slot_saved_player_a
			sta	kt_slot_saved_player_b
			jsr	kt_save_flip_disk_msg

			lda	#kt_fds_music_base::null
			sta	kt_apu_music_base_req_b

			jmp	disk_reload_title
		: ; } else {
			lda	#kt_slot_modes::save_menu_init
			sta	kt_slot_mode
		jmp	:+++++
		; }
	: lda	joypad_p1_b
	and	#joypad_button::up
	beq	:++ ; } else if (joypad.up) {
		lda	kt_presave_menu_selection
		bne	:+ ; if (selection == 0) {
			lda	#3
			sta	kt_presave_menu_selection
		: ; }

		dec	kt_presave_menu_selection

		lda	#kt_fds_sfx_pulse_1::joypad_choice
		sta	kt_apu_sfx_pulse_1_req_b
	jmp	:+++
	: lda	joypad_p1_b
	and	#joypad_button::down
	beq	:++ ; } else if (joypad.down) {
		lda	kt_presave_menu_selection
		cmp	#2
		bne	:+ ; if (selection == 2) {
			lda	#<-1
			sta	kt_presave_menu_selection
		: ; }

		lda	#kt_fds_sfx_pulse_1::joypad_choice
		sta	kt_apu_sfx_pulse_1_req_b

		inc	kt_presave_menu_selection
	: ; }

	jsr	kt_presave_menu_selection_update
	rts
; ----------------------------------------------------------------------
; kt_presave_menu_selection_update - update postion of presave cursor
kt_presave_menu_selection_update:
	ldy	#(OBJ_SIZE*0)
	: ; for (entry of kt_slot_mode_06_oam) {
		lda	kt_presave_menu_oam, y
		sta	oam_buffer, y
		iny
		cpy	#kt_presave_menu_oam_end-kt_presave_menu_oam
		bne	:-
	; }

	ldy	kt_presave_menu_selection
	lda	kt_presave_menu_obj_pos_y, y
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_V
	rts
; ----------------------------------------------------------------------
; kt_save_flip_disk_msg - display disk flip message
kt_save_flip_disk_msg:
	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off

	lda	#game_palette_reqs_kt::palette_l
	sta	game_palette_req_kt

	jsr	oam_init_fds

	lda	#>PPU_VRAM_BG1
	ldx	#chr_slot_bg::blank
	ldy	#PPU_BG_COLOR_LINE_2_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_slot_flip_disk

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off
	rts
; ----------------------------------------------------------------------
; kt_slot_save_menu_init - initialize save menu
        .export kt_slot_save_menu_init
kt_slot_save_menu_init:
	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off

	lda	#>PPU_VRAM_BG1
	ldx	#chr_slot_bg::blank
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	lda	kt_save_player_id
	bne	:+ ; if (player_id == 0) {
		lda	#game_palette_reqs_kt::palette_l
		sta	game_palette_req_kt

		ldy	kt_name_a_gender
		jsr	kt_save_gender_honorific_set
	jmp	:++
	: ; } else {
		lda	#game_palette_reqs_kt::palette_o
		sta	game_palette_req_kt

		ldy	kt_name_b_gender
		jsr	kt_save_gender_honorific_set
	: ; }

	ldy	#0
	: ; for (character of name) {
		lda	kt_save_player_id
		bne	:+ ; if (player_id == 0) {
			lda	kt_name_a_str, y
		jmp	:++
		: ; } else {
			lda	kt_name_b_str, y
		: ; }
		sta	dlist_slot_top_5_name, y

		iny
		cpy	#<(kt_name_str_end-kt_name_str)
		bne	:---
	; }

	lda	#144
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_H
	jsr	kt_save_score_bcd_decode
	jsr	kt_save_score_shuffle

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_slot_top_5

	jsr	fdsbios_ppu_displist_write
	.addr	kt_scor

	lda	kt_scor_val_idx
	beq	:+++
	lda	kt_save_player_id
	bne	:+
	lda	kt_slot_saved_player_a
	bne	:+++
	jmp	:++
	: lda	kt_slot_saved_player_b
	bne	:++
	: ; if (kt_scor_val_idx > 0 && !kt_slot_saved_player) {
		jsr	fdsbios_ppu_displist_write
		.addr	dlist_slot_save_req

		jsr	kt_save_cursor_place_y
	jmp	:++
	: ; } else {
		jmp	kt_save_top_five_cursor_wait
	: ; }

	; if (kt_scor_val_idx > 0 && !kt_slot_saved_player) {
		lda	#0
		sta	kt_presave_menu_selection

		inc	kt_slot_mode

		lda	#ppu_ctlr0::int\
			|ppu_ctlr0::sprite_8\
			|ppu_ctlr0::bg_seg0\
			|ppu_ctlr0::obj_seg1\
			|ppu_ctlr0::inc_1\
			|ppu_ctlr0::bg1
		sta	ppu_ctlr0_b

		lda	#kt_fds_music_base::saving
		sta	kt_apu_music_base_req_b

		jsr	lib_disp_vblk_on
		jsr	lib_disp_blk_off
		rts
	; }
; ----------------------------------------------------------------------
kt_save_player_joypad:	.byte	0
; ----------------
; kt_slot_save_menu_proc - save menu selection
        .export kt_slot_save_menu_proc
kt_slot_save_menu_proc:
	jsr	kt_save_joypad_sample

	lda	kt_save_player_joypad
	and	#joypad_button::face_a
	beq	:+++
	lda	kt_presave_menu_selection
	bne	:+ ; if (joypad.a && selection == 0) {
		jsr	kt_saving_game

		lda	#kt_slot_modes::top_five
		sta	kt_slot_mode
	jmp	:++++
	: lda	title_mode_sel_fds
	beq	:+
	lda	kt_save_player_id
	bne	:+ ; } else if (joypad.a && selection != 0 && title_mode_sel > 0 && player_id == 0) {
		inc	kt_save_player_id

		dec	kt_slot_mode
	jmp	:+++
	: ; } else if (joypad.a && selection != 0) {
		lda	#kt_slot_modes::presave_menu_init
		sta	kt_slot_mode
	jmp	:++
	: lda	kt_save_player_joypad
	and	#joypad_button::up|joypad_button::down
	beq	:+ ; } else if (joypad.in(up, down)) {
		lda	kt_presave_menu_selection
		eor	#1
		sta	kt_presave_menu_selection

		lda	#kt_fds_sfx_pulse_1::joypad_choice
		sta	kt_apu_sfx_pulse_1_req_b
	: ; }

	jsr	kt_save_cursor_place_y
	rts
; ----------------------------------------------------------------------
kt_save_cursor_pos_y_tbl:
	.byte	175, 191
; ----------------
; kt_save_cursor_place_y - place cursor on menu selection
kt_save_cursor_place_y:
	ldy	kt_presave_menu_selection
	lda	kt_save_cursor_pos_y_tbl, y
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_V
	rts
; ----------------------------------------------------------------------
kt_save_gender_honorifics:
	.byte	chr_slot_bg::hira_ku
	.byte	chr_slot_bg::hira_sa
; ----------------
; kt_save_gender_honorific_set - set honorific suffix for gender
kt_save_gender_honorific_set:
	cpy	#NAME_GENDER_X
	bne	:+ ; if (y == NAME_GENDER_X) {
		iny
	: ; }

	lda	kt_save_gender_honorifics, y
	sta	dlist_slot_top_5_honorific
	rts
; ----------------------------------------------------------------------
; kt_save_score_bcd_decode - decode the BCD score
kt_save_score_bcd_decode:
	lda	kt_save_player_id
	bne	:+ ; if (player_id == 0) {
		ldy	#(score_counter_a-score_counter)
	jmp	:++
	: ; } else {
		ldy	#(score_counter_b-score_counter)
	: ; }
	lda	score_counter, y
	jsr	kt_save_bcd_decode_ax
	sta	dlist_slot_top_5_score
	stx	dlist_slot_top_5_score+1

	iny
	lda	score_counter, y
	jsr	kt_save_bcd_decode_ax
	sta	dlist_slot_top_5_score+2
	stx	dlist_slot_top_5_score+3

	iny
	lda	score_counter, y
	jsr	kt_save_bcd_decode_ax
	sta	dlist_slot_top_5_score+4
	stx	dlist_slot_top_5_score+5
	rts
; ----------------------------------------------------------------------
kt_scor_vals:
kt_scor_val_00:	.addr	kt_scor_00_val
kt_scor_val_01:	.addr	kt_scor_01_val
kt_scor_val_02:	.addr	kt_scor_02_val
kt_scor_val_03:	.addr	kt_scor_03_val
kt_scor_val_04:	.addr	kt_scor_04_val

kt_scor_names:
	.addr	kt_scor_00_name
	.addr	kt_scor_01_name
	.addr	kt_scor_02_name
	.addr	kt_scor_03_name
	.addr	kt_scor_04_name
; ----------------------------------------------------------------------
kt_scor_val_idx:	.byte	<(kt_scor_val_02-kt_scor_vals)
; ----------------
; kt_save_score_shuffle - move the scores around
kt_save_score_shuffle:
	: ; while (kt_cor_val_idx-- > 0) {
		lda	kt_scor_val_idx
		asl	a
		tay
		lda	kt_scor_vals, y
		sta	kt_slot_score_data_ptr
		lda	kt_scor_vals+1, y
		sta	kt_slot_score_data_ptr+1
		ldy	#0
		: ; for (entry of dlist_slot_top_5_score) {
			lda	dlist_slot_top_5_score, y
			cmp	(kt_slot_score_data_ptr), y
			bcc	:+++
			bne	:+ ; if (entry == 0) {
				iny
				cpy	#<(dlist_slot_top_5_score_end-dlist_slot_top_5_score)
				bne	:-
			; } else break;
		: ; }

		ldy	kt_scor_val_idx
		beq	:+ ; if (kt_scor_val_idx > 0) {
			dec	kt_scor_val_idx
			jmp	:---
		; } else break;
	: ; }

	; if (*score_data_ptr > *top_5_score) {
		dec	kt_scor_val_idx
	: ; }

	; if (kt_scor_val_idx != val_02) {
		ldy	kt_scor_val_idx
	cpy	#<(kt_scor_val_02-kt_scor_vals)
	bne	:+ ; } else {
		ldy	#<((kt_scor_val_00-kt_scor_vals)-2)
	: ; }
	iny
	iny
	sty	kt_scor_val_idx
	rts
; ----------------------------------------------------------------------
kt_save_obj_reload_req:	.byte	0
kt_score_save_idx:	.byte	0
; ----------------
; kt_saving_game - process saving of score file
kt_saving_game:
	lda	#kt_fds_music_base::null
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off

	lda	#>PPU_VRAM_BG1
	ldx	#chr_slot_bg::blank
	ldy	#PPU_BG_COLOR_LINE_2_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_slot_saving

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off
	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	dec	kt_scor_val_idx
	lda	#<(kt_scor_val_02-kt_scor_vals)
	sta	kt_score_save_idx
	: ; for (save_idx = kt_scor_val_02; save_idx > val_idx; save_idx--) {
		lda	kt_score_save_idx
		cmp	kt_scor_val_idx
		beq	:+++ ; if (save_idx > val_idx) {
			asl	a
			tay
			lda	kt_scor_vals, y
			sta	kt_slot_score_swap_val_a
			lda	kt_scor_names, y
			sta	kt_slot_score_swap_name_a
			lda	kt_scor_vals+1, y
			sta	kt_slot_score_swap_val_a+1
			lda	kt_scor_names+1, y
			sta	kt_slot_score_swap_name_a+1

			dey
			dey
			lda	kt_scor_vals, y
			sta	kt_slot_score_swap_val_b
			lda	kt_scor_names, y
			sta	kt_slot_score_swap_name_b
			lda	kt_scor_vals+1, y
			sta	kt_slot_score_swap_val_b+1
			lda	kt_scor_names+1, y
			sta	kt_slot_score_swap_name_b+1

			ldy	#0
			: ; for (entry of val) {
				lda	(kt_slot_score_swap_val_b), y
				sta	(kt_slot_score_swap_val_a), y
				iny
				cpy	#<(dlist_slot_top_5_score_end-dlist_slot_top_5_score)
				bne	:-
			; }

			ldy	#0
			: ; for (entry of name) {
				lda	(kt_slot_score_swap_name_b), y
				sta	(kt_slot_score_swap_name_a), y
				iny
				cpy	#<(dlist_slot_top_5_name_end-dlist_slot_top_5_name)
				bne	:-
			; }

			dec	kt_score_save_idx
			jmp	:---
		; }
	: ; }

	lda	kt_scor_val_idx
	asl	a
	pha
	tay
	lda	kt_scor_vals, y
	sta	kt_slot_score_data_ptr
	lda	kt_scor_vals+1, y
	sta	kt_slot_score_data_ptr+1
	ldy	#0
	sty	kt_save_obj_reload_req
	: ; for (digit of val) {
		lda	dlist_slot_top_5_score, y
		sta	(kt_slot_score_data_ptr), y
		iny
		cpy	#<(dlist_slot_top_5_score_end-dlist_slot_top_5_score)
		bne	:-
	; }
	pla

	tay
	lda	kt_scor_names, y
	sta	kt_slot_score_data_ptr
	lda	kt_scor_names+1, y
	sta	kt_slot_score_data_ptr+1
	ldy	#0
	: ; for (character of name) {
		lda	dlist_slot_top_5_name, y
		sta	(kt_slot_score_data_ptr), y
		iny
		cpy	#<(dlist_slot_top_5_name_end-dlist_slot_top_5_name)
		bne	:-
	; }

	: ; while (file_write(header_b, scor) != 0) {
		lda	#FILE_NO_SCOR
		jsr	fdsbios_file_write
		.addr	disk_header_id_b
		.addr	disk_header_scor
		beq	:+
		jsr	lib_disk_error

		lda	#game_palette_reqs_kt::palette_l
		sta	game_palette_req_kt
		sta	kt_save_obj_reload_req
		jmp	:-
	: ; }

	: ; while (filetbl_load(header_b, cge_obj_tbl) != 0) {
		lda	kt_save_obj_reload_req
		beq	:+
		jsr	fdsbios_filetbl_load
		.addr	disk_header_id_b
		.addr	disk_load_cge_obj_tbl
		beq	:+
		jsr	lib_disk_error
		jmp	:-
	: ; }

	ldy	#MIRROR_MODE_H
	jsr	lib_fds_mirror_select

	lda	kt_save_player_id
	bne	:+ ; if (player_id == 0) {
		lda	#1
		sta	kt_slot_saved_player_a
	jmp	:++
	: ; } else {
		lda	#1
		sta	kt_slot_saved_player_b
	: ; }
	
	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off
	rts
; ----------------
disk_load_cge_obj_tbl:
	.byte	FILE_ID_CGE_OBJ
	.byte	FILE_ID_NULL
; ----------------------------------------------------------------------
; kt_slot_mode_top_five - post-save selection
        .export kt_slot_mode_top_five
kt_slot_mode_top_five:
	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off

	lda	#>PPU_VRAM_BG1
	ldx	#chr_slot_bg::blank
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_slot_top_5

	jsr	fdsbios_ppu_displist_write
	.addr	kt_scor
; ----------------
; kt_save_top_five_cursor_wait - cursor wait rendering
kt_save_top_five_cursor_wait:
	jsr	oam_init_fds

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_slot_press_a

	lda	#192
	sta	kt_slot_cursor_pos_y
	sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_V
	lda	#chr_cge_obj::cursor_down
	sta	oam_buffer+OAM_PTR_CURSOR+OBJ_CHR_NO
	lda	#obj_attr::color0
	sta	oam_buffer+OAM_PTR_CURSOR+OBJ_ATTR
	lda	#124
	sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_H

	lda	#1
	sta	kt_slot_cursor_debounce

	lda	#kt_slot_modes::select_next
	sta	kt_slot_mode

	lda	#kt_fds_music_base::saving
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off
	rts
; ----------------------------------------------------------------------
; kt_slot_mode_select_next - post-save continue
        .export kt_slot_mode_select_next
kt_slot_mode_select_next:
	jsr	kt_save_joypad_sample

	lda	kt_save_player_joypad
	and	#joypad_button::face_a
	beq	:++ ; if (joypad.a) {
		lda	#240
		sta	oam_buffer+OAM_PTR_CURSOR+OBJ_POS_V

		lda	title_mode_sel_fds
		beq	:+
		lda	kt_save_player_id
		bne	:+ ; if (title_mode_sel > 0 && player_id == 0) {
			inc	kt_save_player_id

			lda	#kt_slot_modes::save_menu_init
			sta	kt_slot_mode

			lda	#<(kt_scor_val_02-kt_scor_vals)
			sta	kt_scor_val_idx
		jmp	:+++
		: ; } else {
			lda	#kt_slot_modes::presave_menu_init
			sta	kt_slot_mode
		jmp	:++
		; }
	: ; } else {
		jsr	kt_slot_cursor_blink
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_save_joypad_sample - get the player joypad
kt_save_joypad_sample:
	lda	kt_save_player_id
	bne	:+ ; if (player_id == 0) {
		lda	joypad_p1_b
	jmp	:++
	: ; } else {
		lda	joypad_p2_b
	: ; }
	sta	kt_save_player_joypad
	rts
; ----------------------------------------------------------------------
; kt_save_bcd_decode_ax - decode BCD into a (hi) and x (lo)
kt_save_bcd_decode_ax:
	pha
	and	#NIBBLE_MASK_LO
	clc
	adc	#chr_slot_bg::digits
	tax
	pla
	lsr	a
	lsr	a
	lsr	a
	lsr	a
	clc
	adc	#chr_slot_bg::digits
	rts
