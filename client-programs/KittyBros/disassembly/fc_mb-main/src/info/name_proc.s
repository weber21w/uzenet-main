.include	"sys/ppu.i"

.include	"sys/fds.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"fileids.i"
.include	"joypad.i"
.include	"oshirase.i"
.include	"chr_ext.i"
.include	"sound.i"

.segment	"PRG_OSHIRASE_CODE"

; ----------------------------------------------------------------------
	.export	name_reg_player_id
	.export	name_reg_state
name_reg_cursor_a_row:		.byte	0
name_reg_cursor_a_column:	.byte	0
name_reg_cursor_b_column:	.byte	0
name_reg_cursor_b_row:		.byte	0
name_reg_row_b_current:		.byte	0
name_reg_player_id:		.byte	0
name_reg_state:			.byte	0
name_reg_digit_a:		.byte	0
name_reg_digit_b:		.byte	0
	.byte	0
; ----------------
; name_reg_proc - name registration process
        .export name_reg_proc
name_reg_proc:
	jsr	name_reg_dpad_proc

	ldy	name_reg_cursor_b_row
	cpy	name_reg_row_b_current
	beq	:+ ; if (row_b > 0) {
		tya
		asl	a
		sta	name_reg_state
	: ; }
	sty	name_reg_row_b_current

	lda	name_reg_state
	jsr	fdsbios_tbljmp
	.addr	name_reg_attr_row_a
	.addr	name_reg_proc_row
	.addr	name_reg_attr_row_b
	.addr	name_reg_proc_row
	.addr	name_reg_attr_row_c
	.addr	name_reg_proc_row
; ----------------------------------------------------------------------
name_reg_attr_row_a:
	lda	#nmi_addr_kt_b::name_attr_a
	sta	nmi_buffer_ptr_fds_b
	inc	name_reg_state
	rts
; ----------------------------------------------------------------------
name_reg_attr_row_b:
	lda	#nmi_addr_kt_b::name_attr_b
	sta	nmi_buffer_ptr_fds_b
	inc	name_reg_state
	rts
; ----------------------------------------------------------------------
name_reg_attr_row_c:
	lda	#nmi_addr_kt_b::name_attr_c
	sta	nmi_buffer_ptr_fds_b
	inc	name_reg_state
	rts
; ----------------------------------------------------------------------
; name_reg_proc_row - handle buttons on a row
name_reg_proc_row:
	lda	joypad_p1_b
	and	#joypad_button::start
	beq	:+ ; if (joypad.start) {
		jmp	disk_load_title
	: lda	joypad_p1_b
	and	#joypad_button::select
	beq	:+ ; } else if (joypad.select) {
		jmp	name_reg_player_swap
	: ldx	name_reg_player_id
	lda	joypad_press_b, x
	bpl	:+++++ ; } else if (joypad.a) {
		lda	#kt_fds_sfx_pulse_1::joypad_select
		sta	kt_apu_sfx_pulse_1_req_b

		lda	name_reg_cursor_a_column
		cmp	#NAME_REG_TBL_A_ROW_SHORT_LEN
		bcc	:++
		lda	name_reg_cursor_a_row
		cmp	#5
		bne	:+ ; if (row_a == 5) {
			jmp	name_reg_name_write
		: cmp	#4
		bne	:+ ; } else if (row_a == 4) {
			jmp	name_reg_player_swap
		: ; } else {
			jsr	name_reg_gender_update
			jsr	name_reg_cursor_b_wrap
			lda	name_reg_cursor_b_row
			bne	:+++
			lda	name_reg_cursor_a_column
			cmp	#NAME_REG_TBL_A_ROW_SHORT_LEN
			bcs	:+++ ; if (row_b == 0 && column_a < max) {
				lda	name_reg_cursor_a_row
				asl	a
				sta	name_reg_glyph_no
				asl	a
				asl	a
				adc	name_reg_glyph_no
				adc	name_reg_cursor_a_column
				tay
				lda	name_reg_charmap, y
				ldy	name_reg_cursor_b_column
				ldx	name_reg_player_id
				bne	:+ ; if (player_id == 0) {
					sta	kt_name_a_str, y
				jmp	:++
				: ; } else {
					sta	kt_name_b_str, y
				: ; }
				sta	lib_text_script_data_b

				lda	name_reg_nt_column_a, y
				sta	lib_text_ptr+1
				lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8)
				sta	lib_text_ptr
				lda	#1
				sta	lib_text_req

				inc	name_reg_cursor_b_column
				lda	name_reg_cursor_b_column
				cmp	#(NAME_REG_TBL_A_ROW_SHORT_LEN/2)
				bne	:+ ; if (++column == middle) {
					lda	#0
					sta	name_reg_cursor_b_column
					inc	name_reg_cursor_b_row
				; }
			; }
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
; name_reg_cursor_b_wrap - wrap cursor around for secondary table
name_reg_cursor_b_wrap:
	lda	name_reg_cursor_b_row
	cmp	#(name_reg_cursor_b_row_second-name_reg_cursor_b_row_max)
	bne	:++
	lda	name_reg_cursor_a_column
	cmp	#NAME_REG_TBL_A_ROW_SHORT_LEN
	bcc	:++
	lda	name_reg_cursor_a_row
	cmp	#(name_reg_cursor_a_row_max_long_end-name_reg_cursor_a_row_max)
	bcs	:++ ; if (row_b == second && column_a >= end && row_a >= short) {
		; if () {
			lda	#0
		ldy	name_reg_cursor_a_row
		beq	:+ ; } else {
			lda	#(NAME_REG_TBL_A_ROW_SHORT_LEN/2)
		: ; }
		clc
		adc	name_reg_cursor_a_column
		sec
		sbc	#NAME_REG_TBL_A_ROW_SHORT_LEN
		ldy	name_reg_cursor_b_column
		sta	name_reg_digit_a, y
		clc
		adc	#chr_oshirase_b::digits
		sta	lib_text_script_data_b
		lda	name_reg_nt_column_b, y
		sta	lib_text_ptr+1
		lda	#>(PPU_VRAM_BG1+PPU_BG_ROW_8)
		sta	lib_text_ptr
		lda	#1
		sta	lib_text_req

		inc	name_reg_cursor_b_column
		lda	name_reg_cursor_b_column
		cmp	#2
		bne	:+ ; if (++column_b == 2) {
			inc	name_reg_cursor_b_row
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
; name_reg_gender_update - update gender selection
name_reg_gender_update:
	lda	name_reg_cursor_b_row
	cmp	#(name_reg_cursor_b_row_last-name_reg_cursor_b_row_max)
	bne	:++++
	lda	name_reg_cursor_a_column
	cmp	#NAME_REG_TBL_A_ROW_SHORT_LEN
	bne	:++++
	lda	name_reg_cursor_a_row
	cmp	#(name_reg_cursor_a_row_player_end-name_reg_cursor_a_row_max)
	bcs	:++++
	cmp	#(name_reg_cursor_a_row_max_long_end-name_reg_cursor_a_row_max)
	bcc	:++++ ; if () {
		; if () {
			ldx	#NAME_GENDER_M
			ldy	#nmi_addr_kt_b::name_otoko
		lda	name_reg_cursor_a_row
		cmp	#(name_reg_cursor_a_row_max_long_end-name_reg_cursor_a_row_max)
		beq	:+ ; } else {
			inx
			iny
		: ; }
		sty	nmi_buffer_ptr_fds_b

		lda	name_reg_player_id
		bne	:+ ; if (player_id == 0) {
			stx	kt_name_a_gender
		beq	:++
		: ; } else {
			stx	kt_name_b_gender
		: ; }
		
		lda	#0
		sta	name_reg_cursor_b_row
	: ; }
	
	rts
; ----------------
	.assert	((nmi_addr_kt_b::name_onna)=(nmi_addr_kt_b::name_otoko+1))\
	,error\
	,"nmi_addr_kt_b name_onna position assumed"
; ----------------------------------------------------------------------
name_reg_cursor_a_pos_x:
	.byte	32
	.byte	48
	.byte	64
	.byte	80
	.byte	96
	.byte	120
	.byte	136
	.byte	152
	.byte	168
	.byte	184
	.byte	200
	.byte	208
	.byte	216
	.byte	224
	.byte	232

name_reg_cursor_a_pos_y:
	.byte	127
	.byte	143
	.byte	159
	.byte	175
	.byte	191
	.byte	207

name_reg_cursor_b_pos_x:
	.byte	120
	.byte	128
	.byte	136
	.byte	144
	.byte	152

name_reg_cursor_b_pos_y:
	.byte	63
	.byte	79
	.byte	95
	.byte	120
	.byte	128
	.byte	136
	.byte	144
	.byte	152
	.byte	160
	.byte	120
	.byte	128

name_reg_nt_column_a:
	.byte	PPU_BG_COL_15
	.byte	PPU_BG_COL_16
	.byte	PPU_BG_COL_17
	.byte	PPU_BG_COL_18
	.byte	PPU_BG_COL_19
	.byte	PPU_BG_COL_20

name_reg_nt_column_b:
	.byte	(PPU_BG_ROW_2+PPU_BG_COL_15)
	.byte	(PPU_BG_ROW_2+PPU_BG_COL_16)

name_reg_charmap:
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::hira_e
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_ma
	.byte	chr_oshirase_b::hira_mi
	.byte	chr_oshirase_b::hira_mu
	.byte	chr_oshirase_b::hira_me
	.byte	chr_oshirase_b::hira_mo

	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ki
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::hira_ke
	.byte	chr_oshirase_b::hira_ko
	.byte	chr_oshirase_b::hira_ya
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_yu
	.byte	chr_oshirase_b::blank
	.byte	chr_oshirase_b::hira_yo

	.byte	chr_oshirase_b::hira_sa
	.byte	chr_oshirase_b::hira_shi
	.byte	chr_oshirase_b::hira_su
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::hira_so
	.byte	chr_oshirase_b::hira_ra
	.byte	chr_oshirase_b::hira_ri
	.byte	chr_oshirase_b::hira_ru
	.byte	chr_oshirase_b::hira_re
	.byte	chr_oshirase_b::hira_ro

	.byte	chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::hira_chi
	.byte	chr_oshirase_b::hira_tsu
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_wa
	.byte	chr_oshirase_b::hira_wo
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten
	.byte	chr_oshirase_b::handakuten

	.byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::hira_ni
	.byte	chr_oshirase_b::hira_nu
	.byte	chr_oshirase_b::hira_ne
	.byte	chr_oshirase_b::hira_no
	.byte	chr_oshirase_b::hira_a_sm
	.byte	chr_oshirase_b::hira_i_sm
	.byte	chr_oshirase_b::hira_u_sm
	.byte	chr_oshirase_b::hira_e_sm
	.byte	chr_oshirase_b::hira_o_sm

	.byte	chr_oshirase_b::hira_ha
	.byte	chr_oshirase_b::hira_hi
	.byte	chr_oshirase_b::hira_fu
	.byte	chr_oshirase_b::hira_he
	.byte	chr_oshirase_b::hira_ho
	.byte	chr_oshirase_b::hira_ya_sm
	.byte	chr_oshirase_b::hira_yu_sm
	.byte	chr_oshirase_b::hira_yo_sm
	.byte	chr_oshirase_b::hira_tsu_sm
	.byte	chr_oshirase_b::kana_dash
; ----------------------------------------------------------------------
; name_reg_name_write - write out the name file to disk
name_reg_name_write:
	jsr	name_reg_number_update

	lda	#kt_fds_music_base::null
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	: ; while (write(FILE_NO_NAME, header, name) != 0) {
		lda	#FILE_NO_NAME
		jsr	fdsbios_file_write
		.addr	disk_header_id
		.addr	disk_fileheader_name
		beq	:+
		jsr	lib_disk_error
		jmp	:-
	: ; }
	
	jsr	lib_disp_vblk_on
	jmp	disk_load_title
; ----------------
; disk_fileheader_name - name file header data
disk_fileheader_name:
	.byte	FILE_ID_NAME
	.byte	"NAME    "
	.addr	kt_name
	.word	(kt_name_end-kt_name)
	.byte	fds_file_type::prg

	.addr	kt_name
	.byte	fds_file_type::prg
; ----------------------------------------------------------------------
; name_reg_player_swap - switch player properties
name_reg_player_swap:
	lda	#0
	sta	name_reg_state
	sta	name_reg_cursor_a_column
	sta	name_reg_cursor_a_row
	sta	name_reg_cursor_b_column
	sta	name_reg_cursor_b_row

	jsr	name_reg_number_update

	ldx	#0
	: ; for () {
		lda	oam_buffer+(OBJ_SIZE*8)+OBJ_ATTR, x
		eor	#obj_attr::color_bits
		sta	oam_buffer+(OBJ_SIZE*8)+OBJ_ATTR, x
		jsr	oam_entry_inc
		cpx	#((OBJ_SIZE*14)-(OBJ_SIZE*8))
		bne	:-
	; }

	ldx	#0
	stx	name_reg_state

	; if ((player_id ^= 1) == 0) {
		ldy	#nmi_addr_kt_b::name_player_0_1
	lda	name_reg_player_id
	eor	#1
	sta	name_reg_player_id
	beq	:+ ; } else {
		ldy	#nmi_addr_kt_b::name_player_1_0
	: ; }
	sty	nmi_buffer_ptr_fds_b

	jsr	lib_core_loop
; ----------------
; name_reg_dlist_update - rewrite the display list for the current name
	.export	name_reg_dlist_update
name_reg_dlist_update:
	; if (player_id == 0) {
		ldx	#<((kt_name_a_str-kt_name)-PPU_ADDR_SIZE)
	lda	name_reg_player_id
	beq	:+ ; } else {
		ldx	#<((kt_name_b_str-kt_name)-PPU_ADDR_SIZE)
	: ; }

	lda	kt_name_str+0, x
	sta	LAE6D
	lda	kt_name_str+1, x
	sta	LAE6D+1
	lda	kt_name_str+2, x
	sta	LAE6D+2
	lda	kt_name_str+3, x
	sta	LAE6D+3
	lda	kt_name_str+4, x
	sta	LAE6D+4

	lda	kt_name_a_number, x
	cmp	#<-1
	bne	:+ ; if (name.number == -1) {
		sta	name_reg_digit_a
		sta	name_reg_digit_b

		lda	#chr_oshirase_b::kana_dash
		sta	LAE6D+8
		sta	LAE6D+9
	bne	:++
	: ; } else {
		pha
		lsr	a
		lsr	a
		lsr	a
		lsr	a
		sta	name_reg_digit_a
		clc
		adc	#chr_oshirase_b::digits
		sta	LAE6D+8
		pla

		and	#NIBBLE_MASK_LO
		sta	name_reg_digit_b
		clc
		adc	#chr_oshirase_b::digits
		sta	LAE6D+9
	: ; }
	
	ldy	kt_name_a_gender, x
	iny
	lda	name_reg_gender_a, y
	sta	LAE6D+13
	lda	name_reg_gender_b, y
	sta	LAE6D+14
	lda	name_reg_gender_c, y
	sta	LAE6D+15
	lda	#nmi_addr_kt_b::name_screen_null
	sta	nmi_buffer_ptr_fds_b
	rts
; ----------------------------------------------------------------------
; name_reg_number_update - update number part of name
name_reg_number_update:
	lda	name_reg_digit_a
	cmp	#<-1
	bne	:+ ; if (digit_a == -1) {
		lda	name_reg_digit_b
		jmp	:++
	: ldy	name_reg_digit_b
	cpy	#<-1
	beq	:+ ; } else if (digit_b != -1) {
		lda	name_reg_digit_a
		jsr	lib_asl_4_fds
		ora	name_reg_digit_b
	: ; }
	
	ldy	name_reg_player_id
	bne	:+ ; if (player_id == 0) {
		sta	kt_name_a_number
		beq	:++
	: ; } else {
		sta	kt_name_b_number
	: ; }

	rts
; ----------------------------------------------------------------------
name_reg_gender_a:
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_o

name_reg_gender_b:
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_n

name_reg_gender_c:
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::hira_ko
	.byte	chr_oshirase_b::hira_na
; ----------------------------------------------------------------------
name_reg_cursor_b_row_max:
	.byte	4
name_reg_cursor_b_row_second:
	.byte	1
name_reg_cursor_b_row_last:
	.byte	0
name_reg_cursor_b_row_max_end:

name_reg_cursor_a_row_max:
	.byte	14
	.byte	14
name_reg_cursor_a_row_max_long_end:
	.byte	NAME_REG_TBL_A_ROW_SHORT_LEN
	.byte	NAME_REG_TBL_A_ROW_SHORT_LEN
name_reg_cursor_a_row_player_end:
	.byte	NAME_REG_TBL_A_ROW_SHORT_LEN
	.byte	NAME_REG_TBL_A_ROW_SHORT_LEN
name_reg_cursor_a_row_max_end:
; ----------------
; name_reg_dpad_proc - handle dpad for name registry
name_reg_dpad_proc:
	ldx	name_reg_player_id
	lda	lib_joypad_wrap_press, x
	and	#joypad_button::up|joypad_button::down|joypad_button::left|joypad_button::right
	beq	name_reg_dpad_proc_clamp_column ; if (joypad_wrap.d_pad) {
		lda	#kt_fds_sfx_pulse_1::joypad_choice
		sta	kt_apu_sfx_pulse_1_req_b

		lda	joypad_held_b, x
		and	#joypad_button::face_b
		bne	:++++++ ; if (!joypad.b) {
			lda	lib_joypad_wrap_press, x
			ldy	name_reg_cursor_a_column
			ldx	name_reg_cursor_a_row

			lsr	a
			bcc	:+ ; if (joypad.right) {
				iny
			: ; }

			lsr	a
			bcc	:+ ; if (joypad.left) {
				dey
			: ; }

			lsr	a
			bcc	:++ ; if (joypad.down) {
				inx
				cpx	#(name_reg_cursor_a_row_max_long_end-name_reg_cursor_a_row_max)
				bne	:+
				cpy	#NAME_REG_TBL_A_ROW_SHORT_LEN
				bcc	:+ ; if (++row > long_max && column >= max) {
					ldy	#NAME_REG_TBL_A_ROW_SHORT_LEN
				: ; }
				cpx	#(name_reg_cursor_a_row_max_end-name_reg_cursor_a_row_max)
				bne	:+ ; if (row > max) {
					ldx	#0
				; }
			: ; }

			lsr	a
			bcc	:+ ; if (joypad.up) {
				dex
				bpl	:+ ; if (--row < 0) {
					ldx	#(name_reg_cursor_a_row_max_end-name_reg_cursor_a_row_max)-1
				; }
			bne	:+
			: ; }

			sty	name_reg_cursor_a_column
			stx	name_reg_cursor_a_row
		jmp	:++++++
		: ; } else {
			lda	lib_joypad_wrap_press, x
			ldy	name_reg_cursor_b_column
			ldx	name_reg_cursor_b_row

			lsr	a
			bcc	:+ ; if (joypad.right) {
				iny
			: ; }

			lsr	a
			bcc	:+ ; if (joypad.left) {
				dey
			: ; }

			lsr	a
			bcc	:+ ; if (joypad.down) {
				inx
				cpx	#(name_reg_cursor_b_row_max_end-name_reg_cursor_b_row_max)
				bne	:+ ; if (++row > max) {
					ldx	#0
				; }
			: ; }

			lsr	a
			bcc	:+ ; if (joypad.up) {
				dex
				bpl	:+ ; if (--row < 0) {
					ldx	#(name_reg_cursor_b_row_max_end-name_reg_cursor_b_row_max)-1
				; }
			: ; }

			sty	name_reg_cursor_b_column
			stx	name_reg_cursor_b_row
		; }
	: ; }

name_reg_dpad_proc_clamp_column:
	ldy	name_reg_cursor_b_row
	lda	name_reg_cursor_b_column
	bpl	:+ ; if (column_b < 0 || column_b > max) {
		; if (column_b < 0) {
			lda	name_reg_cursor_b_row_max, y
			jmp	:++
		: sec
		sbc	#1
		cmp	name_reg_cursor_b_row_max, y
		bcc	:++ ; } else {
			lda	#0
		: ; }
		sta	name_reg_cursor_b_column
	: ; }
	
	ldy	name_reg_cursor_a_row
	lda	name_reg_cursor_a_column
	bpl	:+ ; if (column_a < 0 || column_a > max) {
		; if (column_a < 0) {
			lda	name_reg_cursor_a_row_max, y
			jmp	:++
		: sec
		sbc	#1
		cmp	name_reg_cursor_a_row_max, y
		bcc	:++ ; } else {
			lda	#0
		: ; }
		sta	name_reg_cursor_a_column
	: ; }

	jsr	name_reg_cursor_a_render
	jmp	name_reg_cursor_b_render
; ----------------------------------
name_reg_cursor_a_render:
	ldx	name_reg_cursor_a_row
	ldy	name_reg_cursor_a_pos_y, x
	sty	oam_buffer+(OBJ_SIZE*2)+OBJ_POS_V
	sty	oam_buffer+(OBJ_SIZE*3)+OBJ_POS_V
	dey
	sty	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_V
	sty	oam_buffer+(OBJ_SIZE*1)+OBJ_POS_V

	ldx	name_reg_cursor_a_column
	ldy	name_reg_cursor_a_pos_x, x
	sty	oam_buffer+(OBJ_SIZE*1)+OBJ_POS_H
	sty	oam_buffer+(OBJ_SIZE*3)+OBJ_POS_H
	dey
	sty	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_H
	sty	oam_buffer+(OBJ_SIZE*2)+OBJ_POS_H
	cpx	#NAME_REG_TBL_A_ROW_SHORT_LEN
	bne	:++
	ldy	name_reg_cursor_a_row
	cpy	#(name_reg_cursor_a_row_max_long_end-name_reg_cursor_a_row_max)
	bcc	:++ ; if (row == short) {
		ldx	name_reg_cursor_a_column
		lda	name_reg_cursor_a_pos_x, x
		clc
		adc	#7
		sta	oam_buffer+(OBJ_SIZE*0)+OBJ_POS_H
		sta	oam_buffer+(OBJ_SIZE*2)+OBJ_POS_H

		lda	name_reg_cursor_a_pos_x, x
		clc
		adc	#3*PPU_CHR_WIDTH_PX
		cpy	#(name_reg_cursor_a_row_player_end-name_reg_cursor_a_row_max)
		bne	:+
		ldy	name_reg_player_id
		bne	:+ ; if (player_id == 0) {
			adc	#PPU_CHR_WIDTH_PX
		: ; }
		sta	oam_buffer+(OBJ_SIZE*1)+OBJ_POS_H
		sta	oam_buffer+(OBJ_SIZE*3)+OBJ_POS_H
	: ; }

	ldy	#chr_title_obj::box_corner_nw
	sty	oam_buffer+(OBJ_SIZE*0)+OBJ_CHR_NO
	sty	oam_buffer+(OBJ_SIZE*1)+OBJ_CHR_NO
	sty	oam_buffer+(OBJ_SIZE*2)+OBJ_CHR_NO
	sty	oam_buffer+(OBJ_SIZE*3)+OBJ_CHR_NO

	ldy	#obj_attr::no_flip|obj_attr::color0
	sty	oam_buffer+(OBJ_SIZE*0)+OBJ_ATTR
	ldy	#obj_attr::h_flip|obj_attr::color0
	sty	oam_buffer+(OBJ_SIZE*1)+OBJ_ATTR
	ldy	#obj_attr::v_flip|obj_attr::color0
	sty	oam_buffer+(OBJ_SIZE*2)+OBJ_ATTR
	ldy	#obj_attr::v_flip|obj_attr::h_flip|obj_attr::color0
	sty	oam_buffer+(OBJ_SIZE*3)+OBJ_ATTR
	rts
; ----------------
name_reg_cursor_b_render:
	ldx	name_reg_cursor_b_row
	ldy	name_reg_cursor_b_pos_y, x
	sty	oam_buffer+(OBJ_SIZE*6)+OBJ_POS_V
	sty	oam_buffer+(OBJ_SIZE*7)+OBJ_POS_V
	dey
	sty	oam_buffer+(OBJ_SIZE*4)+OBJ_POS_V
	sty	oam_buffer+(OBJ_SIZE*5)+OBJ_POS_V

	ldy	name_reg_cursor_b_column
	lda	name_reg_cursor_b_pos_x, y
	tay
	cpx	#2
	bne	:+ ; if (row == 2) {
		clc
		adc	#PPU_CHR_WIDTH_PX*2
	: ; }
	sta	oam_buffer+(OBJ_SIZE*5)+OBJ_POS_H
	sta	oam_buffer+(OBJ_SIZE*7)+OBJ_POS_H

	dey
	sty	oam_buffer+(OBJ_SIZE*4)+OBJ_POS_H
	sty	oam_buffer+(OBJ_SIZE*6)+OBJ_POS_H

	ldy	#chr_title_obj::box_corner_nw
	sty	oam_buffer+(OBJ_SIZE*4)+OBJ_CHR_NO
	sty	oam_buffer+(OBJ_SIZE*5)+OBJ_CHR_NO
	sty	oam_buffer+(OBJ_SIZE*6)+OBJ_CHR_NO
	sty	oam_buffer+(OBJ_SIZE*7)+OBJ_CHR_NO

	ldy	#obj_attr::no_flip|obj_attr::color3
	sty	oam_buffer+(OBJ_SIZE*4)+OBJ_ATTR
	ldy	#obj_attr::h_flip|obj_attr::color3
	sty	oam_buffer+(OBJ_SIZE*5)+OBJ_ATTR
	ldy	#obj_attr::v_flip|obj_attr::color3
	sty	oam_buffer+(OBJ_SIZE*6)+OBJ_ATTR
	ldy	#obj_attr::v_flip|obj_attr::h_flip|obj_attr::color3
	sty	oam_buffer+(OBJ_SIZE*7)+OBJ_ATTR
	rts
