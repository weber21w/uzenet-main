.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_apu_music_wave - wave music track
        .export kt_apu_music_wave
kt_apu_music_wave:
	lda	kt_apu_wave_offset
	beq	:++++++++ ; if (offset > 0) {
		dec	kt_apu_wave_note_len
		beq	:++
		bne	:++++++ ; if (--note_len == 0) {
			: ; while (note == len) {
				; if (got_len) {
					jsr	kt_apu_note_length_load
					sta	kt_apu_wave_note_len_b
				: ; }
		
				ldy	kt_apu_wave_offset
				inc	kt_apu_wave_offset
				lda	(kt_apu_track), y
				bmi	:--
			; }
			sta	kt_apu_music_note_current
		
			lda	kt_apu_sfx_wave_current
			bne	:+++ ; if (kt_apu_music_D1_current == APU_NULL) {
				lda	#0
				sta	kt_apu_wave_silenced

				lda	kt_apu_music_note_current
				cmp	#KT_SND_NOTE_NULL
				beq	:+ ; if (note_current != KT_SND_NOTE_NULL) {
					ldy	kt_apu_music_base_current
					lda	kt_apu_music_pitch_shifts-1, y
					clc
					adc	kt_apu_music_note_current
				: ; }
			
				jsr	kt_apu_write_note_ext
				beq	:+ ; if (pulse_1_silence()) {
					jsr	kt_apu_wave_init
				jmp	:++
				: ; } else {
					lda	#1
					sta	kt_apu_wave_silenced
				; }
			: ; }
		
			lda	kt_apu_wave_note_len_b
			sta	kt_apu_wave_note_len
		: ; }
	
		lda	kt_apu_sfx_wave_current
		ora	kt_apu_wave_silenced
		bne	:++ ; if (music_D1_current == APU_NULL && !silenced) {
			lda	kt_apu_music_base_current
			cmp	#kt_fds_music_base::continue
			beq	:+
			lda	kt_apu_wave_note_len
			cmp	#3
			bcs	:+ ; if (current != no_00 && note_len < 3) {
				lda	#fds_snd_vol_env::off|0
				sta	FDS_SND_VOL
			bne	:++
			: ; } else {
				jsr	kt_apu_wave_continue
				lda	kt_apu_music_wave_const_vol
				sta	FDS_SND_WAVE_VOL
			; }
		; }
	: ; }

	rts
