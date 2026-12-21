.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; game_platform_attr_load - load attributes for platform types
	.export	game_platform_attr_load
game_platform_attr_load:
	lda	#<dlist_platform_attr_base
	ldx	#>dlist_platform_attr_base
	jsr	ppu_displist_write_ax

	.if	.defined(V2) ; if (platform_disp_count != 0) {
		lda	#<dlist_platform_attr_v2
		ldx	#>dlist_platform_attr_v2
	ldy	platform_disp_count
	bne	ppu_displist_write_ax
	.endif	; } else if (game_platform_type.in(no_00, no_04)) {
		lda	#<dlist_platform_attr_00_04
		ldx	#>dlist_platform_attr_00_04
	ldy	game_platform_type
	beq	ppu_displist_write_ax
	cpy	#game_platform_types::no_04
	beq	ppu_displist_write_ax ; } else if (game_platform_type.in(no_01, no_03)) {
		lda	#<dlist_platform_attr_01_03
		ldx	#>dlist_platform_attr_01_03
	cpy	#game_platform_types::no_01
	beq	ppu_displist_write_ax
	cpy	#game_platform_types::no_03
	beq	ppu_displist_write_ax ; } else {
		lda	#<dlist_platform_attr_02
		ldx	#>dlist_platform_attr_02
	; }
; ----------------
; ppu_displist_write_ax - perform a display list from the a and x registers (hi, lo)
	.export	ppu_displist_write_ax
ppu_displist_write_ax:
	sta	ppu_displist_write_addr
	stx	ppu_displist_write_addr+1

.if	!.defined(KT)
	jsr	ppu_displist_write

ppu_displist_write_ax_rts:
	rts
.else
	jmp	ppu_displist_write
.endif
; ----------------------------------------------------------------------
.if	!.defined(KT)
PAL_REFRESH_RTS	= ppu_displist_write_ax_rts
.else
PAL_REFRESH_RTS	= lib_ppu_px_to_nt_rts
.endif

; pal_refresh - load a new palette if requested
	.export	pal_refresh
pal_refresh:
	ldy	game_palette_req
	beq	PAL_REFRESH_RTS ; if (game_palette_req > null) {
		dey

		.if	!.defined(V2)
		beq	:+ ; if (game_palette_req == no_01) {
			lda	#<dlist_palette_game
			ldx	#>dlist_palette_game
		bne	:++
		: ; } else {
			lda	#<dlist_palette_title
			ldx	#>dlist_palette_title
		: ; }
		.else
			lda	palette_tbl_lo, y
			ldx	palette_tbl_hi, y
		.endif	; V2

		ldy	#game_palette_reqs::null
		sty	game_palette_req

	beq	ppu_displist_write_ax
	; }
; ----------------
	.assert	(game_palette_reqs::null=0)\
	,error\
	,"game_palette_reqs 0 assumed"
; ----------------------------------------------------------------------
.if	(.defined(V2))&&(!.defined(KT))
	.include	"../../data/dlists/palette_v2_tbl.s"
.endif	; V2 && !KT
; ----------------------------------------------------------------------
.if	.defined(V2)
	.include	"../lib/ppu_px_to_nt.s"
.endif	; V2
