
.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"fileids.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"
.include	"sound.i"
.include	"loading.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; load_screen_player_proc - process player script
        .export load_screen_player_proc
load_screen_player_proc:
	ldx	#(LOADING_OBJ_SIZE*0)
	: ; for () {
		stx	kt_load_screen_obj_idx

		jsr	load_screen_obj_script_proc
		jsr	load_screen_obj_ani

		ldx	kt_load_screen_obj_idx
		bne	:+ ; if () {
			ldx	#(LOADING_OBJ_SIZE*1)
			bne	:-
		; }
	: ; }

	lda	#<load_obj_player_a
	sta	fds_obj_load_buffer
	lda	#>load_obj_player_a
	sta	fds_obj_load_buffer+1
	jsr	fdsbios_obj_load

	lda	#<load_obj_player_b
	sta	fds_obj_load_buffer
	lda	#>load_obj_player_b
	sta	fds_obj_load_buffer+1
	jmp	fdsbios_obj_load
; ----------------------------------------------------------------------
; load_screen_kitajima_proc - process kitajima script
        .export load_screen_kitajima_proc
load_screen_kitajima_proc:
	ldx	#(LOADING_OBJ_SIZE*2)

	jsr	load_screen_obj_script_proc
	jsr	load_screen_obj_ani

	lda	#<load_obj_kitajima_a
	sta	fds_obj_load_buffer
	lda	#>load_obj_kitajima_a
	sta	fds_obj_load_buffer+1
	jmp	fdsbios_obj_load
; ----------------------------------------------------------------------
; load_screen_obj_script_proc - process object script
load_screen_obj_script_proc:
	lda	load_screen_objs+fds_obj_ext::script, x
	sta	load_screen_obj_script_ptr
	lda	load_screen_objs+fds_obj_ext::script+1, x
	sta	load_screen_obj_script_ptr+1
	ldy	#0
	lda	load_screen_objs+fds_obj_ext::timer_move, x
	beq	:+ ; if (obj.timer_move > 0) {
		dec	load_screen_objs+fds_obj_ext::timer_move, x
		lda	load_screen_objs+fds_obj_ext::veloc, x
		jmp	load_screen_obj_script_proc_next
	: ; } else {
		; while (*script != JMP && obj.veloc == 0) {
			lda	(load_screen_obj_script_ptr), y
			iny
			cmp	#LOAD_OBJ_SCRIPT_MOVE
			bne	:+ ; if (*script == MOVE) {
				lda	(load_screen_obj_script_ptr), y
				sta	load_screen_objs+fds_obj_ext::timer_move, x
				iny
				lda	(load_screen_obj_script_ptr), y
				sta	load_screen_objs+fds_obj_ext::veloc, x
				iny
				bne	load_screen_obj_script_proc_next
			: cmp	#LOAD_OBJ_SCRIPT_CMD
			bne	:++++++++ ; } else if (*script == CMD) {
				lda	(load_screen_obj_script_ptr), y
				bpl	:++++++
				cmp	#LOAD_OBJ_SCRIPT_CMD_STATE_FLIP
				bne	:+ ; if (*cmd == STATE_FLIP) {
					lda	load_screen_objs+fds_obj_load_ptr_state, x
					eor	#$80
					sta	load_screen_objs+fds_obj_load_ptr_state, x
					iny
					bne	:--
				: cmp	#LOAD_OBJ_SCRIPT_CMD_PRIO_FLIP
				bne	:+ ; } else if (*cmd == PRIO_FLIP) {
					lda	load_screen_objs+fds_obj_load_ptr_prio_color, x
					eor	#obj_attr::priority_bit
					sta	load_screen_objs+fds_obj_load_ptr_prio_color, x
					iny
					bne	:---
				: cmp	#LOAD_OBJ_SCRIPT_CMD_OAM_ASSIGN
				bne	:+ ; } else if (*cmd == OAM_ASSIGN) {
					iny
					lda	(load_screen_obj_script_ptr), y
					sta	load_screen_objs+fds_obj_load_ptr_oam_entry, x
					iny
					bne	:----
				: cmp	#LOAD_OBJ_SCRIPT_CMD_SFX_PULSE_1
				bne	:+ ; } else if (*cmd == MUSIC_D0) {
					iny
					lda	(load_screen_obj_script_ptr), y
					sta	kt_apu_sfx_pulse_1_req_b
					iny
					bne	:-----
				: cmp	#LOAD_OBJ_SCRIPT_CMD_SFX_WAVE
				bne	:+ ; } else if (*cmd == SFX_WAVE) {
					iny
					lda	(load_screen_obj_script_ptr), y
					sta	kt_apu_sfx_wave_req_b
					iny
					bne	:------
				: ; } else {
					; if ((*cmd & LOAD_OBJ_SCRIPT_CMD_H_FLIP)) {
						pha
						lda	load_screen_objs+fds_obj_load_ptr_orientation, x
						eor	#FDS_OBJ_ATTR_H_FLIP
						sta	load_screen_objs+fds_obj_load_ptr_orientation, x
						pla

						and	#<~LOAD_OBJ_SCRIPT_CMD_H_FLIP
					: ; }
					sta	load_screen_objs+fds_obj_ext::base_frame, x

					iny
					: bne	:---------
			: cmp	#LOAD_OBJ_SCRIPT_POS
			bne	:+ ; } else if (*script == POS) {
				lda	(load_screen_obj_script_ptr), y
				sta	load_screen_objs+fds_obj_load_ptr_pos_x, x
				iny
				lda	(load_screen_obj_script_ptr), y
				sta	load_screen_objs+fds_obj_load_ptr_pos_y, x
				iny
				bne	:--
			: ; } else {
				cmp	#LOAD_OBJ_SCRIPT_JMP
				beq	:++++
			; }
		; }
	; }

	; if (!load_screen_obj_script_ptr != JMP) {
	load_screen_obj_script_proc_next:
		pha
		tya
		clc
		adc	load_screen_objs+fds_obj_ext::script, x
		sta	load_screen_objs+fds_obj_ext::script, x
		bcc	:+ ; if (carry) {
			inc	load_screen_objs+fds_obj_ext::script+1, x
		: ; }
		pla

		pha
		lsr	a
		lsr	a
		lsr	a
		lsr	a

		pha
		and	#NIBBLE_SIGN_BIT
		beq	:+ ; if (negative) {
			pla
			ora	#NIBBLE_MASK_HI
			pha
		: ; }
		pla

		clc
		adc	load_screen_objs+fds_obj_load_ptr_pos_x, x
		sta	load_screen_objs+fds_obj_load_ptr_pos_x, x
		pla

		and	#NIBBLE_MASK_LO

		pha
		and	#NIBBLE_SIGN_BIT
		beq	:+ ; if (negative) {
			pla
			ora	#NIBBLE_MASK_HI
			pha
		: ; }
		pla

		clc
		adc	load_screen_objs+fds_obj_load_ptr_pos_y, x
		sta	load_screen_objs+fds_obj_load_ptr_pos_y, x
		rts
	: ; } else {
		lda	(load_screen_obj_script_ptr), y
		sta	load_screen_objs+fds_obj_ext::script, x
		iny
		lda	(load_screen_obj_script_ptr), y
		sta	load_screen_objs+fds_obj_ext::script+1, x

		inc	kt_load_screen_mode

		lda	#0
		sta	kt_load_screen_step

		rts
	; }
; ----------------------------------------------------------------------
fds_obj_load_ani_frame_time	= fds_obj_load_ptr_sub_y
fds_obj_load_ani_frame_off	= fds_obj_load_ptr_sub_x

; load_screen_obj_ani - update animation
load_screen_obj_ani:
	ldy	#6
	lda	load_screen_objs+fds_obj_ext::base_frame, x
	beq	:+
	ldy	#4
	cmp	#7
	beq	:+ ; if (obj.base_frame > 0 && obj.base_frame < 7) {
		sta	load_screen_objs+fds_obj_load_ani_frame, x
		jmp	:+++
	: dec	load_screen_objs+fds_obj_load_ani_frame_time, x
	bne	:++ ; } else if (--obj.frame_time == 0) {
		tya
		sta	load_screen_objs+fds_obj_load_ani_frame_time, x

		ldy	load_screen_objs+fds_obj_load_ani_frame_off, x
		lda	load_screen_obj_ani_frame_offs, y
		sta	load_screen_objs+fds_obj_load_ani_frame, x

		; if () {
			iny
		cpy	#<(load_screen_obj_ani_frame_offs_end-load_screen_obj_ani_frame_offs)
		bne	:+ ; } else {
			ldy	#0
		: ; }
		tya
		sta	load_screen_objs+fds_obj_load_ani_frame_off, x
	: ; }

	rts
; ----------------
; load_screen_obj_ani_frame_offs - frame ID for subpixel positions
load_screen_obj_ani_frame_offs:
	.byte	0
	.byte	1
	.byte	2
	.byte	1
load_screen_obj_ani_frame_offs_end:
