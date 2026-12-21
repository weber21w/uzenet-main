.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"sound.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	kt_apu_ram, kt_apu_ram_end
	.export	kt_apu_pulse_1_offset
	.export	kt_apu_pulse_2_offset
	.export	kt_apu_triangle_offset
	.export	kt_apu_noise_offset
	.export	kt_apu_wave_offset
	.export	kt_apu_pulse_1_note_len
	.export	kt_apu_pulse_2_note_len
	.export	kt_apu_triangle_note_len
	.export	kt_apu_noise_note_len
	.export	kt_apu_wave_note_len
	.export	kt_apu_pulse_1_note_len_b
	.export	kt_apu_pulse_2_note_len_b
	.export	kt_apu_triangle_note_len_b
	.export	kt_apu_noise_note_len_b
	.export	kt_apu_wave_note_len_b
	.export	kt_apu_pulse_2_env_ctl
	.export	kt_apu_pulse_1_env_ctl
	.export	kt_apu_note_len_offset
	.export	kt_apu_octave
	.export	kt_apu_note
	.export	kt_apu_note_pulse_1
	.export	kt_apu_note_pulse_2
	.export	kt_apu_bend_note
	.export	kt_apu_wave_env_offset
	.export	kt_apu_wave_mod_offset
	.export	kt_apu_wave_mod_val
	.export	kt_apu_wave_sample_offset
	.export	kt_apu_wave_mod_count
	.export	kt_apu_music_wave_const_vol
	.export	kt_apu_wave_mod_write_b
	.export	kt_apu_wave_frame
	.export	kt_apu_wave_env_step
	.export	kt_apu_wave_mod_step
	.export	kt_apu_music_base_subtrack
	.export	kt_apu_music_base_working
	.export	kt_apu_music_base_wave_current
	.export	kt_apu_noise_offset_b
	.export	kt_apu_pulse_1_note
	.export	kt_apu_pulse_2_env_offset
	.export	kt_apu_pulse_1_env_offset
	.export	kt_apu_music_base_reset_ptr
	.export	kt_apu_music_noise_env_swap
	.export	kt_apu_music_noise_env_ctl
	.export	kt_apu_pulse_1_silenced
	.export	kt_apu_pulse_2_silenced
	.export	kt_apu_music_note_current
	.export	kt_apu_wave_silenced
	.export	kt_apu_wave_note_offset
	.export	kt_apu_wave_vol_cutoff
	.export	kt_apu_wave_note_step
	.export	kt_apu_music_base_wave_req
	.export	kt_apu_pause_debounce
	.export	kt_apu_pause_debounce_step
	.export	kt_apu_sfx_noise_len
kt_apu_ram:
kt_apu_pulse_1_offset:		.byte	$FF
kt_apu_pulse_2_offset:		.byte	$FF
kt_apu_triangle_offset:		.byte	$FF
kt_apu_noise_offset:		.byte	$FF
kt_apu_wave_offset:		.byte	$FF
kt_apu_pulse_1_note_len:	.byte	$FF
kt_apu_pulse_2_note_len:	.byte	$FF
kt_apu_triangle_note_len:	.byte	$FF
kt_apu_noise_note_len:		.byte	$FF
kt_apu_wave_note_len:		.byte	$FF
kt_apu_pulse_1_note_len_b:	.byte	$FF
kt_apu_pulse_2_note_len_b:	.byte	$FF
kt_apu_triangle_note_len_b:	.byte	$FF
kt_apu_noise_note_len_b:	.byte	$FF
kt_apu_wave_note_len_b:		.byte	$FF
				.byte	$FF
				.byte	$FF
kt_apu_pulse_2_env_ctl:		.byte	$FF
kt_apu_pulse_1_env_ctl:		.byte	$FF
kt_apu_note_len_offset:		.byte	$FF
kt_apu_octave:			.byte	$FF
kt_apu_note:			.word	$FFFF
kt_apu_note_pulse_1:		.byte	$FF
kt_apu_note_pulse_2:		.byte	$FF
kt_apu_bend_note:		.byte	$FF
kt_apu_wave_env_offset:		.byte	$FF
kt_apu_wave_mod_offset:		.byte	$FF
kt_apu_wave_mod_val:		.byte	$FF
kt_apu_wave_sample_offset:	.byte	$FF
kt_apu_wave_mod_count:		.byte	$FF
kt_apu_music_wave_const_vol:	.byte	$FF
kt_apu_wave_mod_write_b:	.byte	$FF
kt_apu_wave_frame:		.byte	$FF
kt_apu_wave_env_step:		.byte	$FF
kt_apu_wave_mod_step:		.byte	$FF
kt_apu_music_base_subtrack:	.byte	$FF
kt_apu_music_base_working:	.byte	$FF
kt_apu_music_base_wave_current:	.byte	$FF
kt_apu_noise_offset_b:		.byte	$FF
kt_apu_pulse_1_note:		.byte	$FF
kt_apu_pulse_2_env_offset:	.byte	$FF
kt_apu_pulse_1_env_offset:	.byte	$FF
kt_apu_music_base_reset_ptr:	.byte	$FF
kt_apu_music_noise_env_swap:	.byte	$FF
kt_apu_music_noise_env_ctl:	.byte	$FF
kt_apu_pulse_1_silenced:	.byte	$FF
kt_apu_pulse_2_silenced:	.byte	$FF
kt_apu_music_note_current:	.byte	$FF
kt_apu_wave_silenced:		.byte	$FF
				.byte	$FF
				.byte	$FF
kt_apu_wave_note_offset:	.byte	$FF
kt_apu_wave_vol_cutoff:		.byte	$FF
kt_apu_wave_note_step:		.byte	$FF
kt_apu_music_base_wave_req:	.byte	$FF
kt_apu_pause_debounce:		.byte	$FF
kt_apu_pause_debounce_step:	.byte	$FF
kt_apu_sfx_noise_len:		.byte	$FF
				.byte	$FF
				.byte	$FF
				.byte	$FF
				.byte	$FF
				.byte	$FF
kt_apu_ram_end:
; ----------------------------------------------------------------------
; apu_cycle_fds - secondary APU engine entry
	.export	apu_cycle_fds
apu_cycle_fds:
	lda	#255
	sta	DMCFRAMECOUNT
	lda	#dmcstatus::noise\
		|dmcstatus::tri\
		|dmcstatus::pulse_2\
		|dmcstatus::pulse_1
	sta	DMCSTATUS

	lda	kt_apu_pause
	cmp	kt_apu_pause_last
	sta	kt_apu_pause_last
	beq	:+ ; if (pause != pause_last) {
		lda	#APU_NULL
		sta	kt_apu_pulse_2_env_ctl
		sta	kt_apu_pulse_1_env_ctl
		sta	kt_apu_sfx_pulse_1_current
		sta	kt_apu_sfx_wave_current
		sta	kt_apu_sfx_noise_current
		sta	DMCSTATUS

		lda	#1
		sta	kt_apu_pulse_1_silenced
		sta	kt_apu_pulse_2_silenced

		lda	#fds_snd_vol_env::off|0
		sta	FDS_SND_VOL

		jsr	kt_apu_pause_toggle
	: ; }
	
	lda	kt_apu_pause_toggling
	beq	:+ ; if (kt_apu_pause_toggling) {
		jsr	kt_apu_pause_toggle_done
	jmp	:++
	: lda	kt_apu_pause
	bne	:+ ; } else if (!pause) {
		jsr	kt_apu_sfx_pulse_1_play
		jsr	kt_apu_sfx_wave_play
		jsr	kt_apu_sfx_noise_play
		jsr	kt_apu_music_base_play

		lda	#APU_NULL
		sta	kt_apu_sfx_pulse_1_req
		sta	kt_apu_sfx_wave_req
		sta	kt_apu_sfx_noise_req
		sta	kt_apu_music_base_req
	: ; }

	rts
