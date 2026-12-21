.include	"sound.i"

	.export	apu_music_perfect_data
apu_music_perfect_data:

	.export	apu_music_perfect_pulse_2
apu_music_perfect_pulse_2:
	snd_cmp_byte	length_a::eighth, sound_notes::G4
	snd_cmp_byte	length_a::eighth, sound_notes::B4
	snd_cmp_byte	length_a::eighth, sound_notes::D5
	snd_cmp_byte	length_a::eighth, sound_notes::F5
	snd_cmp_byte	length_a::eighth, sound_notes::G5
	snd_cmp_byte	length_a::eighth, sound_notes::F5
	snd_cmp_byte	length_a::eighth, sound_notes::D5
	snd_cmp_byte	length_a::eighth, sound_notes::B4
	snd_cmp_byte	length_a::whole, sound_notes::G4
	.byte	SND_TRACK_END

	.export apu_music_perfect_triangle
apu_music_perfect_triangle:
	snd_cmp_byte	length_a::half, sound_notes::G4
	snd_cmp_byte	length_a::half, sound_notes::D4
	snd_cmp_byte	length_a::whole, sound_notes::G3
