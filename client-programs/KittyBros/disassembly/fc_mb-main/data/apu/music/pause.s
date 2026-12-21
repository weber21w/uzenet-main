.include	"sound.i"

	.export	apu_music_pause_data
apu_music_pause_data:

	.export	apu_music_pause_pulse_2
apu_music_pause_pulse_2:
	snd_cmp_byte	length_c::sixteenth, sound_notes::C6
	snd_cmp_byte	length_c::sixteenth, sound_notes::G5
	snd_cmp_byte	length_c::sixteenth, sound_notes::C6
	snd_cmp_byte	length_c::sixteenth, sound_notes::G5
	snd_cmp_byte	length_c::sixteenth, sound_notes::C6
	snd_cmp_byte	length_c::sixteenth, sound_notes::G5
	snd_cmp_byte	length_c::sixteenth, sound_notes::C6
	snd_cmp_byte	length_c::half, sound_notes::G5
	.byte	SND_TRACK_END
