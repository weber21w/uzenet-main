.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"chr.i"
.include	"actor.i"

.linecont	+

	.export	actor_coin_data, actor_coin_data_end
actor_coin_data:
actor_coin_data_active:		.byte	1
actor_coin_data_motion:		.byte	actor_motions::left
actor_coin_data_timer_reprime:	.byte	3
actor_coin_data_timer:		.byte	0
actor_coin_data_ani_frame:	.byte	actor_ani_ids::coin
actor_coin_data_render_type:	.byte	ACTOR_RENDER_TYPE_X8_Y16
actor_coin_data_chr_no:		.byte	COIN_CHR_NO
actor_coin_data_attr:		.byte	obj_attr::color2
actor_coin_data_pos_y:		.byte	0
actor_coin_data_pos_x:		.byte	0
actor_coin_data_oam_ptr:	.byte	(OBJ_SIZE*0)
actor_coin_data_prop_misc:	.byte	0
actor_coin_data_data_ptr:	.addr	0
actor_coin_data_platform_id:	.byte	0
actor_coin_data_id:		.byte	actor_ids::coin
actor_coin_data_col:		.byte	0
actor_coin_data_misc:		.byte	$00
actor_coin_data_motion_b:	.byte	actor_motions::none
actor_coin_data_veloc_x_tbl:	.byte	actor_motion_x_entries::no_00
actor_coin_data_veloc_x_idx:	.byte	actor_motion_x_00::val_a
actor_coin_data_veloc_x:	.byte	0
actor_coin_data_state:		.byte	actor_states::no_00
actor_coin_data_misc_ptr:	.addr	0
actor_coin_data_vram_pos:	.addr	0
actor_coin_data_vram_idx:	.byte	0
actor_coin_data_player_col:	.byte	0
actor_coin_data_floor_tile_id:	.byte	0
actor_coin_data_col_height:	.byte	15
actor_coin_data_col_width:	.byte	15
actor_coin_data_end:
	.assert	((actor_coin_data_end-actor_coin_data)=ACTOR_SIZE)\
	,error\
	,"actor_coin_data mis-sized"
