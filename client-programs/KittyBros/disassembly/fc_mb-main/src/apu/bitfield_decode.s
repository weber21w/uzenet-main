.include	"sys/cpu.i"

; ----------------------------------------------------------------------
.if	!.defined(CLS)
APU_BITFIELD_SIZE	= (BITS_IN_BYTE)
.else
APU_BITFIELD_SIZE	= 10
.endif	; CLS

; apu_bitfield_decode - get an index from a request bitfield
	.export	apu_bitfield_decode
apu_bitfield_decode:
	ldy	#(APU_BITFIELD_SIZE-1)

	.if	.defined(CLS)
	cmp	#music_base::empty
	beq	:++ ; if (a != empty) {
		dey

		cmp	#music_base::cutscene_ctd
		beq	:++ ; if (a != cutscene_ctd) {
			dey
		; }
	; }
	.endif	; CLS

	; if (a.not_in(-1, 3)) {
		: ; for (bit of bitfield) {
			asl	a
			bcs	:+
			dey
			bne	:-
		: ; }
	; }
