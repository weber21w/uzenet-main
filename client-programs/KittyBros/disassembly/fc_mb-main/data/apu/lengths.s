; ----------------------------------------------------------------------
; apu_note_lengths - note length tables
	.export	apu_note_lengths
apu_note_lengths:
	.if	.defined(PAL_V2)
	.export	apu_note_lengths_pal_a
	.export	apu_note_length_pal_a_sixteenth
	.export	apu_note_length_pal_a_eighth
	.export	apu_note_length_pal_a_quarter
	.export	apu_note_length_pal_a_half
	.export	apu_note_length_pal_a_whole
	.export	apu_note_length_pal_a_quarterdot
	.export	apu_note_length_pal_a_halfdot
apu_note_lengths_pal_a:
apu_note_length_pal_a_sixteenth:	.byte	3
apu_note_length_pal_a_eighth:		.byte	6
apu_note_length_pal_a_quarter:		.byte	12
apu_note_length_pal_a_half:		.byte	24
apu_note_length_pal_a_whole:		.byte	48
apu_note_length_pal_a_quarterdot:	.byte	18
apu_note_length_pal_a_halfdot:		.byte	36
	.endif	; PAL_V2

	.export	apu_note_lengths_a
	.export	apu_note_length_a_sixteenth
	.export	apu_note_length_a_eighth
	.export	apu_note_length_a_quarter
	.export	apu_note_length_a_half
	.export	apu_note_length_a_whole
	.export	apu_note_length_a_quarterdot
	.export	apu_note_length_a_halfdot
apu_note_lengths_a:
apu_note_length_a_sixteenth:	.byte	3
apu_note_length_a_eighth:	.byte	7
apu_note_length_a_quarter:	.byte	14
apu_note_length_a_half:		.byte	28
apu_note_length_a_whole:	.byte	56
apu_note_length_a_quarterdot:	.byte	21
apu_note_length_a_halfdot:	.byte	42

.if	.defined(PAL_V2)
	.byte	4
.endif	; PAL_V2

	.export	apu_note_lengths_b
	.export	apu_note_length_b_sixteenth
	.export	apu_note_length_b_eighth
	.export	apu_note_length_b_quarter
	.export	apu_note_length_b_half
	.export	apu_note_length_b_whole
	.export	apu_note_length_b_quarterdot
	.export	apu_note_length_b_halfdot
.if	!.defined(PAL_V2)
	.export	apu_note_length_b_sixteenthdot
apu_note_lengths_b:
apu_note_length_b_sixteenth:	.byte	4
apu_note_length_b_eighth:	.byte	8
apu_note_length_b_quarter:	.byte	16
apu_note_length_b_half:		.byte	32
apu_note_length_b_whole:	.byte	64
apu_note_length_b_quarterdot:	.byte	24
apu_note_length_b_halfdot:	.byte	48
apu_note_length_b_sixteenthdot:	.byte	6
.else
apu_note_lengths_b:
apu_note_length_b_sixteenth:	.byte	4
apu_note_length_b_eighth:	.byte	8
apu_note_length_b_quarter:	.byte	16
apu_note_length_b_half:		.byte	33
apu_note_length_b_whole:	.byte	66
apu_note_length_b_quarterdot:	.byte	24
apu_note_length_b_halfdot:	.byte	49
.endif	; PAL_V2

	.export	apu_note_lengths_c
	.export	apu_note_length_c_sixteenth
	.export	apu_note_length_c_eighth
	.export	apu_note_length_c_quarter
	.export	apu_note_length_c_half
	.export	apu_note_length_c_whole
	.export	apu_note_length_c_quarterdot
.if	!.defined(PAL_V2)
	.export	apu_note_length_c_halfdot
apu_note_lengths_c:
apu_note_length_c_sixteenth:	.byte	5
apu_note_length_c_eighth:	.byte	10
apu_note_length_c_quarter:	.byte	20
apu_note_length_c_half:		.byte	40
apu_note_length_c_whole:	.byte	80
apu_note_length_c_quarterdot:	.byte	30
apu_note_length_c_halfdot:	.byte	60
.else
	.export	apu_note_length_c_sixteenthdot
apu_note_lengths_c:
apu_note_length_c_sixteenth:	.byte	4
apu_note_length_c_eighth:	.byte	9
apu_note_length_c_quarter:	.byte	18
apu_note_length_c_half:		.byte	36
apu_note_length_c_whole:	.byte	72
apu_note_length_c_quarterdot:	.byte	27
apu_note_length_c_sixteenthdot:	.byte	6
.endif	; PAL_V2

.if	!.defined(PAL_V2)
	.export	apu_note_lengths_d
	.export	apu_note_length_d_sixteenth
	.export	apu_note_length_d_eighth
	.export	apu_note_length_d_quarter
	.export	apu_note_length_d_half
	.export	apu_note_length_d_whole
	.export	apu_note_length_d_quarterdot
	.export	apu_note_length_d_sixteenthdot
apu_note_lengths_d:
apu_note_length_d_sixteenth:	.byte	4
apu_note_length_d_eighth:	.byte	11
apu_note_length_d_quarter:	.byte	22
apu_note_length_d_half:		.byte	44
apu_note_length_d_whole:	.byte	88
apu_note_length_d_quarterdot:	.byte	33
apu_note_length_d_sixteenthdot:	.byte	7
.else
	.export	apu_note_lengths_d
	.export	apu_note_length_d_sixteenth
	.export	apu_note_length_d_eighth
	.export	apu_note_length_d_quarter
	.export	apu_note_length_d_half
	.export	apu_note_length_d_whole
	.export	apu_note_length_d_quarterdot
	.export	apu_note_length_d_halfdot
apu_note_lengths_d:
apu_note_length_d_sixteenth:	.byte	8
apu_note_length_d_eighth:	.byte	16
apu_note_length_d_quarter:	.byte	32
apu_note_length_d_half:		.byte	64
apu_note_length_d_whole:	.byte	128
apu_note_length_d_quarterdot:	.byte	48
apu_note_length_d_halfdot:	.byte	96
.endif	; PAL_V2
