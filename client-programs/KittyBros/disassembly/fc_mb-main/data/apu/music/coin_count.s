.include	"sound.i"

	.export	apu_music_coin_count_data
apu_music_coin_count_data:

	.export	apu_music_coin_count_pulse_2
apu_music_coin_count_pulse_2:
	snd_cmp_byte	length_a::half, sound_notes::G4
	.byte	SND_TRACK_END
