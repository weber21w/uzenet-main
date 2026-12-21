.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
kt_apu_music_base_play_do_b:	jmp	kt_apu_music_base_play_do
; ----------------
; kt_apu_music_pulse_2 - pulse 2 music track
	.export	kt_apu_music_pulse_2
kt_apu_music_pulse_2:
	dec	kt_apu_pulse_2_note_len
	bne	:++++++
	beq	:++
	; if (--note_len == 0) {
		: ; while (note == len) {
			; if (got_len) {
				jsr	kt_apu_note_length_load
				sta	kt_apu_pulse_2_note_len_b
			: ; }
	
			ldy	kt_apu_pulse_2_offset
			inc	kt_apu_pulse_2_offset
			lda	(kt_apu_track), y
			beq	kt_apu_music_base_play_do_b
			bmi	:--
		; }

		sta	kt_apu_music_note_current
		lda	#0
		sta	kt_apu_pulse_2_silenced
		lda	kt_apu_music_note_current
		cmp	#KT_SND_NOTE_NULL
		beq	:+ ; if (note_current != null) {
			ldy	kt_apu_music_base_current
			lda	kt_apu_music_pitch_shifts-1, y
			clc
			adc	kt_apu_music_note_current
		: ; }

		jsr	kt_apu_write_note_pulse_2
		beq	:+ ; if (write_note()) {
			lda	#15
			sta	kt_apu_pulse_2_env_ctl
		bne	:++
		: lda	kt_apu_music_base_current
		cmp	#kt_fds_music_base::continue
		beq	:+ ; } else if (current != continue) {
			lda	#1
			sta	kt_apu_pulse_2_silenced
		: ; }

		lda	kt_apu_pulse_2_note_len_b
		sta	kt_apu_pulse_2_note_len
	: ; }

	lda	kt_apu_pulse_2_silenced
	bne	:++ ; if (!silenced) {
		jsr	kt_apu_write_bend_pulse_2
		lda	kt_apu_pulse_2_env_ctl
		beq	:+ ; if (env_ctl-- > 0) {
			lsr	a
			dec	kt_apu_pulse_2_env_ctl
		: ; }
	
		clc
		adc	kt_apu_pulse_2_env_offset
		tay
		lda	kt_apu_pulse_envelope, y
		tax
		lda	kt_apu_music_base_current
		cmp	#kt_fds_music_base::continue
		beq	:++
		lda	kt_apu_pulse_2_note_len
		cmp	#3
		bcs	:++
	: ; }

	; if (note_len < 3) {
		ldx	#channel_vol::duty_125|channel_vol::constant_vol|channel_vol::silent
	: ; }
	stx	PULSE2_VOL
	ldy	#<~pulse_sweep::enable
	sty	PULSE2_SWEEP
	bne	kt_apu_music_pulse_1
