.include	"actor.i"

; ----------------------------------------------------------------------
	.export	actor_ani_tbl
actor_ani_tbl:
; ----------------------------------------------------------------------
	.export	actor_ani_player_walk
actor_ani_player_walk:
	.byte	actor_render_frames::player_b
	.byte	actor_render_frames::player_d
	.byte	actor_render_frames::player_c
	.byte	actor_render_frames::player_d

	.byte	ACTOR_ANI_JMP, actor_ani_ids::player_walk
; ----------------------------------------------------------------------
	.export	actor_ani_player_skid
actor_ani_player_skid:
	.byte	actor_render_frames::player_e
	.byte	actor_render_frames::player_f

	.byte	ACTOR_ANI_JMP, actor_ani_ids::player_skid
; ----------------------------------------------------------------------
	.export	actor_ani_splash
actor_ani_splash:
	.byte	actor_render_frames::splash_a
	.byte	actor_render_frames::splash_b
	.byte	actor_render_frames::splash_c

	.byte	ACTOR_ANI_JMP, actor_ani_ids::splash
; ----------------------------------------------------------------------
	.export	actor_ani_shellcreeper
actor_ani_shellcreeper:

	.byte	actor_render_frames::shellcreeper_a
	.byte	actor_render_frames::shellcreeper_a
	.byte	actor_render_frames::shellcreeper_b
	.byte	actor_render_frames::shellcreeper_b
	.byte	actor_render_frames::shellcreeper_c
	.byte	actor_render_frames::shellcreeper_c

	.byte	ACTOR_ANI_JMP, actor_ani_ids::shellcreeper
; ----------------------------------------------------------------------
	.export	actor_ani_sidestepper
actor_ani_sidestepper:
	.byte	actor_render_frames::sidestepper_a
	.byte	actor_render_frames::sidestepper_a
	.byte	actor_render_frames::sidestepper_b
	.byte	actor_render_frames::sidestepper_b
	.byte	actor_render_frames::sidestepper_a
	.byte	actor_render_frames::sidestepper_a
	.byte	actor_render_frames::sidestepper_c
	.byte	actor_render_frames::sidestepper_c

	.byte	ACTOR_ANI_JMP, actor_ani_ids::sidestepper
; ----------------------------------------------------------------------
	.export	actor_ani_sidestepper_agro
actor_ani_sidestepper_agro:
	.byte	actor_render_frames::sidestepper_d
	.byte	actor_render_frames::sidestepper_d
	.byte	actor_render_frames::sidestepper_e
	.byte	actor_render_frames::sidestepper_e
	.byte	actor_render_frames::sidestepper_d
	.byte	actor_render_frames::sidestepper_d
	.byte	actor_render_frames::sidestepper_f
	.byte	actor_render_frames::sidestepper_f

	.byte	ACTOR_ANI_JMP, actor_ani_ids::sidestepper_agro
; ----------------------------------------------------------------------
	.export	actor_ani_fighterfly
actor_ani_fighterfly:
	.byte	actor_render_frames::fighterfly_a
	.byte	actor_render_frames::fighterfly_b
	.byte	actor_render_frames::fighterfly_c
	.byte	actor_render_frames::fighterfly_b

	.byte	ACTOR_ANI_JMP, actor_ani_ids::fighterfly
; ----------------------------------------------------------------------
	.export	actor_ani_coin
actor_ani_coin:
	.byte	actor_render_frames::coin_a
	.byte	actor_render_frames::coin_b
	.byte	actor_render_frames::coin_c
	.byte	actor_render_frames::coin_d
	.byte	actor_render_frames::coin_e

	.byte	ACTOR_ANI_JMP, actor_ani_ids::coin
; ----------------------------------------------------------------------
	.export	actor_ani_slipice
actor_ani_slipice:
	.byte	actor_render_frames::slipice_a
	.byte	actor_render_frames::slipice_b
	.byte	actor_render_frames::slipice_c

	.byte	ACTOR_ANI_JMP, actor_ani_ids::slipice
; ----------------------------------------------------------------------
	.export	actor_ani_fireball
actor_ani_fireball:
	.byte	actor_render_frames::fireball_a
	.byte	actor_render_frames::fireball_a
	.byte	actor_render_frames::fireball_b
	.byte	actor_render_frames::fireball_b
	.byte	actor_render_frames::fireball_c
	.byte	actor_render_frames::fireball_c
	.byte	actor_render_frames::fireball_d
	.byte	actor_render_frames::fireball_d

	.byte	ACTOR_ANI_JMP, actor_ani_ids::fireball
