.include	"actor.i"

; ----------------------------------------------------------------------
	.export	actor_v2_frames_icicle
actor_v2_frames_icicle:
.if     !.defined(PAL)
	.byte	48, actor_render_frames::icicle_a
	.byte	48, actor_render_frames::icicle_b
	.byte	8, actor_render_frames::icicle_c
	.byte	8, actor_render_frames::icicle_d
	.byte	8, actor_render_frames::icicle_c
	.byte	8, actor_render_frames::icicle_d
	.byte	8, actor_render_frames::icicle_c
	.byte	8, actor_render_frames::icicle_d
	.byte	8, actor_render_frames::icicle_c
	.byte	8, actor_render_frames::icicle_d
.else
	.byte	40, actor_render_frames::icicle_a
	.byte	40, actor_render_frames::icicle_b
	.byte	6, actor_render_frames::icicle_c
	.byte	6, actor_render_frames::icicle_d
	.byte	6, actor_render_frames::icicle_c
	.byte	6, actor_render_frames::icicle_d
	.byte	6, actor_render_frames::icicle_c
	.byte	6, actor_render_frames::icicle_d
	.byte	6, actor_render_frames::icicle_c
	.byte	6, actor_render_frames::icicle_d
.endif
	.byte	<-1
; ----------------------------------------------------------------------
	.export	icicle_veloc_y, icicle_veloc_y_0
icicle_veloc_y:
icicle_veloc_y_0:
.if     !.defined(PAL)
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	4
.else
        .byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	4
	.byte	4
	.byte	4
.endif  ; !PAL

	.byte	<-1
