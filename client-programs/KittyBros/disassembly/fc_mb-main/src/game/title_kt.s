.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"chr_ext.i"
.include	"sound.i"
.include	"title.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; title_render_kt - draw the title screen
	.export	title_render_kt
title_render_kt:
	jsr	lib_disp_vblk_off

	ldy	#chr_title_bg::dakuten_lo
	sty	lib_text_script_data_a_1
	ldy	#chr_title_bg::blank_00
	sty	lib_text_script_data_a_3
	iny
	sty	lib_text_script_data_a_2

	lda	#game_palette_reqs_kt::palette_g
	sta	game_palette_req_kt

	lda	#>PPU_VRAM_BG1
	ldx	#chr_title_bg::blank_00
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_title_screen_kt

	jsr	oam_init_fds

	lda	#ppu_ctlr0::int\
		|ppu_ctlr0::sprite_8\
		|ppu_ctlr0::bg_seg0\
		|ppu_ctlr0::obj_seg1\
		|ppu_ctlr0::inc_1\
		|ppu_ctlr0::bg1
	sta	ppu_ctlr0_b

	lda	#0
	sta	pos_y_game

	lda	#kt_fds_music_base::title
	sta	kt_apu_music_base_req_b

	inc	kt_mode

	jsr	lib_disp_vblk_on
	jmp	lib_disp_blk_off
; ----------------------------------------------------------------------
; title_proc_kt - title screen loop
	.export	title_proc_kt
title_proc_kt:
	lda	joypad_p1_b
	and	#joypad_button::face_a|joypad_button::start
	beq	:+ ; if (joypad.in(a, start)) {
		inc	kt_mode
	: ; }

	rts
; ----------------------------------------------------------------------
; title_menu_render_kt - draw the starting menu
	.export	title_menu_render_kt
title_menu_render_kt:
	jsr	lib_disp_ppu_off

	lda	#game_palette_reqs_kt::palette_k
	sta	game_palette_req_kt

	lda	#>PPU_VRAM_BG1
	ldx	#chr_title_bg::blank_00
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_title_menu_kt

	jsr	oam_init_fds

	lda	#kt_title_modes::single
	sta	title_mode_sel_fds
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_ATTR
	jsr	title_cursor_place_kt
	lda	#chr_title_obj::cursor
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_CHR_NO
	lda	#72
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_H

	inc	kt_mode

	jsr	lib_disp_vblk_on
	jmp	lib_disp_blk_off
; ----------------------------------------------------------------------
; title_menu_proc_kt - handle the starting menu
	.export	title_menu_proc_kt
title_menu_proc_kt:
	lda	joypad_p1_b
	and	#joypad_button::face_a|joypad_button::start
	beq	:+++ ; if (joypad.face_a || joypad.start) {
		lda	kt_frame_count
		sta	kt_title_select_frame

		lda	title_mode_sel_fds
		cmp	#kt_title_modes::name_register
		bcs	:+ ; if (mode < name_register) {
			lda	#kt_fds_music_base::null
			sta	kt_apu_music_base_req_b

			lda	title_mode_sel_fds
			ldy	#kt_title_modes::single
			sty	title_mode_sel_fds
			sty	kt_player_count
			lsr	a
			rol	title_mode_sel_fds
			asl	title_mode_sel_fds
			lsr	a
			rol	kt_player_count

			inc	kt_mode

			rts
		: cmp	#kt_title_modes::name_register
		bne	:+ ; } else if (mode == name_register) {
			lda	#kt_modes::name_reg_init
			sta	kt_mode

			jsr	disk_load_oshirase
		jmp	:++++++
		: ; } else if (mode == info)  {
			lda	#kt_modes::info_init
			sta	kt_mode

			jsr	disk_load_oshirase
		jmp	:+++++
		; }
	: ; } else {
	lda	joypad_p1_b
	and	#joypad_button::up
	beq	:++ ; } else if (joypad.up) {
		lda	title_mode_sel_fds
		bne	:+ ; if (mode == single_a) {
			lda	#kt_title_modes::info+1
			sta	title_mode_sel_fds
		: ; }
		dec	title_mode_sel_fds

		lda	#kt_fds_sfx_pulse_1::joypad_choice
		sta	kt_apu_sfx_pulse_1_req_b
	jmp	:+++
	: lda	joypad_p1_b
	and	#joypad_button::select|joypad_button::down
	beq	:++ ; } else if (joypad.down || joypad.select) {
		lda	title_mode_sel_fds
		cmp	#kt_title_modes::info
		bne	:+ ; if (mode == no_05) {
			lda	#<(kt_title_modes::single-1)
			sta	title_mode_sel_fds
		: ; }
		inc	title_mode_sel_fds

		lda	#kt_fds_sfx_pulse_1::joypad_choice
		sta	kt_apu_sfx_pulse_1_req_b
	: ; }

	jmp	title_cursor_place_kt
; ----------------
	.export	title_cursor_kt_pos_y
	.export	title_cursor_kt_pos_y_vec00
	.export	title_cursor_kt_pos_y_vec01
	.export	title_cursor_kt_pos_y_vec02
	.export	title_cursor_kt_pos_y_vec03
	.export	title_cursor_kt_pos_y_vec04
	.export	title_cursor_kt_pos_y_vec05
title_cursor_kt_pos_y:
title_cursor_kt_pos_y_vec00:	.byte	71
title_cursor_kt_pos_y_vec01:	.byte	87
title_cursor_kt_pos_y_vec02:	.byte	127
title_cursor_kt_pos_y_vec03:	.byte	143
title_cursor_kt_pos_y_vec04:	.byte	167
title_cursor_kt_pos_y_vec05:	.byte	183
title_cursor_kt_pos_y_end:
	.assert	((title_cursor_kt_pos_y_end-title_cursor_kt_pos_y)=kt_title_modes::count)\
	,error\
	,"title_cursor_kt_pos_y mis-sized"
; ----------------
title_cursor_place_kt:
	ldy	title_mode_sel_fds
	lda	title_cursor_kt_pos_y, y
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_V
	rts
