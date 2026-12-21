.include	"sys/ppu.i"

.include	"mem.i"

; ----------------------------------------------------------------------
; nmi - non-maskable (vertical) interrupt
	.export	nmi
nmi:
	.if	.defined(FDS)
		cli
	.endif	; FDS

	.if	.defined(V2)
		php
	.endif	; V2

	pha
	txa
	pha
	tya
	pha

	lda	#<oam_buffer
	sta	PPU_OAM_AR
	lda	#>oam_buffer
	sta	OBJ_DMA

	lda	nmi_req
	beq	:+ ; if (nmi_req) {
		jsr	lib_ppu_vram_read

		jsr	actor_slipice_plat_freeze

		jsr	nmi_displist_write

		jsr	pal_refresh

		jsr	ppu_displist_write_scc_h_v
		jsr	joypad_read

		jsr	scenery_update

		ldy	#1
		sty	nmi_ran

		dey
		sty	course_proc_ran
	: ; }

	lda	#1
	sta	nmi_done

	pla
	tay
	pla
	tax
	pla

	.if	.defined(V2)
		plp
	.endif	; V2

	rti
