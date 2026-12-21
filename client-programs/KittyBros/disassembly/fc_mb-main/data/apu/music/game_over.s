.include	"sound.i"

	.export	apu_music_game_over_data
apu_music_game_over_data:

	.export	apu_music_game_over_pulse_2
apu_music_game_over_pulse_2:
	snd_cmp_byte	length_b::sixteenth, sound_notes::B4
	snd_cmp_byte	length_b::eighth, sound_notes::C5
	snd_cmp_byte	length_b::sixteenth, sound_notes::none
	snd_cmp_byte	length_b::quarter, sound_notes::B4
	snd_cmp_byte	length_b::eighth, sound_notes::A4
	snd_cmp_byte	length_b::quarterdot, sound_notes::G4
	snd_cmp_byte	length_b::sixteenth, sound_notes::Gx4
	snd_cmp_byte	length_b::eighth, sound_notes::A4
	snd_cmp_byte	length_b::sixteenth, sound_notes::none
	snd_cmp_byte	length_b::quarter, sound_notes::G4
	snd_cmp_byte	length_b::eighth, sound_notes::F4
	snd_cmp_byte	length_b::quarterdot, sound_notes::E4
	snd_cmp_byte	length_b::quarter, sound_notes::D4
	snd_cmp_byte	length_b::quarter, sound_notes::F4
	snd_cmp_byte	length_b::eighth, sound_notes::A4
	snd_cmp_byte	length_b::quarterdot, sound_notes::C5
	snd_cmp_byte	length_b::sixteenth, sound_notes::Cx5
	snd_cmp_byte	length_b::quarterdot, sound_notes::D5
	snd_cmp_byte	length_b::sixteenth, sound_notes::none
	snd_cmp_byte	length_b::sixteenth, sound_notes::Dx5
	snd_cmp_byte	length_b::quarterdot, sound_notes::E5
	snd_cmp_byte	length_b::sixteenth, sound_notes::none
	snd_cmp_byte	length_b::whole, sound_notes::C5
	.byte	SND_TRACK_END

	.export	apu_music_game_over_triangle
apu_music_game_over_triangle:
	snd_cmp_byte	length_b::quarter, sound_notes::C5
	snd_cmp_byte	length_b::quarter, sound_notes::G4
.if	!.defined(CLS)
	snd_cmp_byte	length_b::quarter, sound_notes::E4
.else
	snd_cmp_byte	length_b::quarter, sound_notes::B4
.endif	; CLS
	snd_cmp_byte	length_b::quarter, sound_notes::C4
	snd_cmp_byte	length_b::quarter, sound_notes::A4
	snd_cmp_byte	length_b::quarter, sound_notes::E4
	snd_cmp_byte	length_b::quarter, sound_notes::C4
	snd_cmp_byte	length_b::quarter, sound_notes::A3
	snd_cmp_byte	length_b::quarter, sound_notes::D4
	snd_cmp_byte	length_b::quarter, sound_notes::A3
	snd_cmp_byte	length_b::quarter, sound_notes::F3
	snd_cmp_byte	length_b::quarter, sound_notes::D3
	snd_cmp_byte	length_b::sixteenth, sound_notes::G4
	snd_cmp_byte	length_b::sixteenth, sound_notes::F4
	snd_cmp_byte	length_b::sixteenth, sound_notes::G4
	snd_cmp_byte	length_b::sixteenth, sound_notes::F4
	snd_cmp_byte	length_b::quarter, sound_notes::G4
	snd_cmp_byte	length_b::sixteenth, sound_notes::E4
	snd_cmp_byte	length_b::sixteenth, sound_notes::D4
	snd_cmp_byte	length_b::sixteenth, sound_notes::E4
	snd_cmp_byte	length_b::sixteenth, sound_notes::D4
	snd_cmp_byte	length_b::quarter, sound_notes::E4
	snd_cmp_byte	length_b::sixteenth, sound_notes::C4
	snd_cmp_byte	length_b::sixteenth, SOUND_NOTE_B3
	snd_cmp_byte	length_b::sixteenth, sound_notes::C4
	snd_cmp_byte	length_b::sixteenth, SOUND_NOTE_B3
	snd_cmp_byte	length_b::sixteenth, sound_notes::C4
	snd_cmp_byte	length_b::sixteenth, SOUND_NOTE_B3
	snd_cmp_byte	length_b::sixteenth, sound_notes::C4
	snd_cmp_byte	length_b::sixteenth, SOUND_NOTE_B3
	snd_cmp_byte	length_b::whole, sound_notes::C4
