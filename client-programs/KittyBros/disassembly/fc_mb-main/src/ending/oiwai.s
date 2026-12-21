.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"const.i"
.include	"fileids.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"chr.i"
.include	"chr_ext.i"
.include	"charmap.oiwai.i"
.include	"oshirase.i"
.include	"sound.i"

.linecont	+

.segment	"PRG_OIWAI_1_CODE"

.if	.defined(OG_PAD)
	.res	5, $FF
.endif	; OG_PAD
; ----------------------------------------------------------------------
; kt_oiwai_proc - victory message screen
	.export	kt_oiwai_proc
	.export	kt_oiwai_proc_tbl
	.export	kt_oiwai_vec_00
	.export	kt_oiwai_vec_01
	.export	kt_oiwai_vec_02
	.export	kt_oiwai_vec_03
	.export	kt_oiwai_vec_04
	.export	kt_oiwai_vec_05
kt_oiwai_proc:
	lda	kt_oiwai_mode
	jsr	fdsbios_tbljmp
kt_oiwai_proc_tbl:
kt_oiwai_vec_00:	.addr	disk_load_owari
kt_oiwai_vec_01:	.addr	kt_oiwai_init
kt_oiwai_vec_02:	.addr	kt_oiwai_proc_a
kt_oiwai_vec_03:	.addr	kt_oiwai_proc_cursor
kt_oiwai_vec_04:	.addr	kt_owari_init_b
kt_oiwai_vec_05:	.addr	kt_owari_proc_b
kt_oiwai_proc_tbl_end:
	.assert	(((kt_oiwai_proc_tbl_end-kt_oiwai_proc_tbl)/WORD_SIZE)=kt_oiwai_modes::count)\
	,error\
	,"kt_oiwai_proc_tbl mis-sized"
; ----------------------------------------------------------------------
; disk_load_owari - load ending file
disk_load_owari:
	ldy	#MIRROR_MODE_H
	jsr	lib_fds_mirror_select

	ldy	#(zp_work_end-zp_work)-1
	: ; for (entry of zp_work) {
		lda	zp_work, y
		sta	kt_work_buffer, y
		dey
		bpl	:-
	; }

	lda	kt_owari_load_req
	bne	:+ ; if (!kt_owari_load_req) {
		inc	kt_oiwai_mode

		lda	#0
		sta	kt_mario_loaded
		jmp	:++++
	: ; } else {
		jsr	lib_disp_blk_on
		jsr	lib_disp_vblk_off

		: ; while (load(owari) != 0) {
			jsr	fdsbios_filetbl_load
			.addr	disk_header_id_b
			.addr	disk_tbl_owari
			beq	:+ ; if (load(owari) != 0) {
				jsr	lib_disk_error
				jmp	:-
			; }
		: ; }

		ldy	#MIRROR_MODE_H
		jsr	lib_fds_mirror_select

		lda	#0
		sta	kt_mario_loaded

		lda	#kt_oiwai_modes::owari_init
		sta	kt_oiwai_mode

		jsr	lib_disp_vblk_on
	: ; }

	rts
; ----------------
disk_tbl_owari:
	.byte	FILE_ID_OWARI_2
	.byte	FILE_ID_CGE_OBJ
	.byte	FILE_ID_NULL
; ----------------------------------------------------------------------
; kt_oiwai_init - initialize victory message
kt_oiwai_init:
	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off
	jsr	oam_init_fds

	ldy	#>chr_oiwai
	ldx	#>(chr_oiwai_end-chr_oiwai)
	lda	#>PPU_VRAM_CHR1
	jsr	lib_chr_swap

	ldx	#chr_oiwai::blank
	lda	#>PPU_VRAM_BG1
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	ldx	#<(kt_name_str_end-kt_name_str)
	lda	kt_score_hi_player_id
	bne	:+ ; if (player_id == 0) {
		lda	kt_name_a_gender
		jsr	oiwai_gender_honorific_write
		ldy	#<(kt_name_a_str_end-kt_name_str)
	jmp	:++
	: ; } else {
		lda	kt_name_b_gender
		jsr	oiwai_gender_honorific_write
		ldy	#<(kt_name_b_str_end-kt_name_str)
	: ; }
	; for (entry of kt_name_str) {
		dey
		dex

		; if (kt_name_str[y] != blank) {
			lda	kt_name_str, y
		cmp	#chr_oshirase_b::blank
		bne	:+ ; } else {
			lda	#chr_oiwai::dialog_blank
		: ; }
		sta	dlist_oiwai_name, x

		cpx	#0
		bne	:--
	; }

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_oiwai_victory

	lda	#game_palette_reqs_kt::palette_i
	sta	game_palette_req_kt

	ldy	#0
	sty	kt_oiwai_cursor_proc_state
	sty	kt_oiwai_unk
	sty	kt_oiwai_proc_a_frame_idx
	sty	kt_oiwai_proc_a_frame_idx+1
	sty	kt_oiwai_chr_set_states
	sty	kt_oiwai_chr_set_states+1
	iny
	sty	kt_oiwai_proc_a_frames
	sty	kt_oiwai_proc_a_frames+1
	lda	#4
	sta	kt_oiwai_chr_reset_timers
	sta	kt_oiwai_chr_reset_timers+1

	lda	#chr_oiwai::digit_spec+1
	sta	lib_text_script_data_a_1
	lda	#chr_oiwai::dakuten_spec
	sta	lib_text_script_data_a_3
	lda	#chr_oiwai::digit_spec+2
	sta	lib_text_script_data_a_2

	lda	#<kt_oiwai_oam_list_player
	sta	lib_oam_list_ptr
	lda	#>kt_oiwai_oam_list_player
	sta	lib_oam_list_ptr+1
	ldy	#(OBJ_SIZE*0)
	jsr	lib_oam_list_write

	ldx	#0
	ldy	#<((game_oiwai_code_buffer_end-game_oiwai_code_buffer)-1)
	: ; for (entry of game_oiwai_code_buffer) {
		lda	game_oiwai_code_buffer, x
		sta	dlist_oiwai_code_value, y
		inx
		dey
		bpl	:-
	; }

	lda	#0
	sta	dlist_oiwai_code_value

	lda	#PPU_BG_ROW_7+PPU_BG_COL_11
	sta	dlist_oiwai_code+1
	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_7)
	sta	dlist_oiwai_postcard_msg
	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_7)
	sta	dlist_oiwai_postcard_msg+1
	lda	#PPU_BG_ROW_2+PPU_BG_COL_13
	sta	dlist_oiwai_code_value_line+1
	lda	#PPU_BG_ROW_4+PPU_BG_COL_7
	sta	dlist_oiwai_details_msg+1

	lda	#95
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_POS_V
	sta	kt_oiwai_cursor_pos_y
	lda	#chr_obj::cursor_kt
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_CHR_NO
	lda	#obj_attr::color0
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_ATTR
	lda	#208
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_POS_H

	lda	#1
	sta	kt_oiwai_cursor_state
	sta	kt_oiwai_cursor_debounce

	lda	#kt_fds_music_base::ending
	sta	kt_apu_music_base_req_b

	inc	kt_oiwai_mode

	jsr	lib_disp_vblk_on
	jmp	lib_disp_blk_off
; ----------------------------------
oiwai_gender_honorifics:
oiwai_gender_kun:
	.byte	chr_oiwai::hira_ku
	.byte	chr_oiwai::hira_n
oiwai_gender_kun_end:

oiwai_gender_san:
	.byte	chr_oiwai::hira_sa
	.byte	chr_oiwai::hira_n
; ----------------
; oiwai_gender_honorific_write - write in a suffix based on gender selection
oiwai_gender_honorific_write:
	cmp	#NAME_GENDER_X
	bne	:+ ; if (gender == NAME_GENDER_X) {
		lda	#((oiwai_gender_kun-oiwai_gender_honorifics)/(oiwai_gender_kun_end-oiwai_gender_kun))
	: ; }
	asl	a
	tay
	lda	oiwai_gender_honorifics, y
	sta	dlist_oiwai_honorific
	iny
	lda	oiwai_gender_honorifics, y
	sta	dlist_oiwai_honorific+1
	rts
; ----------------------------------
kt_oiwai_oam_list_player:
	.byte	167, chr_obj::player+0, obj_attr::color0, 248
	.byte	167, chr_obj::player+1, obj_attr::color0, 0
	.byte	175, chr_obj::player+2, obj_attr::color0, 248
	.byte	175, chr_obj::player+3, obj_attr::color0, 0
	.byte	183, chr_obj::player+4, obj_attr::color0, 248
	.byte	183, chr_obj::player+5, obj_attr::color0, 0
	.byte	167, chr_obj::player+1, obj_attr::h_flip|obj_attr::color1, 248
	.byte	167, chr_obj::player+0, obj_attr::h_flip|obj_attr::color1, 0
	.byte	175, chr_obj::player+3, obj_attr::h_flip|obj_attr::color1, 248
	.byte	175, chr_obj::player+2, obj_attr::h_flip|obj_attr::color1, 0
	.byte	183, chr_obj::player+5, obj_attr::h_flip|obj_attr::color1, 248
	.byte	183, chr_obj::player+4, obj_attr::h_flip|obj_attr::color1, 0
	.byte	OAM_LIST_END
; ----------------------------------------------------------------------
kt_oiwai_frame_a_states:	.byte	1, 3, 0
kt_oiwai_frame_a_frame_count:	.byte	112, 1
kt_oiwai_frame_b_states:	.byte	2, 4, 5
kt_oiwai_frame_b_frame_count:	.byte	112, 1
				.byte	$FF
kt_oiwai_chr_idx:		.byte	0
kt_oiwai_chr_set_state:		.byte	0
kt_oiwai_chr_set_states:	.byte	0, 0
kt_oiwai_unk:			.byte	0
				.byte	0
kt_oiwai_proc_a_frames:		.byte	1, 1
				.byte	0
kt_oiwai_frame_idx_base:	.byte	0
kt_oiwai_proc_a_frame_idx:	.byte	0, 0
; ----------------
; kt_oiwai_proc_a - process player sprites
kt_oiwai_proc_a:
	ldx	#0
	: ; for (object of objects) {
		stx	kt_oiwai_frame_idx_base
		dec	kt_oiwai_proc_a_frames, x
		bne	:+++ ; if (--frame == 0) {
			ldy	kt_oiwai_proc_a_frame_idx, x
			cpx	#0
			bne	:+ ; if (frame_idx_base == 0) {
				lda	kt_oiwai_frame_a_states, y

				pha
				lda	kt_oiwai_frame_a_frame_count, y
			jmp	:++
			: ; } else {
				lda	kt_oiwai_frame_b_states, y

				pha
				lda	kt_oiwai_frame_b_frame_count, y
			: ; }
			sta	kt_oiwai_proc_a_frames, x
			pla
			sta	kt_oiwai_chr_set_states, x

			beq	:++++ ; if (state != 0) {
				inc	kt_oiwai_proc_a_frame_idx, x
			; } else break;
		: ; }
		cpx	#0
		bne	:+ ; if (frame_idx_base == 0) {
			lda	#(OBJ_SIZE*0)
		jmp	:++
		: ; } else {
			lda	#(OBJ_SIZE*6)
		: ; }
		sta	kt_oiwai_chr_idx

		ldx	kt_oiwai_frame_idx_base
		jsr	kt_oiwai_obj_load
		jsr	kt_oiwai_chr_set_all

		ldx	kt_oiwai_frame_idx_base
		jsr	kt_oiwai_obj_store

		ldx	kt_oiwai_frame_idx_base
		bne	:++ ; if (idx_base == 0) {
			inx
			jmp	:------
		; } else break;
	; }
	: ; if () {
		inc	kt_oiwai_mode
	: ; }

	jsr	kt_oiwai_cursor_blink
	rts
; ----------------------------------------------------------------------
; kt_oiwai_obj_load - load the current object 
kt_oiwai_obj_load:
	lda	kt_oiwai_chr_set_states, x
	sta	kt_oiwai_chr_set_state
	lda	kt_oiwai_chr_ani_timers, x
	sta	kt_oiwai_chr_ani_timer
	lda	kt_oiwai_chr_reset_timers, x
	sta	kt_oiwai_chr_reset_timer

kt_oiwai_rts:
	rts
; ----------------------------------------------------------------------
; kt_oiwai_obj_store - store the current object
kt_oiwai_obj_store:
	lda	kt_oiwai_chr_reset_timer
	sta	kt_oiwai_chr_reset_timers, x
	lda	kt_oiwai_chr_ani_timer
	sta	kt_oiwai_chr_ani_timers, x
	rts
; ----------------------------------------------------------------------
; kt_oiwai_chr_set_all - object animation cycle
kt_oiwai_chr_set_all:
	lda	kt_oiwai_chr_set_state
	jsr	fdsbios_tbljmp
	.addr	kt_oiwai_rts
	.addr	kt_oiwai_chr_abc_set
	.addr	kt_oiwai_chr_def_set
	.addr	kt_oiwai_chr_g_set
	.addr	kt_oiwai_chr_h_set
	.addr	kt_oiwai_rts
; ----------------------------------------------------------------------
kt_oiwai_chr_list_a:
	.addr	kt_oiwai_obj_chr_a
	.addr	kt_oiwai_obj_chr_b
	.addr	kt_oiwai_obj_chr_c

kt_oiwai_chr_list_b:
	.addr	kt_oiwai_obj_chr_d
	.addr	kt_oiwai_obj_chr_e
	.addr	kt_oiwai_obj_chr_f
; ----------------------------------------------------------------------
kt_oiwai_chr_reset_timer_base:	.byte	4
kt_oiwai_chr_reset_timer:	.byte	4
kt_oiwai_chr_reset_timers:	.byte	4, 4
kt_oiwai_chr_ani_timer:		.byte	0
kt_oiwai_chr_ani_timers:	.byte	0, 0
				.byte	1
; ----------------------------------------------------------------------
; kt_oiwai_chr_abc_set - animate ABC animation frames
kt_oiwai_chr_abc_set:
	ldx	kt_oiwai_chr_idx
	jsr	kt_oiwai_pos_x_dec
	jsr	kt_oiwai_chr_ani_get
	lda	kt_oiwai_chr_list_a, y
	sta	lib_oam_list_ptr
	lda	kt_oiwai_chr_list_a+1, y
	sta	lib_oam_list_ptr+1
	jmp	kt_oiwai_chr_reset
; ----------------------------------------------------------------------
; kt_oiwai_chr_def_set - animate DEF animation frames
kt_oiwai_chr_def_set:
	ldx	kt_oiwai_chr_idx
	jsr	kt_oiwai_pos_x_inc
	jsr	kt_oiwai_chr_ani_get
	lda	kt_oiwai_chr_list_b, y
	sta	lib_oam_list_ptr
	lda	kt_oiwai_chr_list_b+1, y
	sta	lib_oam_list_ptr+1
; ----------------
; kt_oiwai_chr_reset - reset after normal frame
kt_oiwai_chr_reset:
	dec	kt_oiwai_chr_reset_timer
	bne	:+ ; if (--kt_oiwai_chr_reset_timer) {
		ldx	kt_oiwai_chr_idx
		jsr	kt_oiwai_oam_list_write
		lda	kt_oiwai_chr_reset_timer_base
		sta	kt_oiwai_chr_reset_timer
	: ; }
	
	rts
; ----------------------------------
; kt_oiwai_chr_ani_get - get frame based on timer
kt_oiwai_chr_ani_get:
	lda	kt_oiwai_chr_ani_timer
	cmp	#2
	bne	:+ ; if (ani_timer++ == 2) {
		lda	#<-1
		sta	kt_oiwai_chr_ani_timer
	: ; }
	inc	kt_oiwai_chr_ani_timer
	lda	kt_oiwai_chr_ani_timer
	asl	a
	tay
	rts
; ----------------------------------------------------------------------
; kt_oiwai_chr_g_set - setup animation g
kt_oiwai_chr_g_set:
	lda	#<kt_oiwai_obj_chr_g
	sta	lib_oam_list_ptr
	lda	#>kt_oiwai_obj_chr_g
	sta	lib_oam_list_ptr+1
	jmp	kt_oiwai_chr_no_set
; ----------------------------------------------------------------------
; kt_oiwai_chr_h_set - setup animation h
kt_oiwai_chr_h_set:
	lda	#<kt_oiwai_obj_chr_h
	sta	lib_oam_list_ptr
	lda	#>kt_oiwai_obj_chr_h
	sta	lib_oam_list_ptr+1
; ----------------
; kt_oiwai_chr_no_set - setup indexed OAM entry
kt_oiwai_chr_no_set:
	ldx	kt_oiwai_chr_idx
	jmp	kt_oiwai_oam_list_write
; ----------------
; kt_oiwai_oam_list_write - setup CHR entries for oiwai object
kt_oiwai_oam_list_write:
	ldy	#0
	: ; for (entry of sprite) {
		inx
		lda	(lib_oam_list_ptr), y
		sta	oam_buffer+OBJ_CHR_NO-1, x
		iny
		inx
		inx
		inx
		cpy	#6
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
kt_oiwai_pos_x_unk:	.byte	0
; ----------------
; kt_oiwai_pos_x_dec - decrement horizontal (X) position of player
kt_oiwai_pos_x_dec:
	ldy	#6
	: ; for (entry of player) {
		inx
		inx
		inx
		dec	oam_buffer+OBJ_POS_H-3, x
		inx
		dey
		bne	:-
	; }

	rts
; ----------------
; kt_oiwai_pos_x_inc - increment horizontal (X) position of player
kt_oiwai_pos_x_inc:
	ldy	#6
	: ; for (entry of player) {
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
kt_oiwai_cursor_proc_state:	.byte	0
; ----------------
; kt_oiwai_proc_cursor - victory code process
kt_oiwai_proc_cursor:
	lda	joypad_p1_b
	and	#joypad_button::face_a
	beq	:++ ; if (joypad.a) {
		ldy	kt_oiwai_cursor_proc_state
		bne	:+ ; if (state == 0) {
			inc	kt_oiwai_cursor_proc_state

			lda	#<dlist_oiwai_code
			sta	lib_text_script_ptr
			lda	#>dlist_oiwai_code
			sta	lib_text_script_ptr+1
			lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_5)
			sta	lib_text_commit_ptr
			lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_5)
			sta	lib_text_commit_ptr+1
			lda	#3
			sta	lib_text_commit_req_count
		jmp	:++
		: ; } else {
			lda	#kt_fds_music_base::null
			sta	kt_apu_music_base_req_b

			jsr	lib_disp_blk_on
			jsr	lib_disp_vblk_off

			ldy	#>chr_oiwai
			ldx	#>(chr_oiwai_end-chr_oiwai)
			lda	#>PPU_VRAM_CHR1
			jsr	lib_chr_swap

			jsr	lib_disp_vblk_on

			lda	#kt_oiwai_modes::owari_load
			sta	kt_oiwai_mode

			lda	#1
			sta	kt_reload_req
		; }
	: ; }

	jsr	kt_oiwai_cursor_blink
	rts
; ----------------------------------------------------------------------
	.export	kt_oiwai_cursor_debounce
	.export	kt_oiwai_cursor_state
	.export	kt_oiwai_cursor_pos_y
kt_oiwai_cursor_debounce:	.byte	0
kt_oiwai_cursor_state:		.byte	0
kt_oiwai_cursor_pos_y:		.byte	0
; ----------------
; kt_oiwai_cursor_blink - blink the cursor
	.export	kt_oiwai_cursor_blink
kt_oiwai_cursor_blink:
	dec	kt_oiwai_cursor_debounce
	bne	:++ ; if (--debounce == 0) {
		lda	kt_oiwai_cursor_state
		eor	#1
		sta	kt_oiwai_cursor_state
		beq	:+ ; if ((state ~= state) != 0) {
			lda	#16
			sta	kt_oiwai_cursor_debounce
			lda	kt_oiwai_cursor_pos_y
			sta	oam_buffer+(OBJ_SIZE*63)+OBJ_POS_V
		jmp	:++
		: ; } else {
			lda	#7
			sta	kt_oiwai_cursor_debounce
			lda	#240
			sta	oam_buffer+(OBJ_SIZE*63)+OBJ_POS_V
		; }
	: ; }

	rts
