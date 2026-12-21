.ifndef	ACTOR_I
ACTOR_I	= 1

.include	"sys/cpu.i"

.include	"mem.i"
.include	"chr.i"
.include	"actor_base.i"

FIREBALL_SPEC_A		= $AA
FIREBALL_SPEC_B		= $BB
FIREBALL_SPEC_C		= $CC
FIREBALL_SPEC_D		= $DD
FIREBALL_SPEC_F		= $FF

	.enum	actor_ids
		null		= $00
		player_a	= $01
		player_b	= $02
		player_mask	= NIBBLE_MASK_LO

		shellcreeper	= $10
		sidestepper	= $20
		fighterfly	= $30
		coin_b		= $40
		slipice		= $80
		fireball_a	= $A0
		fireball_b	= $B0
		coin		= $F0
		actor_mask	= NIBBLE_MASK_HI
	.endenum

	.enum	actor_cols
		bump_actor_react	= $00
		coin_touch		= $01
		bump_ctd		= $02
		bump_flip_check		= $03
		kicked			= $04
		bump_motion		= $05
		bump_score		= $06
		coin_poof		= $08
		lo_mask	= NIBBLE_MASK_LO

		fireball_hit	= $10
		hi_mask	= NIBBLE_MASK_HI
	.endenum

	; actor_render_types - sprite shapes
	.enum	actor_render_types
		; 16x24 rectangle
		x16_y24	= <((actor_render_types_vec_x16_y24-actor_render_types)/WORD_SIZE)

		; 16x16 square
		x16_y16	= <((actor_render_types_vec_x16_y16-actor_render_types)/WORD_SIZE)

		.if	.defined(V2)
		x16_y8			= <((actor_render_types_vec_x16_y8-actor_render_types)/WORD_SIZE)
		.endif	; V2

		.if	!.defined(V2)
		; unused sidestepper/fighterfly shape
		sidestepper_fighterfly_b	= <((actor_render_types_vec_sidestepper_fighterfly_b-actor_render_types)/WORD_SIZE)

		; sidestepper/fighterfly shape
		sidestepper_fighterfly	= <((actor_render_types_vec_sidestepper_fighterfly-actor_render_types)/WORD_SIZE)

		; sidestepper/fighterfly, flipped
		sidestepper_fighterfly_flipped = <((actor_render_types_vec_sidestepper_fighterfly_flipped-actor_render_types)/WORD_SIZE)
		.endif	; !V2

		; 8x16 rectangle
		x8_y16		= <((actor_render_types_vec_x8_y16-actor_render_types)/WORD_SIZE)

		.if	!.defined(V2)
		; offset shellcreeper shape
		shellcreeper		= <((actor_render_types_vec_shellcreeper-actor_render_types)/WORD_SIZE)
		.endif	; V2

		; 8x8 square
		x8_y8		= <((actor_render_types_vec_x8_y8-actor_render_types)/WORD_SIZE)

		.if	.defined(V2)
		x16_y16_corner	= <((actor_render_types_vec_x16_y16_corner-actor_render_types)/WORD_SIZE)
		x15_y15		= <((actor_render_types_vec_x15_y15-actor_render_types)/WORD_SIZE)
		x8_y16_b	= <((actor_render_types_vec_x8_y16_b-actor_render_types)/WORD_SIZE)
		x10_y10_corner	= <((actor_render_types_vec_x10_y10_corner-actor_render_types)/WORD_SIZE)
		shellcreeper_a		= <((actor_render_types_vec_shellcreeper_a-actor_render_types)/WORD_SIZE)
		shellcreeper_b		= <((actor_render_types_vec_shellcreeper_b-actor_render_types)/WORD_SIZE)
		shellcreeper_c		= <((actor_render_types_vec_shellcreeper_c-actor_render_types)/WORD_SIZE)
		shellcreeper_d		= <((actor_render_types_vec_shellcreeper_d-actor_render_types)/WORD_SIZE)
		shellcreeper_e		= <((actor_render_types_vec_shellcreeper_e-actor_render_types)/WORD_SIZE)
		shellcreeper_f		= <((actor_render_types_vec_shellcreeper_f-actor_render_types)/WORD_SIZE)
		shellcreeper_g		= <((actor_render_types_vec_shellcreeper_g-actor_render_types)/WORD_SIZE)
		shellcreeper_h		= <((actor_render_types_vec_shellcreeper_h-actor_render_types)/WORD_SIZE)
		shellcreeper_i		= <((actor_render_types_vec_shellcreeper_i-actor_render_types)/WORD_SIZE)
		shellcreeper_j		= <((actor_render_types_vec_shellcreeper_j-actor_render_types)/WORD_SIZE)
		shellcreeper_k		= <((actor_render_types_vec_shellcreeper_k-actor_render_types)/WORD_SIZE)
		shellcreeper_l		= <((actor_render_types_vec_shellcreeper_l-actor_render_types)/WORD_SIZE)
		shellcreeper_m		= <((actor_render_types_vec_shellcreeper_m-actor_render_types)/WORD_SIZE)
		shellcreeper_n		= <((actor_render_types_vec_shellcreeper_n-actor_render_types)/WORD_SIZE)
		shellcreeper_o		= <((actor_render_types_vec_shellcreeper_o-actor_render_types)/WORD_SIZE)
		shellcreeper_p		= <((actor_render_types_vec_shellcreeper_p-actor_render_types)/WORD_SIZE)
		.endif	; V2

		count
	.endenum

	.if	.defined(V2)
	.enum	actor_render_frames
		player_a	= <((actor_render_list_vec_00-actor_render_list_chr)/WORD_SIZE)
		player_b	= <((actor_render_list_vec_01-actor_render_list_chr)/WORD_SIZE)
		player_c	= <((actor_render_list_vec_02-actor_render_list_chr)/WORD_SIZE)
		player_d	= <((actor_render_list_vec_03-actor_render_list_chr)/WORD_SIZE)
		player_e	= <((actor_render_list_vec_04-actor_render_list_chr)/WORD_SIZE)
		player_f	= <((actor_render_list_vec_05-actor_render_list_chr)/WORD_SIZE)
		player_g	= <((actor_render_list_vec_06-actor_render_list_chr)/WORD_SIZE)
		player_h	= <((actor_render_list_vec_07-actor_render_list_chr)/WORD_SIZE)
		player_i	= <((actor_render_list_vec_08-actor_render_list_chr)/WORD_SIZE)
		player_j	= <((actor_render_list_vec_09-actor_render_list_chr)/WORD_SIZE)
		player_k	= <((actor_render_list_vec_0A-actor_render_list_chr)/WORD_SIZE)
		player_l	= <((actor_render_list_vec_0B-actor_render_list_chr)/WORD_SIZE)
		player_m	= <((actor_render_list_vec_0C-actor_render_list_chr)/WORD_SIZE)

		no_0D	= <((actor_render_list_vec_0D-actor_render_list_chr)/WORD_SIZE)
		no_0E	= <((actor_render_list_vec_0E-actor_render_list_chr)/WORD_SIZE)
		no_0F	= <((actor_render_list_vec_0F-actor_render_list_chr)/WORD_SIZE)

		splash_a	= <((actor_render_list_vec_10-actor_render_list_chr)/WORD_SIZE)
		splash_b	= <((actor_render_list_vec_11-actor_render_list_chr)/WORD_SIZE)
		splash_c	= <((actor_render_list_vec_12-actor_render_list_chr)/WORD_SIZE)

		shellcreeper_a	= <((actor_render_list_vec_13-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_b	= <((actor_render_list_vec_14-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_c	= <((actor_render_list_vec_15-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_d	= <((actor_render_list_vec_16-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_e	= <((actor_render_list_vec_17-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_f	= <((actor_render_list_vec_18-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_g	= <((actor_render_list_vec_19-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_h	= <((actor_render_list_vec_1A-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_i	= <((actor_render_list_vec_1B-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_j	= <((actor_render_list_vec_1C-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_k	= <((actor_render_list_vec_1D-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_l	= <((actor_render_list_vec_1E-actor_render_list_chr)/WORD_SIZE)

		sidestepper_a	= <((actor_render_list_vec_1F-actor_render_list_chr)/WORD_SIZE)
		sidestepper_b	= <((actor_render_list_vec_20-actor_render_list_chr)/WORD_SIZE)
		sidestepper_c	= <((actor_render_list_vec_21-actor_render_list_chr)/WORD_SIZE)
		sidestepper_d	= <((actor_render_list_vec_22-actor_render_list_chr)/WORD_SIZE)
		sidestepper_e	= <((actor_render_list_vec_23-actor_render_list_chr)/WORD_SIZE)
		sidestepper_f	= <((actor_render_list_vec_24-actor_render_list_chr)/WORD_SIZE)
		sidestepper_g	= <((actor_render_list_vec_25-actor_render_list_chr)/WORD_SIZE)
		sidestepper_h	= <((actor_render_list_vec_26-actor_render_list_chr)/WORD_SIZE)
		sidestepper_i	= <((actor_render_list_vec_27-actor_render_list_chr)/WORD_SIZE)
		sidestepper_j	= <((actor_render_list_vec_28-actor_render_list_chr)/WORD_SIZE)

		fighterfly_a	= <((actor_render_list_vec_29-actor_render_list_chr)/WORD_SIZE)
		fighterfly_b	= <((actor_render_list_vec_2A-actor_render_list_chr)/WORD_SIZE)
		fighterfly_c	= <((actor_render_list_vec_2B-actor_render_list_chr)/WORD_SIZE)
		fighterfly_d	= <((actor_render_list_vec_2C-actor_render_list_chr)/WORD_SIZE)
		fighterfly_e	= <((actor_render_list_vec_2D-actor_render_list_chr)/WORD_SIZE)

		coin_a	= <((actor_render_list_vec_2E-actor_render_list_chr)/WORD_SIZE)
		coin_b	= <((actor_render_list_vec_2F-actor_render_list_chr)/WORD_SIZE)
		coin_c	= <((actor_render_list_vec_30-actor_render_list_chr)/WORD_SIZE)
		coin_d	= <((actor_render_list_vec_31-actor_render_list_chr)/WORD_SIZE)
		coin_e	= <((actor_render_list_vec_32-actor_render_list_chr)/WORD_SIZE)

		sparkle_a	= <((actor_render_list_vec_33-actor_render_list_chr)/WORD_SIZE)
		sparkle_b	= <((actor_render_list_vec_34-actor_render_list_chr)/WORD_SIZE)
		sparkle_c	= <((actor_render_list_vec_35-actor_render_list_chr)/WORD_SIZE)
		sparkle_d	= <((actor_render_list_vec_36-actor_render_list_chr)/WORD_SIZE)

		slipice_a	= <((actor_render_list_vec_37-actor_render_list_chr)/WORD_SIZE)
		slipice_b	= <((actor_render_list_vec_38-actor_render_list_chr)/WORD_SIZE)
		slipice_c	= <((actor_render_list_vec_39-actor_render_list_chr)/WORD_SIZE)
		slipice_d	= <((actor_render_list_vec_3A-actor_render_list_chr)/WORD_SIZE)
		slipice_e	= <((actor_render_list_vec_3B-actor_render_list_chr)/WORD_SIZE)
		slipice_f	= <((actor_render_list_vec_3C-actor_render_list_chr)/WORD_SIZE)

		icicle_a	= <((actor_render_list_vec_3D-actor_render_list_chr)/WORD_SIZE)
		icicle_b	= <((actor_render_list_vec_3E-actor_render_list_chr)/WORD_SIZE)
		icicle_c	= <((actor_render_list_vec_3F-actor_render_list_chr)/WORD_SIZE)
		icicle_d	= <((actor_render_list_vec_40-actor_render_list_chr)/WORD_SIZE)

		fireball_a	= <((actor_render_list_vec_41-actor_render_list_chr)/WORD_SIZE)
		fireball_b	= <((actor_render_list_vec_42-actor_render_list_chr)/WORD_SIZE)
		fireball_c	= <((actor_render_list_vec_43-actor_render_list_chr)/WORD_SIZE)
		fireball_d	= <((actor_render_list_vec_44-actor_render_list_chr)/WORD_SIZE)
		fireball_e	= <((actor_render_list_vec_45-actor_render_list_chr)/WORD_SIZE)
		fireball_f	= <((actor_render_list_vec_46-actor_render_list_chr)/WORD_SIZE)
		fireball_g	= <((actor_render_list_vec_47-actor_render_list_chr)/WORD_SIZE)
		fireball_h	= <((actor_render_list_vec_48-actor_render_list_chr)/WORD_SIZE)
		fireball_i	= <((actor_render_list_vec_49-actor_render_list_chr)/WORD_SIZE)
		fireball_j	= <((actor_render_list_vec_4A-actor_render_list_chr)/WORD_SIZE)
		fireball_k	= <((actor_render_list_vec_4B-actor_render_list_chr)/WORD_SIZE)
		fireball_l	= <((actor_render_list_vec_4C-actor_render_list_chr)/WORD_SIZE)

		poof_a	= <((actor_render_list_vec_4D-actor_render_list_chr)/WORD_SIZE)
		poof_b	= <((actor_render_list_vec_4E-actor_render_list_chr)/WORD_SIZE)
		poof_c	= <((actor_render_list_vec_4F-actor_render_list_chr)/WORD_SIZE)
		poof_d	= <((actor_render_list_vec_50-actor_render_list_chr)/WORD_SIZE)
		poof_e	= <((actor_render_list_vec_51-actor_render_list_chr)/WORD_SIZE)

		slipice_g	= <((actor_render_list_vec_52-actor_render_list_chr)/WORD_SIZE)

		no_53	= <((actor_render_list_vec_53-actor_render_list_chr)/WORD_SIZE)
		no_54	= <((actor_render_list_vec_54-actor_render_list_chr)/WORD_SIZE)
		no_55	= <((actor_render_list_vec_55-actor_render_list_chr)/WORD_SIZE)
		no_56	= <((actor_render_list_vec_56-actor_render_list_chr)/WORD_SIZE)
		no_57	= <((actor_render_list_vec_57-actor_render_list_chr)/WORD_SIZE)
		no_58	= <((actor_render_list_vec_58-actor_render_list_chr)/WORD_SIZE)

		money	= <((actor_render_list_vec_59-actor_render_list_chr)/WORD_SIZE)

		shellcreeper_out_a	= <((actor_render_list_vec_5A-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_b	= <((actor_render_list_vec_5B-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_c	= <((actor_render_list_vec_5C-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_d	= <((actor_render_list_vec_5D-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_e	= <((actor_render_list_vec_5E-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_f	= <((actor_render_list_vec_5F-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_g	= <((actor_render_list_vec_60-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_h	= <((actor_render_list_vec_61-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_i	= <((actor_render_list_vec_62-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_j	= <((actor_render_list_vec_63-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_k	= <((actor_render_list_vec_64-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_l	= <((actor_render_list_vec_65-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_m	= <((actor_render_list_vec_66-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_n	= <((actor_render_list_vec_67-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_o	= <((actor_render_list_vec_68-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_p	= <((actor_render_list_vec_69-actor_render_list_chr)/WORD_SIZE)
		shellcreeper_out_q	= <((actor_render_list_vec_6A-actor_render_list_chr)/WORD_SIZE)
		count

		hi_bit	= %10000000
	.endenum
	.endif

	; animation table entries
	.enum	actor_ani_ids
		; normal player walking
		player_walk	= <(actor_ani_player_walk-actor_ani_tbl)

		; player skidding
		player_skid	= <(actor_ani_player_skid-actor_ani_tbl)

		; shellcreeper enemy
		shellcreeper		= <(actor_ani_shellcreeper-actor_ani_tbl)

		; sidestepper enemy
		sidestepper		= <(actor_ani_sidestepper-actor_ani_tbl)

		; angry sidestepper enemy
		sidestepper_agro	= <(actor_ani_sidestepper_agro-actor_ani_tbl)

		; fighterfly enemy
		fighterfly		= <(actor_ani_fighterfly-actor_ani_tbl)

		; bonus coin
		coin		= <(actor_ani_coin-actor_ani_tbl)

		; slipice enemy
		slipice		= <(actor_ani_slipice-actor_ani_tbl)

		; splash animation
		splash		= <(actor_ani_splash-actor_ani_tbl)

		; fireball enemy
		fireball	= <(actor_ani_fireball-actor_ani_tbl)
	.endenum

	.if	!.defined(V2)	
		ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY	= actor_render_types::sidestepper_fighterfly
		ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY_FLIPPED = actor_render_types::sidestepper_fighterfly_flipped
		ACTOR_RENDER_TYPE_X8_Y16	= actor_render_types::x8_y16
		ACTOR_RENDER_TYPE_SHELLCREEPER	= actor_render_types::shellcreeper
		ACTOR_RENDER_TYPE_X8_Y8		= actor_render_types::x8_y8
	.else
		; these are unused, but held over, in V2 engine
		ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY	= 3
		ACTOR_RENDER_TYPE_SIDESTEPPER_FIGHTERFLY_FLIPPED = 4
		ACTOR_RENDER_TYPE_X8_Y16	= 5
		ACTOR_RENDER_TYPE_SHELLCREEPER	= 6
		ACTOR_RENDER_TYPE_X8_Y8		= 7
	.endif	; V2

	.if	!.defined(V2)
		PLAYER_STAND_CHR	= chr_obj::player+24
		PLAYER_CHR_A		= chr_obj::player+34
		PLAYER_CHR_B		= chr_obj::player+30
		PLAYER_CHR_C		= chr_obj::player+12
		PLAYER_CHR_D		= chr_obj::player+38
	.else
		PLAYER_STAND_CHR	= actor_render_frames::player_g
		PLAYER_CHR_A		= actor_render_frames::player_i
		PLAYER_CHR_B		= actor_render_frames::player_h
		PLAYER_CHR_C		= actor_render_frames::player_d
		PLAYER_CHR_D		= actor_render_frames::player_e
	.endif	; V2

	.enum	actor_palette_ids
		a_1	= <(actor_palette_a_1-actor_palette_tbl)
		a_2	= <(actor_palette_a_2-actor_palette_tbl)
		a_3	= <(actor_palette_a_3-actor_palette_tbl)
		p_3_a	= <(actor_palette_p_3_a-actor_palette_tbl)
		b_2	= <(actor_palette_b_2-actor_palette_tbl)
		b_1	= <(actor_palette_b_1-actor_palette_tbl)
		b_3	= <(actor_palette_b_3-actor_palette_tbl)
		p_3_b	= <(actor_palette_p_3_b-actor_palette_tbl)
		c_0	= <(actor_palette_c_0-actor_palette_tbl)
		c_3	= <(actor_palette_c_3-actor_palette_tbl)
		p_3_c	= <(actor_palette_p_3_c-actor_palette_tbl)
		count
	.endenum

	.enum	actor_motion_x_entries
		no_00	= <(actor_motion_x_tbl_00-actor_motion_x_tbl)
		no_01	= <(actor_motion_x_tbl_01-actor_motion_x_tbl)
		no_02	= <(actor_motion_x_tbl_02-actor_motion_x_tbl)
	.endenum

	.enum	actor_motion_x_00
		val_a	= <((actor_motion_x_tbl_00_a-actor_motion_x_tbl_00)/ACTOR_MOTION_SIZE)
		val_b	= <((actor_motion_x_tbl_00_b-actor_motion_x_tbl_00)/ACTOR_MOTION_SIZE)
		val_c	= <((actor_motion_x_tbl_00_c-actor_motion_x_tbl_00)/ACTOR_MOTION_SIZE)
	.endenum

	.enum	actor_motion_x_01
		val_a	= <((actor_motion_x_tbl_01_a-actor_motion_x_tbl_01)/ACTOR_MOTION_SIZE)
		val_b	= <((actor_motion_x_tbl_01_b-actor_motion_x_tbl_01)/ACTOR_MOTION_SIZE)
		val_c	= <((actor_motion_x_tbl_01_c-actor_motion_x_tbl_01)/ACTOR_MOTION_SIZE)
	.endenum

	.enum	actor_motion_x_02
		val_a	= <((actor_motion_x_tbl_02_a-actor_motion_x_tbl_02)/ACTOR_MOTION_SIZE)
		val_b	= <((actor_motion_x_tbl_02_b-actor_motion_x_tbl_02)/ACTOR_MOTION_SIZE)
		val_c	= <((actor_motion_x_tbl_02_c-actor_motion_x_tbl_02)/ACTOR_MOTION_SIZE)
		val_d	= <((actor_motion_x_tbl_02_d-actor_motion_x_tbl_02)/ACTOR_MOTION_SIZE)
		val_e	= <((actor_motion_x_tbl_02_e-actor_motion_x_tbl_02)/ACTOR_MOTION_SIZE)
		val_f	= <((actor_motion_x_tbl_02_f-actor_motion_x_tbl_02)/ACTOR_MOTION_SIZE)
	.endenum

	.enum	actor_enemies
		shellcreeper	= <((actor_enemy_data_shellcreeper-actor_enemy_data)/ACTOR_SIZE)
		sidestepper	= <((actor_enemy_data_sidestepper-actor_enemy_data)/ACTOR_SIZE)
		fighterfly	= <((actor_enemy_data_fighterfly-actor_enemy_data)/ACTOR_SIZE)
		count
		ext_slipice	= count
		ext_count
	.endenum

	.enum	actor_spawn_groups
		no_00	= <((actor_spawn_tbl_00-actor_spawn_tbl)/WORD_SIZE)
		no_01	= <((actor_spawn_tbl_01-actor_spawn_tbl)/WORD_SIZE)
	.if	.defined(V2)
		v2_00	= <((actor_spawn_tbl_v2_00-actor_spawn_tbl)/WORD_SIZE)
	.endif	; V2
		no_02	= <((actor_spawn_tbl_02-actor_spawn_tbl)/WORD_SIZE)
		no_03	= <((actor_spawn_tbl_03-actor_spawn_tbl)/WORD_SIZE)
		no_04	= <((actor_spawn_tbl_04-actor_spawn_tbl)/WORD_SIZE)
		no_05	= <((actor_spawn_tbl_05-actor_spawn_tbl)/WORD_SIZE)
		no_06	= <((actor_spawn_tbl_06-actor_spawn_tbl)/WORD_SIZE)
		no_07	= <((actor_spawn_tbl_07-actor_spawn_tbl)/WORD_SIZE)
		no_08	= <((actor_spawn_tbl_08-actor_spawn_tbl)/WORD_SIZE)
	.if	!.defined(V2)
		no_09	= <((actor_spawn_tbl_09-actor_spawn_tbl)/WORD_SIZE)
	.endif	; V2
		no_0A	= <((actor_spawn_tbl_0A-actor_spawn_tbl)/WORD_SIZE)
		no_0B	= <((actor_spawn_tbl_0B-actor_spawn_tbl)/WORD_SIZE)
		count
	.endenum

.if	!.defined(V2)
PLAYER_CHR_NO		= chr_obj::player+18
PLAYER_A_OAM_PTR	= (OBJ_SIZE*4)
PLAYER_B_OAM_PTR	= (OBJ_SIZE*10)
SHELLCREEPER_CHR_NO		= chr_obj::shellcreeper+0
SIDESTEPPER_CHR_NO		= chr_obj::sidestepper+0
FIGHTERFLY_CHR_NO		= chr_obj::fighterfly+0
SLIPICE_CHR_NO		= chr_obj::slipice+2
FIREBALL_RENDER_TYPE	= actor_render_types::x8_y8
FIREBALL_CHR_NO		= chr_obj::fireball
FIREBALL_COL_DIM	= 4
FIREBALL_B_OAM_PTR	= (OBJ_SIZE*1)
COIN_CHR_NO		= chr_obj::coin+5
COIN_B_CHR_NO		= chr_obj::coin+1
.else
PLAYER_CHR_NO		= actor_render_frames::player_a
PLAYER_A_OAM_PTR	= (OBJ_SIZE*8)
PLAYER_B_OAM_PTR	= (OBJ_SIZE*14)
SHELLCREEPER_CHR_NO		= actor_render_frames::shellcreeper_a
SIDESTEPPER_CHR_NO		= actor_render_frames::sidestepper_a
FIGHTERFLY_CHR_NO		= actor_render_frames::fighterfly_a
SLIPICE_CHR_NO		= actor_render_frames::slipice_a
FIREBALL_RENDER_TYPE	= actor_render_types::x16_y16
FIREBALL_CHR_NO		= actor_render_frames::fireball_i
FIREBALL_COL_DIM	= 7
FIREBALL_B_OAM_PTR	= (OBJ_SIZE*4)
COIN_CHR_NO		= actor_render_frames::coin_c
COIN_B_CHR_NO		= actor_render_frames::coin_a
.endif	; V2

.endif	; ACTOR_I
