.include	"const.i"
.include	"joypad.i"

; ----------------------------------------------------------------------
; demo_joypad_a - player a demo inputs
	.export	demo_joypad_a
demo_joypad_a:
.if	!.defined(PAL)
	.byte	joypad_button::none, 92
	.byte	joypad_button::right, 80
	.byte	joypad_button::none, 16
	.byte	joypad_button::left, 20
	.byte	joypad_button::face_a|joypad_button::left, 64
	.byte	joypad_button::none, 16
	.byte	joypad_button::right, 40
	.byte	joypad_button::none, 80
	.byte	joypad_button::face_a, 64
	.byte	joypad_button::left, 40
	.byte	joypad_button::none, 20
	.byte	joypad_button::right, 16
	.byte	joypad_button::face_a|joypad_button::right, 64
	.byte	joypad_button::none, 72
	.byte	joypad_button::right, 48
	.byte	joypad_button::face_a|joypad_button::right, 48
	.byte	joypad_button::right, 16
	.byte	joypad_button::none, 16
	.byte	joypad_button::left, 69
	.byte	joypad_button::face_a|joypad_button::left, 64
	.byte	joypad_button::left, 32
	.byte	joypad_button::none, 8
	.byte	joypad_button::right, 64
	.byte	joypad_button::face_a|joypad_button::right, 64
.else
.if	!.defined(V2)
	.byte	joypad_button::none, 112
	.byte	joypad_button::right, 56
	.byte	joypad_button::none, 16
	.byte	joypad_button::left, 24
	.byte	joypad_button::face_a|joypad_button::left, 1
	.byte	joypad_button::right, 56
	.byte	joypad_button::face_a, 96
	.byte	joypad_button::face_a, 72
	.byte	joypad_button::left, 14
	.byte	joypad_button::face_a|joypad_button::left, 64
	.byte	joypad_button::none, 16
	.byte	joypad_button::right, 16
	.byte	joypad_button::face_a|joypad_button::right, 88
	.byte	joypad_button::none, 64
	.byte	joypad_button::face_a, 48
	.byte	joypad_button::face_a, 32
	.byte	joypad_button::right, 32
	.byte	joypad_button::left, 136
	.byte	joypad_button::right, 32
	.byte	joypad_button::face_a, 64
	.byte	joypad_button::left, 96
	.byte	joypad_button::face_a|joypad_button::left, 48
	.byte	joypad_button::right, 80
	.byte	joypad_button::face_a|joypad_button::right, 128
.else
	.byte	joypad_button::none, 76
	.byte	joypad_button::right, 66
	.byte	joypad_button::none, 10
	.byte	joypad_button::left, 16
	.byte	joypad_button::face_a|joypad_button::left, 53
	.byte	joypad_button::none, 16
	.byte	joypad_button::right, 16
	.byte	joypad_button::none, 32
	.byte	joypad_button::face_a, 53
	.byte	joypad_button::left, 96
	.byte	joypad_button::none, 16
	.byte	joypad_button::face_a|joypad_button::left, 53
	.byte	joypad_button::left, 32
	.byte	joypad_button::none, 60
	.byte	joypad_button::right, 40
	.byte	joypad_button::face_a|joypad_button::right, 48
	.byte	joypad_button::right, 48
	.byte	joypad_button::none, 10
	.byte	joypad_button::left, 72
	.byte	joypad_button::face_a|joypad_button::left, 53
	.byte	joypad_button::left, 16
	.byte	joypad_button::none, 6
	.byte	joypad_button::right, 16
	.byte	joypad_button::face_a|joypad_button::right, 53
.endif	; V2
.endif	; PAL
	.byte	LIST_END
; ----------------------------------------------------------------------
; demo_joypad_b - player b demo inputs
	.export	demo_joypad_b
demo_joypad_b:
.if	!.defined(PAL)
	.byte	joypad_button::none, 48
	.byte	joypad_button::left, 80
	.byte	joypad_button::none, 16
	.byte	joypad_button::right, 24
	.byte	joypad_button::face_a|joypad_button::right, 48
	.byte	joypad_button::face_a|joypad_button::right, 24
	.byte	joypad_button::none, 16
	.byte	joypad_button::left, 36
	.byte	joypad_button::face_a|joypad_button::left, 96
	.byte	joypad_button::face_a|joypad_button::left, 64
	.byte	joypad_button::none, 8
	.byte	joypad_button::right, 36
	.byte	joypad_button::face_a|joypad_button::right, 64
	.byte	joypad_button::none, 24
	.byte	joypad_button::left, 16
	.byte	joypad_button::face_a|joypad_button::left, 64
	.byte	joypad_button::none, 64
	.byte	joypad_button::right, 96
	.byte	joypad_button::none, 80
	.byte	joypad_button::right, 255
.else
.if	!.defined(V2)
	.byte	joypad_button::none, 160
	.byte	joypad_button::left, 56
	.byte	joypad_button::right, 32
	.byte	joypad_button::face_a|joypad_button::right, 64
	.byte	joypad_button::none, 32
	.byte	joypad_button::left, 16
	.byte	joypad_button::face_a|joypad_button::left, 57
	.byte	joypad_button::face_a|joypad_button::left, 32
	.byte	joypad_button::none, 48
	.byte	joypad_button::left, 8
	.byte	joypad_button::face_a|joypad_button::left, 64
	.byte	joypad_button::face_a, 144
	.byte	joypad_button::left, 32
	.byte	joypad_button::right, 48
	.byte	joypad_button::face_a|joypad_button::right, 80
	.byte	joypad_button::none, 80
	.byte	joypad_button::right, 184
	.byte	joypad_button::face_a|joypad_button::right, 128
	.byte	joypad_button::none, 80
	.byte	joypad_button::right, 255
.else
	.byte	joypad_button::none, 40
	.byte	joypad_button::left, 66
	.byte	joypad_button::none, 10
	.byte	joypad_button::right, 20
	.byte	joypad_button::face_a|joypad_button::right, 40
	.byte	joypad_button::face_a|joypad_button::right, 20
	.byte	joypad_button::none, 10
	.byte	joypad_button::left, 30
	.byte	joypad_button::face_a|joypad_button::left, 80
	.byte	joypad_button::left, 96
	.byte	joypad_button::none, 6
	.byte	joypad_button::right, 42
	.byte	joypad_button::face_a, 48
	.byte	joypad_button::none, 20
	.byte	joypad_button::right, 48
	.byte	joypad_button::face_a|joypad_button::left, 64
	.byte	joypad_button::left, 53
	.byte	joypad_button::right, 80
	.byte	joypad_button::none, 66
	.byte	joypad_button::right, 255
.endif	; V2
.endif	; PAL
