.include	"mem.i"

; ----------------------------------------------------------------------
; lib_ppu_add_offset_nt - add the scenery offset to the data pointer
	.export	lib_ppu_add_offset_nt
lib_ppu_add_offset_nt:
	pha
	clc
	lda	course_scenery_data
	adc	course_scenery_offset
	sta	course_scenery_data
	lda	course_scenery_data+1
	adc	course_scenery_offset+1
	sta	course_scenery_data+1
	pla
	rts
