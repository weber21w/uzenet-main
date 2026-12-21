.include	"sound.i"

.segment	"PR_SIDEA_CODE"

.if	.defined(OG_PAD)
	.res	5, $FF
.endif	; OG_PAD

; ----------------------------------------------------------------------
	.export kt_apu_music_base_tbl
	.export	kt_apu_music_base_tbl_01
	.export	kt_apu_music_base_tbl_02
	.export	kt_apu_music_base_tbl_03
	.export	kt_apu_music_base_tbl_04
	.export	kt_apu_music_base_tbl_05
	.export	kt_apu_music_base_tbl_06
	.export	kt_apu_music_base_tbl_07
	.export	kt_apu_music_base_tbl_08
	.export	kt_apu_music_base_tbl_09
	.export	kt_apu_music_base_tbl_0A
	.export	kt_apu_music_base_tbl_0B
	.export	kt_apu_music_base_tbl_0C
	.export	kt_apu_music_base_tbl_0D
	.export	kt_apu_music_base_tbl_0E
	.export	kt_apu_music_base_tbl_0F
	.export	kt_apu_music_base_tbl_10
	.export	kt_apu_music_base_tbl_11
	.export	kt_apu_music_base_tbl_12
	.export	kt_apu_music_base_tbl_13
	.export	kt_apu_music_base_tbl_14
kt_apu_music_base_tbl:
kt_apu_music_base_tbl_01:	.byte	(kt_apu_music_track_a-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_02:	.byte	(kt_apu_music_track_b-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_03:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_04:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_05:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_06:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_07:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_08:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_09:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_0A:	.byte	(kt_apu_music_track_c-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_0B:	.byte	(kt_apu_music_track_a-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_0C:	.byte	(kt_apu_music_track_a-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_0D:	.byte	(kt_apu_music_track_a-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_0E:	.byte	(kt_apu_music_track_a-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_0F:	.byte	(kt_apu_music_track_a-kt_apu_music_base_tbl)

kt_apu_music_base_tbl_10:	.byte	(kt_apu_music_track_d-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_11:	.byte	(kt_apu_music_track_d-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_12:	.byte	(kt_apu_music_track_e-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_13:	.byte	(kt_apu_music_track_d-kt_apu_music_base_tbl)
kt_apu_music_base_tbl_14:	.byte	(kt_apu_music_track_d-kt_apu_music_base_tbl)

kt_apu_music_track_a:
	.byte	(kt_apu_music_track_a_reset-kt_apu_music_track_a)
kt_apu_music_track_a_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_offsets_a_01-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_02-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_03-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	0

kt_apu_music_track_b:
	.byte	(kt_apu_music_track_b_reset-kt_apu_music_track_b)
kt_apu_music_track_b_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_offsets_a_04-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_05-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_06-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	0

kt_apu_music_track_c:
	.byte	(kt_apu_music_track_c_reset-kt_apu_music_track_c)
kt_apu_music_track_c_reset:
	.byte	kt_fds_sfx_wave_base::no_0A
	.byte	(kt_apu_music_offsets_a_07-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_08-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_09-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_08-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	(kt_apu_music_offsets_a_0A-KT_APU_MUSIC_OFFSET_BASE_A)
	.byte	0

kt_apu_music_track_d:
	.byte	(kt_apu_music_track_d_reset-kt_apu_music_track_d)
kt_apu_music_track_d_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_offsets_b_01-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_02-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_06-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_03-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_02-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_06-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_06-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_07-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	kt_fds_sfx_wave_base::no_02
	.byte	(kt_apu_music_offsets_b_04-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_05-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	0

kt_apu_music_track_e:
	.byte	(kt_apu_music_track_e_reset-kt_apu_music_track_e)
kt_apu_music_track_e_reset:
	.byte	kt_fds_sfx_wave_base::no_03
	.byte	(kt_apu_music_offsets_b_08-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	(kt_apu_music_offsets_b_09-KT_APU_MUSIC_OFFSET_BASE_B)
	.byte	0
; ----------------------------------------------------------------------
.if	.defined(OG_PAD)
	.byte	0
.endif	; OG_PAD
; ----------------------------------------------------------------------
        .export kt_apu_music_offsets_a
kt_apu_music_offsets_a:
kt_apu_music_offsets_a_00:
	.byte	kt_fds_note_lengths::group_a
	.addr	0
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_offsets_a_01:
	.byte	kt_fds_note_lengths::group_b
	.addr	LD460
	.byte	<(LD460_pulse_1-LD460)
	.byte	<(LD460_triangle-LD460)
	.byte	<(LD460_noise-LD460)
	.byte	<(LD460_wave-LD460)
	.byte	kt_fds_pulse_envelopes::env_b
	.byte	kt_fds_pulse_envelopes::env_b

kt_apu_music_offsets_a_02:
	.byte	kt_fds_note_lengths::group_b
	.addr	LD506
	.byte	<(LD506_pulse_1-LD506)
	.byte	<(LD506_triangle-LD506)
	.byte	<(LD506_noise-LD506)
	.byte	<(LD506_wave-LD506)
	.byte	kt_fds_pulse_envelopes::env_b
	.byte	kt_fds_pulse_envelopes::env_b

kt_apu_music_offsets_a_03:
	.byte	kt_fds_note_lengths::group_b
	.addr	LD5AC
	.byte	<(LD5AC_pulse_1-LD5AC)
	.byte	<(LD5AC_triangle-LD5AC)
	.byte	<(LD5AC_noise-LD5AC)
	.byte	<(LD5AC_wave-LD5AC)
	.byte	kt_fds_pulse_envelopes::env_b
	.byte	kt_fds_pulse_envelopes::env_b

kt_apu_music_offsets_a_04:
	.byte	kt_fds_note_lengths::group_a
	.addr	LD6A0
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	kt_fds_pulse_envelopes::env_e
	.byte	kt_fds_pulse_envelopes::env_e

kt_apu_music_offsets_a_05:
	.byte	kt_fds_note_lengths::group_a
	.addr	LD6AA
	.byte	<(LD6AA_pulse_1-LD6AA)
	.byte	<(LD6AA_triangle-LD6AA)
	.byte	<(LD6AA_noise-LD6AA)
	.byte	<(LD6AA_wave-LD6AA)
	.byte	kt_fds_pulse_envelopes::env_d
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_offsets_a_06:
	.byte	kt_fds_note_lengths::group_a
	.addr	LD73E
	.byte	<(LD73E_pulse_1-LD73E)
	.byte	<(LD73E_triangle-LD73E)
	.byte	<(LD73E_noise-LD73E)
	.byte	<(LD73E_wave-LD73E)
	.byte	kt_fds_pulse_envelopes::env_d
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_offsets_a_07:
	.byte	kt_fds_note_lengths::group_g
	.addr	LD771
	.byte	<(LD771_pulse_1-LD771)
	.byte	<(LD771_triangle-LD771)
	.byte	<(LD771_noise-LD771)
	.byte	<(LD771_wave-LD771)
	.byte	kt_fds_pulse_envelopes::env_i
	.byte	kt_fds_pulse_envelopes::env_i

kt_apu_music_offsets_a_08:
	.byte	kt_fds_note_lengths::group_g
	.addr	LD780
	.byte	<(LD780_pulse_1-LD780)
	.byte	<(LD780_triangle-LD780)
	.byte	<(LD780_noise-LD780)
	.byte	<(LD780_wave-LD780)
	.byte	kt_fds_pulse_envelopes::env_i
	.byte	kt_fds_pulse_envelopes::env_i

kt_apu_music_offsets_a_09:
	.byte	kt_fds_note_lengths::group_g
	.addr	LD80D
	.byte	<(LD80D_pulse_1-LD80D)
	.byte	<(LD80D_triangle-LD80D)
	.byte	<(LD80D_noise-LD80D)
	.byte	<(LD80D_wave-LD80D)
	.byte	kt_fds_pulse_envelopes::env_i
	.byte	kt_fds_pulse_envelopes::env_i

kt_apu_music_offsets_a_0A:
	.byte	kt_fds_note_lengths::group_g
	.addr	LD889
	.byte	<(LD889_pulse_1-LD889)
	.byte	<(LD889_triangle-LD889)
	.byte	<(LD889_noise-LD889)
	.byte	<(LD889_wave-LD889)
	.byte	kt_fds_pulse_envelopes::env_i
	.byte	kt_fds_pulse_envelopes::env_i

        .export kt_apu_music_offsets_b
kt_apu_music_offsets_b:
kt_apu_music_offsets_b_01:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD90C
	.byte	<(LD90C_pulse_1-LD90C)
	.byte	<(LD90C_triangle-LD90C)
	.byte	APU_NULL
	.byte	<(LD90C_wave-LD90C)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_offsets_b_02:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD962
	.byte	<(LD962_pulse_1-LD962)
	.byte	<(LD962_triangle-LD962)
	.byte	APU_NULL
	.byte	<(LD962_wave-LD962)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_offsets_b_03:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD9D6
	.byte	<(LD9D6_pulse_1-LD9D6)
	.byte	<(LD9D6_triangle-LD9D6)
	.byte	APU_NULL
	.byte	<(LD9D6_wave-LD9D6)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_offsets_b_04:
	.byte	kt_fds_note_lengths::group_c
	.addr	LDA41
	.byte	<(LDA41_pulse_1-LDA41)
	.byte	<(LDA41_triangle-LDA41)
	.byte	APU_NULL
	.byte	<(LDA41_wave-LDA41)
	.byte	kt_fds_pulse_envelopes::env_g
	.byte	kt_fds_pulse_envelopes::env_g

kt_apu_music_offsets_b_05:
	.byte	kt_fds_note_lengths::group_c
	.addr	LDAC9
	.byte	<(LDAC9_pulse_1-LDAC9)
	.byte	<(LDAC9_triangle-LDAC9)
	.byte	APU_NULL
	.byte	<(LDAC9_wave-LDAC9)
	.byte	kt_fds_pulse_envelopes::env_g
	.byte	kt_fds_pulse_envelopes::env_g

kt_apu_music_offsets_b_06:
	.byte	kt_fds_note_lengths::group_c
	.addr	LDB4F
	.byte	<(LDB4F_pulse_1-LDB4F)
	.byte	<(LDB4F_triangle-LDB4F)
	.byte	APU_NULL
	.byte	<(LDB4F_wave-LDB4F)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_offsets_b_07:
	.byte	kt_fds_note_lengths::group_c
	.addr	LDB9B
	.byte	<(LDB9B_pulse_1-LDB9B)
	.byte	<(LDB9B_triangle-LDB9B)
	.byte	APU_NULL
	.byte	<(LDB9B_wave-LDB9B)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_offsets_b_08:
	.byte	kt_fds_note_lengths::group_c
	.addr	LDC03
	.byte	APU_NULL
	.byte	<(LDC03_triangle-LDC03)
	.byte	<(LDC03_noise-LDC03)
	.byte	<(LDC03_wave-LDC03)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_offsets_b_09:
	.byte	kt_fds_note_lengths::group_c
	.addr	LDCA5
	.byte	APU_NULL
	.byte	<(LDCA5_triangle-LDCA5)
	.byte	<(LDCA5_noise-LDCA5)
	.byte	<(LDCA5_wave-LDCA5)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a
; ----------------------------------------------------------------------
	.export	LD460
LD460:
	.export	LD460_pulse_2
LD460_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarterdot
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_END

	.export	LD460_triangle
LD460_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarterdot
		.byte	KT_SND_NOTE_NULL

	.export	LD460_pulse_1
LD460_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::sixteenth
		.byte	kt_sound_notes::D6
		.byte	kt_sound_notes::Dx6
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx5
		.byte	kt_sound_notes::E5
		.byte	KT_SND_NOTE_NULL

	.export	LD460_noise
LD460_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|1

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|1

	.export	LD460_wave
LD460_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::none_b
		.byte	kt_sound_fds_notes::Dx4
		.byte	kt_sound_fds_notes::B4
		.byte	kt_sound_fds_notes::Dx4
		.byte	kt_sound_fds_notes::none_b
		.byte	kt_sound_fds_notes::Dx4
		.byte	kt_sound_fds_notes::none_b
		.byte	kt_sound_fds_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::F4
		.byte	kt_sound_fds_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_fds_notes::B4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_fds_notes::B4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::half
		.byte	kt_sound_fds_notes::F4
; ----------------------------------------------------------------------
	.export	LD506
LD506:
	.export	LD506_pulse_2
LD506_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarterdot
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_END

	.export	LD506_triangle
LD506_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarterdot
		.byte	KT_SND_NOTE_NULL

	.export	LD506_pulse_1
LD506_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::sixteenth
		.byte	kt_sound_notes::D6
		.byte	kt_sound_notes::Dx6
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_e
		.byte	kt_sound_notes::C6
		.byte	KT_SND_NOTE_NULL

	.export	LD506_noise
LD506_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|1

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|1

	.export	LD506_wave
LD506_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::F4
		.byte	kt_sound_fds_notes::D4
		.byte	kt_sound_fds_notes::B4
		.byte	kt_sound_fds_notes::D4
		.byte	kt_sound_fds_notes::F4
		.byte	kt_sound_fds_notes::D4
		.byte	kt_sound_fds_notes::B4
		.byte	kt_sound_fds_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::none_b
		.byte	kt_sound_fds_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_fds_notes::B4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_fds_notes::B4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::half
		.byte	kt_sound_fds_notes::none_b
; ----------------------------------------------------------------------
	.export	LD5AC
LD5AC:
	.export	LD5AC_pulse_2
LD5AC_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::C5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::E5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::sixteenth
		.byte	kt_sound_notes::E5
		.byte	kt_sound_notes::Fx5
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C5
		.byte	kt_sound_notes::Cx5
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::A5

	.byte	SND_TRACK_END

	.export	LD5AC_triangle
LD5AC_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Cx5

	.export	LD5AC_pulse_1
LD5AC_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3

	.export	LD5AC_noise
LD5AC_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	kt_fds_noises::none
		.byte	kt_fds_noises::noise_02
		.byte	kt_fds_noises::noise_00

	.export	LD5AC_wave
LD5AC_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::D4
		.byte	kt_sound_fds_notes::Ax3
		.byte	kt_sound_fds_notes::none_b
		.byte	kt_sound_fds_notes::Ax3
		.byte	kt_sound_fds_notes::D4
		.byte	kt_sound_fds_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_fds_notes::none_b

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_fds_notes::none_b

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_fds_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_fds_notes::none_b

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::D4
		.byte	kt_sound_fds_notes::B3
		.byte	kt_sound_fds_notes::none_b
		.byte	kt_sound_fds_notes::B3
		.byte	kt_sound_fds_notes::D4
		.byte	kt_sound_fds_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_fds_notes::none_b

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_fds_notes::none_b

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twelfth_c
		.byte	kt_sound_fds_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::twentyfourth_b
		.byte	kt_sound_fds_notes::none_b

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::eighth
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::sixteenth
		.byte	kt_sound_fds_notes::C4
		.byte	kt_sound_fds_notes::Ax3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::E4
		.byte	kt_sound_fds_notes::Dx4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_b::quarter
		.byte	kt_sound_fds_notes::none_b
		.byte	kt_sound_fds_notes::G3
; ----------------------------------------------------------------------
	.export	LD6A0
LD6A0:
	.export	LD6A0_pulse_2
LD6A0_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::E5

	.byte	SND_TRACK_END
; ----------------------------------------------------------------------
	.export	LD6AA
LD6AA:
	.export	LD6AA_pulse_2
LD6AA_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::Fx5
		.byte	kt_sound_notes::A5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_notes::C6

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_notes::B5
		.byte	kt_sound_notes::C6
		.byte	kt_sound_notes::Gx5
		.byte	kt_sound_notes::B5
		.byte	kt_sound_notes::Fx5
		.byte	kt_sound_notes::Gx5
		.byte	kt_sound_notes::E5
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::Fx5
		.byte	kt_sound_notes::A5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::halfdot
		.byte	kt_sound_notes::C6

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_END

	.export	LD6AA_triangle
LD6AA_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_sound_notes::A4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4

	.export	LD6AA_pulse_1
LD6AA_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Cx5

	.export	LD6AA_noise
LD6AA_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::halfdot
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.export	LD6AA_wave
LD6AA_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_fds_notes::F2
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_sound_fds_notes::D2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarterdot
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_fds_notes::F2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	kt_sound_fds_notes::F2
		.byte	kt_sound_fds_notes::F2
; ----------------------------------------------------------------------
	.export	LD73E
LD73E:
	.export	LD73E_pulse_2
LD73E_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::sixteenth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::E5
		.byte	kt_sound_notes::E5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	kt_sound_notes::A5

	.byte	SND_TRACK_END

	.export	LD73E_triangle
LD73E_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::whole
		.byte	kt_sound_notes::D4

	.export	LD73E_pulse_1
LD73E_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::whole
		.byte	kt_sound_notes::B3

	.export	LD73E_noise
LD73E_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.export	LD73E_wave
LD73E_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::half
		.byte	kt_sound_fds_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_a::whole
		.byte	kt_sound_fds_notes::Gx2
; ----------------------------------------------------------------------
	.export	LD771
LD771:
	.export	LD771_pulse_2
LD771_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_END

	.export	LD771_triangle
LD771_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL

	.export	LD771_pulse_1
LD771_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::G4

	.export	LD771_noise
LD771_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	kt_fds_noises::none

	.export	LD771_wave
LD771_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL
; ----------------------------------------------------------------------
	.export	LD780
LD780:
	.export	LD780_pulse_2
LD780_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_END

	.export	LD780_triangle
LD780_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::C4
		.byte	KT_SND_NOTE_NULL

	.export	LD780_pulse_1
LD780_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::none_c

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::E4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::B3

	.export	LD780_noise
LD780_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_fds_noises::noise_00
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_END

	.export	LD780_wave
LD780_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_fds_notes::B2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_fds_notes::F2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_fds_notes::B2
		.byte	KT_SND_NOTE_NULL
; ----------------------------------------------------------------------
	.export	LD80D
LD80D:
	.export	LD80D_pulse_2
LD80D_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::B4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::C5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_END

	.export	LD80D_triangle
LD80D_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.export	LD80D_pulse_1
LD80D_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Ax3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::Gx3
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::G3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Ax3

	.export	LD80D_noise
LD80D_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_fds_noises::noise_00
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_END

	.export	LD80D_wave
LD80D_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::Fx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_sound_fds_notes::E2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::C3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL
; ----------------------------------------------------------------------
	.export	LD889
LD889:
	.export	LD889_pulse_2
LD889_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::whole
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_END

	.export	LD889_triangle
LD889_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::whole
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::Dx3

	.export	LD889_pulse_1
LD889_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::E5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::C5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3

	.export	LD889_noise
LD889_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::eighth
		.byte	kt_fds_noises::noise_00

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::whole
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOTE_NULL

	.export	LD889_wave
LD889_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	kt_sound_fds_notes::Fx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Fx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Dx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::sixth_a
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::twelfth_b
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_g::quarter
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::G3
; ----------------------------------------------------------------------
	.export	LD90C
LD90C:
	.export	LD90C_pulse_2
LD90C_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::whole
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::none_c

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::Ax3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::G3
		.byte	kt_sound_notes::Gx3

	.byte	SND_TRACK_END

	.export	LD90C_triangle
LD90C_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::whole
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx3
		.byte	kt_sound_notes::A3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::Ax3
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::E3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.export	LD90C_pulse_1
LD90C_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::whole
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	kt_sound_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::F3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4

	.export	LD90C_wave
LD90C_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Ax3
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarterdot
		.byte	kt_sound_fds_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Ax3
; ----------------------------------------------------------------------
	.export	LD962
LD962:
	.export	LD962_pulse_2
LD962_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Ax2
		.byte	kt_sound_notes::B2
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::Gx2
		.byte	kt_sound_notes::A2
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::D3

	.byte	SND_TRACK_END

	.export	LD962_triangle
LD962_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G2
		.byte	kt_sound_notes::G2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F2
		.byte	kt_sound_notes::F2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx2
		.byte	kt_sound_notes::Gx2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.export	LD962_pulse_1
LD962_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::none_c
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::G3
		.byte	kt_sound_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::G3
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G3

	.export	LD962_wave
LD962_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::C4
		.byte	kt_sound_fds_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Ax3
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
; ----------------------------------------------------------------------
	.export	LD9D6
LD9D6:
	.export	LD9D6_pulse_2
LD9D6_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::Gx2
		.byte	kt_sound_notes::A2
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::Gx2
		.byte	kt_sound_notes::A2
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Ax2
		.byte	kt_sound_notes::B2
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::Gx2
		.byte	kt_sound_notes::A2

	.byte	SND_TRACK_END

	.export	LD9D6_triangle
LD9D6_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F2
		.byte	kt_sound_notes::F2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F2
		.byte	kt_sound_notes::F2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G2
		.byte	kt_sound_notes::G2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F2
		.byte	kt_sound_notes::F2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.export	LD9D6_pulse_1
LD9D6_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::G3
		.byte	kt_sound_notes::Gx3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4

	.export	LD9D6_wave
LD9D6_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Ax3
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarterdot
		.byte	kt_sound_fds_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Ax3
; ----------------------------------------------------------------------
	.export	LDA41
LDA41:
	.export	LDA41_pulse_2
LDA41_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D5
		.byte	kt_sound_notes::Cx5
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::none_d
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::E5
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_END

	.export	LDA41_triangle
LDA41_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Gx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Gx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::C4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::C4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::Ax3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax3
		.byte	kt_sound_notes::C4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::none_d
		.byte	KT_SND_NOTE_NULL

	.export	LDA41_pulse_1
LDA41_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::A3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::A3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::A3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::none_c
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::F4

	.export	LDA41_wave
LDA41_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::none_c
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::none_c
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::none_c
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::A3
		.byte	kt_sound_fds_notes::Gx3
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::A3
		.byte	kt_sound_fds_notes::Gx3
; ----------------------------------------------------------------------
	.export	LDAC9
LDAC9:
	.export	LDAC9_pulse_2
LDAC9_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D5
		.byte	kt_sound_notes::Cx5
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::none_d
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_END

	.export	LDAC9_triangle
LDAC9_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Gx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Gx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::C4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Gx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	KT_SND_NOTE_NULL

	.export	LDAC9_pulse_1
LDAC9_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::A3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::A3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::A3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Ax4

	.export	LDAC9_wave
LDAC9_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::none_c
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::none_c
		.byte	kt_sound_fds_notes::Fx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::none_c
		.byte	kt_sound_fds_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::F3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	KT_SND_NOTE_NULL
; ----------------------------------------------------------------------
	.export	LDB4F
LDB4F:
	.export	LDB4F_pulse_2
LDB4F_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Ax2
		.byte	kt_sound_notes::B2
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::G2
		.byte	kt_sound_notes::A2
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3

	.byte	SND_TRACK_END

	.export	LDB4F_triangle
LDB4F_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G2
		.byte	kt_sound_notes::G2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F2
		.byte	kt_sound_notes::F2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.export	LDB4F_pulse_1
LDB4F_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::Fx4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Ax4

	.export	LDB4F_wave
LDB4F_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::Fx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL
; ----------------------------------------------------------------------
	.export	LDB9B
LDB9B:
	.export	LDB9B_pulse_2
LDB9B_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Ax2
		.byte	kt_sound_notes::B2
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::Gx2
		.byte	kt_sound_notes::A2
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::D3
		.byte	kt_sound_notes::Dx3

	.byte	SND_TRACK_END

	.export	LDB9B_triangle
LDB9B_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G2
		.byte	kt_sound_notes::G2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F2
		.byte	kt_sound_notes::F2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_b
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.export	LDB9B_pulse_1
LDB9B_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::E3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::Fx4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Ax4

	.export	LDB9B_wave
LDB9B_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::Dx2
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::Fx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::F2
		.byte	kt_sound_fds_notes::Gx2
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::whole
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL
; ----------------------------------------------------------------------
	.export	LDC03
LDC03:
	.export	LDC03_pulse_2
LDC03_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Fx3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Fx3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Cx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_END

	.export	LDC03_triangle
LDC03_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::D4

	.export	LDC03_noise
LDC03_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.export	LDC03_wave
LDC03_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_fds_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_fds_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::halfdot
		.byte	kt_sound_fds_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_fds_notes::B2
; ----------------------------------------------------------------------
	.export	LDCA5
LDCA5:
	.export	LDCA5_pulse_2
LDCA5_pulse_2:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_END

	.export	LDCA5_triangle
LDCA5_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C4

	.export	LDCA5_noise
LDCA5_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_fds_noises::noise_01

	.export	LDCA5_wave
LDCA5_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::C3
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::C3
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	kt_sound_fds_notes::C3
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::C3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	kt_sound_fds_notes::Dx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixth_a
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::twelfth_b
		.byte	kt_sound_fds_notes::E3
