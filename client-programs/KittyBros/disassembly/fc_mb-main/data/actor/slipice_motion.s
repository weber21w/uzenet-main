.include	"actor.i"

; ----------------------------------------------------------------------
	.export	actor_v2_frames_slipice
actor_v2_frames_slipice:
	.byte	4, actor_render_frames::slipice_e
	.byte	4, actor_render_frames::slipice_f
	.byte	4, actor_render_frames::slipice_g
	.byte	4, actor_render_frames::poof_e
	.byte	<-1
