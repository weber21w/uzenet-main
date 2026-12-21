.include	"sys/apu.i"
.include	"sys/fds.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	kt_apu_notes
	.export	kt_apu_notes_C2
	.export	kt_apu_notes_Cx2
	.export	kt_apu_notes_D2
	.export	kt_apu_notes_Dx2
	.export	kt_apu_notes_E2
	.export	kt_apu_notes_F2
	.export	kt_apu_notes_Fx2
	.export	kt_apu_notes_G2
	.export	kt_apu_notes_Gx2
	.export	kt_apu_notes_A2
	.export	kt_apu_notes_Ax2
	.export	kt_apu_notes_B2
kt_apu_notes:
kt_apu_notes_C2:	.word	(apu_chromatic_scale::C2<<1)
kt_apu_notes_Cx2:	.word	(apu_chromatic_scale::Cx2<<1)
kt_apu_notes_D2:	.word	(apu_chromatic_scale::D2<<1)-2
kt_apu_notes_Dx2:	.word	(apu_chromatic_scale::Dx2<<1)
kt_apu_notes_E2:	.word	(apu_chromatic_scale::E2<<1)
kt_apu_notes_F2:	.word	(apu_chromatic_scale::F2<<1)+2
kt_apu_notes_Fx2:	.word	(apu_chromatic_scale::Fx2<<1)
kt_apu_notes_G2:	.word	(apu_chromatic_scale::G2<<1)
kt_apu_notes_Gx2:	.word	(apu_chromatic_scale::Gx2<<1)
kt_apu_notes_A2:	.word	(apu_chromatic_scale::A2<<1)-4
kt_apu_notes_Ax2:	.word	(apu_chromatic_scale::Ax2<<1)-2
kt_apu_notes_B2:	.word	(apu_chromatic_scale::B2<<1)-2

	.export	kt_apu_notes_wave
	.export	kt_apu_notes_wave_Fx6
	.export	kt_apu_notes_wave_F6
	.export	kt_apu_notes_wave_E6
	.export	kt_apu_notes_wave_Dx6
	.export	kt_apu_notes_wave_D6
	.export	kt_apu_notes_wave_Cx6
	.export	kt_apu_notes_wave_C6
	.export	kt_apu_notes_wave_B5
	.export	kt_apu_notes_wave_Ax5
	.export	kt_apu_notes_wave_A5
	.export	kt_apu_notes_wave_Gx5
	.export	kt_apu_notes_wave_G5
kt_apu_notes_wave:
kt_apu_notes_wave_Fx6:	.word	(apu_chromatic_scale::Fx6)
kt_apu_notes_wave_F6:	.word	(apu_chromatic_scale::F6)+1
kt_apu_notes_wave_E6:	.word	(apu_chromatic_scale::E6)+1
kt_apu_notes_wave_Dx6:	.word	(apu_chromatic_scale::Dx6)+1
kt_apu_notes_wave_D6:	.word	(apu_chromatic_scale::D6)+1
kt_apu_notes_wave_Cx6:	.word	(apu_chromatic_scale::Cx6)+1
kt_apu_notes_wave_C6:	.word	(apu_chromatic_scale::C6)+1
kt_apu_notes_wave_B5:	.word	(apu_chromatic_scale::B5)+1
kt_apu_notes_wave_Ax5:	.word	(apu_chromatic_scale::Ax5)+1
kt_apu_notes_wave_A5:	.word	(apu_chromatic_scale::A5)+1
kt_apu_notes_wave_Gx5:	.word	(apu_chromatic_scale::Gx5)+1
kt_apu_notes_wave_G5:	.word	(apu_chromatic_scale::G5)+1
