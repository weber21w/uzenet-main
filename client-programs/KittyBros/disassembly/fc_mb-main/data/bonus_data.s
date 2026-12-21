.include	"sys/ppu.i"

.include	"charmap.i"
.include	"chr.i"

.linecont	+

; rlist_player_name_a - player a name for bonus display
	.export	rlist_player_name_a
rlist_player_name_a:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"MARIO"
	:
; ----------------------------------------------------------------------
; rlist_player_name_b - player b name for bonus display
	.export	rlist_player_name_b
rlist_player_name_b:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"LUIGI"
	:
; ----------------------------------------------------------------------
.if	!.defined(V2)
BONUS_PLAYER_OAM_A	= chr_obj::player+19
BONUS_PLAYER_OAM_B	= chr_obj::player+18
BONUS_PLAYER_OAM_C	= chr_obj::player+21
BONUS_PLAYER_OAM_D	= chr_obj::player+20
BONUS_PLAYER_OAM_E	= chr_obj::player+23
BONUS_PLAYER_OAM_F	= chr_obj::player+22
.else
BONUS_PLAYER_OAM_A	= chr_obj::player+1
BONUS_PLAYER_OAM_B	= chr_obj::player+0
BONUS_PLAYER_OAM_C	= chr_obj::player+17
BONUS_PLAYER_OAM_D	= chr_obj::player+16
BONUS_PLAYER_OAM_E	= chr_obj::player+19
BONUS_PLAYER_OAM_F	= chr_obj::player+18
.endif	; KT

; bonus_oam_player - player sprites for bonus display
	.export	bonus_oam_player, bonus_oam_player_a, bonus_oam_player_a_end
bonus_oam_player:
; bonus_oam_player_a - player a sprites for bonus display
bonus_oam_player_a:
	.byte	64, BONUS_PLAYER_OAM_A, obj_attr::h_flip|obj_attr::color0, 32
	.byte	64, BONUS_PLAYER_OAM_B, obj_attr::h_flip|obj_attr::color0, 40
	.byte	72, BONUS_PLAYER_OAM_C, obj_attr::h_flip|obj_attr::color0, 32
	.byte	72, BONUS_PLAYER_OAM_D, obj_attr::h_flip|obj_attr::color0, 40
	.byte	80, BONUS_PLAYER_OAM_E, obj_attr::h_flip|obj_attr::color0, 32
	.byte	80, BONUS_PLAYER_OAM_F, obj_attr::h_flip|obj_attr::color0, 40
bonus_oam_player_a_end:
; ----------------------------------------------------------------------
; bonus_oam_player_b - player b sprites for bonus display
	.export	bonus_oam_player_b, bonus_oam_player_b_end
bonus_oam_player_b:
	.byte	120, BONUS_PLAYER_OAM_A, obj_attr::h_flip|obj_attr::color1, 32
	.byte	120, BONUS_PLAYER_OAM_B, obj_attr::h_flip|obj_attr::color1, 40
	.byte	128, BONUS_PLAYER_OAM_C, obj_attr::h_flip|obj_attr::color1, 32
	.byte	128, BONUS_PLAYER_OAM_D, obj_attr::h_flip|obj_attr::color1, 40
	.byte	136, BONUS_PLAYER_OAM_E, obj_attr::h_flip|obj_attr::color1, 32
	.byte	136, BONUS_PLAYER_OAM_F, obj_attr::h_flip|obj_attr::color1, 40
bonus_oam_player_b_end:
	.assert	((bonus_oam_player_b_end-bonus_oam_player_b)=(bonus_oam_player_a_end-bonus_oam_player_a))\
	,error\
	,"bonus_oam_player_b mis-sized"
; ----------------------------------------------------------------------
; dlist_perfect - perfect message for bonus
	.export	dlist_perfect
dlist_perfect:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"PERFECT!"
	:
; ----------------------------------------------------------------------
; dlist_bonus_5000pts - 5000pts message for bonus
	.export	dlist_bonus_5000pts
dlist_bonus_5000pts:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"5000PTS'"
	:
; ----------------------------------------------------------------------
; dlist_bonus_3000pts - 3000pts message for bonus
	.export	dlist_bonus_3000pts
dlist_bonus_3000pts:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"3000PTS'"
	:
; ----------------------------------------------------------------------
; dlist_bonus_no_bonus - message for no bonus
	.export	dlist_bonus_no_bonus
dlist_bonus_no_bonus:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"     NO BONUS."
	:
