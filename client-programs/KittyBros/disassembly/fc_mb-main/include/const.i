.ifndef	CONST_I
CONST_I	= 1

.include	"sys/cpu.i"
.include	"sys/palette.i"

NMI_INC_ROW		= %10000000
NMI_REPEAT		= %01000000
NMI_LEN_MASK		= %00111111
NMI_LIST_END		= 0
OAM_LIST_END		= $FF
NMI_LIST_END_FDS	= $FF
OAM_INIT_SCANLINE	= 244
TIMER_LONG_DELAY	= 10
LIST_NULL		= 0
LIST_END		= $AA
COURSE_BONUS		= $AA
COURSE_LIST_END		= $FF
BLOCK_LIST_A_END	= $00
PPU_COLOR_EMPTY		= PPU_COLOR_PITCH0
POW_HITS_MAX		= 3
PLAYER_LIVES_INIT	= 2
PLAYER_LIVES_MAX	= 3
PLAYER_LIVES_ROW	= 32
PLAYER_COUNT_MIN	= 0
PLAYER_COUNT_MAX	= 2
ACTOR_COUNT_MAX		= 6
COURSE_ACTOR_OFFSET_SPEC = $AA
COURSE_ACTOR_OFFSET_SPEC_B = $BB
BONUS_COIN_MAX		= 10
ACTOR_RENDER_OFFSET_Y	= (<-1)
ACTOR_RENDER_DOUBLE_FLAG = %10000000
PLATFORM_BUMP_BIT_COUNT	= 6
RAND_SEED		= $5F
KT_TILE_BLANK_MISC	= $FF
LIB_TEXT_SUB_A		= $EE
LIB_TEXT_SUB_B		= $EF
LIB_TEXT_SUB_C		= $F0
LIB_TEXT_BUFFER_END	= $FF

SCORE_TOP_ENTRY_MASK	= %11110000
SCORE_TOP_ENTRY_BIT	= 4
SCORE_BOTH_MASK		= %00001000
SCORE_MID_DIGIT_MASK	= %00001000
SCORE_COUNTER_MASK	= %00000111
SCORE_DIGITS_MASK	= %00000111

SCORE_MOD_BIT_0		= %00000001

SCORE_ONE_UP_BCD	= $20000

.if	.defined(KT)
SCORE_HIGH_A_BCD	= $100000
SCORE_HIGH_B_BCD	= $200000
.endif	; KT

.if	!.defined(PAL)
BONUS_TICK_LO	= 6
.else
BONUS_TICK_LO	= 5
.endif	; PAL

.if	!.defined(V2)
ACTOR_MOVING_MAX	= 4
.else
ACTOR_MOVING_MAX	= 5
.endif	; KT

.if	.defined(KT)
DLIST_SCORE_ADDR_MASK	= 0
.elseif	.defined(CLS)
DLIST_SCORE_ADDR_MASK	= $4000
.endif	; KT|CLS

.if	.defined(FDS)
MIRROR_MODE_V		= 0
MIRROR_MODE_H		= 1
.endif	; FDS

.if	.defined(CLS)
	.enum	cutscene_dlists
		demonstration		= <((cutscene_dlist_scripts_00-cutscene_dlist_scripts)/WORD_SIZE)
		jumpup			= <((cutscene_dlist_scripts_01-cutscene_dlist_scripts)/WORD_SIZE)
		shellcreeper_hit_a	= <((cutscene_dlist_scripts_02-cutscene_dlist_scripts)/WORD_SIZE)
		enemy_kick_off		= <((cutscene_dlist_scripts_03-cutscene_dlist_scripts)/WORD_SIZE)
		enemy_upside_down	= <((cutscene_dlist_scripts_04-cutscene_dlist_scripts)/WORD_SIZE)
		enemy_harm_sidestepper	= <((cutscene_dlist_scripts_05-cutscene_dlist_scripts)/WORD_SIZE)
		sidestepper_hit_a	= <((cutscene_dlist_scripts_06-cutscene_dlist_scripts)/WORD_SIZE)
		sidestepper_hit_b	= <((cutscene_dlist_scripts_07-cutscene_dlist_scripts)/WORD_SIZE)
		enemy_harm_fighterfly	= <((cutscene_dlist_scripts_08-cutscene_dlist_scripts)/WORD_SIZE)
		fighterfly_hit_a	= <((cutscene_dlist_scripts_09-cutscene_dlist_scripts)/WORD_SIZE)
		enemy_harm_slipice	= <((cutscene_dlist_scripts_0A-cutscene_dlist_scripts)/WORD_SIZE)
		demonstration_blank	= <((cutscene_dlist_scripts_0B-cutscene_dlist_scripts)/WORD_SIZE)
		jumpup_blank		= <((cutscene_dlist_scripts_0C-cutscene_dlist_scripts)/WORD_SIZE)
		shellcreeper_hit_a_blank = <((cutscene_dlist_scripts_0D-cutscene_dlist_scripts)/WORD_SIZE)
		sidestepper_hit_a_blank	= <((cutscene_dlist_scripts_0E-cutscene_dlist_scripts)/WORD_SIZE)
		sidestepper_hit_a_misc	= <((cutscene_dlist_scripts_0F-cutscene_dlist_scripts)/WORD_SIZE)
		sidestepper_hit_a_misc_blank = <((cutscene_dlist_scripts_10-cutscene_dlist_scripts)/WORD_SIZE)
		sidestepper_hit_b_blank	= <((cutscene_dlist_scripts_11-cutscene_dlist_scripts)/WORD_SIZE)
		fighterfly_hit_a_blank	= <((cutscene_dlist_scripts_12-cutscene_dlist_scripts)/WORD_SIZE)
		count

		none	= <-1
	.endenum
.endif	; CLS

	.enum	game_states
		course_setup	= <((game_state_tbl_vec_00-game_state_tbl)/WORD_SIZE)
		course_load	= <((game_state_tbl_vec_01-game_state_tbl)/WORD_SIZE)
		course_render	= <((game_state_tbl_vec_02-game_state_tbl)/WORD_SIZE)
		gameplay_init	= <((game_state_tbl_vec_03-game_state_tbl)/WORD_SIZE)
		course_proc	= <((game_state_tbl_vec_04-game_state_tbl)/WORD_SIZE)
		.if	!.defined(V2)
		null		= <((game_state_tbl_vec_05-game_state_tbl)/WORD_SIZE)
		.else
		ani_b		= <((game_state_tbl_vec_05-game_state_tbl)/WORD_SIZE)
		.endif
		bonus_stats	= <((game_state_tbl_vec_06-game_state_tbl)/WORD_SIZE)
		null_b		= <((game_state_tbl_vec_07-game_state_tbl)/WORD_SIZE)
		state_cooldown	= <((game_state_tbl_vec_08-game_state_tbl)/WORD_SIZE)
		state_restore	= <((game_state_tbl_vec_09-game_state_tbl)/WORD_SIZE)
		state_reload	= <((game_state_tbl_vec_0A-game_state_tbl)/WORD_SIZE)
		.if	!.defined(FDS)
		title_enter	= <((game_state_tbl_vec_0B-game_state_tbl)/WORD_SIZE)
		.else
		title_check	= <((game_state_tbl_vec_0B-game_state_tbl)/WORD_SIZE)
		.endif
		.if	.defined(KT)
		bonus_score_calc = <((game_state_tbl_vec_0C-game_state_tbl)/WORD_SIZE)
		.endif
		.if	.defined(CLS)
		cutscene_init		= <((game_state_tbl_vec_0C-game_state_tbl)/WORD_SIZE)
		cutscene_dlist_init	= <((game_state_tbl_vec_0D-game_state_tbl)/WORD_SIZE)
		cutscene_script_init	= <((game_state_tbl_vec_0E-game_state_tbl)/WORD_SIZE)
		cutscene_proc_full	= <((game_state_tbl_vec_0F-game_state_tbl)/WORD_SIZE)
		cutscene_proc_render	= <((game_state_tbl_vec_10-game_state_tbl)/WORD_SIZE)
		cutscene_base_b		= <((game_state_tbl_vec_11-game_state_tbl)/WORD_SIZE)
		.endif
		count
	.endenum

	.enum	game_phases
		no_00
		no_01
		no_02
		no_03
		no_04
		no_05
		no_06
		no_07
		no_08
		no_09
		no_0A
		no_0B
		no_0C
		no_0D
		no_0E
		no_0F
		
		hi_01	= $10
		hi_02	= $20
		hi_03	= $30
		hi_04	= $40

		lo_mask	= NIBBLE_MASK_LO
		hi_mask	= NIBBLE_MASK_HI
	.endenum

.if	!.defined(V2)
GAME_slipice_PHASE	= game_phases::no_08
.else
GAME_slipice_PHASE	= game_phases::no_09
.endif

	.enum	game_palette_reqs
		null
		game
		title
		no_03
	.endenum

	.enum	game_platform_types
		no_00
		no_01
		no_02
		no_03
		no_04

		hi_bit	= %10000000
	.endenum

	.enum	bonus_modes
		off
		init
		done
	.endenum

	.enum	game_surface_type
		none
		platform
		bump

		lo_mask		= NIBBLE_MASK_LO
	.endenum

	.enum	platform_bump_levels
		level_01	= $10
		level_02	= $20
		level_03	= $30
	.endenum

.if	.defined(KT)

	.enum	kt_modes
		title_render		= <((kt_proc_vec00-kt_proc_tbl)/WORD_SIZE)
		title_proc		= <((kt_proc_vec01-kt_proc_tbl)/WORD_SIZE)
		title_menu_render	= <((kt_proc_vec02-kt_proc_tbl)/WORD_SIZE)
		title_menu_proc		= <((kt_proc_vec03-kt_proc_tbl)/WORD_SIZE)
		load_screen_init	= <((kt_proc_vec04-kt_proc_tbl)/WORD_SIZE)
		load_screen_proc	= <((kt_proc_vec05-kt_proc_tbl)/WORD_SIZE)
		name_reg_init		= <((kt_proc_vec06-kt_proc_tbl)/WORD_SIZE)
		name_reg_proc		= <((kt_proc_vec07-kt_proc_tbl)/WORD_SIZE)
		flip_screen_init	= <((kt_proc_vec08-kt_proc_tbl)/WORD_SIZE)
		flip_screen_proc	= <((kt_proc_vec09-kt_proc_tbl)/WORD_SIZE)
		dload_slot		= <((kt_proc_vec0A-kt_proc_tbl)/WORD_SIZE)
		slot_proc		= <((kt_proc_vec0B-kt_proc_tbl)/WORD_SIZE)
		dload_mario_b		= <((kt_proc_vec0C-kt_proc_tbl)/WORD_SIZE)
		oiwai_proc		= <((kt_proc_vec0D-kt_proc_tbl)/WORD_SIZE)
		info_init		= <((kt_proc_vec0E-kt_proc_tbl)/WORD_SIZE)
		info_proc		= <((kt_proc_vec0F-kt_proc_tbl)/WORD_SIZE)
		load_screen_pause	= <((kt_proc_vec10-kt_proc_tbl)/WORD_SIZE)
		count
	.endenum

	.enum	kt_oiwai_modes
		owari_load	= <((kt_oiwai_vec_00-kt_oiwai_proc_tbl)/WORD_SIZE)
		init		= <((kt_oiwai_vec_01-kt_oiwai_proc_tbl)/WORD_SIZE)
		proc_a		= <((kt_oiwai_vec_02-kt_oiwai_proc_tbl)/WORD_SIZE)
		proc_b		= <((kt_oiwai_vec_03-kt_oiwai_proc_tbl)/WORD_SIZE)
		owari_init	= <((kt_oiwai_vec_04-kt_oiwai_proc_tbl)/WORD_SIZE)
		owari_proc	= <((kt_oiwai_vec_05-kt_oiwai_proc_tbl)/WORD_SIZE)
		count
	.endenum

	.enum	game_palette_reqs_kt
		null
		palette_a	= <(((nmi_addrs_pal_kt_a-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_b	= <(((nmi_addrs_pal_kt_b-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_c	= <(((nmi_addrs_pal_kt_c-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_d	= <(((nmi_addrs_pal_kt_d-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_e	= <(((nmi_addrs_pal_kt_e-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_f	= <(((nmi_addrs_pal_kt_f-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_g	= <(((nmi_addrs_pal_kt_g-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_h	= <(((nmi_addrs_pal_kt_h-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_i	= <(((nmi_addrs_pal_kt_i-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_j	= <(((nmi_addrs_pal_kt_j-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_k	= <(((nmi_addrs_pal_kt_k-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_l	= <(((nmi_addrs_pal_kt_l-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_m	= <(((nmi_addrs_pal_kt_m-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_n	= <(((nmi_addrs_pal_kt_n-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_o	= <(((nmi_addrs_pal_kt_o-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		palette_p	= <(((nmi_addrs_pal_kt_p-nmi_addrs_pal_kt)/WORD_SIZE)+1)
		count		= palette_p
	.endenum

	.enum	nmi_addr_load_c
		null
		no_00	= <(((nmi_addrs_kt_load_c_vec_00-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_01	= <(((nmi_addrs_kt_load_c_vec_01-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_02	= <(((nmi_addrs_kt_load_c_vec_02-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_03	= <(((nmi_addrs_kt_load_c_vec_03-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_04	= <(((nmi_addrs_kt_load_c_vec_04-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_05	= <(((nmi_addrs_kt_load_c_vec_05-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_06	= <(((nmi_addrs_kt_load_c_vec_06-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_07	= <(((nmi_addrs_kt_load_c_vec_07-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_08	= <(((nmi_addrs_kt_load_c_vec_08-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_09	= <(((nmi_addrs_kt_load_c_vec_09-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_0A	= <(((nmi_addrs_kt_load_c_vec_0A-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_0B	= <(((nmi_addrs_kt_load_c_vec_0B-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_0C	= <(((nmi_addrs_kt_load_c_vec_0C-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_0D	= <(((nmi_addrs_kt_load_c_vec_0D-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		no_0E	= <(((nmi_addrs_kt_load_c_vec_0E-nmi_addrs_kt_load_c)/WORD_SIZE)+1)
		count	= no_0E
	.endenum

	.enum	nmi_addr_kt_b
		null
		slot_window	= <(((nmi_addrs_kt_b_vec_00-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_f_2	= <(((nmi_addrs_kt_b_vec_01-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_f_3	= <(((nmi_addrs_kt_b_vec_02-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_a_2	= <(((nmi_addrs_kt_b_vec_03-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_a_3	= <(((nmi_addrs_kt_b_vec_04-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_b_2	= <(((nmi_addrs_kt_b_vec_05-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_b_3	= <(((nmi_addrs_kt_b_vec_06-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_c_lo = <(((nmi_addrs_kt_b_vec_07-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_flip_c_hi = <(((nmi_addrs_kt_b_vec_08-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_sign_a	= <(((nmi_addrs_kt_b_vec_09-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_a_sign_b	= <(((nmi_addrs_kt_b_vec_0A-nmi_addrs_kt_b)/WORD_SIZE)+1)
		info_null_a	= <(((nmi_addrs_kt_b_vec_0B-nmi_addrs_kt_b)/WORD_SIZE)+1)
		info_null_b	= <(((nmi_addrs_kt_b_vec_0C-nmi_addrs_kt_b)/WORD_SIZE)+1)
		info_null_c	= <(((nmi_addrs_kt_b_vec_0D-nmi_addrs_kt_b)/WORD_SIZE)+1)
		info_null_d	= <(((nmi_addrs_kt_b_vec_0E-nmi_addrs_kt_b)/WORD_SIZE)+1)
		info_null_e	= <(((nmi_addrs_kt_b_vec_0F-nmi_addrs_kt_b)/WORD_SIZE)+1)
		info_null_f	= <(((nmi_addrs_kt_b_vec_10-nmi_addrs_kt_b)/WORD_SIZE)+1)
		info_null_g	= <(((nmi_addrs_kt_b_vec_11-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_c_dash	= <(((nmi_addrs_kt_b_vec_12-nmi_addrs_kt_b)/WORD_SIZE)+1)
		load_c_coin	= <(((nmi_addrs_kt_b_vec_13-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_null_a	= <(((nmi_addrs_kt_b_vec_14-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_null_b	= <(((nmi_addrs_kt_b_vec_15-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_attr_a	= <(((nmi_addrs_kt_b_vec_16-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_attr_b	= <(((nmi_addrs_kt_b_vec_17-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_attr_c	= <(((nmi_addrs_kt_b_vec_18-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_otoko	= <(((nmi_addrs_kt_b_vec_19-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_onna	= <(((nmi_addrs_kt_b_vec_1A-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_player_0_1	= <(((nmi_addrs_kt_b_vec_1B-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_null_c	= <(((nmi_addrs_kt_b_vec_1C-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_null_d	= <(((nmi_addrs_kt_b_vec_1D-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_null_e	= <(((nmi_addrs_kt_b_vec_1E-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_null_f	= <(((nmi_addrs_kt_b_vec_1F-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_null_g	= <(((nmi_addrs_kt_b_vec_20-nmi_addrs_kt_b)/WORD_SIZE)+1)
		blossom_a	= <(((nmi_addrs_kt_b_vec_21-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_player_1_0	= <(((nmi_addrs_kt_b_vec_22-nmi_addrs_kt_b)/WORD_SIZE)+1)
		name_screen_null = <(((nmi_addrs_kt_b_vec_23-nmi_addrs_kt_b)/WORD_SIZE)+1)
		kt_wait		= <(((nmi_addrs_kt_b_vec_24-nmi_addrs_kt_b)/WORD_SIZE)+1)
		count		= kt_wait
	.endenum

	.enum	kt_flip_screen_player_proc
		null
		move_left	= <(((kt_flip_screen_player_proc_vec_00-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		move_right	= <(((kt_flip_screen_player_proc_vec_01-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		none_a		= <(((kt_flip_screen_player_proc_vec_02-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		player_motion	= <(((kt_flip_screen_player_proc_vec_03-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		priority_flip	= <(((kt_flip_screen_player_proc_vec_04-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		pos_set		= <(((kt_flip_screen_player_proc_vec_05-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		none_b		= <(((kt_flip_screen_player_proc_vec_06-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		ani_h		= <(((kt_flip_screen_player_proc_vec_07-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		ani_g		= <(((kt_flip_screen_player_proc_vec_08-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		shift_down	= <(((kt_flip_screen_player_proc_vec_09-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		color_flip	= <(((kt_flip_screen_player_proc_vec_0A-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		script_a	= <(((kt_flip_screen_player_proc_vec_0B-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		script_b	= <(((kt_flip_screen_player_proc_vec_0C-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		script_c	= <(((kt_flip_screen_player_proc_vec_0D-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		none_c		= <(((kt_flip_screen_player_proc_vec_0E-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		units_reset	= <(((kt_flip_screen_player_proc_vec_0F-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		pos_y_dec2	= <(((kt_flip_screen_player_proc_vec_10-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		veloc_x_shift	= <(((kt_flip_screen_player_proc_vec_11-kt_flip_screen_player_proc_tbl)/WORD_SIZE)+1)
		count		= veloc_x_shift
	.endenum

	.enum	kt_flip_screen_sidestepper_proc
		null
		move_left	= <(((kt_flip_screen_sidestepper_proc_vec_00-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)+1)
		move_right	= <(((kt_flip_screen_sidestepper_proc_vec_01-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)+1)
		pos_y_inc2	= <(((kt_flip_screen_sidestepper_proc_vec_02-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)+1)
		pos_y_dec2	= <(((kt_flip_screen_sidestepper_proc_vec_03-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)+1)
		none_a		= <(((kt_flip_screen_sidestepper_proc_vec_04-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)+1)
		render_b	= <(((kt_flip_screen_sidestepper_proc_vec_05-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)+1)
		motion		= <(((kt_flip_screen_sidestepper_proc_vec_06-kt_flip_screen_sidestepper_proc_tbl)/WORD_SIZE)+1)
		count		= motion
	.endenum

.endif	; KT

.if	!.defined(PAL_V2)
COURSE_GAMEOVER_TIMER	= 16
.else
COURSE_GAMEOVER_TIMER	= 8
.endif	; PAL_V2

.endif	; CONST_I
