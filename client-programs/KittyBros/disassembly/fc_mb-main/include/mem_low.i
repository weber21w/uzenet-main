.ifndef	MEM_LOW_I
MEM_LOW_I	= 1

.include	"mem.i"

lib_ppu_x_px		= zp_byte_00	; width in pixels
lib_ppu_y_px		= zp_byte_01	; height in pixels
lib_ppu_nt_dbyt		= zp_addr_00	; PPU nametable address for pixel coordinate

nt_init_clear_chr	= zp_byte_00	; CHR ID for clearing nametables
nt_init_nt_id		= zp_byte_01	; nametable number to clear
nt_init_addr_hi		= zp_byte_02	; high part of nametable address for clear operation

oam_init_buffer		= zp_addr_00	; address used for oam_fill

actor_v2_idx		= zp_byte_00	; index for special Kaettekita objects

dlist_buffer_update_dest	= zp_addr_00	; PPU destination for display list buffering
dlist_buffer_update_src		= zp_addr_02	; CPU source for display list buffering
dlist_buffer_update_height	= zp_byte_04	; height of display list object
dlist_buffer_update_width	= zp_byte_05	; width of display list object
dlist_buffer_update_cursor	= zp_byte_06	; current position in display list buffering

ppu_displist_write_addr	= zp_addr_00	; display list target address

ppu_displist_copy_src	= zp_addr_00
ppu_displist_copy_dest	= zp_addr_02
ppu_displist_copy_src_idx = zp_byte_04
ppu_displist_copy_dest_idx = zp_byte_05

ppu_vram_read_src	= zp_addr_00
ppu_vram_read_idx	= zp_byte_02

oam_buffer_copy_src	= zp_addr_00	; OAM data source
oam_buffer_copy_size	= zp_byte_02	; OAM data size
oam_buffer_copy_dest	= zp_addr_03	; OAM buffer destination

score_adjust_value	= zp_byte_00	; operand for score arithmetic
score_adjust_flags	= zp_byte_01	; operation flags for score arithmetic

dlist_buffer_addr_ppu	= zp_addr_00
dlist_buffer_addr_cpu	= zp_addr_02
dlist_buffer_width	= zp_byte_04
dlist_buffer_height	= zp_byte_05

score_top_mask			= zp_byte_00	; top score setting bits
score_bcd_decode_digit_lo	= zp_byte_01	; low digit in BCD decoding
score_bcd_decode_digit_hi	= zp_byte_02	; high digit in BCD decoding
score_calc_base			= zp_byte_03	; base value for score calculations
score_action_negate		= zp_byte_04	; negation flag for score calculations
score_digits_ab			= zp_byte_05	; high digits in 24-bit BCD
score_digits_cd			= zp_byte_06	; mid digits in 24-bit BCD
score_digits_ef			= zp_byte_07	; low digits in 24-bit BCD

disp_score_mask			= zp_byte_00	; score digit mask
disp_score_print_do_digit_count	= zp_byte_01	; score digit count
disp_score_print_do_cursor	= zp_byte_02	; score digit current position
disp_score_print_do_mods	= zp_byte_03	; score digit modifiers

lib_rand_buffer		= zp_byte_07	; buffer for RNG operations

tbljmp_tbl_ptr		= course_scenery_data	; pointer to table for indexed jump
tbljmp_target_ptr	= course_scenery_data	; pointer to target for indexed jump

start_ram_buffer	= zp_addr_00	; buffer for cold-boot RAM clearing

player_ani_slowdown_veloc_x_idx		= zp_byte_00
player_ani_slowdown_ani_frame		= zp_byte_00
player_ani_slowdown_floor_tile_id	= zp_byte_01

game_platform_next_byte		= zp_byte_00
game_platform_dlist_idx		= zp_byte_02
game_platform_render_type	= zp_byte_07
game_platform_block_id		= zp_byte_1C

game_hud_phase		= zp_tbl_00

platform_props_tmp	= zp_byte_00
platform_props_off	= zp_byte_01
platform_props_base	= zp_byte_05
platform_bump_bit_no	= zp_byte_07

lib_oam_list_ptr	= zp_addr_00
lib_oam_list_idx	= zp_byte_02

kt_load_name_addr	= zp_byte_00
kt_load_name_idx	= zp_byte_01

load_screen_a_star_move_se_veloc_x	= zp_byte_00
load_screen_a_star_move_se_veloc_y	= zp_byte_01

load_screen_obj_script_ptr	= zp_addr_00

name_reg_glyph_no	= zp_byte_00

info_shellcreeper_render_column	= zp_byte_00
info_shellcreeper_render_row	= zp_byte_01
info_shellcreeper_render_pos_x	= zp_byte_02
info_shellcreeper_render_pos_y	= zp_byte_03
info_script_ptr			= zp_byte_0A

kt_flip_screen_chr_count_b	= zp_byte_00

kt_flip_screen_player_a_chr	= zp_byte_00
kt_flip_screen_player_a_idx	= zp_byte_01
kt_flip_screen_player_b_idx	= zp_byte_02

lib_text_script_buffer	= zp_addr_00

kt_slot_score_data_ptr	= zp_addr_00

kt_slot_score_swap_val_a	= zp_addr_00
kt_slot_score_swap_val_b	= zp_addr_02
kt_slot_score_swap_name_a	= zp_addr_04
kt_slot_score_swap_name_b	= zp_addr_06

kt_slot_oam_swap_count		= zp_byte_00

cutscene_data_ptr		= zp_addr_00
cutscene_dlist_count		= zp_byte_00
cutscene_ani_script_timer	= zp_byte_02
cutscene_ani_script_frame_start	= zp_byte_03
cutscene_ani_script_frame_end	= zp_byte_04
cutscene_ani_script_oam_idx	= zp_byte_05

actor_motion_platform	= zp_byte_00

platform_freeze_counter	= zp_byte_01

lib_chr_swap_new	= zp_addr_02

ani_script_data		= zp_addr_06

fireball_bounce_offset	= zp_byte_07

actor_render_oam_idx	= zp_byte_08
actor_render_chr_idx	= zp_byte_09
actor_render_pos_idx	= zp_byte_0A
actor_render_pos_attr	= zp_byte_0B
actor_render_chr	= zp_addr_10

icicle_death_chr_id	= zp_byte_0C

game_platform_pal_id	= zp_byte_0E

kt_slot_string_ptr      = zp_addr_0E

lib_chr_ram_src		= zp_addr_10

pow_col			= zp_byte_10
col_player_b_motion	= zp_byte_10

oam_ptr_bonus		= zp_byte_11

actor_proc_oam_chr_no	= zp_byte_11

actor_motion_current	= zp_byte_11

actor_col_tmp		= zp_byte_11

course_scenery_idx_tmp	= zp_byte_11

col_offset_width	= zp_byte_1C
col_offset_height	= zp_byte_1D
col_tmp			= zp_byte_1E
col_result		= zp_byte_1F

col_v2_margin_y		= zp_byte_1C

actor_motion_tmp	= zp_byte_1D

course_actor_offset_mult_b	= zp_byte_1D
course_actor_offset_mult	= zp_byte_1E
course_actor_offset_b		= zp_byte_1F

LE9FA_fireball_type	= zp_byte_1E

actor_scenery_y_b	= zp_byte_1E

bonus_stats_score_cd	= zp_byte_1E

bonus_stats_oam_count	= zp_byte_1E

bonus_coin_pos_y	= zp_byte_1E
bonus_coin_pos_x	= zp_byte_1F

bonus_score_adjust_flags = zp_byte_1F

bonus_coin_count	= zp_byte_1E

player_lives_icons	= zp_byte_1E

actor_score_value_hi	= zp_byte_1E

actor_turn_base		= zp_byte_1E

col_player_motion_a	= zp_byte_1E
col_player_motion_b	= zp_byte_1F

player_motion_joypad	= zp_byte_1E
player_motion_tmp	= zp_byte_1F

player_attr_tmp		= zp_byte_1E

player_sfx_tmp		= zp_byte_1E

col_player_pos_x	= zp_byte_1F

col_player_fireball_x	= zp_byte_1F

col_score_tmp		= zp_byte_1F

actor_v2_player_idx	= zp_byte_0C
actor_v2_joypad		= zp_byte_1E
actor_v2_margin		= zp_byte_1E
actor_v2_friction	= zp_byte_1F

.endif	; MEM_LOW_I
