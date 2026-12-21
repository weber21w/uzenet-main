.include	"sound.i"

	.export apu_music_start_game_data
apu_music_start_game_data:

	.export apu_music_start_game_pulse_2
apu_music_start_game_pulse_2:
	snd_cmp_byte	length_c::quarterdot, sound_notes::C4
	snd_cmp_byte	length_c::eighth, sound_notes::G3
	snd_cmp_byte	length_c::quarterdot, sound_notes::C4
	snd_cmp_byte	length_c::eighth, sound_notes::G3
	snd_cmp_byte	length_c::eighth, sound_notes::C4
	snd_cmp_byte	length_c::eighth, sound_notes::G3
	snd_cmp_byte	length_c::eighth, sound_notes::C4
	snd_cmp_byte	length_c::eighth, sound_notes::E4
	snd_cmp_byte	length_c::half, sound_notes::G4
	snd_cmp_byte	length_c::quarterdot, sound_notes::F4
	snd_cmp_byte	length_c::eighth, sound_notes::D4
	snd_cmp_byte	length_c::quarterdot, sound_notes::F4
	snd_cmp_byte	length_c::eighth, sound_notes::D4
	snd_cmp_byte	length_c::eighth, sound_notes::F4
	snd_cmp_byte	length_c::eighth, sound_notes::D4
	snd_cmp_byte	length_c::eighth, SOUND_NOTE_B3
	snd_cmp_byte	length_c::eighth, sound_notes::D4
	snd_cmp_byte	length_c::half, sound_notes::G3
	.byte	SND_TRACK_END

	.export	apu_music_start_game_pulse_1
apu_music_start_game_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|length_c::quarterdot
		.byte	sound_notes::C5

	.byte	SND_TRACK_NOTE_LEN|length_c::eighth
		.byte	sound_notes::G4

	.byte	SND_TRACK_NOTE_LEN|length_c::quarterdot
		.byte	sound_notes::C5

	.byte	SND_TRACK_NOTE_LEN|length_c::eighth
		.byte	sound_notes::G4
		.byte	sound_notes::C5
		.byte	sound_notes::G4
		.byte	sound_notes::C5
		.byte	sound_notes::E5

	.byte	SND_TRACK_NOTE_LEN|length_c::half
		.byte	sound_notes::G5

	.byte	SND_TRACK_NOTE_LEN|length_c::quarterdot
		.byte	sound_notes::F5

	.byte	SND_TRACK_NOTE_LEN|length_c::eighth
		.byte	sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|length_c::quarterdot
		.byte	sound_notes::F5

	.byte	SND_TRACK_NOTE_LEN|length_c::eighth
		.byte	sound_notes::D5
		.byte	sound_notes::F5
		.byte	sound_notes::D5
		.byte	sound_notes::B4
		.byte	sound_notes::D5

	.byte	SND_TRACK_NOTE_LEN|length_c::half
		.byte	sound_notes::G4

	.byte	SND_TRACK_END

	.export	apu_music_start_game_triangle
apu_music_start_game_triangle:
	snd_cmp_byte	length_c::quarterdot, sound_notes::C4
	snd_cmp_byte	length_c::eighth, sound_notes::G3
	snd_cmp_byte	length_c::quarterdot, sound_notes::C4
	snd_cmp_byte	length_c::eighth, sound_notes::G3
	snd_cmp_byte	length_c::whole, sound_notes::C4
	snd_cmp_byte	length_c::quarterdot, sound_notes::D4
	snd_cmp_byte	length_c::eighth, SOUND_NOTE_B3
	snd_cmp_byte	length_c::quarterdot, sound_notes::D4
	snd_cmp_byte	length_c::eighth, SOUND_NOTE_B3
	snd_cmp_byte	length_c::quarter, sound_notes::D4
	snd_cmp_byte	length_c::quarter, SOUND_NOTE_B3
	snd_cmp_byte	length_c::half, sound_notes::G3
