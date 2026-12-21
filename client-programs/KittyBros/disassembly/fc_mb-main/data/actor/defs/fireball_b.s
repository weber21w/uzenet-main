.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"chr.i"
.include	"actor.i"

.linecont	+

	.export	actor_fireball_b_data, actor_fireball_b_data_end
actor_fireball_b_data:
actor_fireball_b_data_active:			.byte	1
actor_fireball_b_data_motion:			.byte	actor_motions::left
actor_fireball_b_data_timer_reprime:		.byte	3
actor_fireball_b_data_timer:			.byte	1
actor_fireball_b_data_ani_frame:		.byte	actor_ani_ids::fireball
actor_fireball_b_data_render_type:		.byte	FIREBALL_RENDER_TYPE
actor_fireball_b_data_chr_no:			.byte	FIREBALL_CHR_NO
actor_fireball_b_data_attr:			.byte	obj_attr::color2
actor_fireball_b_data_pos_y:			.byte	OAM_INIT_SCANLINE
actor_fireball_b_data_pos_x:			.byte	0
actor_fireball_b_data_oam_ptr:			.byte	FIREBALL_B_OAM_PTR
actor_fireball_b_data_fireball_timer:		.byte	0
actor_fireball_b_data_data_ptr:			.addr	0
actor_fireball_b_data_platform_id:		.byte	0
actor_fireball_b_data_id:			.byte	actor_ids::fireball_b
actor_fireball_b_data_col:			.byte	0
actor_fireball_b_data_misc:			.byte	$01
actor_fireball_b_data_motion_b:			.byte	actor_motions::none
actor_fireball_b_data_veloc_x_tbl:		.byte	actor_motion_x_entries::no_00
actor_fireball_b_data_veloc_x_idx:		.byte	actor_motion_x_00::val_a
actor_fireball_b_data_veloc_x:			.byte	1
actor_fireball_b_data_state:			.byte	actor_states::no_00
actor_fireball_b_data_misc_ptr:			.addr	0
actor_fireball_b_data_vram_pos:			.addr	0
actor_fireball_b_data_vram_idx:			.byte	0
actor_fireball_b_data_player_col:		.byte	0
actor_fireball_b_data_floor_tile_id:		.byte	0
actor_fireball_b_data_col_height:		.byte	FIREBALL_COL_DIM
actor_fireball_b_data_col_width:		.byte	FIREBALL_COL_DIM
actor_fireball_b_data_end:
	.assert	((actor_fireball_b_data_end-actor_fireball_b_data)=ACTOR_SIZE)\
	,error\
	,"actor_fireball_b_data mis-sized"
