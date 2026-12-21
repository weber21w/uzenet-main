.include	"chr.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; actor_turns - actor turning CHR IDs
	.export	actor_turns
	.export	actor_turn_shellcreeper, actor_turn_sidestepper
actor_turns:
actor_turn_shellcreeper:
.if	!.defined(V2)
	.byte	chr_obj::shellcreeper_turn+0
	.byte	chr_obj::shellcreeper_turn+0
	.byte	chr_obj::shellcreeper_turn+0
	.byte	chr_obj::shellcreeper_turn+0
	.byte	ACTOR_TURN_FLIP

	.byte	chr_obj::shellcreeper_turn+0
	.byte	chr_obj::shellcreeper_turn+0
	.byte	chr_obj::shellcreeper_turn+0
.else
	.byte	actor_render_frames::shellcreeper_e
	.byte	actor_render_frames::shellcreeper_e
	.byte	actor_render_frames::shellcreeper_e
	.byte	actor_render_frames::shellcreeper_e
	.byte	actor_render_frames::shellcreeper_f
	.byte	actor_render_frames::shellcreeper_f
	.byte	actor_render_frames::shellcreeper_f
.endif
	.byte	ACTOR_TURN_END

.if	.defined(V2)
	.byte	actor_render_frames::sidestepper_g
.endif

actor_turn_sidestepper:
.if	!.defined(V2)
	.byte	chr_obj::sidestepper+9
	.byte	chr_obj::sidestepper+9
	.byte	chr_obj::sidestepper+9
	.byte	chr_obj::sidestepper+9
	.byte	ACTOR_TURN_FLIP

	.byte	chr_obj::sidestepper+9
	.byte	chr_obj::sidestepper+9
	.byte	chr_obj::sidestepper+9
.else
	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_h
	.byte	actor_render_frames::sidestepper_h
	.byte	actor_render_frames::sidestepper_h
	.byte	actor_render_frames::sidestepper_h
	.byte	actor_render_frames::sidestepper_h
	.byte	ACTOR_TURN_FLIP

	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_g
	.byte	actor_render_frames::sidestepper_g
.endif	; KT
	.byte	ACTOR_TURN_END
