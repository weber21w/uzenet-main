.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
kt_apu_music_triangle_b:	jmp	kt_apu_music_triangle
; ----------------
; kt_apu_music_pulse_1 - pulse 1 music track
        .export kt_apu_music_pulse_1
kt_apu_music_pulse_1:
	lda	kt_apu_pulse_1_offset
	beq	kt_apu_music_triangle_b ; if (offset > 0) {
		dec	kt_apu_pulse_1_note_len
		bne	:+++++++
		beq	:++ ; if (--note_len == 0) {
			: ; while (note == len) {
				; if (got_len) {
					jsr	kt_apu_note_length_load
					sta	kt_apu_pulse_1_note_len_b
				: ; }
		
				ldy	kt_apu_pulse_1_offset
				inc	kt_apu_pulse_1_offset
				lda	(kt_apu_track), y
				bmi	:--
				bne	:+ ; if (*track == 0) {
					ldy	kt_apu_pulse_1_offset
					inc	kt_apu_pulse_1_offset
					lda	(kt_apu_track), y
					sta	kt_apu_pulse_1_note
					bne	:-
				; }
			: ; }
			sta	kt_apu_music_note_current
	
			lda	kt_apu_sfx_pulse_1_current
			bne	:+++ ; if (sfx_current == APU_NULL) {
				lda	#0
				sta	kt_apu_pulse_1_silenced
	
				lda	kt_apu_music_note_current
				cmp	#KT_SND_NOTE_NULL
				beq	:+ ; if (note != null) {
					ldy	kt_apu_music_base_current
					lda	kt_apu_music_pitch_shifts-1, y
					clc
					adc	kt_apu_music_note_current
				: ; }
		
				jsr	kt_apu_write_note_pulse_1
				beq	:+ ; if (write_note()) {
					lda	#15
					sta	kt_apu_pulse_1_env_ctl
				bne	:++
				: lda	kt_apu_music_base_current
				cmp	#kt_fds_music_base::continue
				beq	:+ ; } else if (music_current != no_00) {
					lda	#1
					sta	kt_apu_pulse_1_silenced
				; }
			: ; }
	
			lda	kt_apu_pulse_1_note_len_b
			sta	kt_apu_pulse_1_note_len
			lda	kt_apu_sfx_pulse_1_current
			bne	:+ ; if (sfx_current == APU_NULL) {
				lda	kt_apu_pulse_1_note
				sta	PULSE1_SWEEP
			; }
		: ; } 
	
		lda	kt_apu_sfx_pulse_1_current
		bne	:++++ ; if (sfx_current == APU_NULL) {
			lda	kt_apu_pulse_1_silenced
			bne	:++ ; if (!silenced) {
				lda	kt_apu_pulse_1_env_ctl
				beq	:+ ; if (env_ctl) {
					lsr	a
					dec	kt_apu_pulse_1_env_ctl
				: ; }
				clc
				adc	kt_apu_pulse_1_env_offset
				tay
				lda	kt_apu_pulse_envelope, y
				tax
				lda	kt_apu_music_base_current
				cmp	#APU_NULL
				beq	:++
				lda	kt_apu_pulse_1_note_len
				cmp	#3
				bcs	:++
			: ; }
		
			; if (silenced || (current != APU_NULL && note_len < 3)) {
				ldx	#channel_vol::duty_125|channel_vol::constant_vol|channel_vol::silent
			: ; }
			stx	PULSE1_VOL
		; }
	: ; }
