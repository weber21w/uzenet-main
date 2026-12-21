.include	"sound.i"

	.export	apu_music_respawn_player_data
apu_music_respawn_player_data:

	.export	apu_music_respawn_player_pulse_2
apu_music_respawn_player_pulse_2:
	snd_cmp_byte	length_b::halfdot, sound_notes::none
	snd_cmp_byte	length_b::halfdot, sound_notes::none
	.byte	SND_TRACK_END

	.export	apu_music_respawn_player_triangle
apu_music_respawn_player_triangle:
	snd_cmp_byte	length_b::eighth, sound_notes::C5
	snd_cmp_byte	length_b::eighth, sound_notes::C5
	snd_cmp_byte	length_b::eighth, sound_notes::E5
	snd_cmp_byte	length_b::eighth, sound_notes::G5
	snd_cmp_byte	length_b::eighth, sound_notes::none
	snd_cmp_byte	length_b::eighth, sound_notes::E5
	snd_cmp_byte	length_b::sixteenth, sound_notes::G5
	snd_cmp_byte	length_b::sixteenth, sound_notes::Gx5
	snd_cmp_byte	length_b::sixteenth, sound_notes::A5
	snd_cmp_byte	length_b::sixteenth, sound_notes::Ax5
	snd_cmp_byte	length_b::sixteenth, sound_notes::B5
	snd_cmp_byte	length_b::whole, sound_notes::C6
