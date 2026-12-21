.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
kt_apu_wave_continue_b:	jmp	kt_apu_wave_continue
; ----------------------------------------------------------------------
; kt_apu_sfx_wave_play - play a wavetable sound
	.export	kt_apu_sfx_wave_play
kt_apu_sfx_wave_play:
	lda	kt_apu_sfx_wave_req
	bne	:+
	lda	kt_apu_sfx_wave_current
	bne	kt_apu_wave_continue_b
	rts
	: ; if (req != APU_NULL) {
		sta	kt_apu_sfx_wave_current

		ldy	#<((kt_apu_sfx_wave_offsets_ext-1)-kt_apu_sfx_wave_offsets)
		: ; for (bit of current) {
			lsr	a
			iny
			bcc	:-
		; }
		tya
	; } else if (current != APU_NULL) continue;
; ----------------
; kt_apu_sfx_wave_header_find - pull the header for a wavetable sound
        .export kt_apu_sfx_wave_header_find
kt_apu_sfx_wave_header_find:
	tay
	lda	kt_apu_sfx_wave_offsets-1, y
	tay
	lda	kt_apu_sfx_wave_offsets+0, y
	sta	kt_apu_wave_env_offset
	lda	kt_apu_sfx_wave_offsets+1, y
	sta	kt_apu_wave_sample_offset
	lda	kt_apu_sfx_wave_offsets+2, y
	sta	kt_apu_wave_mod_offset
	lda	kt_apu_sfx_wave_offsets+3, y
	sta	kt_apu_wave_mod_val
	lda	kt_apu_sfx_wave_offsets+4, y
	sta	kt_apu_wave_mod_count
	lda	kt_apu_sfx_wave_offsets+5, y
	sta	kt_apu_music_wave_const_vol
	lda	kt_apu_sfx_wave_offsets+6, y
	sta	kt_apu_wave_vol_cutoff
	lda	kt_apu_sfx_wave_offsets+7, y
	sta	kt_apu_wave_note_offset

	lda	#fds_snd_wave_vol::bus_req
	sta	FDS_SND_WAVE_VOL

	ldx	#0
	ldy	kt_apu_wave_sample_offset
	: ; for (byte of sample) {
		lda	kt_apu_wave_samples, y
		sta	FDS_SND_RAM, x
		iny
		inx
		cpx	#<((kt_apu_wave_sample_a_end-kt_apu_wave_sample_a)*1)
		bne	:-
	; }
	: ; for (byte of sample) {
		dey
		lda	kt_apu_wave_samples, y
		sta	FDS_SND_RAM, x

		inx
		cpx	#<((kt_apu_wave_sample_a_end-kt_apu_wave_sample_a)*2)
		bne	:-
	; }

	lda	#FDS_SND_MOD_ENV_4X
	sta	FDS_SND_MOD_FREQ_HI

	ldx	#0
	ldy	kt_apu_wave_mod_val
	: ; for (byte of wave_mod_data) {
		lda	kt_apu_wave_mod_data, y
		sta	kt_apu_wave_mod_write_b
		lsr	a
		lsr	a
		lsr	a
		lsr	a
		sta	FDS_SND_MOD_WRITE
		lda	kt_apu_wave_mod_write_b
		and	#NIBBLE_MASK_LO
		sta	FDS_SND_MOD_WRITE

		iny
		inx
		cpx	#<(kt_apu_wave_mod_data_a_end-kt_apu_wave_mod_data_a)
		bne	:-
	; }
	: ; for (byte of wave_mod_data) {
		dey
		lda	kt_apu_wave_mod_data, y
		sta	kt_apu_wave_mod_write_b
		and	#NIBBLE_MASK_LO
		sta	FDS_SND_MOD_WRITE
		lda	kt_apu_wave_mod_write_b
		lsr	a
		lsr	a
		lsr	a
		lsr	a
		sta	FDS_SND_MOD_WRITE

		dex
		bne	:-
	; }

	lda	kt_apu_wave_mod_count
	sta	FDS_SND_MOD_COUNT
	lda	kt_apu_sfx_wave_current
	bne	kt_apu_wave_init
	rts
; ----------------
; kt_apu_wave_init - start wavetable frame
        .export kt_apu_wave_init
kt_apu_wave_init:
	lda	#0
	sta	kt_apu_wave_frame
	sta	kt_apu_wave_env_step
	sta	kt_apu_wave_mod_step
	sta	kt_apu_wave_note_step
; ----------------
; kt_apu_wave_continue - continue wavetable frames
        .export kt_apu_wave_continue
kt_apu_wave_continue:
	lda	kt_apu_wave_env_step
	clc
	adc	kt_apu_wave_env_offset
	tay
	lda	kt_apu_wave_frame
	cmp	kt_apu_wave_env_tbl, y
	bne	:+ ; if (env[offset+step] == frame) {
		iny
		lda	kt_apu_wave_env_tbl, y
		sta	FDS_SND_VOL

		inc	kt_apu_wave_env_step
		inc	kt_apu_wave_env_step
	: ; }

	lda	kt_apu_wave_mod_step
	clc
	adc	kt_apu_wave_mod_offset
	tay
	lda	kt_apu_wave_frame
	cmp	kt_apu_wave_mod_tbl, y
	bne	:+ ; if (mod[offset+step] == frame) {
		iny
		lda	kt_apu_wave_mod_tbl, y
		sta	FDS_SND_MOD_ENV
		iny
		lda	kt_apu_wave_mod_tbl, y
		sta	FDS_SND_MOD_FREQ_LO
		iny
		lda	kt_apu_wave_mod_tbl, y
		sta	FDS_SND_MOD_FREQ_HI
		inc	kt_apu_wave_mod_step
		inc	kt_apu_wave_mod_step
		inc	kt_apu_wave_mod_step
		inc	kt_apu_wave_mod_step
	: ; }

	lda	kt_apu_sfx_wave_current
	bne	:+ ; if (current == APU_NULL) {
		inc	kt_apu_wave_frame
		rts
	: ; } else {
		lda	kt_apu_wave_note_step
		clc
		adc	kt_apu_wave_note_offset
		tay
		lda	kt_apu_wave_frame
		cmp	kt_apu_wave_note_tbl, y
		bne	:+ ; if (pulse_1[offset+step] == frame) {
			iny
			lda	kt_apu_wave_note_tbl, y
			jsr	kt_apu_write_note_ext
			inc	kt_apu_wave_note_step
			inc	kt_apu_wave_note_step
		: ; }

		lda	kt_apu_wave_frame
		cmp	kt_apu_wave_vol_cutoff
		bcc	:++ ; if (frame >= vol_cutoff) {
			lda	#fds_snd_vol_env::off|0
			sta	FDS_SND_VOL

			asl	a
			sta	kt_apu_sfx_wave_current
			lda	kt_apu_music_base_current
			beq	:+ ; if (music_base_current != APU_NULL) {
				lda	kt_apu_music_base_wave_req
				sta	kt_apu_music_base_wave_current

				jmp	kt_apu_sfx_wave_header_find
			: ; } else {
				rts
			; }
		: ; } else {
			lda	kt_apu_music_wave_const_vol
			sta	FDS_SND_WAVE_VOL
			inc	kt_apu_wave_frame
			rts
		; }
	; }
