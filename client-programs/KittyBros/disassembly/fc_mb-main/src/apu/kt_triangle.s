.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_apu_music_triangle - triangle music track
        .export kt_apu_music_triangle
kt_apu_music_triangle:
	lda	kt_apu_triangle_offset
	beq	kt_apu_music_noise ; if (offset > 0) {
		dec	kt_apu_triangle_note_len
		beq	:++
		bne	:+++++++ ; if (--note_len == 0) {
			: ; while (note == len) {
				; if (got_len) {
					jsr	kt_apu_note_length_load
					sta	kt_apu_triangle_note_len_b
				: ; }
		
				ldy	kt_apu_triangle_offset
				inc	kt_apu_triangle_offset
				lda	(kt_apu_track), y
				bmi	:--
			; }
			sta	kt_apu_music_note_current
		
			lda	kt_apu_sfx_noise_current
			cmp	#kt_fds_sfx_noise::no_01
			beq	:++++ ; if (sfx_noise_current == no_01) {
				lda	kt_apu_music_note_current
				cmp	#KT_SND_NOTE_NULL
				beq	:+ ; if (note != KT_SND_NOTE_NULL) {
					ldy	kt_apu_music_base_current
					lda	kt_apu_music_pitch_shifts-1, y
					clc
					adc	kt_apu_music_note_current
				: ; }
		
				jsr	kt_apu_write_note_triangle
				bne	:+ ; if (!write_note()) {
					lda	#0
				beq	:++
				: ; } else {
					lda	#triangle_vol::counter_halt|1
				: ; }
				sta	TRIANGLE_VOL
			: ; }
		
			lda	kt_apu_triangle_note_len_b
			sta	kt_apu_triangle_note_len
		: ; }
	
		lda	kt_apu_sfx_noise_current
		cmp	#kt_fds_sfx_noise::no_01
		beq	kt_apu_music_noise
		lda	kt_apu_triangle_note_len
		cmp	#2
		bne	kt_apu_music_noise ; if (sfx_noise_current == no_01 && note_len == 2) {
			lda	#0
			sta	TRIANGLE_VOL
			beq	kt_apu_music_noise
		; }
	: ; }
