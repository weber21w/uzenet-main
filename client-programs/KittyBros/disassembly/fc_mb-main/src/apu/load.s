.include	"mem.i"
.include	"sound.i"

; ----------------------------------------------------------------------
; apu_note_decomp - decompose a compressed note
	.export	apu_note_decomp, apu_note_length_load
apu_note_decomp:
	tax
	ror	a
	txa
	rol	a
	rol	a
	rol	a

; apu_note_length_load - load in a note length from the appropriate table
apu_note_length_load:
	and	#SND_NOTE_LEN_MASK
	clc
	adc	apu_note_len_offset
	tay
	lda	apu_note_lengths, y
	rts
