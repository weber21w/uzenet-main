.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"chr.i"
.include	"actor.i"

.linecont	+

; ----------------------------------------------------------------------
; actor_player_data - player data initial seeds
	.export	actor_player_data
actor_player_data:

	.export	actor_player_a_data, actor_player_a_data_end
actor_player_a_data:
actor_player_a_data_active:		.byte	1
actor_player_a_data_motion:		.byte	actor_motions::none
actor_player_a_data_timer_reprime:	.byte	3
actor_player_a_data_timer:		.byte	0
actor_player_a_data_ani_frame:		.byte	actor_ani_ids::player_walk
actor_player_a_data_render_type:	.byte	actor_render_types::x16_y24
actor_player_a_data_chr_no:		.byte	PLAYER_CHR_NO
actor_player_a_data_attr:		.byte	obj_attr::h_flip|obj_attr::color0
actor_player_a_data_pos_y:		.byte	208
actor_player_a_data_pos_x:		.byte	68
actor_player_a_data_oam_ptr:		.byte	PLAYER_A_OAM_PTR
actor_player_a_data_bounce_timer:	.byte	0
actor_player_a_data_data_ptr:		.addr	0
actor_player_a_data_platform_id:	.byte	0
actor_player_a_data_id:			.byte	actor_ids::player_a
actor_player_a_data_col:		.byte	0
actor_player_a_data_misc:		.byte	$00
actor_player_a_data_motion_b:		.byte	actor_motions::none
actor_player_a_data_veloc_x_tbl:	.byte	actor_motion_x_entries::no_00
actor_player_a_data_veloc_x_idx:	.byte	actor_motion_x_00::val_a
actor_player_a_data_veloc_x:		.byte	1
actor_player_a_data_state:		.byte	actor_states::no_00
actor_player_a_data_accel_x:		.byte	0
actor_player_a_data_ani_turn:		.byte	0
actor_player_a_data_vram_pos:		.addr	0
actor_player_a_data_vram_idx:		.byte	0
actor_player_a_data_player_col:		.byte	0
actor_player_a_data_floor_tile_id:	.byte	0
actor_player_a_data_col_height:		.byte	4
actor_player_a_data_col_width:		.byte	4
actor_player_a_data_end:
	.assert	((actor_player_a_data_end-actor_player_a_data)=ACTOR_SIZE)\
	,error\
	,"actor_player_a_data mis-sized"

	.export	actor_player_b_data, actor_player_b_data_end
actor_player_b_data:
actor_player_b_data_active:		.byte	1
actor_player_b_data_motion:		.byte	actor_motions::none
actor_player_b_data_timer_reprime:	.byte	3
actor_player_b_data_timer:		.byte	0
actor_player_b_data_ani_frame:		.byte	actor_ani_ids::player_walk
actor_player_b_data_render_type:	.byte	actor_render_types::x16_y24
actor_player_b_data_chr_no:		.byte	PLAYER_CHR_NO
actor_player_b_data_attr:		.byte	obj_attr::color1
actor_player_b_data_pos_y:		.byte	208
actor_player_b_data_pos_x:		.byte	196
actor_player_b_data_oam_ptr:		.byte	PLAYER_B_OAM_PTR
actor_player_b_data_bounce_timer:	.byte	0
actor_player_b_data_data_ptr:		.addr	0
actor_player_b_data_platform_id:	.byte	0
actor_player_b_data_id:			.byte	actor_ids::player_b
actor_player_b_data_col:		.byte	0
actor_player_b_data_misc:		.byte	$00
actor_player_b_data_motion_b:		.byte	actor_motions::none
actor_player_b_data_veloc_x_tbl:	.byte	actor_motion_x_entries::no_00
actor_player_b_data_veloc_x_idx:	.byte	actor_motion_x_00::val_a
actor_player_b_data_veloc_x:		.byte	1
actor_player_b_data_state:		.byte	actor_states::no_00
actor_player_b_data_accel_x:		.byte	0
actor_player_b_data_ani_turn:		.byte	0
actor_player_b_data_vram_pos:		.addr	0
actor_player_b_data_vram_idx:		.byte	0
actor_player_b_data_player_col:		.byte	0
actor_player_b_data_floor_tile_id:	.byte	0
actor_player_b_data_col_height:		.byte	4
actor_player_b_data_col_width:		.byte	4
actor_player_b_data_end:
	.assert	((actor_player_b_data_end-actor_player_b_data)=ACTOR_SIZE)\
	,error\
	,"actor_player_b_data mis-sized"
