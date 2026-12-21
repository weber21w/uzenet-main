.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"oshirase.i"
.include	"chr_ext.i"
.include	"charmap.owari.i"
.include	"sound.i"

.linecont	+

.segment	"PRG_OWARI_2_CODE"

; ----------------------------------------------------------------------
; kt_owari_init - initialize ending message
	.export	kt_owari_init
kt_owari_init:
	lda	#ppu_ctlr0::int\
		|ppu_ctlr0::sprite_8\
		|ppu_ctlr0::bg_seg1\
		|ppu_ctlr0::obj_seg0\
		|ppu_ctlr0::inc_1\
		|ppu_ctlr0::bg1
	sta	ppu_ctlr0_b

	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off
	jsr	oam_init_fds

	ldy	#>chr_owari
	ldx	#>(chr_owari_end-chr_owari)
	lda	#>PPU_VRAM_CHR1
	jsr	lib_chr_swap

	ldy	#>chr_cge_obj
	ldx	#>(chr_owari-chr_cge_obj)
	lda	#>PPU_VRAM_CHR0
	jsr	lib_chr_swap

	ldx	#chr_owari::blank
	lda	#>PPU_VRAM_BG1
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	ldx	#<(kt_name_str_end-kt_name_str)
	lda	kt_score_hi_player_id
	bne	:+ ; if (player_id == 0) {
		lda	kt_name_a_gender
		jsr	owari_gender_honorific_write
		ldy	#<(kt_name_a_str_end-kt_name_str)
	jmp	:++
	: ; } else {
		lda	kt_name_b_gender
		jsr	owari_gender_honorific_write
		ldy	#<(kt_name_b_str_end-kt_name_str)
	: ; }
	; for () {
		dey
		dex

		; if (kt_name_str[y] != blank) {
			lda	kt_name_str, y
		cmp	#chr_oshirase_b::blank
		bne	:+ ; } else {
			lda	#chr_owari::dialog_blank
		: ; }
		sta	dlist_owari_name, x

		cpx	#0
		bne	:--
	; }

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_owari

	lda	#0
	sta	kt_owari_obj_a_ani_state
	sta	kt_owari_obj_a_ani_frame
	sta	kt_owari_obj_b_ani_frame
	sta	kt_owari_button_a_state
	sta	kt_owari_palette_cycle_step
	lda	#1
	sta	kt_owari_obj_a_ani_timer
	sta	kt_owari_obj_b_ani_timer
	sta	kt_owari_palette_cycle_timer

	lda	#chr_owari::digit_spec+1
	sta	lib_text_script_data_a_1
	lda	#chr_owari::dakuten_spec
	sta	lib_text_script_data_a_3
	lda	#chr_owari::digit_spec+2
	sta	lib_text_script_data_a_2

	ldx	#0
	ldy	#<((game_oiwai_code_buffer_end-game_oiwai_code_buffer)-1)
	: ; for (entry of game_oiwai_code_buffer) {
		lda	game_oiwai_code_buffer, x
		sta	dlist_oiwai_code_value, y
		inx
		dey
		bpl	:-
	; }

	lda	#1
	sta	dlist_oiwai_code_value

	lda	#<kt_owari_oam_list
	sta	lib_oam_list_ptr
	lda	#>kt_owari_oam_list
	sta	lib_oam_list_ptr+1
	ldy	#(OBJ_SIZE*0)
	jsr	lib_oam_list_write

	lda	#game_palette_reqs_kt::palette_j
	sta	game_palette_req_kt

	lda	#kt_fds_music_base::ending
	sta	kt_apu_music_base_req_b

	lda	#PPU_BG_ROW_5+PPU_BG_COL_11
	sta	dlist_oiwai_code+1
	lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_7)
	sta	dlist_oiwai_postcard_msg
	lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_7)
	sta	dlist_oiwai_postcard_msg+1
	lda	#PPU_BG_COL_13
	sta	dlist_oiwai_code_value_line+1
	lda	#PPU_BG_ROW_2+PPU_BG_COL_7
	sta	dlist_oiwai_details_msg+1

	lda	#79
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_POS_V
	sta	kt_oiwai_cursor_pos_y
	lda	#chr_cge_obj::cursor_down
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_CHR_NO
	lda	#obj_attr::color0
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_ATTR
	lda	#208
	sta	oam_buffer+(OBJ_SIZE*63)+OBJ_POS_H

	lda	#1
	sta	kt_oiwai_cursor_state
	sta	kt_oiwai_cursor_debounce

	lda	#64
	sta	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_V
	lda	#chr_cge_obj::dot
	sta	oam_buffer+(OBJ_SIZE*60)+OBJ_CHR_NO
	lda	#obj_attr::priority_low|obj_attr::color3
	sta	oam_buffer+(OBJ_SIZE*60)+OBJ_ATTR
	lda	#248
	sta	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_H

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off

	inc	kt_oiwai_mode
	rts
; ----------------------------------
owari_gender_honorifics:
owari_gender_kun:
	.byte	chr_owari::hira_ku
	.byte	chr_owari::hira_n
owari_gender_kun_end:

owari_gender_san:
	.byte	chr_owari::hira_sa
	.byte	chr_owari::hira_n
; ----------------
; owari_gender_honorific_write - write in a suffix based on gender selection
owari_gender_honorific_write:
	cmp	#NAME_GENDER_X
	bne	:+ ; if (gender == NAME_GENDER_X) {
		lda	#((owari_gender_kun-owari_gender_honorifics)/(owari_gender_kun_end-owari_gender_kun))
	: ; }
	asl	a
	tay
	lda	owari_gender_honorifics, y
	sta	dlist_owari_honorific
	iny
	lda	owari_gender_honorifics, y
	sta	dlist_owari_honorific+1
	rts
; ----------------------------------------------------------------------
kt_owari_obj_a_ani_state:	.byte	0
kt_owari_obj_a_ani_frame:	.byte	0
kt_owari_obj_b_ani_frame:	.byte	0
kt_owari_obj_a_ani_timer:	.byte	0
kt_owari_obj_b_ani_timer:	.byte	0
kt_owari_button_a_state:	.byte	0
; ----------------
; kt_owari_proc - animation and button processing
	.export	kt_owari_proc
kt_owari_proc:
	lda	joypad_p1_b
	and	#joypad_button::face_a
	beq	:++ ; if (joypad.a) {
		ldy	kt_owari_button_a_state
		bne	:+ ; if (state == 0) {
			inc	kt_owari_button_a_state

			lda	#<dlist_oiwai_code
			sta	lib_text_script_ptr
			lda	#>dlist_oiwai_code
			sta	lib_text_script_ptr+1
			lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_5)
			sta	lib_text_commit_ptr
			lda	#<(PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_5)
			sta	lib_text_commit_ptr+1
			lda	#3
			sta	lib_text_commit_req_count
		jmp	:++
		: ; } else {
			lda	#kt_fds_music_base::null
			sta	kt_apu_music_base_req_b

			lda	#0
			sta	lib_text_commit_req_count

			jsr	lib_disp_blk_on
			jsr	lib_disp_vblk_off

			ldy	#>chr_owari
			ldx	#>(chr_owari_end-chr_owari)
			lda	#>PPU_VRAM_CHR1
			jsr	lib_chr_swap

			ldy	#>chr_cge_obj
			ldx	#>(chr_owari-chr_cge_obj)
			lda	#>PPU_VRAM_CHR0
			jsr	lib_chr_swap

			jsr	lib_disp_vblk_on

			lda	#kt_modes::dload_mario_b
			sta	kt_mode
			rts
		; }
	: ; }

	; if (!joypad.a || (state - 1) == 0) {
		jsr	kt_owari_palette_cycle
		jsr	kt_owari_obj_a_animate
		jsr	kt_owari_obj_b_animate
		jsr	kt_oiwai_cursor_blink
		jsr	kt_owari_obj_fall
		rts
	; }
; ----------------------------------------------------------------------
kt_owari_palette_cycle_timer:	.byte	0
kt_owari_palette_cycle_step:	.byte	0
; ----------------
; kt_owari_palette_cycle - cycle palette assignments for ending
kt_owari_palette_cycle:
	dec	kt_owari_palette_cycle_timer
	bne	:+++ ; if (--timer == 0) {
		ldy	kt_owari_palette_cycle_step
		bne	:+ ; if (step == 0) {
			inc	kt_owari_palette_cycle_step

			lda	#game_palette_reqs_kt::palette_m
			sta	game_palette_req_kt

			lda	#7
			sta	kt_owari_palette_cycle_timer
		jmp	:+++
		: dey
		bne	:+ ; } else if (step == 1) {
			inc	kt_owari_palette_cycle_step

			lda	#game_palette_reqs_kt::palette_n
			sta	game_palette_req_kt

			lda	#5
			sta	kt_owari_palette_cycle_timer
		jmp	:++
		: ; } else {
			lda	#0
			sta	kt_owari_palette_cycle_step

			lda	#game_palette_reqs_kt::palette_p
			sta	game_palette_req_kt

			lda	#5
			sta	kt_owari_palette_cycle_timer
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_owari_oam_list_write - load tile for animating object
kt_owari_oam_list_write:
	sta	lib_oam_list_idx
	ldy	#0
	: ; for (entry of oam) {
		inx
		lda	(lib_oam_list_ptr), y
		sta	oam_buffer, x
		iny
		inx
		inx
		inx
		dec	lib_oam_list_idx
		bne	:-
	; }

	rts
; ----------------------------------------------------------------------
kt_owari_obj_a_frames_a:
	.addr	kt_owari_obj_a_frame_a
	.addr	kt_owari_obj_a_frame_b
	.addr	kt_owari_obj_a_frame_c
	.addr	kt_owari_obj_a_frame_d
	.addr	kt_owari_obj_a_frame_e
	.addr	kt_owari_obj_a_frame_f
	.addr	kt_owari_obj_a_frame_g
	.addr	kt_owari_obj_a_frame_h

kt_owari_obj_a_frames_b:
	.addr	kt_owari_obj_a_frame_i
	.addr	kt_owari_obj_a_frame_j
	.addr	kt_owari_obj_a_frame_k
	.addr	kt_owari_obj_a_frame_l
	.addr	kt_owari_obj_a_frame_m
	.addr	kt_owari_obj_a_frame_n
	.addr	kt_owari_obj_a_frame_o
	.addr	kt_owari_obj_a_frame_p
; ----------------
; kt_owari_obj_animate - perform basic object animations
kt_owari_obj_a_animate:
	dec	kt_owari_obj_a_ani_timer
	beq	:+
	jmp	:+++++++
	: ; if (--kt_owari_obj_a_ani_timer == 0) {
		lda	kt_owari_obj_a_ani_frame
		asl	a

		pha
		tay
		lda	kt_owari_obj_a_frames_a, y
		sta	lib_oam_list_ptr
		lda	kt_owari_obj_a_frames_a+1, y
		sta	lib_oam_list_ptr+1

		ldx	#(OBJ_SIZE*0)
		lda	#9
		jsr	kt_owari_oam_list_write

		ldx	#(OBJ_SIZE*9)
		lda	#9
		jsr	kt_owari_oam_list_write

		pla

		tay
		lda	kt_owari_obj_a_frames_b, y
		sta	lib_oam_list_ptr
		lda	kt_owari_obj_a_frames_b+1, y
		sta	lib_oam_list_ptr+1

		ldx	#(OBJ_SIZE*18)
		lda	#9
		jsr	kt_owari_oam_list_write

		ldx	#(OBJ_SIZE*27)
		lda	#9
		jsr	kt_owari_oam_list_write

		lda	#16
		sta	kt_owari_obj_a_ani_timer

		lda	kt_owari_obj_a_ani_state
		bne	:+++
		lda	kt_owari_obj_a_ani_frame
		cmp	#7
		bne	:+ ; if (state == 0 && frame == 7) {
			dec	kt_owari_obj_a_ani_frame
			lda	#1
			sta	kt_owari_obj_a_ani_state
		jmp	:++++++
		: ; } else if (state == 0) {
			cmp	#4
			bne	:+ ; if (frame == 4) {
				ldx	#(OBJ_SIZE*0)
				ldy	#36
				jsr	kt_owari_oam_h_flip
			: ; }

			inc	kt_owari_obj_a_ani_frame
		jmp	:++++
		: lda	kt_owari_obj_a_ani_frame
		bne	:+ ; } else if (state == 1 && frame == 0) {
			sta	kt_owari_obj_a_ani_state
			lda	#1
			sta	kt_owari_obj_a_ani_frame
		jmp	:+++
		: ; } else {
			cmp	#3
			bne	:+ ; if (frame == 3) {
				ldy	#36
				ldx	#(OBJ_SIZE*0)
				jsr	kt_owari_oam_h_flip
			: ; }
		
			dec	kt_owari_obj_a_ani_frame
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
kt_owari_obj_fall_done:	.byte	0
; ----------------
; kt_owari_obj_fall - process southwest falling of object
kt_owari_obj_fall:
	lda	kt_owari_obj_fall_done
	bne	:+ ; if (!fall_done) {
		inc	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_V

		dec	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_H
		dec	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_H
		dec	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_H
		lda	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_H
		cmp	#32
		bne	:++ ; if ((obj.pos_x -= 3) == 32) {
			inc	kt_owari_obj_fall_done
		; }
	: ; }

	; if (fall_done) {
		lda	#240
		sta	oam_buffer+(OBJ_SIZE*60)+OBJ_POS_V
	: ; }

	rts
; ----------------------------------------------------------------------
kt_owari_obj_b_frames:
	.addr	kt_owari_obj_b_frame_a
	.addr	kt_owari_obj_b_frame_b
	.addr	kt_owari_obj_b_frame_d
	.addr	kt_owari_obj_b_frame_e
	.addr	kt_owari_obj_b_frame_d
	.addr	kt_owari_obj_b_frame_b
; ----------------
; kt_owari_obj_b_animate - perform secondary object animations
kt_owari_obj_b_animate:
	dec	kt_owari_obj_b_ani_timer
	bne	:+++ ; if (--timer == 0) {
		lda	kt_owari_obj_b_ani_frame
		asl	a
		tay
		lda	kt_owari_obj_b_frames, y
		sta	lib_oam_list_ptr
		lda	kt_owari_obj_b_frames+1, y
		sta	lib_oam_list_ptr+1

		ldx	#(OBJ_SIZE*36)
		lda	#9
		jsr	kt_owari_oam_list_write

		ldx	#(OBJ_SIZE*45)
		lda	#9
		jsr	kt_owari_oam_list_write

		lda	#7
		sta	kt_owari_obj_b_ani_timer

		lda	kt_owari_obj_b_ani_frame
		cmp	#2
		beq	:+
		cmp	#5
		bne	:++ ; if (frame.in(2, 5)) {
			; if (frame == 5) {
				lda	#<-1
				sta	kt_owari_obj_b_ani_frame
			: ; }

			ldx	#(OBJ_SIZE*36)
			ldy	#18
			jsr	kt_owari_oam_h_flip
		: ; }

		inc	kt_owari_obj_b_ani_frame
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_owari_oam_h_flip - flip OAM entries horizontally
kt_owari_oam_h_flip:
	: ; for (entry of oam) {
		inx
		inx
		lda	oam_buffer, x
		eor	#obj_attr::h_flip
		sta	oam_buffer, x
		inx
		inx
		dey
		bne	:-
	; }

	rts
