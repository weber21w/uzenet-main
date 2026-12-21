.include	"sys/apu.i"

.include	"mem.i"

.include	"sound.i"

; ----------------------------------------------------------------------
; apu_music_pulse_2 - pulse 2 music track
	.export	apu_music_pulse_2, apu_music_pulse_2_do
apu_music_pulse_2:
	dec	apu_pulse_2_note_len
	bne	:+++ ; if (this.header_offset > 0 && --this.note_len == 0) {
		ldy	apu_pulse_2_offset
		inc	apu_pulse_2_offset
		lda	(apu_track), y
		bne	:+
		; if (this.track[this.offset++] == SND_TRACK_END) {
		apu_music_pulse_2_do:
			jsr	apu_pulse_1_silence
			lda	#0
			sta	apu_pulse_1_offset
			sta	apu_triangle_offset
			sta	apu_sfx_pulse_1_current
			sta	apu_sfx_pulse_2_current
			sta	apu_header_loaded
			sta	apu_sfx_fireball_len

			sta	TRIANGLE_VOL

			lda	#channel_vol::duty_125|channel_vol::constant_vol|channel_vol::silent
			sta	PULSE2_VOL
			rts
		: ; } else {
			jsr	apu_note_decomp
			sta	apu_pulse_2_note_len
			txa
			and	#SND_CMP_NOTE_MASK
			jsr	apu_write_note_pulse_2
			beq	:++ ; if (this.write_note() != 0) {
				; if (snd_header_offset == 0) {
					ldx	#channel_vol::duty_500|channel_vol::constant_vol|15
				lda	snd_header_offset
				beq	:+ ; } else if (this.note_len >= LEN_VOL_4) {
					ldx	#channel_vol::duty_500|channel_vol::envelope|7
				lda	apu_pulse_2_note_len
				cmp	#SND_PULSE_2_LEN_VOL_4
				bcs	:+ ; } else {
					ldx	#channel_vol::duty_500|channel_vol::envelope|4
				: ; }
				stx	PULSE2_VOL

				lda	#pulse_sweep::period_8hf|pulse_sweep::negate|pulse_sweep::shift_7
				sta	PULSE2_SWEEP
			; }
		; }
	: ; }
