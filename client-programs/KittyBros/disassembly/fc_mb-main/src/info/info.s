.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"oshirase.i"
.include	"chr_ext.i"
.include	"charmap.oshi.i"
.include	"sound.i"

.segment	"PRG_OSHIRASE_CODE"

; ----------------------------------------------------------------------
; info_init_kt - initialize nagatanien special event info
	.export	info_init_kt
info_init_kt:
	jsr	lib_disp_vblk_off

	lda	#>PPU_VRAM_BG1
	ldx	#chr_oshirase_b::blank_b
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_info_screen

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off

	lda	#info_shellcreeper_ani_frame::frame_e
	sta	info_shellcreeper_chr_idx
	lda	#160
	sta	info_shellcreeper_pos_y
	lda	#64
	sta	info_shellcreeper_pos_x
	jsr	info_shellcreeper_render

	lda	#199
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_V
	sta	oam_buffer+(OBJ_SIZE*1)+OBJ_POS_V
	lda	#240
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_H
	lda	#240+PPU_CHR_WIDTH_PX
	sta	oam_buffer+(OBJ_SIZE*1)+OBJ_POS_H
	lda	#obj_attr::color1
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_ATTR
	sta	oam_buffer+(OBJ_SIZE*1)+OBJ_ATTR
	lda	#chr_oshirase_c::blank
	sta	oam_buffer+(OBJ_SIZE*0)+OBJ_CHR_NO
	sta	oam_buffer+(OBJ_SIZE*1)+OBJ_CHR_NO

	lda	#<info_script
	sta	info_script_ptr
	lda	#>info_script
	sta	info_script_ptr+1

	lda	#chr_oshirase_b::handakuten_lo
	sta	lib_text_script_data_a_2
	lda	#chr_oshirase_b::dakuten_lo
	sta	lib_text_script_data_a_1

	lda	#kt_fds_music_base::info
	sta	kt_apu_music_base_req_b

	inc	kt_mode

	rts
; ----------------------------------------------------------------------
info_proc_script_break_b:	jmp	info_proc_script_break
; ----------------
; info_proc_kt - display nagatanien special event info
	.export	info_proc_kt
info_proc_kt:
	ldy	#0
	info_proc_kt_reset: ; for (line of page) {
		lda	#6
		sta	info_script_column
		lda	#8
		sta	info_script_row
		: ; for (entry of line) {
			lda	(info_script_ptr), y
			cmp	#INFO_SCRIPT_CTRL
			bcc	:+
			tax
			inx
			beq	info_proc_script_break_b
			inx
			beq	info_proc_script_page_break
			bne	:+++++++++
			: cmp	#chr_oshirase_b::handakuten_lo
			beq	:+++++
			cmp	#chr_oshirase_b::dakuten_lo
			beq	:++++ ; if (*script < CTRL && *script.not_in(dakuten, handakuten)) {
				ldx	#0
				stx	lib_text_script_data_a_id

			info_proc_script_load:
				sta	lib_text_script_data_b
				jsr	info_script_pos

				lda	#1
				sta	lib_text_req
				: ; while (lib_nt_dynamic_req) {
					lda	zp_byte_00

					lda	lib_text_req
					bne	:-
				; }
				jsr	lib_core_loop
				jsr	lib_core_loop

				; if (frame < count) {
					inc	info_shellcreeper_ani_frame
					lda	info_shellcreeper_ani_frame
					and	#MOD_8
					lsr	a
					clc
					adc	#info_shellcreeper_ani_frame::frame_e
				cmp	#info_shellcreeper_ani_frame::count
				bne	:+ ; } else {
					lda	#info_shellcreeper_ani_frame::frame_f
				: ; }
				sta	info_shellcreeper_chr_idx

				sty	info_script_idx
				jsr	info_shellcreeper_render
				ldy	info_script_idx

			info_proc_col_inc:
				iny
				bne	:+ ; if (++y == 256) {
					inc	info_script_ptr+1
				: ; }

				inc	info_script_column
			bne	:-----
			: ; } else if (*script.in(dakuten, handakuten)) {
				; if (*script == dakuten) {
					lda	#1
				bne	:++
				: ; } else {
					lda	#2
				: ; }
				sta	lib_text_script_data_a_id

				iny
				bne	:+ ; if (++y == 256) {
					inc	info_script_ptr+1
				: ; }

				lda	(info_script_ptr), y
			jmp	info_proc_script_load
			: ; } else if (*script == LINE_BREAK) {
				inc	info_script_row
				inc	info_script_row

				lda	#5
				sta	info_script_column
			bne	info_proc_col_inc
			; }
		info_proc_script_page_break: ; }

		; if (has_pages) {
			sty	info_script_idx

			lda	#info_shellcreeper_ani_frame::frame_c
			sta	info_shellcreeper_chr_idx
			jsr	info_shellcreeper_render

			lda	info_script_column
			asl	a
			asl	a
			asl	a
			sta	oam_buffer+(OBJ_SIZE*34)+OBJ_POS_H
			lda	#chr_oshirase_c::cursor
			sta	oam_buffer+(OBJ_SIZE*34)+OBJ_CHR_NO
			lda	#obj_attr::color0
			sta	oam_buffer+(OBJ_SIZE*34)+OBJ_ATTR

			: lda	joypad_p1_b
			bmi	:+++ ; while (!joypad.a) {
					lda	info_shellcreeper_ani_frame
					and	#<(CLAMP_16&MOD_32)
					bne	:+ ; if ((frame % 32) < 16) {
						lda	info_script_row
						asl	a
						asl	a
						asl	a
						sta	oam_buffer+(OBJ_SIZE*34)+OBJ_POS_V
					jmp	:++
					: ; } else {
						lda	#OAM_INIT_SCANLINE
						sta	oam_buffer+(OBJ_SIZE*34)+OBJ_POS_V
					: ; }

					inc	info_shellcreeper_ani_frame
					jsr	lib_core_loop
					jmp	:---
			: ; }

			lda	#OAM_INIT_SCANLINE
			sta	oam_buffer+(OBJ_SIZE*34)+OBJ_POS_V

			ldx	#<((info_proc_dlists_blank_end-info_proc_dlists_blank)-1)
			: ; for (entry of info_proc_dlists_blank) {
				lda	info_proc_dlists_blank, x
				sta	nmi_addrs_kt_b, x
				dex
				bpl	:-
			; }

			lda	#nmi_addr_kt_b::slot_window
			sta	info_script_buffer_idx
			: ; for (i = 0; i < 5; i++) {
				lda	info_script_buffer_idx
				sta	nmi_buffer_ptr_fds_b
				: ; while (nmi_buffer_ptr_fds_b != null) {
					lda	nmi_buffer_ptr_fds_b
					bne	:-
				; }

				inc	info_script_buffer_idx
				lda	info_script_buffer_idx
				cmp	#nmi_addr_kt_b::load_a_flip_b_2
				bne	:--
			; }

			ldx	#<((info_proc_dlists_old_end-info_proc_dlists_old)-1)
			: ; for (entry of info_proc_dlists_old) {
				lda	info_proc_dlists_old, x
				sta	nmi_addrs_kt_b, x
				dex
				bpl	:-
			; }

			ldy	info_script_idx
			iny
			bne	:+ ; if (script_idx++ == 256) {
				inc	info_script_ptr+1
			: ; }
		jmp	info_proc_kt_reset
		; } else break;
	info_proc_script_break: ; }

	: ; while (shellcreeper.pos_x < 224) {
		inc	info_shellcreeper_pos_x
		inc	info_shellcreeper_pos_x
		; if () {
			lda	info_shellcreeper_ani_frame
			and	#MOD_16
			lsr	a
			lsr	a
			tay
			iny
		cpy	#info_shellcreeper_ani_frame::frame_e
		bne	:+ ; } else {
			ldy	#info_shellcreeper_ani_frame::frame_c
		: ; }
		sty	info_shellcreeper_chr_idx
		jsr	info_shellcreeper_render

		jsr	lib_core_loop

		inc	info_shellcreeper_ani_frame

		lda	info_shellcreeper_pos_x
		cmp	#224
		bcc	:--
	; }

	jmp	disk_load_title
; ----------------
info_proc_dlists_blank:
	.addr	info_proc_dlist_blank_a
	.addr	info_proc_dlist_blank_b
	.addr	info_proc_dlist_blank_c
	.addr	info_proc_dlist_blank_d
	.addr	info_proc_dlist_blank_e
info_proc_dlists_blank_end:

info_proc_dlists_old:
	.addr	kt_dlist_slot_window
	.addr	dlist_load_a_flip_f_2
	.addr	dlist_load_a_flip_f_3
	.addr	dlist_load_a_flip_a_2
	.addr	dlist_load_a_flip_a_3
info_proc_dlists_old_end:

info_shellcreeper_ani_frame:	nop
info_script_column:	nop
info_script_row:	nop
info_script_idx:	nop
info_script_buffer_idx:	nop
; ----------------
; info_script_pos - load the script position for dynamic text
info_script_pos:
	lda	#0
	sta	lib_text_ptr
	lda	info_script_row
	asl	a
	rol	lib_text_ptr
	asl	a
	rol	lib_text_ptr
	asl	a
	rol	lib_text_ptr
	asl	a
	rol	lib_text_ptr
	asl	a
	rol	lib_text_ptr
	ora	info_script_column
	sta	lib_text_ptr+1
	lda	lib_text_ptr
	ora	#>PPU_VRAM_BG
	sta	lib_text_ptr
	rts
; ----------------------------------------------------------------------
info_shellcreeper_chr_idx:	nop
info_shellcreeper_pos_x:	nop
info_shellcreeper_pos_y:	nop
; ----------------
; info_shellcreeper_render - render the shellcreeper
info_shellcreeper_render:
	lda	info_shellcreeper_chr_idx
	asl	a
	asl	a
	asl	a
	asl	a
	asl	a
	tay
	lda	info_shellcreeper_pos_x
	sta	info_shellcreeper_render_pos_x
	lda	info_shellcreeper_pos_y
	sta	info_shellcreeper_render_pos_y
	ldx	#0
	lda	#INFO_shellcreeper_HEIGHT
	sta	info_shellcreeper_render_row
	: ; for (column of row) {
		lda	#INFO_shellcreeper_WIDTH
		sta	info_shellcreeper_render_column
		: ; for (entry of column) {
			lda	info_shellcreeper_render_pos_y
			sta	oam_buffer+(OBJ_SIZE*4), x
			inx
			lda	info_shellcreeper_chr, y
			sta	oam_buffer+(OBJ_SIZE*4), x
			inx
			iny
			lda	#obj_attr::priority_low|obj_attr::color2
			sta	oam_buffer+(OBJ_SIZE*4), x
			inx
			lda	info_shellcreeper_render_pos_x
			sta	oam_buffer+(OBJ_SIZE*4), x
			inx
			lda	info_shellcreeper_render_pos_x
			clc
			adc	#PPU_CHR_WIDTH_PX
			sta	info_shellcreeper_render_pos_x
			dec	info_shellcreeper_render_column
			bne	:-
		; }

		lda	info_shellcreeper_render_pos_x
		sec
		sbc	#PPU_CHR_WIDTH_PX*INFO_shellcreeper_WIDTH
		sta	info_shellcreeper_render_pos_x
		lda	info_shellcreeper_render_pos_y
		clc
		adc	#PPU_CHR_HEIGHT_PX
		sta	info_shellcreeper_render_pos_y
		dec	info_shellcreeper_render_row
		bne	:--
	; }

	rts
