.include	"sound.i"

	.export	apu_music_start_phase_data
apu_music_start_phase_data:

	.export	apu_music_start_phase_pulse_2
apu_music_start_phase_pulse_2:
	snd_cmp_byte	length_a::eighth, sound_notes::B4
	snd_cmp_byte	length_a::eighth, sound_notes::A4
	snd_cmp_byte	length_a::quarter, sound_notes::G4
	snd_cmp_byte	length_a::quarter, sound_notes::G4
	snd_cmp_byte	length_a::quarter, sound_notes::G4
	snd_cmp_byte	length_a::quarter, sound_notes::B4
	snd_cmp_byte	length_a::whole, sound_notes::C5
	.byte	SND_TRACK_END

	.export apu_music_start_phase_pulse_1
apu_music_start_phase_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|length_a::quarter
		.byte	sound_notes::F2
		.byte	sound_notes::G3
		.byte	sound_notes::D3
		.byte	sound_notes::B2
		.byte	sound_notes::G2

	.byte	SND_TRACK_NOTE_LEN|length_a::eighth
		.byte	sound_notes::C2
		.byte	sound_notes::D2
		.byte	sound_notes::E2
		.byte	sound_notes::G2

	.byte	SND_TRACK_NOTE_LEN|length_a::whole
		.byte	sound_notes::C3
