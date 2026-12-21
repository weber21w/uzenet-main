.include	"sound.i"

; ----------------------------------------------------------------------
; apu_music_offsets - song headers
	.export	apu_music_offsets
	.export	apu_music_offsets_vec_00
	.export	apu_music_offsets_vec_01
	.export	apu_music_offsets_vec_02
	.export	apu_music_offsets_vec_03
	.export	apu_music_offsets_vec_04
	.export	apu_music_offsets_vec_05
	.export	apu_music_offsets_vec_06
	.export	apu_music_offsets_vec_07
apu_music_offsets:
apu_music_offsets_vec_00:	.byte	(apu_music_start_game-apu_music_offsets)
apu_music_offsets_vec_01:	.byte	(apu_music_start_phase-apu_music_offsets)
apu_music_offsets_vec_02:	.byte	(apu_music_perfect-apu_music_offsets)
apu_music_offsets_vec_03:	.byte	(apu_music_pause-apu_music_offsets)
apu_music_offsets_vec_04:	.byte	(apu_music_respawn_player-apu_music_offsets)
apu_music_offsets_vec_05:	.byte	(apu_music_coin_count-apu_music_offsets)
apu_music_offsets_vec_06:	.byte	(apu_music_game_over-apu_music_offsets)
apu_music_offsets_vec_07:	.byte	(apu_music_title-apu_music_offsets)
.if	.defined(CLS)
	.export	apu_music_offsets_vec_08
	.export	apu_music_offsets_vec_09
apu_music_offsets_vec_08:	.byte	(apu_music_cutscene_ctd-apu_music_offsets)
apu_music_offsets_vec_09:	.byte	(apu_music_empty-apu_music_offsets)
.endif	; CLS
; ----------------------------------------------------------------------
.if	!.defined(PAL_V2)
NOTE_LENGTHS_A	= apu_note_lengths_a
NOTE_LENGTHS_B	= apu_note_lengths_b
NOTE_LENGTHS_C	= apu_note_lengths_c
NOTE_LENGTHS_D	= apu_note_lengths_d
.else
NOTE_LENGTHS_A	= apu_note_lengths_pal_a
NOTE_LENGTHS_B	= apu_note_lengths_a
NOTE_LENGTHS_C	= apu_note_lengths_b
NOTE_LENGTHS_D	= apu_note_lengths_c
NOTE_LENGTHS_D_NU = apu_note_lengths_d
.endif	; PAL_V2

apu_music_start_game:
	.byte	<(NOTE_LENGTHS_C-apu_note_lengths)
	.addr	apu_music_start_game_data
	.byte	<(apu_music_start_game_triangle-apu_music_start_game_data)
	.byte	SND_OFFSET_NULL

apu_music_start_phase:
	.byte	<(NOTE_LENGTHS_A-apu_note_lengths)
	.addr	apu_music_start_phase_data
	.byte	SND_OFFSET_NULL
	.byte	<(apu_music_start_phase_pulse_1-apu_music_start_phase_data)

apu_music_perfect:
	.byte	<(NOTE_LENGTHS_A-apu_note_lengths)
	.addr	apu_music_perfect_data
	.byte	<(apu_music_perfect_triangle-apu_music_perfect_data)
	.byte	SND_OFFSET_NULL

apu_music_pause:
	.byte	<(NOTE_LENGTHS_C-apu_note_lengths)
	.addr	apu_music_pause_data
	.byte	SND_OFFSET_NULL
	.byte	SND_OFFSET_NULL

apu_music_respawn_player:
	.byte	<(NOTE_LENGTHS_B-apu_note_lengths)
	.addr	apu_music_respawn_player_data
	.byte	<(apu_music_respawn_player_triangle-apu_music_respawn_player_data)
	.byte	SND_OFFSET_NULL

apu_music_coin_count:
	.byte	<(NOTE_LENGTHS_A-apu_note_lengths)
	.addr	apu_music_coin_count_data
	.byte	SND_OFFSET_NULL
	.byte	SND_OFFSET_NULL

apu_music_game_over:
	.byte	<(NOTE_LENGTHS_B-apu_note_lengths)
	.addr	apu_music_game_over_data
	.byte	<(apu_music_game_over_triangle-apu_music_game_over_data)
	.byte	SND_OFFSET_NULL

apu_music_title:
	.byte	<(NOTE_LENGTHS_D-apu_note_lengths)
	.addr	apu_music_title_data
	.byte	<(apu_music_title_triangle-apu_music_title_data)
	.byte	<(apu_music_title_pulse_1-apu_music_title_data)
	.byte	<(apu_music_title_noise-apu_music_title_data)

.if	.defined(CLS)
apu_music_cutscene_ctd:
	.byte	<(NOTE_LENGTHS_D_NU-apu_note_lengths)
	.addr	apu_music_cutscene_ctd_data
	.byte	<(apu_music_cutscene_ctd_triangle-apu_music_cutscene_ctd_data)
	.byte	SND_OFFSET_NULL

apu_music_empty:
	.byte	<(NOTE_LENGTHS_B-apu_note_lengths)
	.addr	apu_music_empty_data
	.byte	<(apu_music_empty_triangle-apu_music_empty_data)
	.byte	SND_OFFSET_NULL
.endif	; CLS
