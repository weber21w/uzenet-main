.include	"const.i"
.include	"chr.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; actor_ani_tbl - player and actor animation table
	.export	actor_ani_tbl
actor_ani_tbl:
; ----------------------------------------------------------------------
; actor_ani_player_walk - normal player walking
	.export	actor_ani_player_walk
actor_ani_player_walk:
	.byte	chr_obj::player+6
	.byte	chr_obj::player+12
	.byte	chr_obj::player+0
	.byte	chr_obj::player+12

	.byte	ACTOR_ANI_JMP, actor_ani_ids::player_walk
; ----------------------------------------------------------------------
; actor_ani_player_skid - player skidding
	.export	actor_ani_player_skid
actor_ani_player_skid:
	.byte	chr_obj::player+38
	.byte	chr_obj::player+44

	.byte	ACTOR_ANI_JMP, actor_ani_ids::player_skid
; ----------------------------------------------------------------------
; actor_ani_shellcreeper - shellcreeper enemy
	.export	actor_ani_shellcreeper
actor_ani_shellcreeper:
	.byte	chr_obj::shellcreeper+0
	.byte	chr_obj::shellcreeper+2
	.byte	chr_obj::shellcreeper+0
	.byte	chr_obj::shellcreeper+4

	.byte	ACTOR_ANI_JMP, actor_ani_ids::shellcreeper
; ----------------------------------------------------------------------
; actor_ani_sidestepper - sidestepper enemy
	.export	actor_ani_sidestepper
actor_ani_sidestepper:
	.byte	chr_obj::sidestepper+0
	.byte	chr_obj::sidestepper+0
	.byte	chr_obj::sidestepper+3
	.byte	chr_obj::sidestepper+3
	.byte	chr_obj::sidestepper+0
	.byte	chr_obj::sidestepper+0
	.byte	chr_obj::sidestepper+6
	.byte	chr_obj::sidestepper+6

	.byte	ACTOR_ANI_JMP, actor_ani_ids::sidestepper
; ----------------------------------------------------------------------
; actor_ani_sidestepper_agro - angry sidestepper enemy
	.export	actor_ani_sidestepper_agro
actor_ani_sidestepper_agro:
	.byte	chr_obj::sidestepper_agro+0
	.byte	chr_obj::sidestepper_agro+0
	.byte	chr_obj::sidestepper_agro+3
	.byte	chr_obj::sidestepper_agro+3
	.byte	chr_obj::sidestepper_agro+0
	.byte	chr_obj::sidestepper_agro+0
	.byte	chr_obj::sidestepper_agro+6
	.byte	chr_obj::sidestepper_agro+6

	.byte	ACTOR_ANI_JMP, actor_ani_ids::sidestepper_agro
; ----------------------------------------------------------------------
; actor_ani_fighterfly - fighterfly enemy
	.export	actor_ani_fighterfly
actor_ani_fighterfly:
	.byte	chr_obj::fighterfly+0
	.byte	chr_obj::fighterfly+0
	.byte	chr_obj::fighterfly+3
	.byte	chr_obj::fighterfly+3
	.byte	chr_obj::fighterfly+6
	.byte	chr_obj::fighterfly+6

	.byte	ACTOR_ANI_JMP, actor_ani_ids::fighterfly
; ----------------------------------------------------------------------
; actor_ani_coin - bonus coin
	.export	actor_ani_coin
actor_ani_coin:
	.byte	chr_obj::coin+1
	.byte	chr_obj::coin+3
	.byte	chr_obj::coin+5
	.byte	chr_obj::coin+7
	.byte	chr_obj::coin+9

	.byte	ACTOR_ANI_JMP, actor_ani_ids::coin
; ----------------------------------------------------------------------
; actor_ani_slipice - slipice enemy
	.export	actor_ani_slipice
actor_ani_slipice:
	.byte	chr_obj::slipice+2
	.byte	chr_obj::slipice+4
	.byte	chr_obj::slipice+6

	.byte	ACTOR_ANI_JMP, actor_ani_ids::slipice
; ----------------------------------------------------------------------
; actor_ani_splash - splash animation
	.export	actor_ani_splash
actor_ani_splash:
	.byte	chr_obj::splash+0
	.byte	chr_obj::splash+4
	.byte	chr_obj::splash+8

	.byte	ACTOR_ANI_JMP, actor_ani_ids::splash
; ----------------------------------------------------------------------
; actor_ani_fireball - fireball enemy
	.export	actor_ani_fireball
actor_ani_fireball:
	.byte	chr_obj::fireball+0
	.byte	chr_obj::fireball+1
	.byte	chr_obj::fireball+2
	.byte	chr_obj::fireball+3

	.byte	ACTOR_ANI_JMP, actor_ani_ids::fireball
