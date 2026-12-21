.include	"const.i"
.include	"chr.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; ani_script_shellcreeper - animation data for shellcreeper enemies
	.export	ani_script_shellcreeper
ani_script_shellcreeper:
	.addr	actor_enemy_ani
	.addr	actor_shellcreeper_ani_flipped

.if	!.defined(V2)
	.byte	chr_obj::shellcreeper+6
.else
	.byte	actor_render_frames::shellcreeper_g
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SHELLCREEPER

.if	!.defined(V2)
	.byte	chr_obj::shellcreeper+0
.else
	.byte	actor_render_frames::shellcreeper_a
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SHELLCREEPER
; ----------------------------------------------------------------------
; ani_script_sidestepper - animation data for sidestepper enemies
	.export	ani_script_sidestepper
ani_script_sidestepper:
	.addr	actor_enemy_ani
	.addr	actor_sidestepper_ani_flipped

.if	!.defined(V2)
	.byte	chr_obj::sidestepper_agro+0
.else
	.byte	actor_render_frames::sidestepper_d
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY

.if	!.defined(V2)
	.byte	chr_obj::sidestepper+0
.else
	.byte	actor_render_frames::sidestepper_a
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY

.if	!.defined(V2)
	.byte	chr_obj::sidestepper_agro+9
.else
	.byte	actor_render_frames::sidestepper_i
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY_FLIPPED
; ----------------------------------------------------------------------
; ani_script_fighterfly - animation data for fighterfly enemies
	.export	ani_script_fighterfly
ani_script_fighterfly:
	.addr	actor_fighterfly_ani
	.addr	actor_fighterfly_ani_flipped

.if	!.defined(V2)
	.byte	chr_obj::fighterfly_agro+0
.else
	.byte	actor_render_frames::fighterfly_d
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY_FLIPPED

.if	!.defined(V2)
	.byte	chr_obj::fighterfly+0
.else
	.byte	actor_render_frames::fighterfly_a
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY
; ----------------------------------------------------------------------
; ani_script_slipice - animation data for slipice enemies
	.export	ani_script_slipice
ani_script_slipice:
	.addr	actor_slipice_ani
	.addr	0

.if	!.defined(V2)
	.byte	chr_obj::ice_break+0
.else
	.byte	actor_render_frames::slipice_d
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY_FLIPPED
; ----------------------------------------------------------------------
; ani_script_coin_b - animation data for picked up coins
	.export	ani_script_coin_b
ani_script_coin_b:
	.addr	actor_coin_b_ani
	.addr	0

.if	!.defined(V2)
	.byte	chr_obj::sparkle+0
.else
	.byte	actor_render_frames::sparkle_a
.endif	; KT
	.byte	ACTOR_RENDER_TYPE_X8_Y8
; ----------------------------------------------------------------------
actor_enemy_ani:
.if	!.defined(PAL)
	.byte	<-3
	.byte	<-2
	.byte	<-2
.else
	.byte	<-3
	.byte	<-3
	.byte	<-2
.endif	; PAL
; ----------------
	.export	actor_enemy_ani_b
actor_enemy_ani_b:
.if	!.defined(PAL)
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-2
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-2
	.byte	0
	.byte	<-1
	.byte	0
	.byte	0
	.byte	0
.else
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	0
.endif	; PAL
	.byte	ACTOR_ANI_BASE_END
; ----------------------------------------------------------------------
actor_fighterfly_ani:
.if	!.defined(PAL)
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	0
.elseif	!.defined(PAL_V2)
	.byte	<-3
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
.elseif	.defined(PAL_V2)
	.byte	<-2
	.byte	<-3
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
.endif	; PAL

	.byte	ACTOR_ANI_BASE_END
; ----------------------------------------------------------------------
actor_shellcreeper_ani_flipped:
.if	!.defined(PAL)
.if	!.defined(V2)
	.byte	chr_obj::shellcreeper+6, 64
	.byte	chr_obj::shellcreeper+8, 64
	.byte	chr_obj::shellcreeper+6, 64
	.byte	chr_obj::shellcreeper+8, 48
	.byte	chr_obj::shellcreeper+6, 48
	.byte	chr_obj::shellcreeper+8, 32
	.byte	chr_obj::shellcreeper+6, 32
	.byte	chr_obj::shellcreeper+8, 32
	.byte	chr_obj::shellcreeper+6, 32
	.byte	chr_obj::shellcreeper+8, 24
	.byte	chr_obj::shellcreeper+6, 16

	.byte	ACTOR_ANI_FLIP_MIRROR
	.byte	chr_obj::shellcreeper+8, 16
	.byte	chr_obj::shellcreeper+6, 16
	.byte	chr_obj::shellcreeper+8, 8
	.byte	chr_obj::shellcreeper+6, 8
.else
	.byte	actor_render_frames::shellcreeper_g, 64
	.byte	actor_render_frames::shellcreeper_h, 64
	.byte	actor_render_frames::shellcreeper_g, 48
	.byte	actor_render_frames::shellcreeper_h, 48
	.byte	actor_render_frames::shellcreeper_g, 32
	.byte	actor_render_frames::shellcreeper_h, 32
	.byte	actor_render_frames::shellcreeper_g, 24
	.byte	actor_render_frames::shellcreeper_h, 24
	.byte	actor_render_frames::shellcreeper_g, 16
	.byte	actor_render_frames::shellcreeper_h, 16
	.byte	actor_render_frames::shellcreeper_g, 8
	.byte	actor_render_frames::shellcreeper_out_a, 4
	.byte	actor_render_frames::shellcreeper_out_b, 4
	.byte	actor_render_frames::shellcreeper_out_c, 4
	.byte	actor_render_frames::shellcreeper_out_d, 4
	.byte	actor_render_frames::shellcreeper_out_e, 4
	.byte	actor_render_frames::shellcreeper_out_f, 4
	.byte	actor_render_frames::shellcreeper_out_g, 8
	.byte	actor_render_frames::shellcreeper_out_h, 4
	.byte	actor_render_frames::shellcreeper_out_i, 4
	.byte	actor_render_frames::shellcreeper_out_j, 4
	.byte	actor_render_frames::shellcreeper_out_k, 8
	.byte	actor_render_frames::shellcreeper_out_l, 4
	.byte	actor_render_frames::shellcreeper_out_m, 4
	.byte	actor_render_frames::shellcreeper_out_n, 4
	.byte	actor_render_frames::shellcreeper_out_o, 4
	.byte	actor_render_frames::shellcreeper_out_p, 4

	.byte	ACTOR_ANI_FLIP_MIRROR
	.byte	actor_render_frames::shellcreeper_out_q, 4
.endif	; KT
.else
.if	!.defined(V2)
	.byte	chr_obj::shellcreeper+6, 53
	.byte	chr_obj::shellcreeper+8, 53
	.byte	chr_obj::shellcreeper+6, 53
	.byte	chr_obj::shellcreeper+8, 40
	.byte	chr_obj::shellcreeper+6, 40
	.byte	chr_obj::shellcreeper+8, 26
	.byte	chr_obj::shellcreeper+6, 26
	.byte	chr_obj::shellcreeper+8, 26
	.byte	chr_obj::shellcreeper+6, 26
	.byte	chr_obj::shellcreeper+8, 20
	.byte	chr_obj::shellcreeper+6, 13

	.byte	ACTOR_ANI_FLIP_MIRROR
	.byte	chr_obj::shellcreeper+8, 14
	.byte	chr_obj::shellcreeper+6, 14
	.byte	chr_obj::shellcreeper+8, 8
	.byte	chr_obj::shellcreeper+6, 8
.else
	.byte	actor_render_frames::shellcreeper_g, 53
	.byte	actor_render_frames::shellcreeper_h, 53
	.byte	actor_render_frames::shellcreeper_g, 40
	.byte	actor_render_frames::shellcreeper_h, 40
	.byte	actor_render_frames::shellcreeper_g, 26
	.byte	actor_render_frames::shellcreeper_h, 26
	.byte	actor_render_frames::shellcreeper_g, 20
	.byte	actor_render_frames::shellcreeper_h, 20
	.byte	actor_render_frames::shellcreeper_g, 13
	.byte	actor_render_frames::shellcreeper_h, 13
	.byte	actor_render_frames::shellcreeper_g, 8
	.byte	actor_render_frames::shellcreeper_out_a, 4
	.byte	actor_render_frames::shellcreeper_out_b, 4
	.byte	actor_render_frames::shellcreeper_out_c, 4
	.byte	actor_render_frames::shellcreeper_out_d, 4
	.byte	actor_render_frames::shellcreeper_out_e, 4
	.byte	actor_render_frames::shellcreeper_out_f, 4
	.byte	actor_render_frames::shellcreeper_out_g, 8
	.byte	actor_render_frames::shellcreeper_out_h, 4
	.byte	actor_render_frames::shellcreeper_out_i, 4
	.byte	actor_render_frames::shellcreeper_out_j, 4
	.byte	actor_render_frames::shellcreeper_out_k, 8
	.byte	actor_render_frames::shellcreeper_out_l, 4
	.byte	actor_render_frames::shellcreeper_out_m, 4
	.byte	actor_render_frames::shellcreeper_out_n, 4
	.byte	actor_render_frames::shellcreeper_out_o, 4
	.byte	actor_render_frames::shellcreeper_out_p, 4

	.byte	ACTOR_ANI_FLIP_MIRROR
	.byte	actor_render_frames::shellcreeper_out_q, 4
.endif	; KT
.endif	; PAL
	.byte	ACTOR_ANI_FLIP_END
; ----------------------------------------------------------------------
.if	!.defined(V2)
FLIP_sidestepper_FRAME_A	= chr_obj::sidestepper_agro+9
FLIP_sidestepper_FRAME_B	= chr_obj::sidestepper_agro+12
.else
FLIP_sidestepper_FRAME_A	= actor_render_frames::sidestepper_i
FLIP_sidestepper_FRAME_B	= actor_render_frames::sidestepper_j
.endif

actor_sidestepper_ani_flipped:
.if	!.defined(PAL)
	.byte	FLIP_sidestepper_FRAME_A,  64
	.byte	FLIP_sidestepper_FRAME_B, 64
	.byte	FLIP_sidestepper_FRAME_A,  64
	.byte	FLIP_sidestepper_FRAME_B, 48
	.byte	FLIP_sidestepper_FRAME_A,  48
	.byte	FLIP_sidestepper_FRAME_B, 32
	.byte	FLIP_sidestepper_FRAME_A,  32
	.byte	FLIP_sidestepper_FRAME_B, 32
	.byte	FLIP_sidestepper_FRAME_A,  24
	.byte	FLIP_sidestepper_FRAME_B, 16

	.byte	ACTOR_ANI_FLIP_MIRROR
	.byte	FLIP_sidestepper_FRAME_A,  16
	.byte	FLIP_sidestepper_FRAME_B, 8
	.byte	FLIP_sidestepper_FRAME_A,  8
	.byte	FLIP_sidestepper_FRAME_B, 8
.else
	.byte	FLIP_sidestepper_FRAME_A,  53
	.byte	FLIP_sidestepper_FRAME_B, 53
	.byte	FLIP_sidestepper_FRAME_A,  53
	.byte	FLIP_sidestepper_FRAME_B, 40
	.byte	FLIP_sidestepper_FRAME_A,  40
	.byte	FLIP_sidestepper_FRAME_B, 26
	.byte	FLIP_sidestepper_FRAME_A,  26
	.byte	FLIP_sidestepper_FRAME_B, 26
	.byte	FLIP_sidestepper_FRAME_A,  20
	.byte	FLIP_sidestepper_FRAME_B, 13

	.byte	ACTOR_ANI_FLIP_MIRROR
	.if	!.defined(PAL_V2)
		.byte	FLIP_sidestepper_FRAME_A,  14
	.else
		.byte	FLIP_sidestepper_FRAME_A,  13
	.endif	; PAL_V2
	.byte	FLIP_sidestepper_FRAME_B, 8
	.byte	FLIP_sidestepper_FRAME_A,  8
	.byte	FLIP_sidestepper_FRAME_B, 8
.endif	; PAL
	.byte	ACTOR_ANI_FLIP_END
; ----------------------------------------------------------------------
.if	!.defined(V2)
FLIP_fighterfly_FRAME_A	= chr_obj::fighterfly_agro+0
FLIP_fighterfly_FRAME_B	= chr_obj::fighterfly_agro+3
.else
FLIP_fighterfly_FRAME_A	= actor_render_frames::fighterfly_d
FLIP_fighterfly_FRAME_B	= actor_render_frames::fighterfly_e
.endif	; KT
actor_fighterfly_ani_flipped:
.if	!.defined(PAL)
	.byte	FLIP_fighterfly_FRAME_A, 96
	.byte	FLIP_fighterfly_FRAME_B, 64
	.byte	FLIP_fighterfly_FRAME_A, 48
	.byte	FLIP_fighterfly_FRAME_B, 32
	.byte	FLIP_fighterfly_FRAME_A, 32
	.byte	FLIP_fighterfly_FRAME_B, 24
	.byte	FLIP_fighterfly_FRAME_A, 24
	.byte	FLIP_fighterfly_FRAME_B, 16
	.byte	FLIP_fighterfly_FRAME_A, 16

	.byte	ACTOR_ANI_FLIP_MIRROR
	.byte	FLIP_fighterfly_FRAME_B, 8
	.byte	FLIP_fighterfly_FRAME_A, 8
	.byte	FLIP_fighterfly_FRAME_B, 8
	.byte	FLIP_fighterfly_FRAME_A, 8
	.byte	FLIP_fighterfly_FRAME_B, 4
.else
	.byte	FLIP_fighterfly_FRAME_A, 80
	.byte	FLIP_fighterfly_FRAME_B, 53
	.byte	FLIP_fighterfly_FRAME_A, 40
	.byte	FLIP_fighterfly_FRAME_B, 26
	.byte	FLIP_fighterfly_FRAME_A, 26
	.byte	FLIP_fighterfly_FRAME_B, 20
	.byte	FLIP_fighterfly_FRAME_A, 20
	.byte	FLIP_fighterfly_FRAME_B, 14
	.byte	FLIP_fighterfly_FRAME_A, 14

	.byte	ACTOR_ANI_FLIP_MIRROR
	.byte	FLIP_fighterfly_FRAME_B, 8
	.byte	FLIP_fighterfly_FRAME_A, 8
	.byte	FLIP_fighterfly_FRAME_B, 8
	.byte	FLIP_fighterfly_FRAME_A, 8
	.byte	FLIP_fighterfly_FRAME_B, 4
.endif	; PAL
	.byte	ACTOR_ANI_FLIP_END
