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
; load_screen_b_proc - kitajima loading screen
        .export load_screen_b_proc
load_screen_b_proc:
	lda	kt_load_screen_mode
	beq	:+ ; if (mode > init) {
		jsr	load_screen_player_proc
		jsr	load_screen_kitajima_proc
	: ; }
	
	lda	kt_load_screen_mode
	jsr	fdsbios_tbljmp
	.addr	load_screen_b_init
	.addr	load_screen_b_rts
	.addr	load_screen_b_cycle_a
	.addr	load_screen_b_cycle_b
	.addr	load_screen_finish
; ----------------------------------------------------------------------
; load_screen_b_init - prepare kitajima loading screen
load_screen_b_init:
	ldy	#<((load_screen_b_blossom_used_end-load_screen_b_blossom_used)-1)
	lda	#0
	: ; for (entry of blossom_used) {
		sta	load_screen_b_blossom_used, y
		dey
		bpl	:-
	; }

	ldy	#2*((LOADING_OBJ_SIZE)-1)
	: ; for (entry of load_obj_proc_b_players) {
		lda	load_obj_proc_b_players, y
		sta	load_obj_player_a, y
		dey
		bpl	:-
	; }

	ldy	#<(LOADING_OBJ_SIZE)-1
	: ; for (entry of load_obj_kitajima_b) {
		lda	load_obj_kitajima_b, y
		sta	load_obj_kitajima_a, y
		dey
		bpl	:-
	; }

	ldy	#0
	sty	kt_load_screen_step

	ldy	#kt_fds_music_base::load_screen_b
	sty	kt_apu_music_base_req_b

	inc	kt_load_screen_mode

load_screen_b_rts:
	rts
; ----------------------------------------------------------------------
; load_screen_b_cycle_a - kitajima animation first half
load_screen_b_cycle_a:
	jsr	load_screen_b_dust_render
	lda	kt_load_screen_step
	cmp	#5
	bne	load_screen_b_blossom_render
	jmp	load_screen_b_dust_init
; ----------------------------------------------------------------------
; load_screen_b_cycle_b - kitajima animation second half
load_screen_b_cycle_b:
	jsr	load_screen_b_dust_render
	lda	kt_load_screen_step
	clc
	adc	#5
	cmp	#11
	beq	load_screen_b_dust_init
; ----------------
; load_screen_b_blossom_render - handle blossom updates
load_screen_b_blossom_render:
	lda	kt_frame_count
	and	#MOD_4
	bne	:+++ ; if ((kt_frame_count % 4) == 0) {
		: ; while (bg_state[rand()]) {
			lda	#0
			jsr	lib_rand_b
			and	#MOD_16
			cmp	#(load_screen_b_blossom_used_end-load_screen_b_blossom_used)
			bcs	:-
			tay
			lda	load_screen_b_blossom_used, y
			bne	:-
		; }
		lda	#1
		sta	load_screen_b_blossom_used, y

		tya
		asl	a
		tay
		lda	load_screen_b_blossom_addr+1, y
		sta	dlist_load_b_blossom_a+1
		lda	load_screen_b_blossom_addr, y
		sta	dlist_load_b_blossom_a
		lda	load_screen_b_blossom_addr+1, y
		clc
		adc	#<(PPU_VRAM_COLUMN_COUNT*1)
		sta	dlist_load_b_blossom_b+1
		lda	load_screen_b_blossom_addr, y
		adc	#>(PPU_VRAM_COLUMN_COUNT*1)
		sta	dlist_load_b_blossom_b
		lda	load_screen_b_blossom_addr+1, y
		adc	#<(PPU_VRAM_COLUMN_COUNT*2)
		sta	dlist_load_a_blossom_c+1
		lda	load_screen_b_blossom_addr, y
		adc	#>(PPU_VRAM_COLUMN_COUNT*2)
		sta	dlist_load_a_blossom_c
		lda	#nmi_addr_kt_b::blossom_a
		sta	nmi_buffer_ptr_fds_b
		inc	kt_load_screen_step
		rts
	; }
; ----------------
; load_screen_b_dust_init - push dust offscreen
load_screen_b_dust_init:
	ldx	#0
	: ; for (entry of OAM_PTR_LOAD_B_DUST) {
		lda	#OAM_INIT_SCANLINE
		sta	oam_buffer+OAM_PTR_LOAD_B_DUST+OBJ_POS_V, x
		jsr	oam_entry_inc
		cpx	#OAM_PTR_LOAD_B_DUST_SIZE
		bne	:-
	: ; }

	rts
; ----------------
; load_screen_b_blossom_addr - VRAM position of blossom
load_screen_b_blossom_addr:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_6
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_1
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_6
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_29
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_25
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_12
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_1
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_2+PPU_BG_COL_25
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_29
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_29
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_19
load_screen_b_blossom_addr_end:
	.assert	(((load_screen_b_blossom_addr_end-load_screen_b_blossom_addr)/PPU_ADDR_SIZE)=(load_screen_b_blossom_used_end-load_screen_b_blossom_used))\
	,error\
	,"load_screen_b_blossom_addr mis-sized"

; load_screen_b_blossom_state - whether a given position has already been used
load_screen_b_blossom_used:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
load_screen_b_blossom_used_end:
; ----------------------------------------------------------------------
; load_screen_b_dust_render - place dust objects on screen
load_screen_b_dust_render:
	ldx	#0
	ldy	#0
	: ; for (entry of load_screen_b_dust_pos) {
		lda	kt_load_screen_step
		lsr	a
		bcc	:+ ; if ((step % 2)) {
			lda	load_screen_b_dust_pos_x_odd, y
			sta	oam_buffer+OAM_PTR_LOAD_B_DUST+OBJ_POS_H, x
			lda	load_screen_b_dust_pos_y_odd, y
		bne	:++
		: ; } else {
			lda	load_screen_b_dust_pos_x_even, y
			sta	oam_buffer+OAM_PTR_LOAD_B_DUST+OBJ_POS_H, x
			lda	load_screen_b_dust_pos_y_even, y
		: ; }
		sta	oam_buffer+OAM_PTR_LOAD_B_DUST+OBJ_POS_V, x

		lda	#chr_title_obj::dust
		sta	oam_buffer+OAM_PTR_LOAD_B_DUST+OBJ_CHR_NO, x
		lda	#obj_attr::color1
		sta	oam_buffer+OAM_PTR_LOAD_B_DUST+OBJ_ATTR, x
		iny
		jsr	oam_entry_inc
		cpy	#<(load_screen_b_dust_pos_y_odd_end-load_screen_b_dust_pos_y_odd)
		bne	:---
	; }

	rts
; ----------------
	.export	load_screen_b_dust_pos_y_odd, load_screen_b_dust_pos_y_odd_end
load_screen_b_dust_pos_y_odd:
	.byte	32
	.byte	34
	.byte	42
	.byte	36
	.byte	46
	.byte	32
	.byte	48
	.byte	48
	.byte	76
	.byte	58
	.byte	40
	.byte	56
	.byte	72
	.byte	77
	.byte	46
	.byte	80
	.byte	52
	.byte	54
	.byte	58
	.byte	69
	.byte	78
	.byte	48
	.byte	58
	.byte	64
load_screen_b_dust_pos_y_odd_end:

load_screen_b_dust_pos_x_odd:
	.byte	86
	.byte	69
	.byte	83
	.byte	114
	.byte	56
	.byte	58
	.byte	62
	.byte	83
	.byte	65
	.byte	70
	.byte	87
	.byte	72
	.byte	117
	.byte	126
	.byte	86
	.byte	92
	.byte	48
	.byte	110
	.byte	80
	.byte	112
	.byte	56
	.byte	62
	.byte	93
	.byte	96
load_screen_b_dust_pos_x_odd_end:
	.assert	((load_screen_b_dust_pos_x_odd_end-load_screen_b_dust_pos_x_odd)=(load_screen_b_dust_pos_y_odd_end-load_screen_b_dust_pos_y_odd))\
	,error\
	,"load_screen_b_dust_pos_x_odd mis-sized"

load_screen_b_dust_pos_y_even:
	.byte	32
	.byte	34
	.byte	42
	.byte	36
	.byte	46
	.byte	32
	.byte	48
	.byte	48
	.byte	52
	.byte	54
	.byte	58
	.byte	69
	.byte	78
	.byte	48
	.byte	58
	.byte	64
	.byte	76
	.byte	58
	.byte	40
	.byte	56
	.byte	72
	.byte	77
	.byte	46
	.byte	80
load_screen_b_dust_pos_y_even_end:
	.assert	((load_screen_b_dust_pos_y_even_end-load_screen_b_dust_pos_y_even)=(load_screen_b_dust_pos_y_odd_end-load_screen_b_dust_pos_y_odd))\
	,error\
	,"load_screen_b_dust_pos_y_even mis-sized"

load_screen_b_dust_pos_x_even:
	.byte	48
	.byte	110
	.byte	80
	.byte	112
	.byte	56
	.byte	62
	.byte	93
	.byte	96
	.byte	86
	.byte	69
	.byte	83
	.byte	114
	.byte	56
	.byte	58
	.byte	62
	.byte	83
	.byte	65
	.byte	70
	.byte	87
	.byte	72
	.byte	117
	.byte	126
	.byte	86
	.byte	92
load_screen_b_dust_pos_x_even_end:
	.assert	((load_screen_b_dust_pos_x_even_end-load_screen_b_dust_pos_x_even)=(load_screen_b_dust_pos_y_odd_end-load_screen_b_dust_pos_y_odd))\
	,error\
	,"load_screen_b_dust_pos_x_even mis-sized"
