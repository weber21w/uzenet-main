.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"chr.i"
.include	"actor.i"

.linecont	+

	.export	actor_enemy_data
actor_enemy_data:

	.export	actor_enemy_data_shellcreeper
actor_enemy_data_shellcreeper:
actor_enemy_data_shellcreeper_active:		.byte	1
actor_enemy_data_shellcreeper_motion:		.byte	actor_motions::none
actor_enemy_data_shellcreeper_timer_reprime:	.byte	3
actor_enemy_data_shellcreeper_timer:		.byte	0
actor_enemy_data_shellcreeper_ani_frame:	.byte	actor_ani_ids::shellcreeper
actor_enemy_data_shellcreeper_render_type:	.byte	ACTOR_RENDER_TYPE_SHELLCREEPER
actor_enemy_data_shellcreeper_chr_no:		.byte	SHELLCREEPER_CHR_NO
actor_enemy_data_shellcreeper_attr:		.byte	obj_attr::priority_low|obj_attr::color1
actor_enemy_data_shellcreeper_pos_y:		.byte	40
actor_enemy_data_shellcreeper_pos_x:		.byte	0
actor_enemy_data_shellcreeper_oam_ptr:		.byte	(OBJ_SIZE*0)
actor_enemy_data_shellcreeper_pal_id:		.byte	actor_palette_ids::a_1
actor_enemy_data_shellcreeper_data_ptr:	.addr	actor_veloc_y_none
actor_enemy_data_shellcreeper_platform_id:	.byte	0
actor_enemy_data_shellcreeper_id:		.byte	actor_ids::shellcreeper
actor_enemy_data_shellcreeper_col:		.byte	0
actor_enemy_data_shellcreeper_misc:		.byte	$00
actor_enemy_data_shellcreeper_motion_b:	.byte	actor_motions::none
actor_enemy_data_shellcreeper_veloc_x_tbl:	.byte	actor_motion_x_entries::no_01
actor_enemy_data_shellcreeper_veloc_x_idx:	.byte	actor_motion_x_01::val_a
actor_enemy_data_shellcreeper_veloc_x:		.byte	1
actor_enemy_data_shellcreeper_state:		.byte	actor_states::no_00
actor_enemy_data_shellcreeper_misc_ptr:	.addr	0
actor_enemy_data_shellcreeper_vram_pos:	.addr	0
actor_enemy_data_shellcreeper_vram_idx:	.byte	0
actor_enemy_data_shellcreeper_player_col:	.byte	0
actor_enemy_data_shellcreeper_floor_tile_id:	.byte	0
actor_enemy_data_shellcreeper_col_height:	.byte	4
actor_enemy_data_shellcreeper_col_width:	.byte	6
actor_enemy_data_shellcreeper_end:
	.assert	((actor_enemy_data_shellcreeper_end-actor_enemy_data_shellcreeper)=ACTOR_SIZE)\
	,error\
	,"actor_enemy_data_shellcreeper mis-sized"

	.export	actor_enemy_data_sidestepper
actor_enemy_data_sidestepper:
actor_enemy_data_sidestepper_active:		.byte	1
actor_enemy_data_sidestepper_motion:		.byte	actor_motions::none
actor_enemy_data_sidestepper_timer_reprime:	.byte	3
actor_enemy_data_sidestepper_timer:		.byte	0
actor_enemy_data_sidestepper_ani_frame:	.byte	actor_ani_ids::sidestepper
actor_enemy_data_sidestepper_render_type:	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY
actor_enemy_data_sidestepper_chr_no:		.byte	SIDESTEPPER_CHR_NO
actor_enemy_data_sidestepper_attr:		.byte	obj_attr::priority_low|obj_attr::color2
actor_enemy_data_sidestepper_pos_y:		.byte	40
actor_enemy_data_sidestepper_pos_x:		.byte	0
actor_enemy_data_sidestepper_oam_ptr:		.byte	(OBJ_SIZE*0)
actor_enemy_data_sidestepper_pal_id:		.byte	actor_palette_ids::b_2
actor_enemy_data_sidestepper_data_ptr:		.addr	actor_veloc_y_none
actor_enemy_data_sidestepper_platform_id:	.byte	0
actor_enemy_data_sidestepper_id:		.byte	actor_ids::sidestepper
actor_enemy_data_sidestepper_col:		.byte	0
actor_enemy_data_sidestepper_misc:		.byte	$00
actor_enemy_data_sidestepper_motion_b:		.byte	actor_motions::none
actor_enemy_data_sidestepper_veloc_x_tbl:	.byte	actor_motion_x_entries::no_02
actor_enemy_data_sidestepper_veloc_x_idx:	.byte	actor_motion_x_02::val_a
actor_enemy_data_sidestepper_veloc_x:		.byte	1
actor_enemy_data_sidestepper_state:		.byte	actor_states::no_00
actor_enemy_data_sidestepper_misc_ptr:		.addr	0
actor_enemy_data_sidestepper_vram_pos:		.addr	0
actor_enemy_data_sidestepper_vram_idx:		.byte	0
actor_enemy_data_sidestepper_player_col:	.byte	0
actor_enemy_data_sidestepper_floor_tile_id:	.byte	0
actor_enemy_data_sidestepper_col_height:	.byte	5
actor_enemy_data_sidestepper_col_width:	.byte	6
actor_enemy_data_sidestepper_end:
	.assert	((actor_enemy_data_sidestepper_end-actor_enemy_data_sidestepper)=ACTOR_SIZE)\
	,error\
	,"actor_enemy_data_sidestepper mis-sized"

	.export	actor_enemy_data_fighterfly
actor_enemy_data_fighterfly:
actor_enemy_data_fighterfly_active:		.byte	1
actor_enemy_data_fighterfly_motion:		.byte	actor_motions::none
actor_enemy_data_fighterfly_timer_reprime:	.byte	3
actor_enemy_data_fighterfly_timer:		.byte	0
actor_enemy_data_fighterfly_ani_frame:		.byte	actor_ani_ids::fighterfly
actor_enemy_data_fighterfly_render_type:	.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY
actor_enemy_data_fighterfly_chr_no:		.byte	FIGHTERFLY_CHR_NO
actor_enemy_data_fighterfly_attr:		.byte	obj_attr::priority_low|obj_attr::color0
actor_enemy_data_fighterfly_pos_y:		.byte	40
actor_enemy_data_fighterfly_pos_x:		.byte	0
actor_enemy_data_fighterfly_oam_ptr:		.byte	(OBJ_SIZE*0)
actor_enemy_data_fighterfly_pal_id:		.byte	actor_palette_ids::c_0
actor_enemy_data_fighterfly_data_ptr:		.addr	actor_veloc_y_none
actor_enemy_data_fighterfly_platform_id:	.byte	0
actor_enemy_data_fighterfly_id:		.byte	actor_ids::fighterfly
actor_enemy_data_fighterfly_col:		.byte	0
actor_enemy_data_fighterfly_misc:		.byte	$00
actor_enemy_data_fighterfly_motion_b:		.byte	actor_motions::none
actor_enemy_data_fighterfly_veloc_x_tbl:	.byte	actor_motion_x_entries::no_00
actor_enemy_data_fighterfly_veloc_x_idx:	.byte	actor_motion_x_00::val_a
actor_enemy_data_fighterfly_veloc_x:		.byte	1
actor_enemy_data_fighterfly_state:		.byte	actor_states::no_00
actor_enemy_data_fighterfly_misc_ptr:		.addr	0
actor_enemy_data_fighterfly_vram_pos:		.addr	0
actor_enemy_data_fighterfly_vram_idx:		.byte	0
actor_enemy_data_fighterfly_player_col:	.byte	0
actor_enemy_data_fighterfly_floor_tile_id:	.byte	0
actor_enemy_data_fighterfly_col_height:	.byte	5
actor_enemy_data_fighterfly_col_width:		.byte	6
actor_enemy_data_fighterfly_end:
	.assert	((actor_enemy_data_fighterfly_end-actor_enemy_data_fighterfly)=ACTOR_SIZE)\
	,error\
	,"actor_enemy_data_fighterfly mis-sized"

actor_enemy_data_end:
	.assert	(((actor_enemy_data_end-actor_enemy_data)/ACTOR_SIZE)=actor_enemies::count)\
	,error\
	,"actor_enemy_data mis-sized"
