.include	"chr.i"
.include	"actor.i"

	.export actor_cutscene_enemies
actor_cutscene_enemies:
	.addr	actor_cutscene_shellcreeper
	.addr	actor_cutscene_sidestepper
	.addr	actor_cutscene_fighterfly
actor_cutscene_enemies_end:
	.assert	(((actor_cutscene_enemies_end-actor_cutscene_enemies)/WORD_SIZE)=actor_enemies::count)\
	,error\
	,"actor_cutscene_enemies mis-sized"
; ----------------
actor_cutscene_enemies_data:
actor_cutscene_shellcreeper:
actor_cutscene_shellcreeper_active:		.byte	1
actor_cutscene_shellcreeper_motion:		.byte	actor_motions::right
actor_cutscene_shellcreeper_timer_reprime:	.byte	3
actor_cutscene_shellcreeper_timer:		.byte	3
actor_cutscene_shellcreeper_ani_frame:		.byte	actor_ani_ids::shellcreeper
actor_cutscene_shellcreeper_render_type:	.byte	ACTOR_RENDER_TYPE_SHELLCREEPER
actor_cutscene_shellcreeper_chr_no:		.byte	SHELLCREEPER_CHR_NO+2
actor_cutscene_shellcreeper_attr:		.byte	obj_attr::color1
actor_cutscene_shellcreeper_pos_y:		.byte	152
actor_cutscene_shellcreeper_pos_x:		.byte	224
actor_cutscene_shellcreeper_oam_ptr:		.byte	(OBJ_SIZE*40)
actor_cutscene_shellcreeper_pal_id:		.byte	actor_palette_ids::a_1
actor_cutscene_shellcreeper_data_ptr:		.addr	actor_veloc_y_none
actor_cutscene_shellcreeper_platform_id:	.byte	3
actor_cutscene_shellcreeper_id:			.byte	actor_ids::shellcreeper
actor_cutscene_shellcreeper_col:		.byte	0
actor_cutscene_shellcreeper_misc:		.byte	$00
actor_cutscene_shellcreeper_motion_b:		.byte	actor_motions::none
actor_cutscene_shellcreeper_veloc_x_tbl:	.byte	actor_motion_x_entries::no_01
actor_cutscene_shellcreeper_veloc_x_idx:	.byte	actor_motion_x_01::val_a
actor_cutscene_shellcreeper_veloc_x:		.byte	1
actor_cutscene_shellcreeper_state:		.byte	actor_states::no_03
actor_cutscene_shellcreeper_misc_ptr:		.addr	0
actor_cutscene_shellcreeper_vram_pos:		.addr	0
actor_cutscene_shellcreeper_vram_idx:		.byte	0
actor_cutscene_shellcreeper_player_col:		.byte	0
actor_cutscene_shellcreeper_floor_tile_id:	.byte	chr_bg::platform+1
actor_cutscene_shellcreeper_col_height:		.byte	4
actor_cutscene_shellcreeper_col_width:		.byte	6
actor_cutscene_shellcreeper_end:
	.assert	((actor_cutscene_shellcreeper_end-actor_cutscene_shellcreeper)=ACTOR_SIZE)\
	,error\
	,"actor_cutscene_shellcreeper mis-sized"

actor_cutscene_sidestepper:
actor_cutscene_sidestepper_active:		.byte	1
actor_cutscene_sidestepper_motion:		.byte	actor_motions::right
actor_cutscene_sidestepper_timer_reprime:	.byte	2
actor_cutscene_sidestepper_timer:		.byte	1
actor_cutscene_sidestepper_ani_frame:		.byte	actor_ani_ids::sidestepper
actor_cutscene_sidestepper_render_type:		.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY
actor_cutscene_sidestepper_chr_no:		.byte	SIDESTEPPER_CHR_NO+2
actor_cutscene_sidestepper_attr:		.byte	obj_attr::priority_low|obj_attr::color2
actor_cutscene_sidestepper_pos_y:		.byte	152
actor_cutscene_sidestepper_pos_x:		.byte	224
actor_cutscene_sidestepper_oam_ptr:		.byte	(OBJ_SIZE*36)
actor_cutscene_sidestepper_pal_id:		.byte	actor_palette_ids::b_2
actor_cutscene_sidestepper_data_ptr:		.addr	actor_veloc_y_none
actor_cutscene_sidestepper_platform_id:		.byte	1
actor_cutscene_sidestepper_id:			.byte	actor_ids::sidestepper
actor_cutscene_sidestepper_col:			.byte	0
actor_cutscene_sidestepper_misc:		.byte	$00
actor_cutscene_sidestepper_motion_b:		.byte	actor_motions::none
actor_cutscene_sidestepper_veloc_x_tbl:		.byte	actor_motion_x_entries::no_02
actor_cutscene_sidestepper_veloc_x_idx:		.byte	actor_motion_x_02::val_a
actor_cutscene_sidestepper_veloc_x:		.byte	1
actor_cutscene_sidestepper_state:		.byte	actor_states::no_03
actor_cutscene_sidestepper_misc_ptr:		.addr	0
actor_cutscene_sidestepper_vram_pos:		.addr	0
actor_cutscene_sidestepper_vram_idx:		.byte	0
actor_cutscene_sidestepper_player_col:		.byte	0
actor_cutscene_sidestepper_floor_tile_id:	.byte	chr_bg::platform+2
actor_cutscene_sidestepper_col_height:		.byte	5
actor_cutscene_sidestepper_col_width:		.byte	6
actor_cutscene_sidestepper_end:
	.assert	((actor_cutscene_sidestepper_end-actor_cutscene_sidestepper)=ACTOR_SIZE)\
	,error\
	,"actor_cutscene_sidestepper mis-sized"

actor_cutscene_fighterfly:
actor_cutscene_fighterfly_active:		.byte	1
actor_cutscene_fighterfly_motion:		.byte	actor_motions::right
actor_cutscene_fighterfly_timer_reprime:	.byte	3
actor_cutscene_fighterfly_timer:		.byte	4
actor_cutscene_fighterfly_ani_frame:		.byte	actor_ani_ids::fighterfly
actor_cutscene_fighterfly_render_type:		.byte	ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY
actor_cutscene_fighterfly_chr_no:		.byte	FIGHTERFLY_CHR_NO
actor_cutscene_fighterfly_attr:			.byte	obj_attr::color0
actor_cutscene_fighterfly_pos_y:		.byte	152
actor_cutscene_fighterfly_pos_x:		.byte	200
actor_cutscene_fighterfly_oam_ptr:		.byte	(OBJ_SIZE*36)
actor_cutscene_fighterfly_pal_id:		.byte	actor_palette_ids::c_0
actor_cutscene_fighterfly_data_ptr:		.addr	actor_veloc_y_none
actor_cutscene_fighterfly_platform_id:		.byte	1
actor_cutscene_fighterfly_id:			.byte	actor_ids::fighterfly
actor_cutscene_fighterfly_col:			.byte	0
actor_cutscene_fighterfly_misc:			.byte	$00
actor_cutscene_fighterfly_motion_b:		.byte	actor_motions::none
actor_cutscene_fighterfly_veloc_x_tbl:		.byte	actor_motion_x_entries::no_00
actor_cutscene_fighterfly_veloc_x_idx:		.byte	actor_motion_x_00::val_a
actor_cutscene_fighterfly_veloc_x:		.byte	1
actor_cutscene_fighterfly_state:		.byte	actor_states::no_00
actor_cutscene_fighterfly_misc_ptr:		.addr	0
actor_cutscene_fighterfly_vram_pos:		.addr	0
actor_cutscene_fighterfly_vram_idx:		.byte	0
actor_cutscene_fighterfly_player_col:		.byte	0
actor_cutscene_fighterfly_floor_tile_id:	.byte	chr_bg::platform+3
actor_cutscene_fighterfly_col_height:		.byte	5
actor_cutscene_fighterfly_col_width:		.byte	6
actor_cutscene_fighterfly_end:
	.assert	((actor_cutscene_fighterfly_end-actor_cutscene_fighterfly)=ACTOR_SIZE)\
	,error\
	,"actor_cutscene_fighterfly mis-sized"

actor_cutscene_enemies_data_end:
	.assert	(((actor_cutscene_enemies_data_end-actor_cutscene_enemies_data)/ACTOR_SIZE)=actor_enemies::count)\
	,error\
	,"actor_cutscene_enemies_data mis-sized"
