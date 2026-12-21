.include	"const.i"
.include	"chr.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; fireball_ani_spawn - spawning animation for fireballs
	.export	fireball_ani_spawn
fireball_ani_spawn:
.if	!.defined(V2)
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+0, LIST_NULL
.else
	.byte	actor_render_frames::poof_e, LIST_NULL
	.byte	actor_render_frames::poof_d, LIST_NULL
	.byte	actor_render_frames::poof_c, LIST_NULL
	.byte	actor_render_frames::poof_b, LIST_NULL
	.byte	actor_render_frames::poof_a, LIST_NULL
	.byte	actor_render_frames::fireball_i, LIST_NULL
	.byte	actor_render_frames::fireball_j, LIST_NULL
	.byte	actor_render_frames::fireball_k, LIST_NULL
	.byte	actor_render_frames::fireball_l, LIST_NULL
	.byte	actor_render_frames::fireball_e, LIST_NULL
	.byte	actor_render_frames::fireball_f, LIST_NULL
	.byte	actor_render_frames::fireball_g, LIST_NULL
	.byte	actor_render_frames::fireball_h, LIST_NULL
.endif	; V2

	.byte	FIREBALL_SPEC_F
; ----------------------------------------------------------------------
; fireball_ani_poof - poofing out animation for fireballs
	.export	fireball_ani_poof
fireball_ani_poof:
.if	!.defined(V2)
	.byte	chr_obj::poof+0, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	LIST_NULL

	.byte	chr_obj::poof+3, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	LIST_NULL

	.byte	chr_obj::poof+3, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
.else
	.byte	actor_render_frames::fireball_e, LIST_NULL
	.byte	actor_render_frames::fireball_f, LIST_NULL
	.byte	actor_render_frames::fireball_g, LIST_NULL
	.byte	actor_render_frames::fireball_h, LIST_NULL
	.byte	actor_render_frames::fireball_i, LIST_NULL
	.byte	actor_render_frames::fireball_j, LIST_NULL
	.byte	actor_render_frames::fireball_k, LIST_NULL
	.byte	actor_render_frames::fireball_l, LIST_NULL
	.byte	actor_render_frames::poof_a, LIST_NULL
	.byte	actor_render_frames::poof_b, LIST_NULL
	.byte	actor_render_frames::poof_c, LIST_NULL
	.byte	actor_render_frames::poof_d, LIST_NULL
	.byte	actor_render_frames::poof_e, LIST_NULL
.endif	; V2

	.byte	FIREBALL_SPEC_F
; ----------------------------------------------------------------------
; fireball_veloc_y - vertical (y) velocity script for fireballs
	.export	fireball_veloc_y
fireball_veloc_y:
	.byte	0
	.byte	0
	.byte	<-1
	.byte	<-1

	.byte	FIREBALL_SPEC_D

	.byte	<-1
	.byte	<-2
	.byte	<-2
	.byte	<-3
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
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	2
	.byte	1

	.byte	FIREBALL_SPEC_C

	.byte	1
	.byte	1
	.byte	0
	.byte	0

	.byte	FIREBALL_SPEC_B

	.byte	0
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	<-1

	.byte	FIREBALL_SPEC_D

	.byte	<-1
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	1
	.byte	1

	.byte	FIREBALL_SPEC_C

	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	0

	.byte	FIREBALL_SPEC_B

	.byte	0
	.byte	FIREBALL_SPEC_A
