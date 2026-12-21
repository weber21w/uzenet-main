.include	"mem.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_apu_note_length_load - load in a note from the appropriate table
	.export	kt_apu_note_length_load
kt_apu_note_length_load:
	and	#SND_NOTE_LEN_MASK_FDS
	clc
	adc	kt_apu_note_len_offset
	tay
	lda	kt_apu_note_lengths, y
	rts
