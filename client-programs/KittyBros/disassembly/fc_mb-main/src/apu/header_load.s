.include	"mem.i"

; ----------------------------------------------------------------------
; apu_music_header_find - load up a music header
	.export	apu_music_header_find
apu_music_header_find:
	inc	apu_header_loaded
	sty	snd_header_offset
	lda	apu_music_offsets, y
	tay
	lda	apu_music_offsets, y
	sta	apu_note_len_offset
	lda	apu_music_offsets+1, y
	sta	apu_track
	lda	apu_music_offsets+2, y
	sta	apu_track+1
	lda	apu_music_offsets+3, y
	sta	apu_triangle_offset
	lda	apu_music_offsets+4, y
	sta	apu_pulse_1_offset
	lda	apu_music_offsets+5, y
	sta	apu_noise_offset
	lda	#1
	sta	apu_pulse_2_note_len
	sta	apu_pulse_1_note_len
	sta	apu_triangle_note_len
	sta	apu_noise_note_len
	ldy	#0
	sty	apu_pulse_2_offset
