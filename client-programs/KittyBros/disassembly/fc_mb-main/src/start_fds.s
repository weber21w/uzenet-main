.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"chr_ext.i"

.linecont	+

; ----------------------------------------------------------------------
.segment	"VECTORS"
; vectors - 6502 entry vectors
vectors:
	.addr	$4CFF
	.addr	nmi
	.addr	nmi_fds
	.addr	start_fds
	.addr	irq
; ----------------------------------------------------------------------
.segment	"PR_SIDEA_CODE"
; ----------------------------------------------------------------------
; start_fds - FDS disk boot
	.export	start_fds
start_fds:
	cld

	ldx	#2-1
	: ; while (!PPU_SR.int) {
		lda	PPU_SR
		bpl	:-
		dex
		bpl	:-
	; }

	txs

	ldy	#>start_ram_clear_end
	sty	start_ram_buffer+1
	ldy	#<start_ram_clear_end
	sty	start_ram_buffer
	tya
	: ; for (entry of RAM) {
		sta	(start_ram_buffer), y
		dey
		bne	:-
		dec	start_ram_buffer+1
		bpl	:-
	; }

	ldy	#<((kt_apu_ram_end-kt_apu_ram)-1)
	: ; for (entry of kt_apu_ram) {
		sta	kt_apu_ram, y

		dey
		bpl	:-
	; }

	tay
	lda	#>PPU_VRAM_BG1
	ldx	#chr_title_bg::blank_00
	jsr	fdsbios_ppu_fill
	lda	#>PPU_VRAM_BG4
	ldx	#chr_title_bg::blank_00
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	oam_init_fds

	ldy	#MIRROR_MODE_H-1
	sty	PPU_SCC_H_V
	sty	PPU_SCC_H_V

	iny
	jsr	lib_fds_mirror_select
	ldy	#fds_nmimode::game_vec_2
	sty	FDS_STACK_NMIMODE
	ldy	#fds_irqmode::ack_dly
	sty	FDS_STACK_IRQMODE
	ldy	#FDS_RESET_READY
	sty	FDS_STACK_RESET_F
	ldy	#FDS_RESET_SOFT
	sty	FDS_STACK_RESET_T
; ----------------
	lda	kt_mario_running
	bne	:++ ; if (!mario_running) {
		lda	lib_title_load_req
		beq	:+ ; if (title_load_req) {
			jsr	lib_disp_vblk_on
			jsr	disk_load_title
			jmp	:++++
		: lda	kt_load_screen_req
		beq	:+++ ; } else if (load_screen_req) {
			ldx	#>PPU_VRAM_CHR_SIZE
			lda	#>PPU_VRAM_CHR0
			ldy	kt_load_screen_chr_bank
			jsr	lib_chr_swap
			jmp	:+++
		; }
	: ; else {
		lda	#0
		sta	kt_slot_mode_saveonly_req

		lda	kt_mario_loaded
		bne	:+ ; if (!mario_loaded) {
			jsr	lib_disp_vblk_on
			jmp	disk_load_mario
		: ; } else {
			jmp	mario_start
		; }
	: ; }

	; if (!mario_running) {
		lda	#ppu_ctlr0::int\
			|ppu_ctlr0::sprite_8\
			|ppu_ctlr0::bg_seg1\
			|ppu_ctlr0::obj_seg0\
			|ppu_ctlr0::inc_1\
			|ppu_ctlr0::bg1
		sta	PPU_CTLR0
		sta	ppu_ctlr0_b
		lda	#ppu_ctlr1::color\
			|ppu_ctlr1::bglblk_off\
			|ppu_ctlr1::objlblk_off\
			|ppu_ctlr1::bgblk_on\
			|ppu_ctlr1::objblk_on
		sta	ppu_ctlr1_b

		ldy	#0
		sty	nmi_buffer_ptr_fds_b
		sty	lib_text_req
		sty	lib_text_superscript_3_stage
		sty	kt_load_screen_id
		sty	kt_irq_req
		sty	lib_text_superscript_3_stage
		sty	PPU_CTLR0
		sty	PPU_CTLR1
		sty	pos_x_game
		sty	kt_irq_scroll
		sty	pos_y_game
		sty	kt_mode
		sty	nmi_buffer_ptr_load_c
		sty	kt_load_screen_req
		sty	lib_title_load_req

		.export	start_loop
	start_loop:
		: ; for (;;) {
			lda	kt_reload_req
			beq	:++ ; if (kt_reload_req) {
				lda	#0
				sta	kt_reload_req

				ldy	#(zp_work_end-zp_work)-1
				: ; for (entry of zp_work) {
					lda	kt_work_buffer, y
					sta	zp_work, y

					dey
					bpl	:-
				; }

				lda	#ppu_ctlr0::int\
					|ppu_ctlr0::sprite_8\
					|ppu_ctlr0::bg_seg1\
					|ppu_ctlr0::obj_seg0\
					|ppu_ctlr0::inc_1\
					|ppu_ctlr0::bg1
				sta	ppu_ctlr0_b
				lda	ppu_ctlr1_b
				ora	#ppu_ctlr1::objblk_off
				sta	ppu_ctlr1_b
				rts
			: ; } else {
				jsr	kt_proc
				jsr	lib_core_loop
			jmp	:---
			; }
		; }
	; }
; ----------------
	.assert	(MIRROR_MODE_H=1)\
	,error\
	,"MIRROR_MODE_H 1 assumed"
; ----------------------------------------------------------------------
kt_proc:
	lda	kt_mode
	jsr	fdsbios_tbljmp
; ----------------
	.export	kt_proc_tbl
	.export	kt_proc_vec00
	.export	kt_proc_vec01
	.export	kt_proc_vec02
	.export	kt_proc_vec03
	.export	kt_proc_vec04
	.export	kt_proc_vec05
	.export	kt_proc_vec06
	.export	kt_proc_vec07
	.export	kt_proc_vec08
	.export	kt_proc_vec09
	.export	kt_proc_vec0A
	.export	kt_proc_vec0B
	.export	kt_proc_vec0C
	.export	kt_proc_vec0D
	.export	kt_proc_vec0E
	.export	kt_proc_vec0F
	.export	kt_proc_vec10
kt_proc_tbl:
kt_proc_vec00:	.addr	title_render_kt
kt_proc_vec01:	.addr	title_proc_kt
kt_proc_vec02:	.addr	title_menu_render_kt
kt_proc_vec03:	.addr	title_menu_proc_kt

kt_proc_vec04:	.addr	kt_load_screen_init
kt_proc_vec05:	.addr	kt_load_screen_proc

kt_proc_vec06:	.addr	name_reg_init_b
kt_proc_vec07:	.addr	name_reg_proc_b

kt_proc_vec08:	.addr	kt_flip_screen_init
kt_proc_vec09:	.addr	kt_flip_screen_proc

kt_proc_vec0A:	.addr	disk_load_slot
kt_proc_vec0B:	.addr	kt_slot_proc_b
kt_proc_vec0C:	.addr	disk_load_mario_b

kt_proc_vec0D:	.addr	kt_oiwai_proc

kt_proc_vec0E:	.addr	info_init_kt_b
kt_proc_vec0F:	.addr	info_proc_kt_b

kt_proc_vec10:	.addr	kt_load_screen_pause
kt_proc_end:
	.assert	(((kt_proc_end-kt_proc_tbl)/WORD_SIZE)=kt_modes::count)\
	,error\
	,"kt_proc_tbl mis-sized"
