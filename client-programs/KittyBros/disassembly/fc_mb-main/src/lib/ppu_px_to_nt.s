.include	"sys/ppu.i"

.include	"mem.i"
.include	"mem_low.i"

; ----------------------------------------------------------------------
; lib_ppu_px_to_nt - convert pixel coordinates to a background nametable address
	.export	lib_ppu_px_to_nt
lib_ppu_px_to_nt:
	lda	lib_ppu_x_px
	lsr	a
	lsr	a
	lsr	a
	sta	course_scenery_offset

	.if	!.defined(V2)
		lda	#>PPU_VRAM_BG1
		sta	course_scenery_offset+1
	.endif	; V2

	lda	#0
	sta	course_scenery_data+1
	lda	lib_ppu_y_px
	and	#%11111000
	asl	a
	rol	course_scenery_data+1
	asl	a
	rol	course_scenery_data+1

	.if	!.defined(V2)
		sta	course_scenery_data
		jsr	lib_ppu_add_offset_nt
		lda	course_scenery_data+1
		sta	lib_ppu_nt_dbyt
		lda	course_scenery_data
		sta	lib_ppu_nt_dbyt+1
	.else
		ora	course_scenery_offset
		sta	lib_ppu_nt_dbyt+1
		lda	course_scenery_data+1
		ora	#%00100000
		sta	lib_ppu_nt_dbyt
	.endif	; V2

lib_ppu_px_to_nt_rts:
	rts
