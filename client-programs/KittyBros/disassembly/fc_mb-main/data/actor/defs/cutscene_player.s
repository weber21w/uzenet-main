.include	"chr.i"
.include	"actor.i"

	.export	actor_cutscene_player_a
actor_cutscene_player_a:
actor_cutscene_player_a_active:		.byte	1
actor_cutscene_player_a_motion:		.byte	actor_motions::none
actor_cutscene_player_a_timer_reprime:	.byte	3
actor_cutscene_player_a_timer:		.byte	0
actor_cutscene_player_a_ani_frame:	.byte	actor_ani_ids::player_walk
actor_cutscene_player_a_render_type:	.byte	actor_render_types::x16_y24
actor_cutscene_player_a_chr_no:		.byte	PLAYER_CHR_NO
actor_cutscene_player_a_attr:		.byte	obj_attr::h_flip|obj_attr::color0
actor_cutscene_player_a_pos_y:		.byte	200
actor_cutscene_player_a_pos_x:		.byte	164
actor_cutscene_player_a_oam_ptr:	.byte	PLAYER_A_OAM_PTR
actor_cutscene_player_a_prop_misc:	.byte	0
actor_cutscene_player_a_data_ptr:	.addr	0
actor_cutscene_player_a_platform_id:	.byte	0
actor_cutscene_player_a_id:		.byte	actor_ids::player_a
actor_cutscene_player_a_col:		.byte	0
actor_cutscene_player_a_misc:		.byte	$00
actor_cutscene_player_a_motion_b:	.byte	actor_motions::none
actor_cutscene_player_a_veloc_x_tbl:	.byte	actor_motion_x_entries::no_00
actor_cutscene_player_a_veloc_x_idx:	.byte	actor_motion_x_00::val_a
actor_cutscene_player_a_veloc_x:	.byte	1
actor_cutscene_player_a_state:		.byte	0
actor_cutscene_player_a_accel_x:	.byte	0
actor_cutscene_player_a_ani_turn:	.byte	0
actor_cutscene_player_a_vram_pos:	.addr	0
actor_cutscene_player_a_vram_idx:	.byte	0
actor_cutscene_player_a_player_col:	.byte	0
actor_cutscene_player_a_floor_tile_id:	.byte	0
actor_cutscene_player_a_col_height:	.byte	4
actor_cutscene_player_a_col_width:	.byte	4
actor_cutscene_player_a_end:
	.assert	((actor_cutscene_player_a_end-actor_cutscene_player_a)=ACTOR_SIZE)\
	,error\
	,"actor_cutscene_player_a mis-sized"

	.export	actor_cutscene_player_b
actor_cutscene_player_b:
actor_cutscene_player_b_active:		.byte	1
actor_cutscene_player_b_motion:		.byte	actor_motions::none
actor_cutscene_player_b_timer_reprime:	.byte	3
actor_cutscene_player_b_timer:		.byte	0
actor_cutscene_player_b_ani_frame:	.byte	actor_ani_ids::player_walk
actor_cutscene_player_b_render_type:	.byte	actor_render_types::x16_y24
actor_cutscene_player_b_chr_no:		.byte	PLAYER_CHR_NO
actor_cutscene_player_b_attr:		.byte	obj_attr::h_flip|obj_attr::color0
actor_cutscene_player_b_pos_y:		.byte	184
actor_cutscene_player_b_pos_x:		.byte	64
actor_cutscene_player_b_oam_ptr:	.byte	PLAYER_A_OAM_PTR
actor_cutscene_player_b_bounce_timer:	.byte	0
actor_cutscene_player_b_data_ptr:	.addr	0
actor_cutscene_player_b_platform_id:	.byte	0
actor_cutscene_player_b_id:		.byte	actor_ids::player_a
actor_cutscene_player_b_col:		.byte	0
actor_cutscene_player_b_misc:		.byte	$00
actor_cutscene_player_b_motion_b:	.byte	actor_motions::none
actor_cutscene_player_b_veloc_x_tbl:	.byte	actor_motion_x_entries::no_00
actor_cutscene_player_b_veloc_x_idx:	.byte	actor_motion_x_00::val_a
actor_cutscene_player_b_veloc_x:	.byte	1
actor_cutscene_player_b_state:		.byte	0
actor_cutscene_player_b_accel_x:	.byte	0
actor_cutscene_player_b_ani_turn:	.byte	0
actor_cutscene_player_b_vram_pos:	.addr	0
actor_cutscene_player_b_vram_idx:	.byte	0
actor_cutscene_player_b_player_col:	.byte	0
actor_cutscene_player_b_floor_tile_id:	.byte	0
actor_cutscene_player_b_col_height:	.byte	4
actor_cutscene_player_b_col_width:	.byte	4
actor_cutscene_player_b_end:
	.assert	((actor_cutscene_player_b_end-actor_cutscene_player_b)=ACTOR_SIZE)\
	,error\
	,"actor_cutscene_player_b mis-sized"
