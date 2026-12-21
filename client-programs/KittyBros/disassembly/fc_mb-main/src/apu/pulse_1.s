.include	"sys/apu.i"

.include	"mem.i"

.include	"sound.i"

; ----------------------------------------------------------------------
; apu_music_pulse_1 - pulse 1 music track
	.export	apu_music_pulse_1
apu_music_pulse_1:
	ldy	apu_pulse_1_offset
	beq	:++++
	dec	apu_pulse_1_note_len
	bne	:++++ ; if (this.offset > 0 && --this.note_len == 0) {
		inc	apu_pulse_1_offset
		lda	(apu_track), y
		beq	apu_music_pulse_2_do
		bpl	:+ ; if (this.track[this.offset++] != 0) {
			; if ((this.track[this.offset] & SND_TRACK_NOTE_LEN)) {
				jsr	apu_note_length_load
				sta	apu_pulse_1_note_len_b
				ldy	apu_pulse_1_offset
				inc	apu_pulse_1_offset
				lda	(apu_track), y
			: ; }

			jsr	apu_write_note_pulse_1
			bne	:+
			ldx	#channel_vol::duty_125|channel_vol::constant_vol|channel_vol::silent
			bne	:++
			:
			ldx	#channel_vol::duty_125|channel_vol::envelope|6
			lda	apu_triangle_offset
			bne	:+ ; if (this.write_note() != 0 && this.header_offset != 0 && this.triangle_offset == 0) {
				ldx	#channel_vol::duty_500|channel_vol::envelope|6
			: ; }

			jsr	apu_write_sfx_pulse_1_raw
			lda	apu_pulse_1_note_len_b
			sta	apu_pulse_1_note_len
		; }
	: ; }
