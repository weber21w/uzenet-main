.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"
.include	"sound.i"
.include	"loading.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; load_screen_a_proc - SMB3 promo screen
        .export load_screen_a_proc
load_screen_a_proc:
	lda	kt_load_screen_mode
	beq	:+ ; if (mode > init) {
		jsr	load_screen_player_proc
	: ; }

	lda	kt_load_screen_mode
	jsr	fdsbios_tbljmp
	.addr	load_screen_a_init
	.addr	lib_core_loop_rts
	.addr	load_screen_a_star_move_v
	.addr	load_screen_a_star_move_se
	.addr	load_screen_a_star_hide
	.addr	load_screen_a_obj_move_track
	.addr	load_screen_a_wait
	.addr	lib_core_loop_rts
	.addr	load_screen_finish
; ----------------------------------------------------------------------
; load_screen_finish - finish loading screen
        .export load_screen_finish
load_screen_finish:
	inc	kt_scor_write_req

	lda	#0
	sta	kt_irq_req
	sta	pos_x_game
	sta	pos_y_game
	sta	kt_load_screen_req

	lda	kt_player_count
	beq	:+ ; if (player_count > 1) {
		lda	#kt_modes::flip_screen_init
		sta	kt_mode
		rts
	: ; } else {
		jsr	lib_disp_ppu_off

		jsr	oam_init_fds

		ldx	#>PPU_VRAM_CHR_SIZE
		lda	#>PPU_VRAM_CHR0
		ldy	kt_load_screen_chr_bank
		jsr	lib_chr_swap

		lda	#>PPU_VRAM_BG1
		ldx	#KT_TILE_BLANK_MISC
		ldy	#PPU_BG_COLOR_LINE_3_ALL
		jsr	fdsbios_ppu_fill

		jsr	fdsbios_ppu_displist_write
		.addr	dlist_flip_b_side

		jsr	load_screen_name_print

		lda	#game_palette_reqs_kt::palette_g
		sta	game_palette_req_kt

		jsr	lib_disp_ppu_on

		jmp	fds_load_mario_wait
	; }
; ----------------------------------------------------------------------
; load_screen_name_print - print player names
        .export	load_screen_name_print
load_screen_name_print:
	lda	PPU_SR

	ldx	#0
	ldy	#0
	beq	:++
	: ; for () {
		; if (second_name) {
			stx	kt_load_name_idx
			lda	kt_name_str+(kt_name_a_str_end-kt_name_str)+1, x
		jmp	:++
		: ; } else {
			stx	kt_load_name_idx
			lda	kt_name_str, x
		: ; }
		sta	kt_load_name_addr
		lda	#0
		asl	kt_load_name_addr
		rol	a
		asl	kt_load_name_addr
		rol	a
		asl	kt_load_name_addr
		rol	a
		asl	kt_load_name_addr
		rol	a
		sta	PPU_VRAM_AR
		lda	kt_load_name_addr
		sta	PPU_VRAM_AR
		lda	PPU_VRAM_IO

		ldx	#(PPU_CHR_SIZE/2)
		: ; for () {
			lda	PPU_VRAM_IO

			dex
			bne	:-
		; }

		ldx	#(PPU_CHR_SIZE/2)
		: ; for () {
			lda	PPU_VRAM_IO
			sta	kt_name_chr, y

			iny
			dex
			bne	:-
		; }

		ldx	kt_load_name_idx
		inx
		cpx	#<(kt_name_a_str_end-kt_name_str)
		bcc	:----
		cpx	#<(2*(kt_name_a_str_end-kt_name_str))
		bcc	:-----
	; }

	rts
; ----------------------------------------------------------------------
; load_screen_a_init - prepare SMB3 promo screen
load_screen_a_init:
	ldx	#OAM_PTR_LOAD_A_STAR_SIZE
	: ; for (entry of oam_kt_load_a_star_data) {
		lda	oam_kt_load_a_star_data-1, x
		sta	oam_buffer+OAM_PTR_LOAD_A_STAR-1, x

		dex
		bne	:-
	; }

	lda	#<oam_kt_load_a_data
	sta	lib_oam_list_ptr
	lda	#>oam_kt_load_a_data
	sta	lib_oam_list_ptr+1
	ldy	#OAM_PTR_LOAD_A_OBJS
	jsr	lib_oam_list_write

	ldx	#OAM_PTR_LOAD_A_OBJS
	lda	#OAM_INIT_SCANLINE
	: ; for (entry of secondary_objects) {
		sta	oam_buffer, x

		jsr	oam_entry_inc
		bne	:-
	; }

	ldy	#2*((LOADING_OBJ_SIZE)-1)
	: ; for (entry of load_obj_proc_a_players) {
		lda	load_obj_proc_a_players, y
		sta	load_obj_player_a, y

		dey
		bpl	:-
	; }

	ldy	#0
	sty	kt_load_screen_step

	iny
	sty	kt_apu_music_base_req_b

	inc	kt_load_screen_mode
	rts
; ----------------------------------------------------------------------
; load_screen_a_star_move_v - move star up and down on SMB3 promo screen
load_screen_a_star_move_v:
	ldy	kt_load_screen_step
	cpy	#<(load_screen_a_star_veloc_y_end-load_screen_a_star_veloc_y)
	beq	:++ ; if (kt_load_screen_step++ < load_screen_a_star_veloc_y_size) {
		ldx	#OAM_PTR_LOAD_A_STAR_SIZE-(OBJ_SIZE*1)
		: ; for (entry of OAM_PTR_LOAD_A_STAR) {
			lda	oam_buffer+OAM_PTR_LOAD_A_STAR+OBJ_POS_V, x
			clc
			adc	load_screen_a_star_veloc_y, y
			sta	oam_buffer+OAM_PTR_LOAD_A_STAR+OBJ_POS_V, x
			jsr	oam_entry_dec
			bpl	:-
		; }

		inc	kt_load_screen_step
	: ; }

	rts
; ----------------
load_screen_a_star_veloc_y:
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	0
	.byte	1
	.byte	1
	.byte	2
	.byte	2
load_screen_a_star_veloc_y_end:
; ----------------------------------------------------------------------
; load_screen_a_star_move_se - move star south east on SMB3 promo screen
load_screen_a_star_move_se:
	ldy	kt_load_screen_step
	cpy	#<(load_screen_a_star_veloc_se_end-load_screen_a_star_veloc_se)
	beq	:++++ ; if (kt_load_screen_step++ < load_screen_a_star_veloc_se_size) {
		lda	load_screen_a_star_veloc_se, y
		pha
		and	#NIBBLE_MASK_LO
		sta	load_screen_a_star_move_se_veloc_x
		pla
		jsr	lib_lsr_4_fds
		sta	load_screen_a_star_move_se_veloc_y
		ldx	#OAM_PTR_LOAD_A_STAR_SIZE-(OBJ_SIZE*1)
		: ; for (entry of OAM_PTR_LOAD_A_STAR) {
			lda	oam_buffer+OAM_PTR_LOAD_A_STAR+OBJ_POS_V, x
			cmp	#OAM_INIT_SCANLINE
			beq	:++ ; if (entry.pos_v != OAM_INIT_SCANLINE) {
				; if ((entry.pos_v - entry.veloc_y) < edge) {
					sec
					sbc	load_screen_a_star_move_se_veloc_y
				cmp	#LOAD_A_EDGE_SCANLINE
				bcc	:+ ; } else {
					lda	#OAM_INIT_SCANLINE
				: ; }
				sta	oam_buffer+OAM_PTR_LOAD_A_STAR+OBJ_POS_V, x
				lda	oam_buffer+OAM_PTR_LOAD_A_STAR+OBJ_POS_H, x
				clc
				adc	load_screen_a_star_move_se_veloc_x
				sta	oam_buffer+OAM_PTR_LOAD_A_STAR+OBJ_POS_H, x
			: ; }

			jsr	oam_entry_dec
			bpl	:---
		; }

		inc	kt_load_screen_step
	: ; }

	rts
; ----------------
load_screen_a_star_veloc_se:
	.byte	(8<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(1<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(1<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(7<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(7<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(6<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(6<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(4<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(4<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(3<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(3<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(2<<BITS_IN_NIBBLE)|(2<<0)
	.byte	(2<<BITS_IN_NIBBLE)|(2<<0)
load_screen_a_star_veloc_se_end:
	.byte	(1<<BITS_IN_NIBBLE)|(2<<0)
; ----------------------------------------------------------------------
; load_screen_a_star_hide - move the star offscreen
load_screen_a_star_hide:
	ldx	#OAM_PTR_LOAD_A_STAR_SIZE
	: ; for (entry of oam_kt_load_a_star_data) {
		lda	oam_kt_load_a_star_data-1, x
		sta	oam_buffer+OAM_PTR_LOAD_A_STAR-1, x
		dex
		bne	:-
	; }

	ldx	#OAM_PTR_LOAD_A_STAR
	lda	#OAM_INIT_SCANLINE
	: ; for (entry of oam_kt_load_a_star_data) {
		sta	oam_buffer, x
		jsr	oam_entry_inc
		cpx	#OAM_PTR_LOAD_A_OBJS
		bne	:-
	; }

	inc	kt_load_screen_mode
	rts
; ----------------------------------------------------------------------
; load_screen_a_obj_move_track - move objects on tracked animation path
load_screen_a_obj_move_track:
	ldx	#>LOAD_A_IRQ_TIMER_BASE
	stx	kt_irq_timer+1
	lda	#<LOAD_A_IRQ_TIMER_BASE
	sta	kt_irq_timer
	ldy	kt_load_screen_step
	: lda	load_screen_veloc_y_common, y
	cmp	#LOAD_ANI_SCRIPT_END
	beq	:++++++ ; if (veloc_y_common[step] != END) {
		cmp	#LOAD_ANI_SCRIPT_TIMER_INC
		bne	:+ ; if (veloc_y_common[step] == TIMER_INC) {
			ldx	#>LOAD_A_IRQ_TIMER_SPEC
			stx	kt_irq_timer+1
			lda	#<LOAD_A_IRQ_TIMER_SPEC
			sta	kt_irq_timer
			iny
			bne	:-
		: cmp	#LOAD_ANI_SCRIPT_NOP
		bne	:+ ; } else if (veloc_y_common[step] == NOP) {
			iny
			bne	:--
		: ; } else {
			lda	pos_y_game
			sec
			sbc	load_screen_veloc_y_common, y
			sta	pos_y_game

			ldx	#0
			: ; for (entry of OAM_PTR_LOAD_A) {
				lda	oam_buffer+OAM_PTR_LOAD_A_START+OBJ_POS_V, x
				cmp	#OAM_INIT_SCANLINE
				bne	:+ ; if () {
					lda	oam_kt_load_a_star_data, x
					sec
					sbc	pos_y_game
					bcc	:++
					sta	oam_buffer+OAM_PTR_LOAD_A_START+OBJ_POS_V, x
					bcs	:++
				: ; } else {
					clc
					adc	load_screen_veloc_y_common, y
					sta	oam_buffer+OAM_PTR_LOAD_A_START+OBJ_POS_V, x
				: ; }

				jsr	oam_entry_inc
				cpx	#OAM_PTR_LOAD_A_END
				bne	:---
			; }

			iny
			sty	kt_load_screen_step
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
; load_screen_a_wait - holds on display list stages
load_screen_a_wait:
	lda	kt_load_screen_a_wait_count
	and	#MOD_8
	cmp	#2
	bcs	:++
	lda	kt_load_screen_a_nmi_ptr
	cmp	#nmi_addr_kt_b::load_a_flip_f_2
	bcc	:+
	cmp	#nmi_addr_kt_b::load_c_dash
	beq	:++ ; if ((kt_load_screen_a_wait_count % 8) < 2 && nmi_buffer_ptr < no_01 || nmi_buffer_ptr != no_12) {
		; if () {
			lda	kt_load_screen_a_nmi_ptr
			sta	nmi_buffer_ptr_fds_b
		: ; }
		inc	kt_load_screen_a_nmi_ptr
	: ; }

	inc	kt_load_screen_a_wait_count
	rts
