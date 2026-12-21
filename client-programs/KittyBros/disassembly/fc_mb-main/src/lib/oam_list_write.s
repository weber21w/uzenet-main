.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; lib_oam_list_write - write an OAM list
	.export	lib_oam_list_write
lib_oam_list_write:
	tya
	tax
	ldy	#0
	: ; for () {
		lda	(lib_oam_list_ptr), y
		cmp	#OAM_LIST_END
		beq	:++ ; if (oam.POS_V != OAM_LIST_END) {
			sta	oam_buffer, x
			iny
			inx
			lda	#(OBJ_SIZE-1)-1
			sta	lib_oam_list_idx
			: ; for (remaining of OAM) {
				lda	(lib_oam_list_ptr), y
				sta	oam_buffer, x

				iny
				inx
				dec	lib_oam_list_idx
				bpl	:-
			; }

			bmi	:--
		; }
	: ; }

	rts
