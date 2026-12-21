.include	"sys/apu.i"

.include	"mem.i"

.include	"sound.i"

; ----------------------------------------------------------------------
; apu_music_noise - noise music track
	.export	apu_music_noise
apu_music_noise:
	lda	snd_header_offset
	cmp	#<(apu_music_offsets_vec_07-apu_music_offsets)
	bne	:+++
	dec	apu_noise_note_len
	bne	:+++ ; if (this.offset == 7 && --this.note_len == 0) {
		ldy	apu_noise_offset
		inc	apu_noise_offset
		lda	(apu_track), y
		jsr	apu_note_decomp
		sta	apu_noise_note_len
		txa
		and	#SND_CMP_NOTE_MASK
		bne	:+ ; if (note == SND_NOISE_LO_SHORT) {
			lda	#channel_vol::envelope|SND_NOISE_SHORT_VOL
			ldx	#SND_NOISE_LOW
			ldy	#SND_NOISE_SHORT_COUNT
		bne	:++
		: ; } else {
			lda	#channel_vol::envelope|SND_NOISE_LONG_VOL
			ldx	#SND_NOISE_HIGH
			ldy	#SND_NOISE_LONG_COUNT
		: ; }
		sta	NOISE_VOL
		stx	NOISE_PERIOD
		sty	NOISE_COUNTER
	: ; }
	
	rts
