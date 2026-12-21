.include	"sound.i"

.linecont	+

.segment	"PRG_SOUND_B_B_CODE"

kt_apu_music_sec_tbl:
	.assert	(kt_apu_music_sec_tbl=kt_apu_music_base_tbl_02)\
	,error\
	,"kt_apu_music_sec_tbl mis-aligned"

kt_apu_music_sec_tbl_02:	.byte	<(kt_apu_music_b_track_a-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_03:	.byte	<(kt_apu_music_b_track_a-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_04:	.byte	<(kt_apu_music_b_track_c-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_05:	.byte	<(kt_apu_music_b_track_b-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_06:	.byte	<(kt_apu_music_b_track_a-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_07:	.byte	<(kt_apu_music_b_track_d-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_08:	.byte	<(kt_apu_music_b_track_e-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_09:	.byte	<(kt_apu_music_b_track_f-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_0A:	.byte	<(kt_apu_music_b_track_g-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_0B:	.byte	<(kt_apu_music_b_track_h-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_0C:	.byte	<(kt_apu_music_b_track_a-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_0D:	.byte	<(kt_apu_music_b_track_a-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_0E:	.byte	<(kt_apu_music_b_track_a-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_0F:	.byte	<(kt_apu_music_b_track_a-kt_apu_music_base_tbl)

kt_apu_music_sec_tbl_10:	.byte	<(kt_apu_music_b_track_i-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_11:	.byte	<(kt_apu_music_b_track_j-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_12:	.byte	<(kt_apu_music_b_track_j-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_13:	.byte	<(kt_apu_music_b_track_k-kt_apu_music_base_tbl)
kt_apu_music_sec_tbl_14:	.byte	<(kt_apu_music_b_track_i-kt_apu_music_base_tbl)

kt_apu_music_b_track_a:
	.byte	<(kt_apu_music_b_track_a_reset-kt_apu_music_b_track_a)
kt_apu_music_b_track_a_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_00-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

kt_apu_music_b_track_b:
	.byte	<(kt_apu_music_b_track_b_reset-kt_apu_music_b_track_b)
kt_apu_music_b_track_b_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_01-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

kt_apu_music_b_track_c:
	.byte	<(kt_apu_music_b_track_c_reset-kt_apu_music_b_track_c)
kt_apu_music_b_track_c_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_02-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

kt_apu_music_b_track_d:
	.byte	<(kt_apu_music_b_track_d_reset-kt_apu_music_b_track_d)
kt_apu_music_b_track_d_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_03-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

kt_apu_music_b_track_e:
	.byte	<(kt_apu_music_b_track_e_reset-kt_apu_music_b_track_e)
kt_apu_music_b_track_e_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_04-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

kt_apu_music_b_track_f:
	.byte	<(kt_apu_music_b_track_f_reset-kt_apu_music_b_track_f)
kt_apu_music_b_track_f_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_05-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

kt_apu_music_b_track_g:
	.byte	<(kt_apu_music_b_track_g_reset-kt_apu_music_b_track_g)
kt_apu_music_b_track_g_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_06-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

kt_apu_music_b_track_h:
	.byte	<(kt_apu_music_b_track_h_reset-kt_apu_music_b_track_h)
kt_apu_music_b_track_h_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_a_07-KT_APU_MUSIC_OFFSET_B_A)
	.byte	0

; ------
kt_apu_music_b_track_i:
	.byte	<(kt_apu_music_b_track_i_reset-kt_apu_music_b_track_i)
kt_apu_music_b_track_i_reset:
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_b_00-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_01-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_05-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_02-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_01-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_05-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_05-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_06-KT_APU_MUSIC_OFFSET_B_B)

	.byte	kt_fds_sfx_wave_base::no_02
	.byte	(kt_apu_music_b_offsets_b_03-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_04-KT_APU_MUSIC_OFFSET_B_B)
	.byte	0

kt_apu_music_b_track_j:
	.byte	<(kt_apu_music_b_track_j_reset-kt_apu_music_b_track_j)
	.byte	kt_fds_sfx_wave_base::no_01
	.byte	(kt_apu_music_b_offsets_b_07-KT_APU_MUSIC_OFFSET_B_B)
kt_apu_music_b_track_j_reset:
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_09-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0A-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0B-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0C-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0B-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0D-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_09-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0A-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0E-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0E-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_09-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0A-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0B-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0C-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0B-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0D-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_09-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_08-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0A-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0E-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0E-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0B-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0C-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0B-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_0D-KT_APU_MUSIC_OFFSET_B_B)
	.byte	0

kt_apu_music_b_track_k:
	.byte	<(kt_apu_music_b_track_k_reset-kt_apu_music_b_track_k)
kt_apu_music_b_track_k_reset:
	.byte	kt_fds_sfx_wave_base::no_0A
	.byte	(kt_apu_music_b_offsets_b_0F-KT_APU_MUSIC_OFFSET_B_B)
	.byte	(kt_apu_music_b_offsets_b_10-KT_APU_MUSIC_OFFSET_B_B)
	.byte	0
; ----------------------------------------------------------------------
	.export	kt_apu_music_b_offsets_a
kt_apu_music_b_offsets_a:
kt_apu_music_b_offsets_a_00:
	.byte	kt_fds_note_lengths::group_f
	.addr	LD4BC
	.byte	<(LD4BC_pulse_1-LD4BC)
	.byte	<(LD4BC_triangle-LD4BC)
	.byte	APU_NULL
	.byte	<(LD4BC_wave-LD4BC)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_a_01:
	.byte	kt_fds_note_lengths::group_f
	.addr	LD51A
	.byte	<(LD51A_pulse_1-LD51A)
	.byte	<(LD51A_triangle-LD51A)
	.byte	APU_NULL
	.byte	<(LD51A_wave-LD51A)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_a_02:
	.byte	kt_fds_note_lengths::group_f
	.addr	LD570
	.byte	<(LD570_pulse_1-LD570)
	.byte	<(LD570_triangle-LD570)
	.byte	APU_NULL
	.byte	<(LD570_wave-LD570)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_a_03:
	.byte	kt_fds_note_lengths::group_e
	.addr	LD5B0
	.byte	<(LD5B0_pulse_1-LD5B0)
	.byte	<(LD5B0_triangle-LD5B0)
	.byte	APU_NULL
	.byte	<(LD5B0_wave-LD5B0)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_a_04:
	.byte	kt_fds_note_lengths::group_e
	.addr	LD5F9
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	<(LD5F9_wave-LD5F9)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_a_05:
	.byte	kt_fds_note_lengths::group_e
	.addr	LD610
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	kt_fds_pulse_envelopes::env_h
	.byte	kt_fds_pulse_envelopes::env_h

kt_apu_music_b_offsets_a_06:
	.byte	kt_fds_note_lengths::group_e
	.addr	LD61C
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	<(LD61C_wave-LD61C)
	.byte	kt_fds_pulse_envelopes::env_e
	.byte	kt_fds_pulse_envelopes::env_e

kt_apu_music_b_offsets_a_07:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD63D
	.byte	APU_NULL
	.byte	<(LD63D_triangle-LD63D)
	.byte	APU_NULL
	.byte	<(LD63D_wave-LD63D)
	.byte	kt_fds_pulse_envelopes::env_i
	.byte	kt_fds_pulse_envelopes::env_i
; --------
	.export	kt_apu_music_b_offsets_b
kt_apu_music_b_offsets_b:
kt_apu_music_b_offsets_b_00:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD660
	.byte	<(LD660_pulse_1-LD660)
	.byte	<(LD660_triangle-LD660)
	.byte	APU_NULL
	.byte	<(LD660_wave-LD660)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_b_offsets_b_01:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD6B6
	.byte	<(LD6B6_pulse_1-LD6B6)
	.byte	<(LD6B6_triangle-LD6B6)
	.byte	APU_NULL
	.byte	<(LD6B6_wave-LD6B6)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_b_offsets_b_02:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD72A
	.byte	<(LD72A_pulse_1-LD72A)
	.byte	<(LD72A_triangle-LD72A)
	.byte	APU_NULL
	.byte	<(LD72A_wave-LD72A)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_b_offsets_b_03:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD795
	.byte	<(LD795_pulse_1-LD795)
	.byte	<(LD795_triangle-LD795)
	.byte	APU_NULL
	.byte	<(LD795_wave-LD795)
	.byte	kt_fds_pulse_envelopes::env_g
	.byte	kt_fds_pulse_envelopes::env_g

kt_apu_music_b_offsets_b_04:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD81D
	.byte	<(LD81D_pulse_1-LD81D)
	.byte	<(LD81D_triangle-LD81D)
	.byte	APU_NULL
	.byte	<(LD81D_wave-LD81D)
	.byte	kt_fds_pulse_envelopes::env_g
	.byte	kt_fds_pulse_envelopes::env_g

kt_apu_music_b_offsets_b_05:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD8A3
	.byte	<(LD8A3_pulse_1-LD8A3)
	.byte	<(LD8A3_triangle-LD8A3)
	.byte	APU_NULL
	.byte	<(LD8A3_wave-LD8A3)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_b_offsets_b_06:
	.byte	kt_fds_note_lengths::group_c
	.addr	LD8EF
	.byte	<(LD8EF_pulse_1-LD8EF)
	.byte	<(LD8EF_triangle-LD8EF)
	.byte	APU_NULL
	.byte	<(LD8EF_wave-LD8EF)
	.byte	kt_fds_pulse_envelopes::env_j
	.byte	kt_fds_pulse_envelopes::env_j

kt_apu_music_b_offsets_b_07:
	.byte	kt_fds_note_lengths::group_d
	.addr	LD957
	.byte	APU_NULL
	.byte	<(LD957_triangle-LD957)
	.byte	APU_NULL
	.byte	APU_NULL
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_08:
	.byte	kt_fds_note_lengths::group_d
	.addr	LD963
	.byte	<(LD963_pulse_1-LD963)
	.byte	<(LD963_triangle-LD963)
	.byte	<(LD963_noise-LD963)
	.byte	<(LD963_wave-LD963)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_09:
	.byte	kt_fds_note_lengths::group_d
	.addr	LD9E3
	.byte	<(LD9E3_pulse_1-LD9E3)
	.byte	<(LD9E3_triangle-LD9E3)
	.byte	<(LD9E3_noise-LD9E3)
	.byte	<(LD9E3_wave-LD9E3)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_0A:
	.byte	kt_fds_note_lengths::group_d
	.addr	LDA14
	.byte	<(LDA14_pulse_1-LDA14)
	.byte	<(LDA14_triangle-LDA14)
	.byte	<(LDA14_noise-LDA14)
	.byte	<(LDA14_wave-LDA14)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_0B:
	.byte	kt_fds_note_lengths::group_d
	.addr	LDA42
	.byte	<(LDA42_pulse_1-LDA42)
	.byte	<(LDA42_triangle-LDA42)
	.byte	<(LDA42_noise-LDA42)
	.byte	<(LDA42_wave-LDA42)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_0C:
	.byte	kt_fds_note_lengths::group_d
	.addr	LDACD
	.byte	<(LDACD_pulse_1-LDACD)
	.byte	<(LDACD_triangle-LDACD)
	.byte	<(LDACD_noise-LDACD)
	.byte	<(LDACD_wave-LDACD)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_0D:
	.byte	kt_fds_note_lengths::group_d
	.addr	LDAFD
	.byte	<(LDAFD_pulse_1-LDAFD)
	.byte	<(LDAFD_triangle-LDAFD)
	.byte	<(LDAFD_noise-LDAFD)
	.byte	<(LDAFD_wave-LDAFD)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_0E:
	.byte	kt_fds_note_lengths::group_d
	.addr	LDB6F
	.byte	<(LDB6F_pulse_1-LDB6F)
	.byte	<(LDB6F_triangle-LDB6F)
	.byte	<(LDB6F_noise-LDB6F)
	.byte	<(LDB6F_wave-LDB6F)
	.byte	kt_fds_pulse_envelopes::env_a
	.byte	kt_fds_pulse_envelopes::env_a

kt_apu_music_b_offsets_b_0F:
	.byte	kt_fds_note_lengths::group_e
	.addr	LDC03
	.byte	<(LDC03_pulse_1-LDC03)
	.byte	<(LDC03_triangle-LDC03)
	.byte	<(LDC03_noise-LDC03)
	.byte	<(LDC03_wave-LDC03)
	.byte	kt_fds_pulse_envelopes::env_k
	.byte	kt_fds_pulse_envelopes::env_k

kt_apu_music_b_offsets_b_10:
	.byte	kt_fds_note_lengths::group_e
	.addr	LDCF5
	.byte	<(LDCF5_pulse_1-LDCF5)
	.byte	<(LDCF5_triangle-LDCF5)
	.byte	<(LDCF5_noise-LDCF5)
	.byte	<(LDCF5_wave-LDCF5)
	.byte	kt_fds_pulse_envelopes::env_k
	.byte	kt_fds_pulse_envelopes::env_k
; ----------------------------------------------------------------------
LD4BC:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::half
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_b
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_c
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_notes::F4

	.byte	APU_NULL

LD4BC_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::half
		.byte	kt_sound_notes::Gx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::G3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_b
		.byte	kt_sound_notes::G3
		.byte	kt_sound_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_c
		.byte	kt_sound_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_notes::B3

LD4BC_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::half
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::half
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_b
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_c
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_notes::D4

LD4BC_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::half
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_fds_notes::Gx2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_b
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixth_c
		.byte	kt_sound_fds_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_fds_notes::D2

LD51A:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_notes::A4

	.byte	APU_NULL

LD51A_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::Cx4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Cx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_notes::F4

LD51A_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::halfdot
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::half
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Fx3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::E3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_notes::Fx3

LD51A_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_fds_notes::Ax2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_fds_notes::Ax2
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Gx2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::whole
		.byte	kt_sound_fds_notes::none_d

LD570:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::halfdot
		.byte	kt_sound_notes::Cx5

	.byte	APU_NULL

LD570_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::halfdot
		.byte	kt_sound_notes::Ax4

LD570_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::half
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::halfdot
		.byte	kt_sound_notes::Cx5

LD570_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_a
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::twelfth_b
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::quarter
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::eighth
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_f::halfdot
		.byte	kt_sound_fds_notes::D2

LD5B0:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::Cx5
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::halfdot
		.byte	kt_sound_notes::Cx5

	.byte	APU_NULL

LD5B0_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::halfdot
		.byte	kt_sound_notes::F4

LD5B0_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::halfdot
		.byte	kt_sound_notes::Ax4

LD5B0_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::D2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::B1

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_fds_notes::A1
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_fds_notes::B1

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::halfdot
		.byte	kt_sound_fds_notes::A1

LD5F9:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_notes::D4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Cx5
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::half
		.byte	kt_sound_notes::Cx5

	.byte	APU_NULL

LD5F9_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::Cx3
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::F2
		.byte	kt_sound_fds_notes::D2
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::F2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::half
		.byte	kt_sound_fds_notes::D2

LD610:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::half
		.byte	kt_sound_notes::E5

	.byte	APU_NULL

LD61C:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::Cx3
		.byte	kt_sound_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_notes::G2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::none_b
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C2
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LD61C_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::D3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_fds_notes::Dx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_a
		.byte	kt_sound_fds_notes::E3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::twelfth_b
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::A2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighthdot
		.byte	kt_sound_fds_notes::Gx2

LD63D:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	kt_sound_notes::D5
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LD63D_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::half
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

LD63D_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::sixteenth
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::eighth
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::halfdot
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_c::quarter
		.byte	KT_SND_NOTE_NULL

LD660:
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

	.byte	APU_NULL

LD660_triangle:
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

LD660_pulse_1:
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

LD660_wave:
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

LD6B6:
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

	.byte	APU_NULL

LD6B6_triangle:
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

LD6B6_pulse_1:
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

LD6B6_wave:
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

LD72A:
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

	.byte	APU_NULL

LD72A_triangle:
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

LD72A_pulse_1:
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

LD72A_wave:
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

LD795:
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

	.byte	APU_NULL

LD795_triangle:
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

LD795_pulse_1:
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

LD795_wave:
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

LD81D:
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

	.byte	APU_NULL

LD81D_triangle:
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

LD81D_pulse_1:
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

LD81D_wave:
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

LD8A3:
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

	.byte	APU_NULL

LD8A3_triangle:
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

LD8A3_pulse_1:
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

LD8A3_wave:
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

LD8EF:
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

	.byte	APU_NULL

LD8EF_triangle:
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

LD8EF_pulse_1:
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

LD8EF_wave:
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

LD957:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LD957_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::none_a

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::E5
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::B3

LD963:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::C4

	.byte	APU_NULL

LD963_triangle:
	.byte	APU_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighthdot
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Dx4

LD963_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::C4

LD963_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

LD963_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::F2
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::Ax2
		.byte	kt_sound_fds_notes::Ax2
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Dx3

LD9E3:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LD9E3_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::none_a

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::E5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4

LD9E3_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL

LD9E3_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

LD9E3_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::Dx3
		.byte	kt_sound_fds_notes::Cx3
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::B2
		.byte	KT_SND_NOTE_NULL

LDA14:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::A3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Gx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LDA14_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::none_a

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::A5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::E5
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::B3

LDA14_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

LDA14_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	kt_fds_noises::none

LDA14_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::Dx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::Dx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

LDA42:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::D5
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::D5
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::D5
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighthdot
		.byte	kt_sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_notes::E5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Fx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::D5
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::D5

	.byte	APU_NULL

LDA42_triangle:
	.byte	APU_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx3

LDA42_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Gx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Gx4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4

LDA42_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

LDA42_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Ax2
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::B2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::Ax2
		.byte	kt_sound_fds_notes::B2
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighthdot
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_fds_notes::Ax2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::Gx2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Ax2
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::E2
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_fds_notes::Gx2
		.byte	kt_sound_fds_notes::Gx2

LDACD:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::D5
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	kt_sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LDACD_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::Cx4

LDACD_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4

LDACD_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

LDACD_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::F2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL

LDAFD:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::whole
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Gx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LDAFD_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Ax3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::whole
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::none_a

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::E5

LDAFD_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL

LDAFD_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	kt_fds_noises::none

LDAFD_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::F2
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::whole
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::D2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

LDB6F:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

	.byte	APU_NULL

LDB6F_triangle:
	.byte	APU_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::C4
		.byte	kt_sound_notes::B3
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_notes::B3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::Gx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::Dx4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

LDB6F_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::whole
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

LDB6F_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	kt_fds_noises::none
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::sixteenth
		.byte	KT_SND_NOISE_ENV_SWAP|0
		.byte	KT_SND_NOISE_ENV_SWAP|0

LDB6F_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Gx2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::E2
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarterdot
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::none_d
		.byte	kt_sound_fds_notes::Gx2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::quarter
		.byte	kt_sound_fds_notes::C2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::eighth
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::E2
		.byte	kt_sound_fds_notes::B1
		.byte	kt_sound_fds_notes::C2
		.byte	kt_sound_fds_notes::D2
		.byte	kt_sound_fds_notes::E2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_d::half
		.byte	KT_SND_NOTE_NULL

LDC03:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::E4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::E4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::halfdot
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Fx4
		.byte	kt_sound_notes::G4

	.byte	APU_NULL

LDC03_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::D4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::B4
		.byte	KT_SND_NOTE_NULL

LDC03_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::B3
		.byte	kt_sound_notes::Fx3
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::A3
		.byte	kt_sound_notes::Gx3
		.byte	kt_sound_notes::Gx3

LDC03_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

LDC03_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::A3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::A3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::Ax3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::D3
		.byte	kt_sound_fds_notes::Cx3

LDCF5:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::C5
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Cx5
		.byte	kt_sound_notes::C5
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighthdot
		.byte	kt_sound_notes::Gx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_notes::G5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Fx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Ax4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_notes::D5
		.byte	kt_sound_notes::Dx5
		.byte	kt_sound_notes::E5
		.byte	kt_sound_notes::C5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Cx5

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::F4
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::A4

	.byte	APU_NULL

LDCF5_triangle:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::G4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::Ax4
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::none_d
		.byte	kt_sound_notes::none_d

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::B4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighthdot
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_notes::Gx4
		.byte	kt_sound_notes::A4
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Fx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::F4
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Cx4
		.byte	kt_sound_notes::C4
		.byte	KT_SND_NOTE_NULL

LDCF5_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Dx4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	KT_SND_NOTE_NULL
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::G4
		.byte	kt_sound_notes::D4
		.byte	kt_sound_notes::Gx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::C4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::half
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_notes::Ax4
		.byte	kt_sound_notes::Fx4
		.byte	kt_sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_notes::Fx3
		.byte	KT_SND_NOTE_NULL

LDCF5_noise:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::none
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::none
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::none
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::none

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_fds_noises::noise_01

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::noise_01
		.byte	kt_fds_noises::none

LDCF5_wave:
	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Gx3
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::Fx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::E3
		.byte	kt_sound_fds_notes::F3
		.byte	kt_sound_fds_notes::E3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighthdot
		.byte	kt_sound_fds_notes::A2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::sixteenth
		.byte	kt_sound_fds_notes::Ax2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_fds_notes::B2

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::G3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::half
		.byte	kt_sound_fds_notes::Dx3

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::eighth
		.byte	kt_sound_fds_notes::E3
		.byte	KT_SND_NOTE_NULL

	.byte	SND_TRACK_NOTE_LEN|kt_fds_note_lengths_e::quarter
		.byte	kt_sound_fds_notes::G3
		.byte	kt_sound_fds_notes::Gx3
		.byte	KT_SND_NOTE_NULL
