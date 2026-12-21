.include	"mem.i"

; ----------------------------------------------------------------------
; course_render - draw the course surroundings and text
	.export	course_render
course_render:
	jsr	lib_ppuctlr1_blk_on
	jsr	nt_init_bg1
	jsr	oam_init

	jsr	game_platform_render
	jsr	game_hud_phase_render

	inc	game_state
	rts
; ----------------------------------------------------------------------
.if	!.defined(V2)
	.include	"../game/title_render.s"
.endif	; V2
