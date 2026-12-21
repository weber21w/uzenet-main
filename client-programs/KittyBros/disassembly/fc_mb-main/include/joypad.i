.ifndef JOYPAD_I
JOYPAD_I	= 1

.include	"mem.i"

; --------------------------------Enums---------------------------------
	; joypad_button - bit masks for joypad button presses
	.enum	joypad_button
		right	= %00000001	; d-pad right
		left	= %00000010	; d-pad left
		down	= %00000100	; d-pad down
		up	= %00001000	; d-pad up
		start	= %00010000	; start
		select	= %00100000	; select
		face_b	= %01000000	; B
		face_a	= %10000000	; A
		none	= %00000000	; no buttons
		all	= %11111111	; all buttons
	.endenum
; ---------------------------Scratch Memory-----------------------------
joypad_bits		= zp_byte_00	; tmporary buffer for joypad_read_do

.if	(!.defined(AC))&&(!.defined(V2))
	TITLE_BUTTON_MASK	= (joypad_button::select|joypad_button::start)
.else
	TITLE_BUTTON_MASK	= (joypad_button::select|joypad_button::start|joypad_button::up|joypad_button::down)
.endif

.endif	; JOYPAD_I
