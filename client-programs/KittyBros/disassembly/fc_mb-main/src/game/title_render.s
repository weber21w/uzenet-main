.include	"sys/ppu.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"sound.i"
.include	"title.i"
.include	"actor_base.i"

; ----------------------------------------------------------------------
; title_render - draw the title screen
	.export	title_render
title_render:
	jsr	lib_ppuctlr1_blk_on
	jsr	nt_init_bg1
	jsr	oam_init

	ldx	#<dlist_title_screen
	ldy	#>dlist_title_screen
	jsr	ppu_displist_write_xy

	lda	#game_palette_reqs::title
	sta	game_palette_req

	.if	!.defined(V2)
	lda	#1
	sta	title_select_debounce
	.endif	; V2

	lda	#<oam_title_cursor
	sta	oam_buffer_copy_src
	lda	#>oam_title_cursor
	sta	oam_buffer_copy_src+1
	lda	#<(oam_title_cursor_end-oam_title_cursor)
	sta	oam_buffer_copy_size
	jsr	oam_buffer_copy

	inc	title_state

	.if	!.defined(V2)
	ldy	title_demo_counter
	.else
	lda	title_demo_counter
	and	#MOD_2
	.endif
	bne	:+ ; if (title_demo_counter == 0) {
		.if	!.defined(V2)
			ldy	#2
			sty	title_demo_counter
		.endif	; V2

		.if	.defined(V2)
			lda	#sfx_pulse_2::coin
			sta	apu_sfx_pulse_2_req
		.endif	; V2

		lda	#79
	bne	:++
	: ; } else {
		.if	!.defined(V2)
			dec	title_demo_counter
		.endif	; V2
		lda	#37
	: ; }

	.if	.defined(V2)
	inc	title_demo_counter
	.endif

	sta	timers_nmi+2
	.if	!.defined(V2)
	bne	lib_ppuctlr1_blk_off_b
	.else
	jmp	lib_ppuctlr1_blk_off
	.endif	; V2
; ----------------------------------------------------------------------
.if	.defined(V2)
	.include	"../course/title_demo.s"
.endif	; V2
; ----------------------------------------------------------------------
; title_state_restart - re-enter the title screen
	.export	title_state_restart
title_state_restart:
	lda	timers_nmi+2
	bne	:+ ; if (timers[2] == 0) {
		lda	#title_states::render
		sta	title_state
	: ; }
	
	rts
