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
; load_screen_c_proc - ball load screen
        .export load_screen_c_proc
load_screen_c_proc:
	lda	kt_load_screen_mode
	beq	:+ ; if (mode > init) {
		jsr	load_screen_player_proc
	: ; }
	
	lda	kt_load_screen_mode
	jsr	fdsbios_tbljmp
	.addr	load_screen_c_init
	.addr	load_screen_c_ball_move_right
	.addr	load_screen_c_ball_repos_right
	.addr	load_screen_c_ball_move_left
	.addr	load_screen_c_dash_render
	.addr	load_screen_c_obj_move_track
	.addr	lib_core_loop_rts
	.addr	load_screen_c_ball_move_x
	.addr	load_screen_c_wipe_scroll
	.addr	load_screen_c_dlist_render
	.addr	load_screen_c_coin_render
	.addr	load_screen_finish
; ----------------
load_screen_c_ball_pos_x:	.byte	16
load_screen_c_step_delay:	.byte	1
load_screen_c_ball_ani_frame:	.byte	0
; ----------------------------------------------------------------------
; load_screen_c_init - prepare ball load screen
load_screen_c_init:
	ldy	#2*((LOADING_OBJ_SIZE)-1)
	: ; for (entry of load_obj_proc_c_players) {
		lda	load_obj_proc_c_players, y
		sta	load_obj_player_a, y
		dey
		bpl	:-
	; }

	ldy	#0
	sty     kt_load_screen_step

        ldy     #kt_fds_music_base::load_screen_c
        sty     kt_apu_music_base_req_b

        ldy     #16
        sty     load_screen_c_ball_pos_x

        inc     kt_load_screen_mode

        rts
; ----------------------------------------------------------------------
; load_screen_c_ball_move_right - move animated ball to right
load_screen_c_ball_move_right:
        lda     load_screen_c_ball_pos_x
        cmp     #56
	beq	:++ ; if (ball.pos_x++ < 56) {
		inc	load_screen_c_ball_pos_x
		dec	load_screen_c_step_delay
		bne	:++ ; if (--delay == 0) {
			; if () {
				ldy	load_screen_c_ball_ani_frame
				iny
			cpy	#<((load_screen_c_ball_chr_end-load_screen_c_ball_chr)/4)
			bne	:+ ; } else {
				ldy	#0
			: ; }
			sty	load_screen_c_ball_ani_frame

			ldy	#8
			sty	load_screen_c_step_delay
		; }
	: ; }

	ldx	#OAM_PTR_LOAD_C_BALL_SIZE*0
	jmp	load_screen_c_ball_render
; ----------------------------------------------------------------------
; load_screen_c_ball_repos_right - reposition ball on right
load_screen_c_ball_repos_right:
	lda	#232
	sta	load_screen_c_ball_pos_x

	inc	kt_load_screen_mode

	rts
; ----------------------------------------------------------------------
; load_screen_c_ball_move_left - move animated ball to left
load_screen_c_ball_move_left:
	lda	load_screen_c_ball_pos_x
	cmp	#184
	beq	:++ ; if (ball.pos_x-- > 184) {
		dec	load_screen_c_ball_pos_x

		dec	load_screen_c_step_delay
		bne	:++ ; if () {
			; if () {
				ldy	load_screen_c_ball_ani_frame
				iny
			cpy	#<((load_screen_c_ball_chr_end-load_screen_c_ball_chr)/4)
			bne	:+ ; } else {
				ldy	#0
			: ; }
			sty	load_screen_c_ball_ani_frame

			ldy	#8
			sty	load_screen_c_step_delay
		; }
	: ; }

	ldx	#OAM_PTR_LOAD_C_BALL_SIZE*1
	jmp	load_screen_c_ball_render
; ----------------------------------------------------------------------
; load_screen_c_dlist_no_12 - draw dash
load_screen_c_dash_render:
	lda	#nmi_addr_kt_b::load_c_dash
	sta	nmi_buffer_ptr_fds_b

	inc	kt_load_screen_mode

	rts
; ----------------------------------------------------------------------
; load_screen_c_obj_move_track - move objects on tracked animation path
load_screen_c_obj_move_track:
	ldx	#>LOAD_C_IRQ_TIMER_BASE
	stx	kt_irq_timer+1
	lda	#<LOAD_C_IRQ_TIMER_BASE
	sta	kt_irq_timer
	ldy	kt_load_screen_step
	: lda	load_screen_veloc_y_common, y
	cmp	#LOAD_ANI_SCRIPT_END
	beq	:+++ ; if (veloc_y_common[step] != END) {
		cmp	#LOAD_ANI_SCRIPT_TIMER_INC
		bne	:+ ; if (veloc_y_common[step] == TIMER_INC) {
			ldx	#>LOAD_C_IRQ_TIMER_SPEC
			stx	kt_irq_timer+1
			lda	#<LOAD_C_IRQ_TIMER_SPEC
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
			iny
			sty	kt_load_screen_step
		; }
	: ; }
	
	rts
; ----------------------------------------------------------------------
; load_screen_c_ball_move_x - common horizontal (X) motion for balls
load_screen_c_ball_move_x:
	ldy	kt_load_screen_step
	lda	load_screen_c_veloc_x_ball, y
	cmp	#LOAD_ANI_SCRIPT_END
	beq	:++ ; if (ball.veloc_x[step] != END) {
		clc
		adc	pos_x_game
		sta	pos_x_game
		sta	kt_irq_scroll
		ldx	#0
		: ; for (ball of balls) {
			lda	oam_buffer+OAM_PTR_LOAD_C_BALL+OBJ_POS_H, x
			sec
			sbc	load_screen_c_veloc_x_ball, y
			sta	oam_buffer+OAM_PTR_LOAD_C_BALL+OBJ_POS_H, x
			jsr	oam_entry_inc
			cpx	#OAM_PTR_LOAD_C_BALL_SIZE*2
			bne	:-
		; }

		inc	kt_load_screen_step
		jmp	load_screen_c_ball_render
	: ; } else {
		inc	kt_load_screen_mode

		lda	#0
		sta	kt_load_screen_step

		rts
	; }
; ----------------------------------------------------------------------
; load_screen_c_wipe_scroll - ball load screen wipe scroll
load_screen_c_wipe_scroll:
	ldy	kt_load_screen_step
	lda	load_screen_c_veloc_y_wipe, y
	cmp	#LOAD_ANI_SCRIPT_END
	beq	:++ ; if (wipe.veloc_y[step] != END) {
		clc
		adc	pos_y_game
		sta	pos_y_game
		dec	pos_x_game
		dec	kt_irq_scroll
		ldx	#0
		: ; for (ball of balls) {
			inc	oam_buffer+OAM_PTR_LOAD_C_BALL+OBJ_POS_H, x
			jsr	oam_entry_inc
			cpx	#OAM_PTR_LOAD_C_BALL_SIZE*2
			bne	:-
		; }

		jsr	load_screen_c_ball_render
		inc	kt_load_screen_step
	: ; }
	
	rts
; ----------------------------------------------------------------------
; load_screen_c_dlist_render - draw ball load screen display lists
load_screen_c_dlist_render:
	ldy	kt_load_screen_step
	cpy	#nmi_addr_load_c::count+1
	beq	:+ ; if (step+ <= count) {
		sty	nmi_buffer_ptr_load_c
		inc	kt_load_screen_step
		rts
	: ; } else {
		ldy	#nmi_addr_load_c::null
		sty	nmi_buffer_ptr_load_c
		rts
	; }
; ----------------------------------------------------------------------
; load_screen_c_coin_render - draw coin display lists
load_screen_c_coin_render:
	ldy	kt_load_screen_step
	bne	:+ ; if (kt_load_screen_state == null) {
		lda	#nmi_addr_kt_b::load_c_coin
		sta	nmi_buffer_ptr_fds_b
		inc	kt_load_screen_step
	: ; }

	rts
; ----------------------------------------------------------------------
; load_screen_veloc_y_common - common script for scrolling load screen
        .export load_screen_veloc_y_common
load_screen_veloc_y_common:
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	4
	.byte	3
	.byte	4
	.byte	3
	.byte	4
	.byte	4
	.byte	4
	.byte	4
	.byte	5
	.byte	4
	.byte	5
	.byte	4
	.byte	5
	.byte	5
	.byte	5
	.byte	5
	.byte	6
	.byte	5
	.byte	6
	.byte	5
	.byte	6
	.byte	6
	.byte	6
	.byte	6
	.byte	7
	.byte	6
	.byte	7
	.byte	6
	.byte	7
	.byte	7
	.byte	7
	.byte	7
	.byte	LOAD_ANI_SCRIPT_NOP
	.byte	LOAD_ANI_SCRIPT_TIMER_INC, 3
	.byte	LOAD_ANI_SCRIPT_TIMER_INC, 0
	.byte	LOAD_ANI_SCRIPT_TIMER_INC, <-3
	.byte	<-3
	.byte	<-3
	.byte	<-3
	.byte	<-3
	.byte	<-2
	.byte	<-3
	.byte	<-2
	.byte	<-3
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	LOAD_ANI_SCRIPT_NOP
	.byte	LOAD_ANI_SCRIPT_TIMER_INC, 3
	.byte	LOAD_ANI_SCRIPT_TIMER_INC, <-3
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	LOAD_ANI_SCRIPT_END
; ----------------------------------------------------------------------
; load_screen_c_veloc_x_ball - horizontal (X) velocity graph for ball
load_screen_c_veloc_x_ball:
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	4
	.byte	3
	.byte	LOAD_ANI_SCRIPT_END
; ----------------------------------------------------------------------
; load_screen_c_veloc_y_wipe - vertical (Y) velocity graph for wipe
load_screen_c_veloc_y_wipe:
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	1
	.byte	2
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-2
	.byte	<-1
	.byte	<-2
	.byte	<-1
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	LOAD_ANI_SCRIPT_END
; ----------------------------------------------------------------------
; load_screen_c_ball_render - render loading screen ball
load_screen_c_ball_render:
	lda	#191
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*0)+OBJ_POS_V, x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*1)+OBJ_POS_V, x
	lda	#199
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*2)+OBJ_POS_V, x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*3)+OBJ_POS_V, x

	lda	load_screen_c_ball_ani_frame
	asl	a
	asl	a
	tay
	lda	load_screen_c_ball_chr, y
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*0)+OBJ_CHR_NO, x
	lda	load_screen_c_ball_chr+1, y
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*1)+OBJ_CHR_NO, x
	lda	load_screen_c_ball_chr+2, y
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*2)+OBJ_CHR_NO, x
	lda	load_screen_c_ball_chr+3, y
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*3)+OBJ_CHR_NO, x

	lda	#obj_attr::color0
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*0)+OBJ_ATTR, x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*1)+OBJ_ATTR, x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*2)+OBJ_ATTR, x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*3)+OBJ_ATTR, x

	lda	load_screen_c_ball_pos_x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*0)+OBJ_POS_H, x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*2)+OBJ_POS_H, x
	clc
	adc	#PPU_CHR_WIDTH_PX
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*1)+OBJ_POS_H, x
	sta	oam_buffer+OAM_PTR_LOAD_C_BALL+(OBJ_SIZE*3)+OBJ_POS_H, x
	rts
; ----------------
; load_screen_c_ball_chr - loading screen ball animation frames
load_screen_c_ball_chr:
	.byte	chr_title_obj::ball_a+0
	.byte	chr_title_obj::ball_a+1
	.byte	chr_title_obj::ball_b+0
	.byte	chr_title_obj::ball_b+1

	.byte	chr_title_obj::ball_a+2
	.byte	chr_title_obj::ball_a+3
	.byte	chr_title_obj::ball_b+2
	.byte	chr_title_obj::ball_b+3

	.byte	chr_title_obj::ball_a+4
	.byte	chr_title_obj::ball_a+5
	.byte	chr_title_obj::ball_b+4
	.byte	chr_title_obj::ball_b+5

	.byte	chr_title_obj::ball_a+6
	.byte	chr_title_obj::ball_a+7
	.byte	chr_title_obj::ball_b+6
	.byte	chr_title_obj::ball_b+7
load_screen_c_ball_chr_end:
