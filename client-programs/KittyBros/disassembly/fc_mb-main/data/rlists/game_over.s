.include	"charmap.i"

; ----------------------------------------------------------------------
; rlist_string_game_over_a - player a game over text
	.export	rlist_string_game_over_a
rlist_string_game_over_a:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"MARIO GAME OVER"
	:
; ----------------------------------------------------------------------
; rlist_string_game_over - shared game over text
	.export	rlist_string_game_over
rlist_string_game_over:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"   GAME OVER   "
	:
; ----------------------------------------------------------------------
; rlist_string_game_over_b - player b game over text
	.export	rlist_string_game_over_b
rlist_string_game_over_b:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"LUIGI GAME OVER"
	:
; ----------------------------------------------------------------------
; rlist_string_game_over_blank - empty game over text
	.export	rlist_string_game_over_blank
rlist_string_game_over_blank:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"               "
	:
