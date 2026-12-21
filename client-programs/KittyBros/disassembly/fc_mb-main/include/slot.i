.ifndef	SLOT_I
SLOT_I	= 1

.include	"sys/cpu.i"
.include	"sys/ppu.i"

OAM_PTR_A	= (OBJ_SIZE*0)
OAM_PTR_B	= (OBJ_SIZE*8)
OAM_PTR_C	= (OBJ_SIZE*16)
OAM_PTR_D	= (OBJ_SIZE*24)
OAM_PTR_D_SIZE	= (OBJ_SIZE*6)
OAM_PTR_CURSOR	= (OBJ_SIZE*63)

KT_SLOT_STRING_END	= $FF

	.enum	kt_slot_modes
		init		= <((kt_slot_mode_vec_00-kt_slot_mode_tbl)/WORD_SIZE)
		cursor_proc	= <((kt_slot_mode_vec_01-kt_slot_mode_tbl)/WORD_SIZE)
		tap_reel	= <((kt_slot_mode_vec_02-kt_slot_mode_tbl)/WORD_SIZE)
		prize_calc	= <((kt_slot_mode_vec_03-kt_slot_mode_tbl)/WORD_SIZE)
		check_done	= <((kt_slot_mode_vec_04-kt_slot_mode_tbl)/WORD_SIZE)
		presave_menu_init = <((kt_slot_mode_vec_05-kt_slot_mode_tbl)/WORD_SIZE)
		presave_menu_proc = <((kt_slot_mode_vec_06-kt_slot_mode_tbl)/WORD_SIZE)
		timer_cooldown	= <((kt_slot_mode_vec_07-kt_slot_mode_tbl)/WORD_SIZE)
		save_menu_init	= <((kt_slot_mode_vec_08-kt_slot_mode_tbl)/WORD_SIZE)
		save_menu_proc	= <((kt_slot_mode_vec_09-kt_slot_mode_tbl)/WORD_SIZE)
		top_five	= <((kt_slot_mode_vec_0A-kt_slot_mode_tbl)/WORD_SIZE)
		select_next	= <((kt_slot_mode_vec_0B-kt_slot_mode_tbl)/WORD_SIZE)
		count
	.endenum

	.enum	kt_slot_actor_proc
		null
		short_shellcreeper_a_write	= <(((kt_slot_actor_render_vec_00-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		short_shellcreeper_b_write	= <(((kt_slot_actor_render_vec_01-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		short_shellcreeper_cde_write	= <(((kt_slot_actor_render_vec_02-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		short_shellcreeper_f_write	= <(((kt_slot_actor_render_vec_03-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		short_shellcreeper_h_write	= <(((kt_slot_actor_render_vec_04-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		shellcreeper_a_write		= <(((kt_slot_actor_render_vec_05-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		shellcreeper_b_write		= <(((kt_slot_actor_render_vec_06-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		actor_pos_y_sub		= <(((kt_slot_actor_render_vec_07-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		actor_pos_y_add		= <(((kt_slot_actor_render_vec_08-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		short_shellcreeper_abc_write	= <(((kt_slot_actor_render_vec_09-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		actor_pos_y_add4	= <(((kt_slot_actor_render_vec_0A-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		actor_veloc_y_graph_lower = <(((kt_slot_actor_render_vec_0B-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		actor_do_vflip		= <(((kt_slot_actor_render_vec_0C-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		shellcreeper_flipped_write	= <(((kt_slot_actor_render_vec_0D-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		short_shellcreeper_g_write	= <(((kt_slot_actor_render_vec_0E-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		short_shellcreeper_i_write	= <(((kt_slot_actor_render_vec_0F-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		splash_a		= <(((kt_slot_actor_render_vec_10-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		splash_b		= <(((kt_slot_actor_render_vec_11-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		splash_c		= <(((kt_slot_actor_render_vec_12-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		splash_d		= <(((kt_slot_actor_render_vec_13-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		none			= <(((kt_slot_actor_render_vec_14-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		music_a			= <(((kt_slot_actor_render_vec_15-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		music_b			= <(((kt_slot_actor_render_vec_16-kt_slot_actor_render_tbl)/WORD_SIZE)+1)
		count	= music_b
	.endenum

	.enum	kt_slot_strings
		unfortunate	= <((kt_slot_string_list_unfortunate-kt_slot_string_list)/WORD_SIZE)
		lives_1		= <((kt_slot_string_list_lives_1-kt_slot_string_list)/WORD_SIZE)
		lives_2		= <((kt_slot_string_list_lives_2-kt_slot_string_list)/WORD_SIZE)
		lives_4		= <((kt_slot_string_list_lives_4-kt_slot_string_list)/WORD_SIZE)
		try_again	= <((kt_slot_string_list_try_again-kt_slot_string_list)/WORD_SIZE)
	.endenum

.endif	; SLOT_I
