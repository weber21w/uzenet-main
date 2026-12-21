.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_apu_music_base_play - playback music
	.export	kt_apu_music_base_play
kt_apu_music_base_play:
	lda	kt_apu_music_base_req
	bmi	kt_apu_music_silence ; if (req != null) {
		bne	kt_apu_music_req_do ; if (req == 0) {
			lda	kt_apu_music_base_current
			beq	kt_apu_music_base_play_rts
			jmp	kt_apu_music_pulse_2
		; }
	; } else kt_apu_music_silence();
; ----------------------------------------------------------------------
; kt_apu_music_silence_check - check if playback should be silenced
kt_apu_music_silence_check:
	lda	kt_apu_music_base_current
	cmp	#kt_fds_music_base::title
	bcs	:+ ; if (current < no_10) {
	; kt_apu_music_silence - silence the music and end playback
	kt_apu_music_silence:
		ldx	#kt_fds_music_base::continue
		stx	kt_apu_music_base_current

	; kt_apu_music_frame_silence - silence the music, retaining the playback track
	kt_apu_music_frame_silence:
		ldx	#0
		stx	kt_apu_pulse_2_env_ctl
		stx	kt_apu_pulse_1_env_ctl
		stx	TRIANGLE_VOL
		ldx	#channel_vol::constant_vol|channel_vol::silent
		stx	PULSE1_VOL
		stx	PULSE2_VOL
		stx	NOISE_VOL
		ldx	#fds_snd_vol_env::off
		stx	FDS_SND_VOL
	kt_apu_music_base_play_rts:	rts
	: ; } else {
		sta	kt_apu_music_base_current

		jsr	kt_apu_music_frame_silence

		lda	kt_apu_music_base_reset_ptr
		sta	kt_apu_music_base_subtrack
		jmp	kt_apu_music_base_play_do
	; }
; ----------------------------------------------------------------------
kt_apu_music_silence_check_b:	jmp	kt_apu_music_silence_check
; ----------------------------------------------------------------------
; kt_apu_music_req_do - load new music request
kt_apu_music_req_do:
	sta	kt_apu_music_base_current

	jsr	kt_apu_music_frame_silence

	sta	kt_apu_music_base_working
	lda	#0
	sta	kt_apu_music_base_subtrack
	ldy	kt_apu_music_base_working
	lda	kt_apu_music_base_tbl-1, y
	clc
	adc	kt_apu_music_base_subtrack
	inc	kt_apu_music_base_subtrack
	tay
	lda	kt_apu_music_base_tbl, y
	sta	kt_apu_music_base_reset_ptr
; ----------------
; kt_apu_music_base_play_do - handle music request
	.export	kt_apu_music_base_play_do
kt_apu_music_base_play_do:
	: ; while (*track < wave_count) {
		ldy	kt_apu_music_base_working
		lda	kt_apu_music_base_tbl-1, y
		clc
		adc	kt_apu_music_base_subtrack
		inc	kt_apu_music_base_subtrack
		tay
		lda	kt_apu_music_base_tbl, y
		tay
		beq	kt_apu_music_silence_check_b ; if (*track > 0) {
			cmp	#kt_fds_sfx_wave_base::count
			bcs	:++ ; if (*track < wave_count) {
				sta	kt_apu_music_base_wave_req
				ldx	kt_apu_sfx_wave_current
				bne	:+ ; if (wave_current == 0) {
					sta	kt_apu_music_base_wave_current
					jsr	kt_apu_sfx_wave_header_find
				: ; }
			
				jmp	:--
			; }
		; }
	: ; }

	lda	kt_apu_music_base_working
	cmp	#kt_fds_music_base::title
	bcs	:+ ; if (current < no_10) {
		lda	0+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_note_len_offset
		lda	1+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_track
		lda	2+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_track+1
		lda	3+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_triangle_offset
		lda	4+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_pulse_1_offset
		lda	5+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_noise_offset
		sta	kt_apu_noise_offset_b
		lda	6+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_wave_offset
		lda	7+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_pulse_2_env_offset
		lda	8+KT_APU_MUSIC_OFFSET_BASE_A, y
		sta	kt_apu_pulse_1_env_offset
	jmp	kt_apu_music_base_selected
	: ; } else {
		lda	0+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_note_len_offset
		lda	1+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_track
		lda	2+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_track+1
		lda	3+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_triangle_offset
		lda	4+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_pulse_1_offset
		lda	5+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_noise_offset
		sta	kt_apu_noise_offset_b
		lda	6+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_wave_offset
		lda	7+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_pulse_2_env_offset
		lda	8+KT_APU_MUSIC_OFFSET_BASE_B, y
		sta	kt_apu_pulse_1_env_offset
	: ; }

	.export	kt_apu_music_base_selected
kt_apu_music_base_selected:
	lda	#0
	sta	kt_apu_pulse_2_offset
	lda	#KT_SND_NOTE_NULL
	sta	kt_apu_pulse_1_note
	lda	#1
	sta	kt_apu_pulse_2_note_len
	sta	kt_apu_pulse_1_note_len
	sta	kt_apu_triangle_note_len
	sta	kt_apu_noise_note_len
	sta	kt_apu_wave_note_len
	bne	kt_apu_music_pulse_2
; ----------------------------------------------------------------------
	.include	"./kt_pulse_2.s"
	.include	"./kt_pulse_1.s"
	.include	"./kt_triangle.s"
	.include	"./kt_noise.s"
	.include	"./kt_wave.s"
