.include	"chr_ext.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	kt_flip_screen_player_chr_a
kt_flip_screen_player_chr_a:
	.byte	chr_title_obj::player_a+0
	.byte	chr_title_obj::player_a+1
	.byte	chr_title_obj::player_a+2
	.byte	chr_title_obj::player_a+3
	.byte	chr_title_obj::player_a+4
	.byte	chr_title_obj::player_a+5

	.export	kt_flip_screen_player_chr_b
kt_flip_screen_player_chr_b:
	.byte	chr_title_obj::player_a+6
	.byte	chr_title_obj::player_a+7
	.byte	chr_title_obj::player_a+8
	.byte	chr_title_obj::player_a+9
	.byte	chr_title_obj::player_a+10
	.byte	chr_title_obj::player_a+11

	.export	kt_flip_screen_player_chr_c
kt_flip_screen_player_chr_c:
	.byte	chr_title_obj::player_a+12
	.byte	chr_title_obj::player_a+13
	.byte	chr_title_obj::player_a+14
	.byte	chr_title_obj::player_a+15
	.byte	chr_title_obj::player_a+16
	.byte	chr_title_obj::player_a+17

	.export	kt_flip_screen_player_chr_d
kt_flip_screen_player_chr_d:
	.byte	chr_title_obj::player_a+1
	.byte	chr_title_obj::player_a+0
	.byte	chr_title_obj::player_a+3
	.byte	chr_title_obj::player_a+2
	.byte	chr_title_obj::player_a+5
	.byte	chr_title_obj::player_a+4

	.export	kt_flip_screen_player_chr_e
kt_flip_screen_player_chr_e:
	.byte	chr_title_obj::player_a+7
	.byte	chr_title_obj::player_a+6
	.byte	chr_title_obj::player_a+9
	.byte	chr_title_obj::player_a+8
	.byte	chr_title_obj::player_a+11
	.byte	chr_title_obj::player_a+10

	.export	kt_flip_screen_player_chr_f
kt_flip_screen_player_chr_f:
	.byte	chr_title_obj::player_a+13
	.byte	chr_title_obj::player_a+12
	.byte	chr_title_obj::player_a+15
	.byte	chr_title_obj::player_a+14
	.byte	chr_title_obj::player_a+17
	.byte	chr_title_obj::player_a+16

	.export	kt_flip_screen_player_chr_g
kt_flip_screen_player_chr_g:
	.byte	chr_title_obj::player_a+24
	.byte	chr_title_obj::player_a+25
	.byte	chr_title_obj::player_a+26
	.byte	chr_title_obj::player_a+27
	.byte	chr_title_obj::player_a+28
	.byte	chr_title_obj::player_a+29

	.export	kt_flip_screen_player_chr_h
kt_flip_screen_player_chr_h:
	.byte	chr_title_obj::player_a+25
	.byte	chr_title_obj::player_a+24
	.byte	chr_title_obj::player_a+27
	.byte	chr_title_obj::player_a+26
	.byte	chr_title_obj::player_a+29
	.byte	chr_title_obj::player_a+28
; ----------------------------------------------------------------------
	.export	kt_flip_screen_sidestepper_chr_a
kt_flip_screen_sidestepper_chr_a:
	.byte	chr_title_obj::sidestepper_a+0
	.byte	chr_title_obj::sidestepper_a+1
	.byte	chr_title_obj::sidestepper_b+0
	.byte	chr_title_obj::sidestepper_b+1

	.export	kt_flip_screen_sidestepper_chr_b
kt_flip_screen_sidestepper_chr_b:
	.byte	chr_title_obj::sidestepper_a+2
	.byte	chr_title_obj::sidestepper_a+3
	.byte	chr_title_obj::sidestepper_b+2
	.byte	chr_title_obj::sidestepper_b+3

	.export	kt_flip_screen_sidestepper_chr_c
kt_flip_screen_sidestepper_chr_c:
	.byte	chr_title_obj::sidestepper_a+4
	.byte	chr_title_obj::sidestepper_a+5
	.byte	chr_title_obj::sidestepper_b+4
	.byte	chr_title_obj::sidestepper_b+5
