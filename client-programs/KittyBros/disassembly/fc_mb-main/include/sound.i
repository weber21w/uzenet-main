.ifndef	SOUND_I
SOUND_I	= 1

.include	"sys/cpu.i"
.include	"sys/apu.i"

.include	"mem.i"

	APU_NULL		= 0

	SND_TRACK_NOTE_LEN	= %10000000
	SND_CMP_LEN_MASK	= %11000001
	SND_CMP_NOTE_MASK	= %00111110
	SND_NOTE_LEN_MASK	= %00000111
	SND_NOTE_LEN_MASK_FDS	= %00011111

	.macro	snd_cmp_byte	len, note
		.byte	<(note|(len<<6)|(len>>2))
	.endmacro

	SND_TRACK_END		= 0
	SND_OFFSET_NULL		= 0

	SND_TRIANGLE_VOL_MAX	= 56

	SND_DMCFRAMECOUNT_DEFAULT	= 192

	SND_PULSE_2_LEN_VOL_4		= 16

	SND_NOISE_LO_SHORT		= $00
	SND_NOISE_HI_LONG		= $04

	SND_NOISE_SHORT_VOL		= 0
	SND_NOISE_LONG_VOL		= 2
	SND_NOISE_HIGH			= (noise_period::C8)
	SND_NOISE_LOW			= (noise_period::E8)
	SND_NOISE_SHORT_COUNT		= 8
	SND_NOISE_LONG_COUNT		= 40

	APU_OCTAVE_SIZE			= 12

	KT_SND_NOTE_NULL		= $7F
	KT_SND_NOTE_MASK		= $7E

	KT_SND_NOISE_ENV_SWAP		= (1<<6)

	.enum	sound_notes
		B3	= <(apu_note_B3-apu_notes)
		none	= <(apu_note_none-apu_notes)
		C6	= <(apu_note_C6-apu_notes)
		C5	= <(apu_note_C5-apu_notes)
		Cx5	= <(apu_note_Cx5-apu_notes)
		D5	= <(apu_note_D5-apu_notes)
		Dx5	= <(apu_note_Dx5-apu_notes)
		E5	= <(apu_note_E5-apu_notes)

		F5	= <(apu_note_F5-apu_notes)
		G5	= <(apu_note_G5-apu_notes)
		Gx5	= <(apu_note_Gx5-apu_notes)
		A5	= <(apu_note_A5-apu_notes)
		Ax5	= <(apu_note_Ax5-apu_notes)
		B5	= <(apu_note_B5-apu_notes)
		C4	= <(apu_note_C4-apu_notes)

		.if	.defined(CLS)
		Cx4	= <(apu_note_Cx4-apu_notes)
		.endif

		D4	= <(apu_note_D4-apu_notes)

		Dx4	= <(apu_note_Dx4-apu_notes)
		E4	= <(apu_note_E4-apu_notes)
		F4	= <(apu_note_F4-apu_notes)
		G4	= <(apu_note_G4-apu_notes)
		Gx4	= <(apu_note_Gx4-apu_notes)
		A4	= <(apu_note_A4-apu_notes)
		Ax4	= <(apu_note_Ax4-apu_notes)
		B4	= <(apu_note_B4-apu_notes)

		C3	= <(apu_note_C3-apu_notes)
		D3	= <(apu_note_D3-apu_notes)

		.if	!.defined(CLS)
		E3	= <(apu_note_E3-apu_notes)
		.endif	; !CLS

		F3	= <(apu_note_F3-apu_notes)
		G3	= <(apu_note_G3-apu_notes)
		Gx3	= <(apu_note_Gx3-apu_notes)
		A3	= <(apu_note_A3-apu_notes)
		Ax3	= <(apu_note_Ax3-apu_notes)

		.if	.defined(CLS)
		B3_b	= <(apu_note_B3_b-apu_notes)
		.endif

		C2	= <(apu_note_C2-apu_notes)
		D2	= <(apu_note_D2-apu_notes)
		E2	= <(apu_note_E2-apu_notes)
		F2	= <(apu_note_F2-apu_notes)
		G2	= <(apu_note_G2-apu_notes)
		B2	= <(apu_note_B2-apu_notes)
		E6	= <(apu_note_E6-apu_notes)

		.if	.defined(CLS)
		Dx3	= <(apu_note_Dx3-apu_notes)
		.endif
	.endenum

.if	!.defined(CLS)
SOUND_NOTE_B3	= sound_notes::B3
.else
SOUND_NOTE_B3	= sound_notes::B3_b
.endif	; CLS

	.if	.defined(CLS)
	.enum	length_a_pal
		sixteenth	= <(apu_note_length_pal_a_sixteenth-apu_note_lengths_pal_a)
		eighth		= <(apu_note_length_pal_a_eighth-apu_note_lengths_pal_a)
		quarter		= <(apu_note_length_pal_a_quarter-apu_note_lengths_pal_a)
		half		= <(apu_note_length_pal_a_half-apu_note_lengths_pal_a)
		whole		= <(apu_note_length_pal_a_whole-apu_note_lengths_pal_a)
		quarterdot	= <(apu_note_length_pal_a_quarterdot-apu_note_lengths_pal_a)
		halfdot		= <(apu_note_length_pal_a_halfdot-apu_note_lengths_pal_a)
	.endenum
	.endif

	.enum	length_a
		sixteenth	= <(apu_note_length_a_sixteenth-apu_note_lengths_a)
		eighth		= <(apu_note_length_a_eighth-apu_note_lengths_a)
		quarter		= <(apu_note_length_a_quarter-apu_note_lengths_a)
		half		= <(apu_note_length_a_half-apu_note_lengths_a)
		whole		= <(apu_note_length_a_whole-apu_note_lengths_a)
		quarterdot	= <(apu_note_length_a_quarterdot-apu_note_lengths_a)
		halfdot		= <(apu_note_length_a_halfdot-apu_note_lengths_a)
	.endenum

	.enum	length_b
		sixteenth	= <(apu_note_length_b_sixteenth-apu_note_lengths_b)
		eighth		= <(apu_note_length_b_eighth-apu_note_lengths_b)
		quarter		= <(apu_note_length_b_quarter-apu_note_lengths_b)
		half		= <(apu_note_length_b_half-apu_note_lengths_b)
		whole		= <(apu_note_length_b_whole-apu_note_lengths_b)
		quarterdot	= <(apu_note_length_b_quarterdot-apu_note_lengths_b)
		halfdot		= <(apu_note_length_b_halfdot-apu_note_lengths_b)
		.if	!.defined(PAL_V2)
		sixteenthdot	= <(apu_note_length_b_sixteenthdot-apu_note_lengths_b)
		.endif	; PAL_V2
	.endenum

	.enum	length_c
		sixteenth	= <(apu_note_length_c_sixteenth-apu_note_lengths_c)
		eighth		= <(apu_note_length_c_eighth-apu_note_lengths_c)
		quarter		= <(apu_note_length_c_quarter-apu_note_lengths_c)
		half		= <(apu_note_length_c_half-apu_note_lengths_c)
		whole		= <(apu_note_length_c_whole-apu_note_lengths_c)
		quarterdot	= <(apu_note_length_c_quarterdot-apu_note_lengths_c)
		.if	!.defined(PAL_V2)
		halfdot		= <(apu_note_length_c_halfdot-apu_note_lengths_c)
		.else
		sixteenthdot	= <(apu_note_length_c_sixteenthdot-apu_note_lengths_c)
		.endif	; PAL_V2
	.endenum

	.enum	length_d
		sixteenth	= <(apu_note_length_d_sixteenth-apu_note_lengths_d)
		eighth		= <(apu_note_length_d_eighth-apu_note_lengths_d)
		quarter		= <(apu_note_length_d_quarter-apu_note_lengths_d)
		half		= <(apu_note_length_d_half-apu_note_lengths_d)
		whole		= <(apu_note_length_d_whole-apu_note_lengths_d)
		quarterdot	= <(apu_note_length_d_quarterdot-apu_note_lengths_d)
		.if	!.defined(PAL_V2)
		sixteenthdot	= <(apu_note_length_d_sixteenthdot-apu_note_lengths_d)
		.else
		halfdot		= <(apu_note_length_d_halfdot-apu_note_lengths_d)
		.endif	; PAL_V2
	.endenum

	.enum	music_base
		start_game	= <(1<<(apu_music_offsets_vec_00-apu_music_offsets))
		start_phase	= <(1<<(apu_music_offsets_vec_01-apu_music_offsets))
		perfect		= <(1<<(apu_music_offsets_vec_02-apu_music_offsets))
		pause		= <(1<<(apu_music_offsets_vec_03-apu_music_offsets))
		respawn_player	= <(1<<(apu_music_offsets_vec_04-apu_music_offsets))
		coin_count	= <(1<<(apu_music_offsets_vec_05-apu_music_offsets))
		game_over	= <(1<<(apu_music_offsets_vec_06-apu_music_offsets))
		title		= <(1<<(apu_music_offsets_vec_07-apu_music_offsets))

	.if	.defined(CLS)
		cutscene_ctd	= $03
		empty		= $FF
	.endif	; CLS
	.endenum

	.enum	sfx_pulse_1
		player_death	= (1<<0)
		pow		= (1<<1)
		enemies_dead	= (1<<2)
		enemy_kick	= (1<<3)
		enemy_bump	= (1<<4)
		jump		= (1<<5)
		skid		= (1<<6)
		step		= (1<<7)
	.endenum

	.enum	sfx_pulse_2
		slipice_defeat	= (1<<0)
		coin		= (1<<1)
		slipice_explode	= (1<<2)
		pipe_coin	= (1<<3)
		pipe_shellcreeper	= (1<<4)
		pipe_sidestepper	= (1<<5)
		pipe_fighterfly	= (1<<6)
		splash		= (1<<7)
	.endenum

	.enum	sfx_triangle
		timer		= (1<<2)
		fireball	= (1<<3)
	.endenum

.if	.defined(KT)

	KT_APU_MUSIC_OFFSET_BASE_A	= (kt_apu_music_offsets_a-6)
	KT_APU_MUSIC_OFFSET_BASE_B	= (kt_apu_music_offsets_b-36)

	KT_APU_MUSIC_OFFSET_B_A		= (kt_apu_music_b_offsets_a-41)
	KT_APU_MUSIC_OFFSET_B_B		= (kt_apu_music_b_offsets_b-45)

	.enum	kt_sound_notes
		none_a	= 0
		C2	= <((kt_apu_notes_C2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Cx2	= <((kt_apu_notes_Cx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		D2	= <((kt_apu_notes_D2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Dx2	= <((kt_apu_notes_Dx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		E2	= <((kt_apu_notes_E2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		F2	= <((kt_apu_notes_F2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Fx2	= <((kt_apu_notes_Fx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))

		G2	= <((kt_apu_notes_G2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Gx2	= <((kt_apu_notes_Gx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		A2	= <((kt_apu_notes_A2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Ax2	= <((kt_apu_notes_Ax2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		B2	= <((kt_apu_notes_B2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		none_b	= <(((kt_apu_notes-WORD_SIZE)-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		C3	= <((kt_apu_notes_C2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Cx3	= <((kt_apu_notes_Cx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))

		D3	= <((kt_apu_notes_D2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Dx3	= <((kt_apu_notes_Dx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		E3	= <((kt_apu_notes_E2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		F3	= <((kt_apu_notes_F2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Fx3	= <((kt_apu_notes_Fx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		G3	= <((kt_apu_notes_G2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Gx3	= <((kt_apu_notes_Gx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		A3	= <((kt_apu_notes_A2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))

		Ax3	= <((kt_apu_notes_Ax2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		B3	= <((kt_apu_notes_B2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		none_c	= <(((kt_apu_notes-WORD_SIZE)-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		C4	= <((kt_apu_notes_C2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Cx4	= <((kt_apu_notes_Cx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		D4	= <((kt_apu_notes_D2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Dx4	= <((kt_apu_notes_Dx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		E4	= <((kt_apu_notes_E2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))

		F4	= <((kt_apu_notes_F2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Fx4	= <((kt_apu_notes_Fx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		G4	= <((kt_apu_notes_G2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Gx4	= <((kt_apu_notes_Gx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		A4	= <((kt_apu_notes_A2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Ax4	= <((kt_apu_notes_Ax2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		B4	= <((kt_apu_notes_B2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		none_d	= <(((kt_apu_notes-WORD_SIZE)-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))

		C5	= <((kt_apu_notes_C2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		Cx5	= <((kt_apu_notes_Cx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		D5	= <((kt_apu_notes_D2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		Dx5	= <((kt_apu_notes_Dx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		E5	= <((kt_apu_notes_E2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		F5	= <((kt_apu_notes_F2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		Fx5	= <((kt_apu_notes_Fx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		G5	= <((kt_apu_notes_G2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))

		Gx5	= <((kt_apu_notes_Gx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		A5	= <((kt_apu_notes_A2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		Ax5	= <((kt_apu_notes_Ax2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		B5	= <((kt_apu_notes_B2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		none_e	= <(((kt_apu_notes-WORD_SIZE)-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		C6	= <((kt_apu_notes_C2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Cx6	= <((kt_apu_notes_Cx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		D6	= <((kt_apu_notes_D2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))

		Dx6	= <((kt_apu_notes_Dx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		E6	= <((kt_apu_notes_E2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		F6	= <((kt_apu_notes_F2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Fx6	= <((kt_apu_notes_Fx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		G6	= <((kt_apu_notes_G2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Gx6	= <((kt_apu_notes_Gx2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		A6	= <((kt_apu_notes_A2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Ax6	= <((kt_apu_notes_Ax2-(kt_apu_notes-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
	.endenum

	.enum	kt_sound_fds_notes
		none_a	= <(((kt_apu_notes_wave-WORD_SIZE)-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Fx5	= <((kt_apu_notes_wave_Fx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		F5	= <((kt_apu_notes_wave_F6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		E5	= <((kt_apu_notes_wave_E6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Dx5	= <((kt_apu_notes_wave_Dx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		D5	= <((kt_apu_notes_wave_D6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Cx5	= <((kt_apu_notes_wave_Cx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		C5	= <((kt_apu_notes_wave_C6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))

		B4	= <((kt_apu_notes_wave_B5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Ax4	= <((kt_apu_notes_wave_Ax5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		A4	= <((kt_apu_notes_wave_A5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		Gx4	= <((kt_apu_notes_wave_Gx5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		G4	= <((kt_apu_notes_wave_G5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*0))
		none_b	= <(((kt_apu_notes_wave-WORD_SIZE)-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Fx4	= <((kt_apu_notes_wave_Fx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		F4	= <((kt_apu_notes_wave_F6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))

		E4	= <((kt_apu_notes_wave_E6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Dx4	= <((kt_apu_notes_wave_Dx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		D4	= <((kt_apu_notes_wave_D6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Cx4	= <((kt_apu_notes_wave_Cx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		C4	= <((kt_apu_notes_wave_C6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		B3	= <((kt_apu_notes_wave_B5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		Ax3	= <((kt_apu_notes_wave_Ax5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		A3	= <((kt_apu_notes_wave_A5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))

		Gx3	= <((kt_apu_notes_wave_Gx5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		G3	= <((kt_apu_notes_wave_G5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*1))
		none_c	= <(((kt_apu_notes_wave-WORD_SIZE)-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Fx3	= <((kt_apu_notes_wave_Fx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		F3	= <((kt_apu_notes_wave_F6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		E3	= <((kt_apu_notes_wave_E6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Dx3	= <((kt_apu_notes_wave_Dx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		D3	= <((kt_apu_notes_wave_D6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))

		Cx3	= <((kt_apu_notes_wave_Cx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		C3	= <((kt_apu_notes_wave_C6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		B2	= <((kt_apu_notes_wave_B5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Ax2	= <((kt_apu_notes_wave_Ax5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		A2	= <((kt_apu_notes_wave_A5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		Gx2	= <((kt_apu_notes_wave_Gx5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		G2	= <((kt_apu_notes_wave_G5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*2))
		none_d	= <(((kt_apu_notes_wave-WORD_SIZE)-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))

		Fx2	= <((kt_apu_notes_wave_Fx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		F2	= <((kt_apu_notes_wave_F6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		E2	= <((kt_apu_notes_wave_E6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		Dx2	= <((kt_apu_notes_wave_Dx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		D2	= <((kt_apu_notes_wave_D6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		Cx2	= <((kt_apu_notes_wave_Cx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		C2	= <((kt_apu_notes_wave_C6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		B1	= <((kt_apu_notes_wave_B5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))

		Ax1	= <((kt_apu_notes_wave_Ax5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		A1	= <((kt_apu_notes_wave_A5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		Gx1	= <((kt_apu_notes_wave_Gx5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		G1	= <((kt_apu_notes_wave_G5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*3))
		none_e	= <(((kt_apu_notes_wave-WORD_SIZE)-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Fx1	= <((kt_apu_notes_wave_Fx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		F1	= <((kt_apu_notes_wave_F6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		E1	= <((kt_apu_notes_wave_E6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))

		Dx1	= <((kt_apu_notes_wave_Dx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		D1	= <((kt_apu_notes_wave_D6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Cx1	= <((kt_apu_notes_wave_Cx6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		C1	= <((kt_apu_notes_wave_C6-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		B0	= <((kt_apu_notes_wave_B5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Ax0	= <((kt_apu_notes_wave_Ax5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		A0	= <((kt_apu_notes_wave_A5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
		Gx0	= <((kt_apu_notes_wave_Gx5-(kt_apu_notes_wave-WORD_SIZE))+((WORD_SIZE*(APU_OCTAVE_SIZE+1))*4))
	.endenum

	.enum	kt_fds_sfx_pulse_1
		joypad_select	= (1<<0)
		joypad_choice	= (1<<1)
		actor_sfx_a	= (1<<2)
		actor_sfx_b	= (1<<3)
		actor_sfx_c	= (1<<4)
		bent		= (1<<5)
		none		= (1<<6)
		ramp		= (1<<7)
	.endenum

	.enum	kt_fds_sfx_wave_base
		no_01		= <((kt_apu_sfx_wave_offset_01-kt_apu_sfx_wave_offsets)+1)
		no_02		= <((kt_apu_sfx_wave_offset_02-kt_apu_sfx_wave_offsets)+1)
		no_03		= <((kt_apu_sfx_wave_offset_03-kt_apu_sfx_wave_offsets)+1)
		no_04		= <((kt_apu_sfx_wave_offset_04-kt_apu_sfx_wave_offsets)+1)
		no_05		= <((kt_apu_sfx_wave_offset_05-kt_apu_sfx_wave_offsets)+1)
		no_06		= <((kt_apu_sfx_wave_offset_06-kt_apu_sfx_wave_offsets)+1)
		no_07		= <((kt_apu_sfx_wave_offset_07-kt_apu_sfx_wave_offsets)+1)
		no_08		= <((kt_apu_sfx_wave_offset_08-kt_apu_sfx_wave_offsets)+1)
		no_09		= <((kt_apu_sfx_wave_offset_09-kt_apu_sfx_wave_offsets)+1)
		no_0A		= <((kt_apu_sfx_wave_offset_0A-kt_apu_sfx_wave_offsets)+1)
		count
		ext		= no_06
	.endenum

	.enum	kt_fds_sfx_wave
		no_06		= (1<<(kt_fds_sfx_wave_base::no_06-kt_fds_sfx_wave_base::ext))
		no_07		= (1<<(kt_fds_sfx_wave_base::no_07-kt_fds_sfx_wave_base::ext))
		no_08		= (1<<(kt_fds_sfx_wave_base::no_08-kt_fds_sfx_wave_base::ext))
		no_09		= (1<<(kt_fds_sfx_wave_base::no_09-kt_fds_sfx_wave_base::ext))
		no_0A		= (1<<(kt_fds_sfx_wave_base::no_0A-kt_fds_sfx_wave_base::ext))
	.endenum

	.enum	kt_fds_sfx_noise
		no_00		= (1<<0)
		no_01		= (1<<1)
	.endenum

	.enum	kt_fds_music_base
		continue	= $00
		no_01		= <((kt_apu_music_base_tbl_01-kt_apu_music_base_tbl)+1)
		load_screen_b	= <((kt_apu_music_base_tbl_02-kt_apu_music_base_tbl)+1)
		no_03		= <((kt_apu_music_base_tbl_03-kt_apu_music_base_tbl)+1)
		load_screen_c	= <((kt_apu_music_base_tbl_04-kt_apu_music_base_tbl)+1)
		no_05		= <((kt_apu_music_base_tbl_05-kt_apu_music_base_tbl)+1)
		no_06		= <((kt_apu_music_base_tbl_06-kt_apu_music_base_tbl)+1)
		slot_winner	= <((kt_apu_music_base_tbl_07-kt_apu_music_base_tbl)+1)
		no_08		= <((kt_apu_music_base_tbl_08-kt_apu_music_base_tbl)+1)
		no_09		= <((kt_apu_music_base_tbl_09-kt_apu_music_base_tbl)+1)
		slot_loser	= <((kt_apu_music_base_tbl_0A-kt_apu_music_base_tbl)+1)
		no_0B		= <((kt_apu_music_base_tbl_0B-kt_apu_music_base_tbl)+1)
		no_0C		= <((kt_apu_music_base_tbl_0C-kt_apu_music_base_tbl)+1)
		no_0D		= <((kt_apu_music_base_tbl_0D-kt_apu_music_base_tbl)+1)
		no_0E		= <((kt_apu_music_base_tbl_0E-kt_apu_music_base_tbl)+1)
		no_0F		= <((kt_apu_music_base_tbl_0F-kt_apu_music_base_tbl)+1)

		title		= <((kt_apu_music_base_tbl_10-kt_apu_music_base_tbl)+1)
		ending		= <((kt_apu_music_base_tbl_11-kt_apu_music_base_tbl)+1)
		info		= <((kt_apu_music_base_tbl_12-kt_apu_music_base_tbl)+1)
		slot		= <((kt_apu_music_base_tbl_13-kt_apu_music_base_tbl)+1)
		saving		= <((kt_apu_music_base_tbl_14-kt_apu_music_base_tbl)+1)

		null		= $80
	.endenum

	.enum	kt_fds_wave_samples
		sample_a	= <(kt_apu_wave_sample_a-kt_apu_wave_samples)
		sample_b	= <(kt_apu_wave_sample_b-kt_apu_wave_samples)
		sample_c	= <(kt_apu_wave_sample_c-kt_apu_wave_samples)
		sample_d	= <(kt_apu_wave_sample_d-kt_apu_wave_samples)
		sample_e	= <(kt_apu_wave_sample_e-kt_apu_wave_samples)
		sample_f	= <(kt_apu_wave_sample_f-kt_apu_wave_samples)
		sample_g	= <(kt_apu_wave_sample_g-kt_apu_wave_samples)
	.endenum

	.enum	kt_fds_wave_mod_data
		data_a	= <(kt_apu_wave_mod_data_a-kt_apu_wave_mod_data)
		data_b	= <(kt_apu_wave_mod_data_b-kt_apu_wave_mod_data)
		data_c	= <(kt_apu_wave_mod_data_c-kt_apu_wave_mod_data)
		data_d	= <(kt_apu_wave_mod_data_d-kt_apu_wave_mod_data)
	.endenum

	.enum	kt_fds_wave_envs
		env_00		= <(kt_apu_wave_env_tbl_00-kt_apu_wave_env_tbl)
		env_32_24_smed	= <(kt_apu_wave_env_tbl_32_24_smed-kt_apu_wave_env_tbl)
		env_40_32_long	= <(kt_apu_wave_env_tbl_40_32_long-kt_apu_wave_env_tbl)
		env_16_24_smed	= <(kt_apu_wave_env_tbl_16_24_smed-kt_apu_wave_env_tbl)
		env_16_24_smed_b = <(kt_apu_wave_env_tbl_16_24_smed_b-kt_apu_wave_env_tbl)
		env_32_8_long	= <(kt_apu_wave_env_tbl_32_8_long-kt_apu_wave_env_tbl)
		env_32_1_short	= <(kt_apu_wave_env_tbl_32_1_short-kt_apu_wave_env_tbl)
		env_32_20_lmed	= <(kt_apu_wave_env_tbl_32_20_lmed-kt_apu_wave_env_tbl)
		env_32_8_short	= <(kt_apu_wave_env_tbl_32_8_short-kt_apu_wave_env_tbl)
		env_24_20_short	= <(kt_apu_wave_env_tbl_24_20_short-kt_apu_wave_env_tbl)
		env_32_24_smed_b = <(kt_apu_wave_env_tbl_32_24_smed_b-kt_apu_wave_env_tbl)
	.endenum

	.enum	kt_fds_wave_mods
		mod_a	= <(kt_apu_wave_mod_a-kt_apu_wave_mod_tbl)
		mod_b	= <(kt_apu_wave_mod_b-kt_apu_wave_mod_tbl)
		mod_c	= <(kt_apu_wave_mod_c-kt_apu_wave_mod_tbl)
		mod_d	= <(kt_apu_wave_mod_d-kt_apu_wave_mod_tbl)
		mod_e	= <(kt_apu_wave_mod_e-kt_apu_wave_mod_tbl)
		mod_f	= <(kt_apu_wave_mod_f-kt_apu_wave_mod_tbl)
	.endenum

	.enum	kt_fds_wave_note_vals
		val_a	= <(kt_apu_wave_note_tbl_a-kt_apu_wave_note_tbl)
		val_b	= <(kt_apu_wave_note_tbl_b-kt_apu_wave_note_tbl)
		val_c	= <(kt_apu_wave_note_tbl_c-kt_apu_wave_note_tbl)
		val_d	= <(kt_apu_wave_note_tbl_d-kt_apu_wave_note_tbl)
		val_e	= <(kt_apu_wave_note_tbl_e-kt_apu_wave_note_tbl)
	.endenum

	.enum	kt_fds_pulse_envelopes
		env_a	= <(kt_apu_pulse_envelope_a-kt_apu_pulse_envelope)
		env_b	= <(kt_apu_pulse_envelope_b-kt_apu_pulse_envelope)
		env_c	= <(kt_apu_pulse_envelope_c-kt_apu_pulse_envelope)
		env_d	= <(kt_apu_pulse_envelope_d-kt_apu_pulse_envelope)
		env_e	= <(kt_apu_pulse_envelope_e-kt_apu_pulse_envelope)
		env_f	= <(kt_apu_pulse_envelope_f-kt_apu_pulse_envelope)
		env_g	= <(kt_apu_pulse_envelope_g-kt_apu_pulse_envelope)
		env_h	= <(kt_apu_pulse_envelope_h-kt_apu_pulse_envelope)
		env_i	= <(kt_apu_pulse_envelope_i-kt_apu_pulse_envelope)
		env_j	= <(kt_apu_pulse_envelope_j-kt_apu_pulse_envelope)
		env_k	= <(kt_apu_pulse_envelope_k-kt_apu_pulse_envelope)
	.endenum

	.enum	kt_fds_noises
		noise_00	= <((kt_apu_music_noise_data_00-kt_apu_music_noise_data)+2)
		noise_01	= <((kt_apu_music_noise_data_01-kt_apu_music_noise_data)+2)
		noise_02	= <((kt_apu_music_noise_data_02-kt_apu_music_noise_data)+2)
		noise_03	= <((kt_apu_music_noise_data_03-kt_apu_music_noise_data)+2)
		noise_04	= <((kt_apu_music_noise_data_04-kt_apu_music_noise_data)+2)
		none		= <((kt_apu_music_noise_data_05-kt_apu_music_noise_data)+2)
	.endenum

	.enum	kt_fds_note_lengths
		group_a	= <(kt_apu_note_lengths_a-kt_apu_note_lengths)
		group_b	= <(kt_apu_note_lengths_b-kt_apu_note_lengths)
		group_c	= <(kt_apu_note_lengths_c-kt_apu_note_lengths)
		group_d	= <(kt_apu_note_lengths_d-kt_apu_note_lengths)
		group_e	= <(kt_apu_note_lengths_e-kt_apu_note_lengths)
		group_f	= <(kt_apu_note_lengths_f-kt_apu_note_lengths)
		group_g	= <(kt_apu_note_lengths_g-kt_apu_note_lengths)
	.endenum

	.enum	kt_fds_note_lengths_a
		sixteenth	= <(kt_apu_note_lengths_a_sixteenth-kt_apu_note_lengths_a)
		eighthdot	= <(kt_apu_note_lengths_a_eighthdot-kt_apu_note_lengths_a)
		eighth		= <(kt_apu_note_lengths_a_eighth-kt_apu_note_lengths_a)
		quarter		= <(kt_apu_note_lengths_a_quarter-kt_apu_note_lengths_a)
		quarterdot	= <(kt_apu_note_lengths_a_quarterdot-kt_apu_note_lengths_a)
		half		= <(kt_apu_note_lengths_a_half-kt_apu_note_lengths_a)
		halfdot		= <(kt_apu_note_lengths_a_halfdot-kt_apu_note_lengths_a)
		whole		= <(kt_apu_note_lengths_a_whole-kt_apu_note_lengths_a)
		twelfth_a	= <(kt_apu_note_lengths_a_twelfth_a-kt_apu_note_lengths_a)
		twelfth_b	= <(kt_apu_note_lengths_a_twelfth_b-kt_apu_note_lengths_a)
		sixth_a		= <(kt_apu_note_lengths_a_sixth_a-kt_apu_note_lengths_a)
		sixth_b		= <(kt_apu_note_lengths_a_sixth_b-kt_apu_note_lengths_a)
		sixth_c		= <(kt_apu_note_lengths_a_sixth_c-kt_apu_note_lengths_a)
		third		= <(kt_apu_note_lengths_a_third-kt_apu_note_lengths_a)
		twentyfourth_a	= <(kt_apu_note_lengths_a_twentyfourth_a-kt_apu_note_lengths_a)
		twentyfourth_b	= <(kt_apu_note_lengths_a_twentyfourth_b-kt_apu_note_lengths_a)
		twelfth_c	= <(kt_apu_note_lengths_a_twelfth_c-kt_apu_note_lengths_a)
	.endenum

	.enum	kt_fds_note_lengths_b
		sixteenth	= <(kt_apu_note_lengths_b_sixteenth-kt_apu_note_lengths_b)
		eighthdot	= <(kt_apu_note_lengths_b_eighthdot-kt_apu_note_lengths_b)
		eighth		= <(kt_apu_note_lengths_b_eighth-kt_apu_note_lengths_b)
		quarter		= <(kt_apu_note_lengths_b_quarter-kt_apu_note_lengths_b)
		quarterdot	= <(kt_apu_note_lengths_b_quarterdot-kt_apu_note_lengths_b)
		half		= <(kt_apu_note_lengths_b_half-kt_apu_note_lengths_b)
		halfdot		= <(kt_apu_note_lengths_b_halfdot-kt_apu_note_lengths_b)
		whole		= <(kt_apu_note_lengths_b_whole-kt_apu_note_lengths_b)
		twelfth_a	= <(kt_apu_note_lengths_b_twelfth_a-kt_apu_note_lengths_b)
		twelfth_b	= <(kt_apu_note_lengths_b_twelfth_b-kt_apu_note_lengths_b)
		sixth_a		= <(kt_apu_note_lengths_b_sixth_a-kt_apu_note_lengths_b)
		sixth_b		= <(kt_apu_note_lengths_b_sixth_b-kt_apu_note_lengths_b)
		sixth_c		= <(kt_apu_note_lengths_b_sixth_c-kt_apu_note_lengths_b)
		third		= <(kt_apu_note_lengths_b_third-kt_apu_note_lengths_b)
		twentyfourth_a	= <(kt_apu_note_lengths_b_twentyfourth_a-kt_apu_note_lengths_b)
		twentyfourth_b	= <(kt_apu_note_lengths_b_twentyfourth_b-kt_apu_note_lengths_b)
		twelfth_c	= <(kt_apu_note_lengths_b_twelfth_c-kt_apu_note_lengths_b)
	.endenum

	.enum	kt_fds_note_lengths_c
		sixteenth	= <(kt_apu_note_lengths_c_sixteenth-kt_apu_note_lengths_c)
		eighthdot	= <(kt_apu_note_lengths_c_eighthdot-kt_apu_note_lengths_c)
		eighth		= <(kt_apu_note_lengths_c_eighth-kt_apu_note_lengths_c)
		quarter		= <(kt_apu_note_lengths_c_quarter-kt_apu_note_lengths_c)
		quarterdot	= <(kt_apu_note_lengths_c_quarterdot-kt_apu_note_lengths_c)
		half		= <(kt_apu_note_lengths_c_half-kt_apu_note_lengths_c)
		halfdot		= <(kt_apu_note_lengths_c_halfdot-kt_apu_note_lengths_c)
		whole		= <(kt_apu_note_lengths_c_whole-kt_apu_note_lengths_c)
		twelfth_a	= <(kt_apu_note_lengths_c_twelfth_a-kt_apu_note_lengths_c)
		twelfth_b	= <(kt_apu_note_lengths_c_twelfth_b-kt_apu_note_lengths_c)
		sixth_a		= <(kt_apu_note_lengths_c_sixth_a-kt_apu_note_lengths_c)
		sixth_b		= <(kt_apu_note_lengths_c_sixth_b-kt_apu_note_lengths_c)
		sixth_c		= <(kt_apu_note_lengths_c_sixth_c-kt_apu_note_lengths_c)
		third		= <(kt_apu_note_lengths_c_third-kt_apu_note_lengths_c)
		twentyfourth_a	= <(kt_apu_note_lengths_c_twentyfourth_a-kt_apu_note_lengths_c)
		twentyfourth_b	= <(kt_apu_note_lengths_c_twentyfourth_b-kt_apu_note_lengths_c)
		twelfth_c	= <(kt_apu_note_lengths_c_twelfth_c-kt_apu_note_lengths_c)
	.endenum

	.enum	kt_fds_note_lengths_d
		sixteenth	= <(kt_apu_note_lengths_d_sixteenth-kt_apu_note_lengths_d)
		eighthdot	= <(kt_apu_note_lengths_d_eighthdot-kt_apu_note_lengths_d)
		eighth		= <(kt_apu_note_lengths_d_eighth-kt_apu_note_lengths_d)
		quarter		= <(kt_apu_note_lengths_d_quarter-kt_apu_note_lengths_d)
		quarterdot	= <(kt_apu_note_lengths_d_quarterdot-kt_apu_note_lengths_d)
		half		= <(kt_apu_note_lengths_d_half-kt_apu_note_lengths_d)
		halfdot		= <(kt_apu_note_lengths_d_halfdot-kt_apu_note_lengths_d)
		whole		= <(kt_apu_note_lengths_d_whole-kt_apu_note_lengths_d)
		twelfth_a	= <(kt_apu_note_lengths_d_twelfth_a-kt_apu_note_lengths_d)
		twelfth_b	= <(kt_apu_note_lengths_d_twelfth_b-kt_apu_note_lengths_d)
		sixth_a		= <(kt_apu_note_lengths_d_sixth_a-kt_apu_note_lengths_d)
		sixth_b		= <(kt_apu_note_lengths_d_sixth_b-kt_apu_note_lengths_d)
		sixth_c		= <(kt_apu_note_lengths_d_sixth_c-kt_apu_note_lengths_d)
		third		= <(kt_apu_note_lengths_d_third-kt_apu_note_lengths_d)
		twentyfourth_a	= <(kt_apu_note_lengths_d_twentyfourth_a-kt_apu_note_lengths_d)
		twentyfourth_b	= <(kt_apu_note_lengths_d_twentyfourth_b-kt_apu_note_lengths_d)
		twelfth_c	= <(kt_apu_note_lengths_d_twelfth_c-kt_apu_note_lengths_d)
	.endenum

	.enum	kt_fds_note_lengths_e
		sixteenth	= <(kt_apu_note_lengths_e_sixteenth-kt_apu_note_lengths_e)
		eighthdot	= <(kt_apu_note_lengths_e_eighthdot-kt_apu_note_lengths_e)
		eighth		= <(kt_apu_note_lengths_e_eighth-kt_apu_note_lengths_e)
		quarter		= <(kt_apu_note_lengths_e_quarter-kt_apu_note_lengths_e)
		quarterdot	= <(kt_apu_note_lengths_e_quarterdot-kt_apu_note_lengths_e)
		half		= <(kt_apu_note_lengths_e_half-kt_apu_note_lengths_e)
		halfdot		= <(kt_apu_note_lengths_e_halfdot-kt_apu_note_lengths_e)
		whole		= <(kt_apu_note_lengths_e_whole-kt_apu_note_lengths_e)
		twelfth_a	= <(kt_apu_note_lengths_e_twelfth_a-kt_apu_note_lengths_e)
		twelfth_b	= <(kt_apu_note_lengths_e_twelfth_b-kt_apu_note_lengths_e)
		sixth_a		= <(kt_apu_note_lengths_e_sixth_a-kt_apu_note_lengths_e)
		sixth_b		= <(kt_apu_note_lengths_e_sixth_b-kt_apu_note_lengths_e)
		sixth_c		= <(kt_apu_note_lengths_e_sixth_c-kt_apu_note_lengths_e)
		third		= <(kt_apu_note_lengths_e_third-kt_apu_note_lengths_e)
		twentyfourth_a	= <(kt_apu_note_lengths_e_twentyfourth_a-kt_apu_note_lengths_e)
		twentyfourth_b	= <(kt_apu_note_lengths_e_twentyfourth_b-kt_apu_note_lengths_e)
		twelfth_c	= <(kt_apu_note_lengths_e_twelfth_c-kt_apu_note_lengths_e)
	.endenum

	.enum	kt_fds_note_lengths_f
		sixteenth	= <(kt_apu_note_lengths_f_sixteenth-kt_apu_note_lengths_f)
		eighthdot	= <(kt_apu_note_lengths_f_eighthdot-kt_apu_note_lengths_f)
		eighth		= <(kt_apu_note_lengths_f_eighth-kt_apu_note_lengths_f)
		quarter		= <(kt_apu_note_lengths_f_quarter-kt_apu_note_lengths_f)
		quarterdot	= <(kt_apu_note_lengths_f_quarterdot-kt_apu_note_lengths_f)
		half		= <(kt_apu_note_lengths_f_half-kt_apu_note_lengths_f)
		halfdot		= <(kt_apu_note_lengths_f_halfdot-kt_apu_note_lengths_f)
		whole		= <(kt_apu_note_lengths_f_whole-kt_apu_note_lengths_f)
		twelfth_a	= <(kt_apu_note_lengths_f_twelfth_a-kt_apu_note_lengths_f)
		twelfth_b	= <(kt_apu_note_lengths_f_twelfth_b-kt_apu_note_lengths_f)
		sixth_a		= <(kt_apu_note_lengths_f_sixth_a-kt_apu_note_lengths_f)
		sixth_b		= <(kt_apu_note_lengths_f_sixth_b-kt_apu_note_lengths_f)
		sixth_c		= <(kt_apu_note_lengths_f_sixth_c-kt_apu_note_lengths_f)
		third		= <(kt_apu_note_lengths_f_third-kt_apu_note_lengths_f)
		twentyfourth_a	= <(kt_apu_note_lengths_f_twentyfourth_a-kt_apu_note_lengths_f)
		twentyfourth_b	= <(kt_apu_note_lengths_f_twentyfourth_b-kt_apu_note_lengths_f)
		twelfth_c	= <(kt_apu_note_lengths_f_twelfth_c-kt_apu_note_lengths_f)
	.endenum

	.enum	kt_fds_note_lengths_g
		sixteenth	= <(kt_apu_note_lengths_g_sixteenth-kt_apu_note_lengths_g)
		eighthdot	= <(kt_apu_note_lengths_g_eighthdot-kt_apu_note_lengths_g)
		eighth		= <(kt_apu_note_lengths_g_eighth-kt_apu_note_lengths_g)
		quarter		= <(kt_apu_note_lengths_g_quarter-kt_apu_note_lengths_g)
		quarterdot	= <(kt_apu_note_lengths_g_quarterdot-kt_apu_note_lengths_g)
		half		= <(kt_apu_note_lengths_g_half-kt_apu_note_lengths_g)
		halfdot		= <(kt_apu_note_lengths_g_halfdot-kt_apu_note_lengths_g)
		whole		= <(kt_apu_note_lengths_g_whole-kt_apu_note_lengths_g)
		twelfth_a	= <(kt_apu_note_lengths_g_twelfth_a-kt_apu_note_lengths_g)
		twelfth_b	= <(kt_apu_note_lengths_g_twelfth_b-kt_apu_note_lengths_g)
		sixth_a		= <(kt_apu_note_lengths_g_sixth_a-kt_apu_note_lengths_g)
		sixth_b		= <(kt_apu_note_lengths_g_sixth_b-kt_apu_note_lengths_g)
		sixth_c		= <(kt_apu_note_lengths_g_sixth_c-kt_apu_note_lengths_g)
		third		= <(kt_apu_note_lengths_g_third-kt_apu_note_lengths_g)
		twentyfourth_a	= <(kt_apu_note_lengths_g_twentyfourth_a-kt_apu_note_lengths_g)
		twentyfourth_b	= <(kt_apu_note_lengths_g_twentyfourth_b-kt_apu_note_lengths_g)
		twelfth_c	= <(kt_apu_note_lengths_g_twelfth_c-kt_apu_note_lengths_g)
	.endenum

.endif	; KT

apu_dividend	= zp_byte_00

.endif	; SOUND_I
