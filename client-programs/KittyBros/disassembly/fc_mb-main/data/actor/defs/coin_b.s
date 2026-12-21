.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"chr.i"
.include	"actor.i"

.linecont	+

	.export	actor_coin_b_data
actor_coin_b_data:
actor_coin_b_data_active:		.byte	1
actor_coin_b_data_motion:		.byte	actor_motions::none
actor_coin_b_data_timer_reprime:	.byte	2
actor_coin_b_data_timer:		.byte	0
actor_coin_b_data_ani_frame:		.byte	actor_ani_ids::coin
actor_coin_b_data_render_type:		.byte	ACTOR_RENDER_TYPE_X8_Y16
actor_coin_b_data_chr_no:		.byte	COIN_B_CHR_NO
actor_coin_b_data_attr:			.byte	obj_attr::priority_low|obj_attr::color2
actor_coin_b_data_pos_y:		.byte	0
actor_coin_b_data_pos_x:		.byte	0
actor_coin_b_data_oam_ptr:		.byte	(OBJ_SIZE*0)
actor_coin_b_data_prop_misc:		.byte	0
actor_coin_b_data_data_ptr:		.addr	actor_veloc_y_none
actor_coin_b_data_platform_id:		.byte	0
actor_coin_b_data_id:			.byte	actor_ids::coin_b
actor_coin_b_data_col:			.byte	0
actor_coin_b_data_misc:			.byte	$01
actor_coin_b_data_motion_b:		.byte	actor_motions::none
actor_coin_b_data_veloc_x_tbl:		.byte	actor_motion_x_entries::no_01
actor_coin_b_data_veloc_x_idx:		.byte	actor_motion_x_01::val_c
actor_coin_b_data_veloc_x:		.byte	1
actor_coin_b_data_state:		.byte	actor_states::no_00
actor_coin_b_data_misc_ptr:		.addr	0
actor_coin_b_data_vram_pos:		.addr	0
actor_coin_b_data_vram_idx:		.byte	0
actor_coin_b_data_player_col:		.byte	0
actor_coin_b_data_floor_tile_id:	.byte	0
actor_coin_b_data_col_height:		.byte	4
actor_coin_b_data_col_width:		.byte	3
actor_coin_b_data_end:
	.assert	((actor_coin_b_data_end-actor_coin_b_data)=ACTOR_SIZE)\
	,error\
	,"actor_coin_b_data mis-sized"
