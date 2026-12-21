.include	"sound.i"

	.export	apu_music_title_data
apu_music_title_data:

	.export apu_music_title_pulse_2
apu_music_title_pulse_2:
	snd_cmp_byte	length_d::quarterdot, sound_notes::C5
	snd_cmp_byte	length_d::half, sound_notes::A4
	snd_cmp_byte	length_d::eighth, sound_notes::none
	snd_cmp_byte	length_d::eighth, sound_notes::G4
	snd_cmp_byte	length_d::quarter, sound_notes::A4
	snd_cmp_byte	length_d::quarter, sound_notes::Ax4
	snd_cmp_byte	length_d::eighth, sound_notes::A4
	snd_cmp_byte	length_d::quarter, sound_notes::G4
	snd_cmp_byte	length_d::quarterdot, sound_notes::C5
	snd_cmp_byte	length_d::half, sound_notes::A4
	snd_cmp_byte	length_d::eighth, sound_notes::none
	snd_cmp_byte	length_d::eighth, sound_notes::G4
	snd_cmp_byte	length_d::quarter, sound_notes::A4
	snd_cmp_byte	length_d::quarter, sound_notes::Ax4
	snd_cmp_byte	length_d::eighth, sound_notes::A4
	snd_cmp_byte	length_d::quarter, sound_notes::G4
	snd_cmp_byte	length_d::eighth, sound_notes::A4
	snd_cmp_byte	length_d::quarter, sound_notes::Ax4
	snd_cmp_byte	length_d::quarter, sound_notes::C5
	snd_cmp_byte	length_d::eighth, sound_notes::Ax4
	snd_cmp_byte	length_d::quarter, sound_notes::A4
	snd_cmp_byte	length_d::eighth, sound_notes::Ax4
	snd_cmp_byte	length_d::quarter, sound_notes::C5
	snd_cmp_byte	length_d::quarter, sound_notes::D5
	snd_cmp_byte	length_d::eighth, sound_notes::C5
	snd_cmp_byte	length_d::eighth, sound_notes::D5
	snd_cmp_byte	length_d::eighth, sound_notes::E5
	snd_cmp_byte	length_d::half, sound_notes::F5
	snd_cmp_byte	length_d::half, sound_notes::G5
	snd_cmp_byte	length_d::whole, sound_notes::F5
	.byte	SND_TRACK_END

	.export	apu_music_title_triangle
apu_music_title_triangle:
	snd_cmp_byte	length_d::quarterdot, sound_notes::F3
	snd_cmp_byte	length_d::eighth, sound_notes::F3
	snd_cmp_byte	length_d::half, sound_notes::F3
	snd_cmp_byte	length_d::quarterdot, sound_notes::C4
	snd_cmp_byte	length_d::eighth, sound_notes::C4
	snd_cmp_byte	length_d::half, sound_notes::C4
	snd_cmp_byte	length_d::quarterdot, sound_notes::F3
	snd_cmp_byte	length_d::eighth, sound_notes::F3
	snd_cmp_byte	length_d::half, sound_notes::F3
	snd_cmp_byte	length_d::quarterdot, sound_notes::C4
	snd_cmp_byte	length_d::eighth, sound_notes::C4
	snd_cmp_byte	length_d::half, sound_notes::C4
	snd_cmp_byte	length_d::quarterdot, sound_notes::F4
	snd_cmp_byte	length_d::eighth, sound_notes::F4

.if	!.defined(CLS)
	snd_cmp_byte	length_d::half, sound_notes::F4
.else
	snd_cmp_byte	length_d::half, sound_notes::F3
.endif	; CLS

	snd_cmp_byte	length_d::quarterdot, sound_notes::Ax3
	snd_cmp_byte	length_d::eighth, sound_notes::Ax3
	snd_cmp_byte	length_d::half, sound_notes::Ax3
	snd_cmp_byte	length_d::quarter, sound_notes::Ax3
	snd_cmp_byte	length_d::quarter, sound_notes::F3
	snd_cmp_byte	length_d::quarter, sound_notes::C4
	snd_cmp_byte	length_d::quarter, sound_notes::G3
	snd_cmp_byte	length_d::quarter, sound_notes::F4
	snd_cmp_byte	length_d::quarter, sound_notes::C4
	snd_cmp_byte	length_d::half, sound_notes::F3

	.export	apu_music_title_pulse_1
apu_music_title_pulse_1:
	.byte	SND_TRACK_NOTE_LEN|length_d::quarter
		.byte	sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|length_d::eighth
		.byte	sound_notes::F3

	.byte	SND_TRACK_NOTE_LEN|length_d::quarter
		.byte	sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|length_d::eighth
		.byte	sound_notes::C4
		.byte	sound_notes::D4
		.byte	sound_notes::Dx4
		.byte	sound_notes::E4
		.byte	sound_notes::F4
		.byte	sound_notes::C4
		.byte	sound_notes::G4
		.byte	sound_notes::C4
		.byte	sound_notes::F4
		.byte	sound_notes::C4
		.byte	sound_notes::E4

	.byte	SND_TRACK_NOTE_LEN|length_d::quarter
		.byte	sound_notes::A4

	.byte	SND_TRACK_NOTE_LEN|length_d::eighth
		.byte	sound_notes::F3

	.byte	SND_TRACK_NOTE_LEN|length_d::quarter
		.byte	sound_notes::F4

	.byte	SND_TRACK_NOTE_LEN|length_d::eighth
		.byte	sound_notes::C4
		.byte	sound_notes::D4
		.byte	sound_notes::F4
		.byte	sound_notes::E4
		.byte	sound_notes::F4
		.byte	sound_notes::C4
		.byte	sound_notes::G4
		.byte	sound_notes::C4
		.byte	sound_notes::F4
		.byte	sound_notes::E4
		.byte	sound_notes::C4
		.byte	sound_notes::F4
		.byte	sound_notes::G4
		.byte	sound_notes::C4
		.byte	sound_notes::A4
		.byte	sound_notes::F4
		.byte	sound_notes::G4
		.byte	sound_notes::C4
		.byte	sound_notes::F4
		.byte	sound_notes::G4
		.byte	sound_notes::A4
		.byte	sound_notes::F4
		.byte	sound_notes::Ax4
		.byte	sound_notes::D4
		.byte	sound_notes::A4
		.byte	sound_notes::F4
		.byte	sound_notes::Ax4
		.byte	sound_notes::D5
		.byte	sound_notes::Ax4
		.byte	sound_notes::C5
		.byte	sound_notes::D5
		.byte	sound_notes::E5
		.byte	sound_notes::C5
		.byte	sound_notes::D5
		.byte	sound_notes::E5

	.byte	SND_TRACK_NOTE_LEN|length_d::sixteenth
		.byte	sound_notes::B4

.if	!.defined(PAL_V2)
	.byte	SND_TRACK_NOTE_LEN|length_d::sixteenthdot
.else
	.byte	SND_TRACK_NOTE_LEN|length_d::halfdot
.endif	; PAL_V2
		.byte	sound_notes::C5

	.byte	SND_TRACK_NOTE_LEN|length_d::quarter
		.byte	sound_notes::Gx3

	.byte	SND_TRACK_NOTE_LEN|length_d::eighth
		.byte	sound_notes::A3

	.byte	SND_TRACK_NOTE_LEN|length_d::whole
		.byte	sound_notes::F3

	.export	apu_music_title_noise
apu_music_title_noise:
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_LO_SHORT
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::quarter, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::quarter, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::quarter, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::quarter, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::quarter, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::eighth, SND_NOISE_HI_LONG
	snd_cmp_byte	length_d::whole, SND_NOISE_HI_LONG
