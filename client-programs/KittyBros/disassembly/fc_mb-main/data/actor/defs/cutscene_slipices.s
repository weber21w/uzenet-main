.include	"chr.i"
.include	"actor.i"

game_cutscene_slipice_data	= $9358	; points into the middle of a subroutine

	.export	actor_cutscene_slipice_a
actor_cutscene_slipice_a:
actor_cutscene_slipice_a_active:	.byte	1
actor_cutscene_slipice_a_motion:	.byte	actor_motions::right
actor_cutscene_slipice_a_timer_reprime:	.byte	1
actor_cutscene_slipice_a_timer:		.byte	0
actor_cutscene_slipice_a_ani_frame:	.byte	actor_ani_ids::slipice+2
actor_cutscene_slipice_a_render_type:	.byte	ACTOR_RENDER_TYPE_X8_Y16
actor_cutscene_slipice_a_chr_no:	.byte	SLIPICE_CHR_NO+1
actor_cutscene_slipice_a_attr:		.byte	obj_attr::color3
actor_cutscene_slipice_a_pos_y:		.byte	100
actor_cutscene_slipice_a_pos_x:		.byte	208
actor_cutscene_slipice_a_oam_ptr:	.byte	(OBJ_SIZE*36)
actor_cutscene_slipice_a_prop_misc:	.byte	0
actor_cutscene_slipice_a_data_ptr:	.addr	game_cutscene_slipice_data
actor_cutscene_slipice_a_platform_id:	.byte	2
actor_cutscene_slipice_a_id:		.byte	actor_ids::slipice
actor_cutscene_slipice_a_col:		.byte	0
actor_cutscene_slipice_a_misc:		.byte	$00
actor_cutscene_slipice_a_motion_b:	.byte	actor_motions::up|actor_motions::right
actor_cutscene_slipice_a_veloc_x_tbl:	.byte	actor_motion_x_entries::no_01
actor_cutscene_slipice_a_veloc_x_idx:	.byte	actor_motion_x_01::val_c
actor_cutscene_slipice_a_veloc_x:	.byte	1
actor_cutscene_slipice_a_state:		.byte	actor_states::no_02
actor_cutscene_slipice_a_misc_ptr:	.addr	$FF
actor_cutscene_slipice_a_vram_pos:	.addr	0
actor_cutscene_slipice_a_vram_idx:	.byte	0
actor_cutscene_slipice_a_player_col:	.byte	0
actor_cutscene_slipice_a_floor_tilie_id:.byte	chr_bg::platform+4
actor_cutscene_slipice_a_col_height:	.byte	4
actor_cutscene_slipice_a_col_width:	.byte	3
actor_cutscene_slipice_a_end:
	.assert	((actor_cutscene_slipice_a_end-actor_cutscene_slipice_a)=ACTOR_SIZE)\
	,error\
	,"actor_cutscene_slipice_a mis-sized"

	.export	actor_cutscene_slipice_b
actor_cutscene_slipice_b:
actor_cutscene_slipice_b_active:	.byte	1
actor_cutscene_slipice_b_motion:	.byte	actor_motions::right
actor_cutscene_slipice_b_timer_reprime:	.byte	1
actor_cutscene_slipice_b_timer:		.byte	0
actor_cutscene_slipice_b_ani_frame:	.byte	actor_ani_ids::slipice+2
actor_cutscene_slipice_b_render_type:	.byte	ACTOR_RENDER_TYPE_X8_Y16
actor_cutscene_slipice_b_chr_no:	.byte	SLIPICE_CHR_NO+1
actor_cutscene_slipice_b_attr:		.byte	obj_attr::color3
actor_cutscene_slipice_b_pos_y:		.byte	100
actor_cutscene_slipice_b_pos_x:		.byte	224
actor_cutscene_slipice_b_oam_ptr:	.byte	(OBJ_SIZE*36)
actor_cutscene_slipice_b_prop_misc:	.byte	0
actor_cutscene_slipice_b_data_ptr:	.addr	game_cutscene_slipice_data
actor_cutscene_slipice_b_platform_id:	.byte	2
actor_cutscene_slipice_b_id:		.byte	actor_ids::slipice
actor_cutscene_slipice_b_col:		.byte	0
actor_cutscene_slipice_b_misc:		.byte	$00
actor_cutscene_slipice_b_motion_b:	.byte	actor_motions::up|actor_motions::right
actor_cutscene_slipice_b_veloc_x_tbl:	.byte	actor_motion_x_entries::no_01
actor_cutscene_slipice_b_veloc_x_idx:	.byte	actor_motion_x_01::val_c
actor_cutscene_slipice_b_veloc_x:	.byte	1
actor_cutscene_slipice_b_state:		.byte	actor_states::no_02
actor_cutscene_slipice_b_misc_ptr:	.addr	$FF
actor_cutscene_slipice_b_vram_pos:	.addr	0
actor_cutscene_slipice_b_vram_idx:	.byte	0
actor_cutscene_slipice_b_player_col:	.byte	0
actor_cutscene_slipice_b_floor_tile_id:	.byte	chr_bg::platform+4
actor_cutscene_slipice_b_col_height:	.byte	4
actor_cutscene_slipice_b_col_width:	.byte	3
actor_cutscene_slipice_b_end:
	.assert	((actor_cutscene_slipice_b_end-actor_cutscene_slipice_b)=ACTOR_SIZE)\
	,error\
	,"actor_cutscene_slipice_b mis-sized"
