.include	"sys/apu.i"

; ----------------------------------------------------------------------
; apu_notes - note assignments
	.export apu_notes
	.export	apu_note_B3
	.export	apu_note_none
	.export	apu_note_C6
	.export	apu_note_C5
	.export	apu_note_Cx5
	.export	apu_note_D5
	.export	apu_note_Dx5
	.export	apu_note_E5
	.export	apu_note_F5
	.export	apu_note_G5
	.export	apu_note_Gx5
	.export	apu_note_A5
	.export	apu_note_Ax5
	.export	apu_note_B5
	.export	apu_note_C4
	.export	apu_note_D4
	.export	apu_note_Dx4
	.export	apu_note_E4
	.export	apu_note_F4
	.export	apu_note_G4
	.export	apu_note_Gx4
	.export	apu_note_A4
	.export	apu_note_Ax4
	.export	apu_note_B4
	.export	apu_note_D3
	.export	apu_note_F3
	.export	apu_note_G3
	.export	apu_note_Gx3
	.export	apu_note_A3
	.export	apu_note_Ax3
	.export	apu_note_C2
	.export	apu_note_D2
	.export	apu_note_E2
	.export	apu_note_F2
	.export	apu_note_G2
	.export	apu_note_B2
	.export	apu_note_E6
apu_notes:
apu_note_B3:	.dbyt	apu_chromatic_scale::B3-1
apu_note_none:	.dbyt	apu_chromatic_scale::none
apu_note_C6:	.dbyt	apu_chromatic_scale::C6-2
apu_note_C5:	.dbyt	apu_chromatic_scale::C5-2
apu_note_Cx5:	.dbyt	apu_chromatic_scale::Cx5-2
apu_note_D5:	.dbyt	apu_chromatic_scale::D5-1
apu_note_Dx5:	.dbyt	apu_chromatic_scale::Dx5-2
apu_note_E5:	.dbyt	apu_chromatic_scale::E5-2
apu_note_F5:	.dbyt	apu_chromatic_scale::F5-1
apu_note_G5:	.dbyt	apu_chromatic_scale::G5-2
apu_note_Gx5:	.dbyt	apu_chromatic_scale::Gx5-2
apu_note_A5:	.dbyt	apu_chromatic_scale::A5-1
apu_note_Ax5:	.dbyt	apu_chromatic_scale::Ax5-2
apu_note_B5:	.dbyt	apu_chromatic_scale::B5-1
apu_note_C4:	.dbyt	apu_chromatic_scale::C4-1

.if	.defined(CLS)
	.export	apu_note_Cx4
apu_note_Cx4:	.dbyt	apu_chromatic_scale::Cx4-1
.endif	; CLS

apu_note_D4:	.dbyt	apu_chromatic_scale::D4-1
apu_note_Dx4:	.dbyt	apu_chromatic_scale::Dx4-1
apu_note_E4:	.dbyt	apu_chromatic_scale::E4-1
apu_note_F4:	.dbyt	apu_chromatic_scale::F4-1
apu_note_G4:	.dbyt	apu_chromatic_scale::G4-1
apu_note_Gx4:	.dbyt	apu_chromatic_scale::Gx4-1
apu_note_A4:	.dbyt	apu_chromatic_scale::A4-1
apu_note_Ax4:	.dbyt	apu_chromatic_scale::Ax4-2
apu_note_B4:	.dbyt	apu_chromatic_scale::B4-1

.if	!.defined(CLS)
	.export	apu_note_C3
apu_note_C3:	.dbyt	apu_chromatic_scale::C3
.endif	; !CLS

apu_note_D3:	.dbyt	apu_chromatic_scale::D3-1

.if	!.defined(CLS)
	.export	apu_note_E3
apu_note_E3:	.dbyt	apu_chromatic_scale::E3-1
.endif	; !CLS

apu_note_F3:	.dbyt	apu_chromatic_scale::F3-1
apu_note_G3:	.dbyt	apu_chromatic_scale::G3+4
apu_note_Gx3:	.dbyt	apu_chromatic_scale::Gx3+4
apu_note_A3:	.dbyt	apu_chromatic_scale::A3
apu_note_Ax3:	.dbyt	apu_chromatic_scale::Ax3-13

.if	.defined(CLS)
	.export	apu_note_B3_b
apu_note_B3_b:	.dbyt	apu_chromatic_scale::B3-1
.endif	; CLS

apu_note_C2:	.dbyt	apu_chromatic_scale::C2
apu_note_D2:	.dbyt	apu_chromatic_scale::D2-1
apu_note_E2:	.dbyt	apu_chromatic_scale::E2
apu_note_F2:	.dbyt	apu_chromatic_scale::F2
apu_note_G2:	.dbyt	apu_chromatic_scale::G2
apu_note_B2:	.dbyt	apu_chromatic_scale::B2-1
apu_note_E6:	.dbyt	apu_chromatic_scale::E6-2

.if	.defined(CLS)
	.export	apu_note_Dx3
	.export	apu_note_C3
apu_note_Dx3:	.dbyt	apu_chromatic_scale::Dx3+14
apu_note_C3:	.dbyt	apu_chromatic_scale::C3-1
.endif	; CLS
