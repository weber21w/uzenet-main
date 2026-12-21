.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"const.i"
.include	"sound.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
        .export kt_apu_wave_samples
        .export kt_apu_wave_sample_a, kt_apu_wave_sample_a_end
        .export kt_apu_wave_sample_b
        .export kt_apu_wave_sample_c
        .export kt_apu_wave_sample_d
        .export kt_apu_wave_sample_e
        .export kt_apu_wave_sample_f
        .export kt_apu_wave_sample_g
kt_apu_wave_samples:
kt_apu_wave_sample_a:
	.byte	$00
	.byte	$01
	.byte	$02
	.byte	$03
	.byte	$04
	.byte	$06
	.byte	$07
	.byte	$09
	.byte	$0B
	.byte	$0E
	.byte	$10
	.byte	$13
	.byte	$18
	.byte	$20
	.byte	$2B
	.byte	$34
	.byte	$3C
	.byte	$3F
	.byte	$3F
	.byte	$3E
	.byte	$3D
	.byte	$3A
	.byte	$36
	.byte	$32
	.byte	$2F
	.byte	$2C
	.byte	$29
	.byte	$26
	.byte	$24
	.byte	$21
	.byte	$1E
	.byte	$18
kt_apu_wave_sample_a_end:

kt_apu_wave_sample_b:
	.byte	$00
	.byte	$01
	.byte	$2C
	.byte	$2E
	.byte	$27
	.byte	$27
	.byte	$2B
	.byte	$2A
	.byte	$28
	.byte	$25
	.byte	$29
	.byte	$2F
	.byte	$2D
	.byte	$2C
	.byte	$2A
	.byte	$22
	.byte	$24
	.byte	$34
	.byte	$3F
	.byte	$31
	.byte	$2D
	.byte	$3A
	.byte	$3B
	.byte	$27
	.byte	$12
	.byte	$0A
	.byte	$1F
	.byte	$2C
	.byte	$27
	.byte	$23
	.byte	$28
	.byte	$22

kt_apu_wave_sample_c:
	.byte	$00
	.byte	$02
	.byte	$04
	.byte	$06
	.byte	$08
	.byte	$0A
	.byte	$0C
	.byte	$0E
	.byte	$10
	.byte	$12
	.byte	$14
	.byte	$16
	.byte	$18
	.byte	$1A
	.byte	$1C
	.byte	$1E
	.byte	$20
	.byte	$22
	.byte	$24
	.byte	$26
	.byte	$28
	.byte	$2A
	.byte	$2C
	.byte	$2E
	.byte	$30
	.byte	$32
	.byte	$34
	.byte	$36
	.byte	$38
	.byte	$3A
	.byte	$3C
	.byte	$3E

kt_apu_wave_sample_d:
	.byte	$00
	.byte	$02
	.byte	$06
	.byte	$07
	.byte	$08
	.byte	$06
	.byte	$05
	.byte	$05
	.byte	$0A
	.byte	$11
	.byte	$16
	.byte	$11
	.byte	$0C
	.byte	$0A
	.byte	$0B
	.byte	$10
	.byte	$17
	.byte	$1D
	.byte	$24
	.byte	$36
	.byte	$3F
	.byte	$3A
	.byte	$32
	.byte	$2C
	.byte	$27
	.byte	$25
	.byte	$22
	.byte	$1E
	.byte	$1C
	.byte	$1E
	.byte	$25
	.byte	$25

kt_apu_wave_sample_e:
	.byte	$00
	.byte	$10
	.byte	$1F
	.byte	$3A
	.byte	$3A
	.byte	$2B
	.byte	$2E
	.byte	$37
	.byte	$3C
	.byte	$3C
	.byte	$3D
	.byte	$3E
	.byte	$2E
	.byte	$25
	.byte	$33
	.byte	$37
	.byte	$28
	.byte	$10
	.byte	$13
	.byte	$28
	.byte	$22
	.byte	$05
	.byte	$03
	.byte	$3E
	.byte	$16
	.byte	$09
	.byte	$00
	.byte	$00
	.byte	$0B
	.byte	$0B
	.byte	$00
	.byte	$02

kt_apu_wave_sample_f:
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$04
	.byte	$06
	.byte	$08
	.byte	$09
	.byte	$0A
	.byte	$10
	.byte	$14
	.byte	$18
	.byte	$18
	.byte	$18
	.byte	$17
	.byte	$18
	.byte	$19
	.byte	$19
	.byte	$1D
	.byte	$1F
	.byte	$1D
	.byte	$1A
	.byte	$19
	.byte	$17
	.byte	$1A
	.byte	$1D
	.byte	$1E
	.byte	$21
	.byte	$23
	.byte	$30
	.byte	$37
	.byte	$3B
	.byte	$3D

kt_apu_wave_sample_g:
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$00
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
	.byte	$3E
; ----------------------------------------------------------------------
        .export kt_apu_wave_mod_data
        .export kt_apu_wave_mod_data_a, kt_apu_wave_mod_data_a_end
        .export kt_apu_wave_mod_data_b
        .export kt_apu_wave_mod_data_c
        .export kt_apu_wave_mod_data_d
kt_apu_wave_mod_data:
kt_apu_wave_mod_data_a:
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
kt_apu_wave_mod_data_a_end:

kt_apu_wave_mod_data_b:
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(7<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(7<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(1<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(0<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(1<<0)

kt_apu_wave_mod_data_c:
	.byte	(3<<BITS_IN_NIBBLE)|(3<<0)
	.byte	(3<<BITS_IN_NIBBLE)|(3<<0)
	.byte	(3<<BITS_IN_NIBBLE)|(3<<0)
	.byte	(3<<BITS_IN_NIBBLE)|(3<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(5<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(5<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(5<<0)
	.byte	(5<<BITS_IN_NIBBLE)|(5<<0)

kt_apu_wave_mod_data_d:
	.byte	(7<<BITS_IN_NIBBLE)|(7<<0)
	.byte	(7<<BITS_IN_NIBBLE)|(7<<0)
	.byte	(7<<BITS_IN_NIBBLE)|(7<<0)
	.byte	(7<<BITS_IN_NIBBLE)|(7<<0)
	.byte	(1<<BITS_IN_NIBBLE)|(1<<0)
	.byte	(1<<BITS_IN_NIBBLE)|(1<<0)
	.byte	(1<<BITS_IN_NIBBLE)|(1<<0)
	.byte	(1<<BITS_IN_NIBBLE)|(1<<0)
; ----------------------------------------------------------------------
        .export kt_apu_wave_env_tbl
        .export kt_apu_wave_env_tbl_00
        .export kt_apu_wave_env_tbl_32_24_smed
        .export kt_apu_wave_env_tbl_40_32_long
        .export kt_apu_wave_env_tbl_16_24_smed
        .export kt_apu_wave_env_tbl_16_24_smed_b
        .export kt_apu_wave_env_tbl_32_8_long
        .export kt_apu_wave_env_tbl_32_1_short
        .export kt_apu_wave_env_tbl_32_20_lmed
        .export kt_apu_wave_env_tbl_32_8_short
        .export kt_apu_wave_env_tbl_24_20_short
        .export kt_apu_wave_env_tbl_32_24_smed_b
kt_apu_wave_env_tbl:
kt_apu_wave_env_tbl_00:
	.byte	0, fds_snd_vol_env::off|0
	.byte	0

kt_apu_wave_env_tbl_32_24_smed:
	.byte	0, fds_snd_vol_env::off|32
	.byte	2, fds_snd_vol_env::on|24
	.byte	0

kt_apu_wave_env_tbl_40_32_long:
	.byte	0, fds_snd_vol_env::off|40
	.byte	8, fds_snd_vol_env::on|32
	.byte	0

kt_apu_wave_env_tbl_16_24_smed:
	.byte	0, fds_snd_vol_env::off|16
	.byte	2, fds_snd_vol_env::on|24
	.byte	0

kt_apu_wave_env_tbl_16_24_smed_b:
	.byte	0, fds_snd_vol_env::off|16
	.byte	2, fds_snd_vol_env::on|24
	.byte	0

kt_apu_wave_env_tbl_32_8_long:
	.byte	0, fds_snd_vol_env::off|32
	.byte	8, fds_snd_vol_env::on|8
	.byte	0

kt_apu_wave_env_tbl_32_1_short:
	.byte	0, fds_snd_vol_env::off|32
	.byte	1, fds_snd_vol_env::on|1
	.byte	0

kt_apu_wave_env_tbl_32_20_lmed:
	.byte	0, fds_snd_vol_env::off|32
	.byte	4, fds_snd_vol_env::on|20
	.byte	0

kt_apu_wave_env_tbl_32_8_short:
	.byte	0, fds_snd_vol_env::off|32
	.byte	1, fds_snd_vol_env::on|8
	.byte	0

kt_apu_wave_env_tbl_24_20_short:
	.byte	0, fds_snd_vol_env::off|24
	.byte	1, fds_snd_vol_env::on|20
	.byte	0

kt_apu_wave_env_tbl_32_24_smed_b:
	.byte	0, fds_snd_vol_env::off|32
	.byte	2, fds_snd_vol_env::on|24
	.byte	0
; ----------------------------------------------------------------------
        .export kt_apu_wave_mod_tbl
        .export kt_apu_wave_mod_a
        .export kt_apu_wave_mod_b
        .export kt_apu_wave_mod_c
        .export kt_apu_wave_mod_d
        .export kt_apu_wave_mod_e
        .export kt_apu_wave_mod_f
kt_apu_wave_mod_tbl:
kt_apu_wave_mod_a:
	.byte	0, fds_snd_mod_env::on|0
        .word   $00

	.byte	0

kt_apu_wave_mod_b:
	.byte	0, fds_snd_mod_env::on|0
        .word   $00

	.byte   16, fds_snd_mod_env::off|fds_snd_mod_env::inc|32
        .word   $10

	.byte	0

kt_apu_wave_mod_c:
	.byte	0, fds_snd_mod_env::on|16
        .word   $80

	.byte	5, fds_snd_mod_env::off|fds_snd_mod_env::inc|56
        .word   $40

	.byte	0

kt_apu_wave_mod_d:
	.byte	0, fds_snd_mod_env::on|24
        .word   $C0

	.byte	0

kt_apu_wave_mod_e:
	.byte	0, fds_snd_mod_env::on|16
        .word   $80

	.byte	1, fds_snd_mod_env::off|fds_snd_mod_env::inc|16
        .word   $80

	.byte	0

kt_apu_wave_mod_f:
	.byte	0, fds_snd_mod_env::on|16
        .word   $80

	.byte	1, fds_snd_mod_env::off|40
        .word   $80

	.byte	0
; ----------------------------------------------------------------------
        .export kt_apu_wave_note_tbl
        .export kt_apu_wave_note_tbl_a
        .export kt_apu_wave_note_tbl_b
        .export kt_apu_wave_note_tbl_c
        .export kt_apu_wave_note_tbl_d
        .export kt_apu_wave_note_tbl_e
kt_apu_wave_note_tbl:
kt_apu_wave_note_tbl_a:
	.byte	0, kt_sound_fds_notes::Ax4
	.byte	4, kt_sound_fds_notes::C5
	.byte	8, kt_sound_fds_notes::D5
	.byte	12, kt_sound_fds_notes::Dx5
	.byte	16, kt_sound_fds_notes::E5
	.byte	20, kt_sound_fds_notes::Fx5
	.byte	0

kt_apu_wave_note_tbl_b:
	.byte	0, kt_sound_fds_notes::Cx3
	.byte	2, kt_sound_fds_notes::D2
	.byte	0

kt_apu_wave_note_tbl_c:
	.byte	0, kt_sound_fds_notes::D4
	.byte	8, kt_sound_fds_notes::Ax3
	.byte	16, kt_sound_fds_notes::G3
	.byte	24, kt_sound_fds_notes::Dx3
	.byte	32, kt_sound_fds_notes::A2
	.byte	40, kt_sound_fds_notes::Ax1
	.byte	0

kt_apu_wave_note_tbl_d:
	.byte	0, kt_sound_fds_notes::A2
	.byte	6, kt_sound_fds_notes::Fx2
	.byte	0

kt_apu_wave_note_tbl_e:
	.byte	0, kt_sound_fds_notes::Cx3
	.byte	0
; ----------------------------------------------------------------------
	.export	kt_apu_sfx_wave_offsets
	.export	kt_apu_sfx_wave_offset_01
	.export	kt_apu_sfx_wave_offset_02
	.export	kt_apu_sfx_wave_offset_03
	.export	kt_apu_sfx_wave_offset_04
	.export	kt_apu_sfx_wave_offset_05
	.export	kt_apu_sfx_wave_offset_06
	.export	kt_apu_sfx_wave_offset_07
	.export	kt_apu_sfx_wave_offset_08
	.export	kt_apu_sfx_wave_offset_09
	.export	kt_apu_sfx_wave_offset_0A
kt_apu_sfx_wave_offsets:
kt_apu_sfx_wave_offset_01:	.byte	<(kt_apu_sfx_wave_01-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_02:	.byte	<(kt_apu_sfx_wave_02-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_03:	.byte	<(kt_apu_sfx_wave_03-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_04:	.byte	<(kt_apu_sfx_wave_04-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_05:	.byte	<(kt_apu_sfx_wave_05-kt_apu_sfx_wave_offsets)

	.export	kt_apu_sfx_wave_offsets_ext
kt_apu_sfx_wave_offsets_ext:
kt_apu_sfx_wave_offset_06:	.byte	<(kt_apu_sfx_wave_06-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_07:	.byte	<(kt_apu_sfx_wave_07-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_08:	.byte	<(kt_apu_sfx_wave_08-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_09:	.byte	<(kt_apu_sfx_wave_09-kt_apu_sfx_wave_offsets)
kt_apu_sfx_wave_offset_0A:	.byte	<(kt_apu_sfx_wave_0A-kt_apu_sfx_wave_offsets)
; ----------------
kt_apu_sfx_wave_01:
	.byte	kt_fds_wave_envs::env_32_24_smed
	.byte	kt_fds_wave_samples::sample_a
	.byte	kt_fds_wave_mods::mod_b, kt_fds_wave_mod_data::data_b, 0
	.byte	fds_snd_wave_vol::vol_two_thirds, 0
	.byte	kt_fds_wave_note_vals::val_a

kt_apu_sfx_wave_02:
	.byte	kt_fds_wave_envs::env_16_24_smed_b
	.byte	kt_fds_wave_samples::sample_d
	.byte	kt_fds_wave_mods::mod_a, kt_fds_wave_mod_data::data_b, 0
	.byte	fds_snd_wave_vol::vol_two_thirds, 0
	.byte	kt_fds_wave_note_vals::val_a

kt_apu_sfx_wave_03:
	.byte	kt_fds_wave_envs::env_40_32_long
	.byte	kt_fds_wave_samples::sample_b
	.byte	kt_fds_wave_mods::mod_a, kt_fds_wave_mod_data::data_b, 0
	.byte	fds_snd_wave_vol::vol_two_thirds, 0
	.byte	kt_fds_wave_note_vals::val_a

kt_apu_sfx_wave_04:
	.byte	kt_fds_wave_envs::env_16_24_smed
	.byte	kt_fds_wave_samples::sample_a
	.byte	kt_fds_wave_mods::mod_b, kt_fds_wave_mod_data::data_b, 0
	.byte	fds_snd_wave_vol::vol_two_thirds, 0
	.byte	kt_fds_wave_note_vals::val_a

kt_apu_sfx_wave_05:
	.byte	kt_fds_wave_envs::env_32_8_long
	.byte	kt_fds_wave_samples::sample_e
	.byte	kt_fds_wave_mods::mod_c, kt_fds_wave_mod_data::data_c, 0
	.byte	fds_snd_wave_vol::vol_full, 24
	.byte	kt_fds_wave_note_vals::val_a

kt_apu_sfx_wave_06:
	.byte	kt_fds_wave_envs::env_32_1_short
	.byte	kt_fds_wave_samples::sample_g
	.byte	kt_fds_wave_mods::mod_d, kt_fds_wave_mod_data::data_d, 0
	.byte	fds_snd_wave_vol::vol_full, 6
	.byte	kt_fds_wave_note_vals::val_b

kt_apu_sfx_wave_07:
	.byte	kt_fds_wave_envs::env_32_20_lmed
	.byte	kt_fds_wave_samples::sample_e
	.byte	kt_fds_wave_mods::mod_c, kt_fds_wave_mod_data::data_c, 32
	.byte	fds_snd_wave_vol::vol_full, 48
	.byte	kt_fds_wave_note_vals::val_c

kt_apu_sfx_wave_08:
	.byte	kt_fds_wave_envs::env_32_8_short
	.byte	kt_fds_wave_samples::sample_b
	.byte	kt_fds_wave_mods::mod_f, kt_fds_wave_mod_data::data_d, 0
	.byte	fds_snd_wave_vol::vol_full, 20
	.byte	kt_fds_wave_note_vals::val_d

kt_apu_sfx_wave_09:
	.byte	kt_fds_wave_envs::env_24_20_short
	.byte	kt_fds_wave_samples::sample_c
	.byte	kt_fds_wave_mods::mod_e, kt_fds_wave_mod_data::data_d, 56
	.byte	fds_snd_wave_vol::vol_full, 32
	.byte	kt_fds_wave_note_vals::val_e

kt_apu_sfx_wave_0A:
	.byte	kt_fds_wave_envs::env_32_24_smed_b
	.byte	kt_fds_wave_samples::sample_a
	.byte	kt_fds_wave_mods::mod_b, kt_fds_wave_mod_data::data_b, 0
	.byte	fds_snd_wave_vol::vol_two_thirds, 0
	.byte	kt_fds_wave_note_vals::val_a
