.include	"sys/ppu.i"

.include	"actor.i"

; ----------------------------------------------------------------------
	.export	actor_icicle_data, actor_icicle_data_end
actor_icicle_data:
	.byte	actor_v2_states::no_01
	.byte	0
	.byte	0
	.byte	<(icicle_veloc_y_0-icicle_veloc_y)
	.byte	84
	.byte	0
	.byte	obj_attr::color3
	.byte	0
actor_icicle_data_end:

	.export	actor_icicle_pos_x
actor_icicle_pos_x:
	.byte	38
	.byte	218
