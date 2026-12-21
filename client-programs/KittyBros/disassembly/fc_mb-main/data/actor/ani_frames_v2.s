.include	"sys/cpu.i"

.include	"chr.i"
.include	"actor.i"

.linecont	+

	.export	actor_render_list_chr
	.export	actor_render_list_vec_00
	.export	actor_render_list_vec_01
	.export	actor_render_list_vec_02
	.export	actor_render_list_vec_03
	.export	actor_render_list_vec_04
	.export	actor_render_list_vec_05
	.export	actor_render_list_vec_06
	.export	actor_render_list_vec_07
	.export	actor_render_list_vec_08
	.export	actor_render_list_vec_09
	.export	actor_render_list_vec_0A
	.export	actor_render_list_vec_0B
	.export	actor_render_list_vec_0C
	.export	actor_render_list_vec_0D
	.export	actor_render_list_vec_0E
	.export	actor_render_list_vec_0F
	.export	actor_render_list_vec_10
	.export	actor_render_list_vec_11
	.export	actor_render_list_vec_12
	.export	actor_render_list_vec_13
	.export	actor_render_list_vec_14
	.export	actor_render_list_vec_15
	.export	actor_render_list_vec_16
	.export	actor_render_list_vec_17
	.export	actor_render_list_vec_18
	.export	actor_render_list_vec_19
	.export	actor_render_list_vec_1A
	.export	actor_render_list_vec_1B
	.export	actor_render_list_vec_1C
	.export	actor_render_list_vec_1D
	.export	actor_render_list_vec_1E
	.export	actor_render_list_vec_1F
	.export	actor_render_list_vec_20
	.export	actor_render_list_vec_21
	.export	actor_render_list_vec_22
	.export	actor_render_list_vec_23
	.export	actor_render_list_vec_24
	.export	actor_render_list_vec_25
	.export	actor_render_list_vec_26
	.export	actor_render_list_vec_27
	.export	actor_render_list_vec_28
	.export	actor_render_list_vec_29
	.export	actor_render_list_vec_2A
	.export	actor_render_list_vec_2B
	.export	actor_render_list_vec_2C
	.export	actor_render_list_vec_2D
	.export	actor_render_list_vec_2E
	.export	actor_render_list_vec_2F
	.export	actor_render_list_vec_30
	.export	actor_render_list_vec_31
	.export	actor_render_list_vec_32
	.export	actor_render_list_vec_33
	.export	actor_render_list_vec_34
	.export	actor_render_list_vec_35
	.export	actor_render_list_vec_36
	.export	actor_render_list_vec_37
	.export	actor_render_list_vec_38
	.export	actor_render_list_vec_39
	.export	actor_render_list_vec_3A
	.export	actor_render_list_vec_3B
	.export	actor_render_list_vec_3C
	.export	actor_render_list_vec_3D
	.export	actor_render_list_vec_3E
	.export	actor_render_list_vec_3F
	.export	actor_render_list_vec_40
	.export	actor_render_list_vec_41
	.export	actor_render_list_vec_42
	.export	actor_render_list_vec_43
	.export	actor_render_list_vec_44
	.export	actor_render_list_vec_45
	.export	actor_render_list_vec_46
	.export	actor_render_list_vec_47
	.export	actor_render_list_vec_48
	.export	actor_render_list_vec_49
	.export	actor_render_list_vec_4A
	.export	actor_render_list_vec_4B
	.export	actor_render_list_vec_4C
	.export	actor_render_list_vec_4D
	.export	actor_render_list_vec_4E
	.export	actor_render_list_vec_4F
	.export	actor_render_list_vec_50
	.export	actor_render_list_vec_51
	.export	actor_render_list_vec_52
	.export	actor_render_list_vec_53
	.export	actor_render_list_vec_54
	.export	actor_render_list_vec_55
	.export	actor_render_list_vec_56
	.export	actor_render_list_vec_57
	.export	actor_render_list_vec_58
	.export	actor_render_list_vec_59
	.export	actor_render_list_vec_5A
	.export	actor_render_list_vec_5B
	.export	actor_render_list_vec_5C
	.export	actor_render_list_vec_5D
	.export	actor_render_list_vec_5E
	.export	actor_render_list_vec_5F
	.export	actor_render_list_vec_60
	.export	actor_render_list_vec_61
	.export	actor_render_list_vec_62
	.export	actor_render_list_vec_63
	.export	actor_render_list_vec_64
	.export	actor_render_list_vec_65
	.export	actor_render_list_vec_66
	.export	actor_render_list_vec_67
	.export	actor_render_list_vec_68
	.export	actor_render_list_vec_69
	.export	actor_render_list_vec_6A
actor_render_list_chr:
actor_render_list_vec_00:	.addr	actor_render_list_player_a
actor_render_list_vec_01:	.addr	actor_render_list_player_b
actor_render_list_vec_02:	.addr	actor_render_list_player_c
actor_render_list_vec_03:	.addr	actor_render_list_player_d
actor_render_list_vec_04:	.addr	actor_render_list_player_e
actor_render_list_vec_05:	.addr	actor_render_list_player_f
actor_render_list_vec_06:	.addr	actor_render_list_player_g
actor_render_list_vec_07:	.addr	actor_render_list_player_h
actor_render_list_vec_08:	.addr	actor_render_list_player_i
actor_render_list_vec_09:	.addr	actor_render_list_player_j
actor_render_list_vec_0A:	.addr	actor_render_list_player_k
actor_render_list_vec_0B:	.addr	actor_render_list_player_l
actor_render_list_vec_0C:	.addr	actor_render_list_player_m

actor_render_list_vec_0D:	.addr	actor_render_list_respawn_plat_a
actor_render_list_vec_0E:	.addr	actor_render_list_respawn_plat_b
actor_render_list_vec_0F:	.addr	actor_render_list_respawn_plat_c

actor_render_list_vec_10:	.addr	actor_render_list_splash_a
actor_render_list_vec_11:	.addr	actor_render_list_splash_b
actor_render_list_vec_12:	.addr	actor_render_list_splash_c

actor_render_list_vec_13:	.addr	actor_render_list_shellcreeper_a
actor_render_list_vec_14:	.addr	actor_render_list_shellcreeper_b
actor_render_list_vec_15:	.addr	actor_render_list_shellcreeper_c
actor_render_list_vec_16:	.addr	actor_render_list_shellcreeper_d
actor_render_list_vec_17:	.addr	actor_render_list_shellcreeper_e
actor_render_list_vec_18:	.addr	actor_render_list_shellcreeper_f
actor_render_list_vec_19:	.addr	actor_render_list_shellcreeper_g
actor_render_list_vec_1A:	.addr	actor_render_list_shellcreeper_h
actor_render_list_vec_1B:	.addr	actor_render_list_shellcreeper_i
actor_render_list_vec_1C:	.addr	actor_render_list_shellcreeper_j
actor_render_list_vec_1D:	.addr	actor_render_list_shellcreeper_k
actor_render_list_vec_1E:	.addr	actor_render_list_shellcreeper_l

actor_render_list_vec_1F:	.addr	actor_render_list_sidestepper_a
actor_render_list_vec_20:	.addr	actor_render_list_sidestepper_b
actor_render_list_vec_21:	.addr	actor_render_list_sidestepper_c
actor_render_list_vec_22:	.addr	actor_render_list_sidestepper_d
actor_render_list_vec_23:	.addr	actor_render_list_sidestepper_e
actor_render_list_vec_24:	.addr	actor_render_list_sidestepper_f
actor_render_list_vec_25:	.addr	actor_render_list_sidestepper_g
actor_render_list_vec_26:	.addr	actor_render_list_sidestepper_h
actor_render_list_vec_27:	.addr	actor_render_list_sidestepper_i
actor_render_list_vec_28:	.addr	actor_render_list_sidestepper_j

actor_render_list_vec_29:	.addr	actor_render_list_fighterfly_a
actor_render_list_vec_2A:	.addr	actor_render_list_fighterfly_b
actor_render_list_vec_2B:	.addr	actor_render_list_fighterfly_c
actor_render_list_vec_2C:	.addr	actor_render_list_fighterfly_d
actor_render_list_vec_2D:	.addr	actor_render_list_fighterfly_e

actor_render_list_vec_2E:	.addr	actor_render_list_coin_a
actor_render_list_vec_2F:	.addr	actor_render_list_coin_b
actor_render_list_vec_30:	.addr	actor_render_list_coin_c
actor_render_list_vec_31:	.addr	actor_render_list_coin_d
actor_render_list_vec_32:	.addr	actor_render_list_coin_e

actor_render_list_vec_33:	.addr	actor_render_list_sparkle_a
actor_render_list_vec_34:	.addr	actor_render_list_sparkle_b
actor_render_list_vec_35:	.addr	actor_render_list_sparkle_c
actor_render_list_vec_36:	.addr	actor_render_list_sparkle_d

actor_render_list_vec_37:	.addr	actor_render_list_slipice_a
actor_render_list_vec_38:	.addr	actor_render_list_slipice_b
actor_render_list_vec_39:	.addr	actor_render_list_slipice_c
actor_render_list_vec_3A:	.addr	actor_render_list_slipice_d
actor_render_list_vec_3B:	.addr	actor_render_list_slipice_e
actor_render_list_vec_3C:	.addr	actor_render_list_slipice_f

actor_render_list_vec_3D:	.addr	actor_render_list_icicle_a
actor_render_list_vec_3E:	.addr	actor_render_list_icicle_b
actor_render_list_vec_3F:	.addr	actor_render_list_icicle_c
actor_render_list_vec_40:	.addr	actor_render_list_icicle_d

actor_render_list_vec_41:	.addr	actor_render_list_fireball_a
actor_render_list_vec_42:	.addr	actor_render_list_fireball_b
actor_render_list_vec_43:	.addr	actor_render_list_fireball_c
actor_render_list_vec_44:	.addr	actor_render_list_fireball_d
actor_render_list_vec_45:	.addr	actor_render_list_fireball_e
actor_render_list_vec_46:	.addr	actor_render_list_fireball_f
actor_render_list_vec_47:	.addr	actor_render_list_fireball_g
actor_render_list_vec_48:	.addr	actor_render_list_fireball_h
actor_render_list_vec_49:	.addr	actor_render_list_fireball_i
actor_render_list_vec_4A:	.addr	actor_render_list_fireball_j
actor_render_list_vec_4B:	.addr	actor_render_list_fireball_k
actor_render_list_vec_4C:	.addr	actor_render_list_fireball_l

actor_render_list_vec_4D:	.addr	actor_render_list_poof_a
actor_render_list_vec_4E:	.addr	actor_render_list_poof_b
actor_render_list_vec_4F:	.addr	actor_render_list_poof_c
actor_render_list_vec_50:	.addr	actor_render_list_poof_d
actor_render_list_vec_51:	.addr	actor_render_list_poof_e

actor_render_list_vec_52:	.addr	actor_render_list_slipice_g

actor_render_list_vec_53:	.addr	actor_render_list_score_a
actor_render_list_vec_54:	.addr	actor_render_list_score_b
actor_render_list_vec_55:	.addr	actor_render_list_score_c
actor_render_list_vec_56:	.addr	actor_render_list_score_d
actor_render_list_vec_57:	.addr	actor_render_list_score_e
actor_render_list_vec_58:	.addr	actor_render_list_score_f

actor_render_list_vec_59:	.addr	actor_render_list_money

actor_render_list_vec_5A:	.addr	actor_render_list_shellcreeper_out_a
actor_render_list_vec_5B:	.addr	actor_render_list_shellcreeper_out_b
actor_render_list_vec_5C:	.addr	actor_render_list_shellcreeper_out_c
actor_render_list_vec_5D:	.addr	actor_render_list_shellcreeper_out_d
actor_render_list_vec_5E:	.addr	actor_render_list_shellcreeper_out_e
actor_render_list_vec_5F:	.addr	actor_render_list_shellcreeper_out_f
actor_render_list_vec_60:	.addr	actor_render_list_shellcreeper_out_g
actor_render_list_vec_61:	.addr	actor_render_list_shellcreeper_out_h
actor_render_list_vec_62:	.addr	actor_render_list_shellcreeper_out_i
actor_render_list_vec_63:	.addr	actor_render_list_shellcreeper_out_j
actor_render_list_vec_64:	.addr	actor_render_list_shellcreeper_out_k
actor_render_list_vec_65:	.addr	actor_render_list_shellcreeper_out_l
actor_render_list_vec_66:	.addr	actor_render_list_shellcreeper_out_m
actor_render_list_vec_67:	.addr	actor_render_list_shellcreeper_out_n
actor_render_list_vec_68:	.addr	actor_render_list_shellcreeper_out_o
actor_render_list_vec_69:	.addr	actor_render_list_shellcreeper_out_p
actor_render_list_vec_6A:	.addr	actor_render_list_shellcreeper_out_q
actor_render_list_chr_end:
	.assert	(((actor_render_list_chr_end-actor_render_list_chr)/WORD_SIZE)=actor_render_frames::count)\
	,error\
	,"actor_render_list_chr mis-sized"
; ----------------------------------
actor_render_list_player_a:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+0
	.byte	chr_obj::player+1
	.byte	chr_obj::player+16
	.byte	chr_obj::player+17
	.byte	chr_obj::player+18
	.byte	chr_obj::player+19
; ----------------
actor_render_list_player_b:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+0
	.byte	chr_obj::player+1
	.byte	chr_obj::player+2
	.byte	chr_obj::player+3
	.byte	chr_obj::player+4
	.byte	chr_obj::player+5
; ----------------
actor_render_list_player_c:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+6
	.byte	chr_obj::player+7
	.byte	chr_obj::player+8
	.byte	chr_obj::player+9
	.byte	chr_obj::player+10
	.byte	chr_obj::player+11
; ----------------
actor_render_list_player_d:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+0
	.byte	chr_obj::player+1
	.byte	chr_obj::player+12
	.byte	chr_obj::player+13
	.byte	chr_obj::player+14
	.byte	chr_obj::player+15
; ----------------
actor_render_list_player_e:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+34
	.byte	chr_obj::player+35
	.byte	chr_obj::player+36
	.byte	chr_obj::player+37
	.byte	chr_obj::player+38
	.byte	chr_obj::player+39
; ----------------
actor_render_list_player_f:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+34
	.byte	chr_obj::player+35
	.byte	chr_obj::player+36
	.byte	chr_obj::player+37
	.byte	chr_obj::player+40
	.byte	chr_obj::player+41
; ----------------
actor_render_list_player_g:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+20
	.byte	chr_obj::player+21
	.byte	chr_obj::player+22
	.byte	chr_obj::player+23
	.byte	chr_obj::player+24
	.byte	chr_obj::player+25
; ----------------
actor_render_list_player_h:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::player+26
	.byte	chr_obj::player+27
	.byte	chr_obj::player+28
	.byte	chr_obj::player+29
; ----------------
actor_render_list_player_i:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::player+30
	.byte	chr_obj::player+31
	.byte	chr_obj::player+32
	.byte	chr_obj::player+33
; ----------------
actor_render_list_player_j:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+42
	.byte	chr_obj::player+43
	.byte	chr_obj::player+44
	.byte	chr_obj::player+45
	.byte	chr_obj::player+46
	.byte	chr_obj::player+47
; ----------------
actor_render_list_player_k:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+48
	.byte	chr_obj::player+49
	.byte	chr_obj::player+50
	.byte	chr_obj::player+51
	.byte	chr_obj::player+52
	.byte	chr_obj::player+53
; ----------------
actor_render_list_player_l:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+54
	.byte	chr_obj::player+55
	.byte	chr_obj::player+44
	.byte	chr_obj::player+45
	.byte	chr_obj::player+46
	.byte	chr_obj::player+47
; ----------------
actor_render_list_player_m:
	.byte	actor_render_types::x16_y24
	.byte	chr_obj::player+56
	.byte	chr_obj::player+57
	.byte	chr_obj::player+50
	.byte	chr_obj::player+51
	.byte	chr_obj::player+52
	.byte	chr_obj::player+53
; ----------------------------------
actor_render_list_respawn_plat_a:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::respawn_plat+0
	.byte	chr_obj::respawn_plat+0
; ----------------
actor_render_list_respawn_plat_b:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::respawn_plat+1
	.byte	chr_obj::respawn_plat+1
; ----------------
actor_render_list_respawn_plat_c:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::respawn_plat+2
	.byte	chr_obj::respawn_plat+2
; ----------------
actor_render_list_splash_a:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::splash+0
	.byte	chr_obj::splash+1
; ----------------
actor_render_list_splash_b:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::splash+2
	.byte	chr_obj::splash+3
	.byte	chr_obj::splash+4
	.byte	chr_obj::splash+5
; ----------------
actor_render_list_splash_c:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::splash+6
	.byte	chr_obj::splash+7
	.byte	chr_obj::splash+8
	.byte	chr_obj::splash+9
; ----------------
actor_render_list_shellcreeper_a:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+0
	.byte	chr_obj::shellcreeper+1
	.byte	chr_obj::shellcreeper+2
	.byte	chr_obj::shellcreeper+3
; ----------------
actor_render_list_shellcreeper_b:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+4
	.byte	chr_obj::shellcreeper+5
	.byte	chr_obj::shellcreeper+6
	.byte	chr_obj::shellcreeper+7
; ----------------
actor_render_list_shellcreeper_c:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+0
	.byte	chr_obj::shellcreeper+1
	.byte	chr_obj::shellcreeper+8
	.byte	chr_obj::shellcreeper+9
; ----------------
actor_render_list_shellcreeper_d:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper_turn+8
	.byte	chr_obj::shellcreeper_turn+9
	.byte	chr_obj::shellcreeper_turn+10
	.byte	chr_obj::shellcreeper_turn+11
; ----------------
actor_render_list_shellcreeper_e:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper_turn+0
	.byte	chr_obj::shellcreeper_turn+1
	.byte	chr_obj::shellcreeper_turn+2
	.byte	chr_obj::shellcreeper_turn+3
; ----------------
actor_render_list_shellcreeper_f:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper_turn+4
	.byte	chr_obj::shellcreeper_turn+5
	.byte	chr_obj::shellcreeper_turn+6
	.byte	chr_obj::shellcreeper_turn+7
; ----------------
actor_render_list_shellcreeper_g:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+10
	.byte	chr_obj::shellcreeper+11
	.byte	chr_obj::shellcreeper+12
	.byte	chr_obj::shellcreeper+13
; ----------------
actor_render_list_shellcreeper_h:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+14
	.byte	chr_obj::shellcreeper+15
	.byte	chr_obj::shellcreeper+16
	.byte	chr_obj::shellcreeper+17
; ----------------
actor_render_list_shellcreeper_i:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+18
	.byte	chr_obj::shellcreeper+19
	.byte	chr_obj::shellcreeper+20
	.byte	chr_obj::shellcreeper+21
; ----------------
actor_render_list_shellcreeper_j:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_k:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+27
	.byte	chr_obj::shellcreeper+28
	.byte	chr_obj::shellcreeper+29
; ----------------
actor_render_list_shellcreeper_l:
	.byte	actor_render_types::x16_y16
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+28
	.byte	chr_obj::shellcreeper+29
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+27
; ----------------
actor_render_list_sidestepper_a:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+0
	.byte	chr_obj::sidestepper+1
	.byte	chr_obj::sidestepper+2
	.byte	chr_obj::sidestepper+3
; ----------------
actor_render_list_sidestepper_b:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper_b+0
	.byte	chr_obj::sidestepper+4
	.byte	chr_obj::sidestepper+5
	.byte	chr_obj::sidestepper+6
; ----------------
actor_render_list_sidestepper_c:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+7
	.byte	chr_obj::sidestepper+8
	.byte	chr_obj::sidestepper+9
	.byte	chr_obj::sidestepper+10
; ----------------
actor_render_list_sidestepper_d:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+17
	.byte	chr_obj::sidestepper+18
	.byte	chr_obj::sidestepper+19
	.byte	chr_obj::sidestepper+20
; ----------------
actor_render_list_sidestepper_e:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+21
	.byte	chr_obj::sidestepper+22
	.byte	chr_obj::sidestepper+23
	.byte	chr_obj::sidestepper+24
; ----------------
actor_render_list_sidestepper_f:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+17
	.byte	chr_obj::sidestepper+18
	.byte	chr_obj::sidestepper+25
	.byte	chr_obj::sidestepper+26
; ----------------
actor_render_list_sidestepper_g:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+11
	.byte	chr_obj::sidestepper+12
	.byte	chr_obj::sidestepper+13
	.byte	chr_obj::sidestepper+14
; ----------------
actor_render_list_sidestepper_h:
	.byte	actor_render_types::x8_y16
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::h_flip, chr_obj::sidestepper+15
	.byte	chr_obj::sidestepper+16
; ----------------
actor_render_list_sidestepper_i:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+27
	.byte	chr_obj::sidestepper+28
	.byte	chr_obj::sidestepper+29
	.byte	chr_obj::sidestepper+30
; ----------------
actor_render_list_sidestepper_j:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sidestepper+31
	.byte	chr_obj::sidestepper+32
	.byte	chr_obj::sidestepper+29
	.byte	chr_obj::sidestepper+30
; ----------------
actor_render_list_fighterfly_a:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fighterfly+0
	.byte	chr_obj::fighterfly+1
	.byte	chr_obj::fighterfly+2
	.byte	chr_obj::fighterfly+3
; ----------------
actor_render_list_fighterfly_b:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fighterfly+4
	.byte	chr_obj::fighterfly+5
	.byte	chr_obj::fighterfly+6
	.byte	chr_obj::fighterfly+7
; ----------------
actor_render_list_fighterfly_c:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fighterfly+8
	.byte	chr_obj::fighterfly+9
	.byte	chr_obj::fighterfly+10
	.byte	chr_obj::fighterfly+11
; ----------------
actor_render_list_fighterfly_d:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fighterfly+12
	.byte	chr_obj::fighterfly+13
	.byte	chr_obj::fighterfly+14
	.byte	chr_obj::fighterfly+15
; ----------------
actor_render_list_fighterfly_e:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fighterfly+16
	.byte	chr_obj::fighterfly+17
	.byte	chr_obj::fighterfly+18
	.byte	chr_obj::fighterfly+19
; ----------------
actor_render_list_coin_a:
	.byte	actor_render_types::x8_y16
	.byte	chr_obj::coin+1
	.byte	chr_obj::coin+2
; ----------------
actor_render_list_coin_b:
	.byte	actor_render_types::x8_y16
	.byte	chr_obj::coin+3
	.byte	chr_obj::coin+4
; ----------------
actor_render_list_coin_c:
	.byte	actor_render_types::x8_y16
	.byte	chr_obj::coin+5
	.byte	chr_obj::coin+6
; ----------------
actor_render_list_coin_d:
	.byte	actor_render_types::x8_y16
	.byte	chr_obj::coin+7
	.byte	chr_obj::coin+8
; ----------------
actor_render_list_coin_e:
	.byte	actor_render_types::x8_y16
	.byte	chr_obj::coin+9
	.byte	chr_obj::coin+10
; ----------------
actor_render_list_sparkle_a:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::sparkle+0
; ----------------
actor_render_list_sparkle_b:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::sparkle+1
; ----------------
actor_render_list_sparkle_c:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::sparkle+2
; ----------------
actor_render_list_sparkle_d:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::sparkle+3
	.byte	chr_obj::sparkle+4
	.byte	chr_obj::sparkle+5
	.byte	chr_obj::sparkle+6
; ----------------
actor_render_list_slipice_a:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::slipice+0
	.byte	chr_obj::slipice+1
	.byte	chr_obj::slipice+2
	.byte	chr_obj::slipice+3
; ----------------
actor_render_list_slipice_b:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::slipice+4
	.byte	chr_obj::slipice+5
	.byte	chr_obj::slipice+6
	.byte	chr_obj::slipice+7
; ----------------
actor_render_list_slipice_c:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::slipice+8
	.byte	chr_obj::slipice+9
	.byte	chr_obj::slipice+10
	.byte	chr_obj::slipice+11
; ----------------
actor_render_list_slipice_d:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::slipice+12
	.byte	chr_obj::slipice+13
	.byte	chr_obj::slipice+14
	.byte	chr_obj::slipice+15
; ----------------
actor_render_list_slipice_e:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::slipice+16
	.byte	chr_obj::slipice+17
	.byte	chr_obj::slipice+18
	.byte	chr_obj::slipice+19
; ----------------
actor_render_list_slipice_f:
	.byte	actor_render_types::x10_y10_corner
	.byte	chr_obj::slipice+20
	.byte	chr_obj::slipice+21
	.byte	chr_obj::slipice+22
	.byte	chr_obj::slipice+23
; ----------------
actor_render_list_icicle_a:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::icicle_a+0
; ----------------
actor_render_list_icicle_b:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::icicle_a+1
; ----------------
actor_render_list_icicle_c:
	.byte	actor_render_types::x8_y16_b
	.byte	chr_obj::icicle_a+2
	.byte	chr_obj::icicle_a+3
; ----------------
actor_render_list_icicle_d:
	.byte	actor_render_types::x8_y16_b
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::h_flip, chr_obj::icicle_a+2
	.byte	chr_obj::icicle_a+3
; ----------------
actor_render_list_fireball_a:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fireball+0
	.byte	chr_obj::fireball+1
	.byte	chr_obj::fireball+2
	.byte	chr_obj::fireball+3
; ----------------
actor_render_list_fireball_b:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fireball+4
	.byte	chr_obj::fireball+5
	.byte	chr_obj::fireball+6
	.byte	chr_obj::fireball+7
; ----------------
actor_render_list_fireball_c:
	.byte	actor_render_types::x16_y16
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::fireball+3
	.byte	chr_obj::fireball+2
	.byte	chr_obj::fireball+1
	.byte	chr_obj::fireball+0
; ----------------
actor_render_list_fireball_d:	.byte	actor_render_types::x16_y16
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::fireball+7
	.byte	chr_obj::fireball+6
	.byte	chr_obj::fireball+5
	.byte	chr_obj::fireball+4
; ----------------
actor_render_list_fireball_e:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fireball+8
	.byte	chr_obj::fireball+9
	.byte	chr_obj::fireball+10
	.byte	chr_obj::fireball+11
; ----------------
actor_render_list_fireball_f:
	.byte	actor_render_types::x16_y16
	.byte	chr_obj::fireball+12
	.byte	chr_obj::fireball+13
	.byte	chr_obj::fireball+14
	.byte	chr_obj::fireball+15
; ----------------
actor_render_list_fireball_g:
	.byte	actor_render_types::x16_y16
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::fireball+11
	.byte	chr_obj::fireball+10
	.byte	chr_obj::fireball+9
	.byte	chr_obj::fireball+8
; ----------------
actor_render_list_fireball_h:
	.byte	actor_render_types::x16_y16
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::fireball+15
	.byte	chr_obj::fireball+14
	.byte	chr_obj::fireball+13
	.byte	chr_obj::fireball+12
; ----------------
actor_render_list_fireball_i:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::fireball+16
; ----------------
actor_render_list_fireball_j:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::fireball+17
; ----------------
actor_render_list_fireball_k:
	.byte	actor_render_types::x8_y8
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::fireball+17
; ----------------
actor_render_list_fireball_l:
	.byte	actor_render_types::x8_y8
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::fireball+16
; ----------------
actor_render_list_poof_a:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::poof+0
; ----------------
actor_render_list_poof_b:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::poof+1
; ----------------
actor_render_list_poof_c:
	.byte	actor_render_types::x8_y8
	.byte	chr_obj::poof+2
; ----------------
actor_render_list_poof_d:
	.byte	actor_render_types::x15_y15
	.byte	chr_obj::poof+3
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::h_flip, chr_obj::poof+3
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::poof+3
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::h_flip, chr_obj::poof+3
; ----------------
actor_render_list_poof_e:
	.byte	actor_render_types::x15_y15
	.byte	chr_obj::poof+4
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::h_flip, chr_obj::poof+4
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip|obj_attr::h_flip, chr_obj::poof+4
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::h_flip, chr_obj::poof+4
; ----------------
actor_render_list_slipice_g:
	.byte	actor_render_types::x16_y16_corner
	.byte	chr_obj::slipice+20
	.byte	chr_obj::slipice+21
	.byte	chr_obj::slipice+22
	.byte	chr_obj::slipice+23
; ----------------
actor_render_list_score_a:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::score+1
	.byte	chr_obj::score+7
; ----------------
actor_render_list_score_b:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::score+2
	.byte	chr_obj::score+7
; ----------------
actor_render_list_score_c:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::score+3
	.byte	chr_obj::score+7
; ----------------
actor_render_list_score_d:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::score+4
	.byte	chr_obj::score+7
; ----------------
actor_render_list_score_e:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::score+5
	.byte	chr_obj::score+7
; ----------------
actor_render_list_score_f:
	.byte	actor_render_types::x16_y8
	.byte	chr_obj::score+6
	.byte	chr_obj::score+7
; ----------------
actor_render_list_money:
	.byte	actor_render_types::x8_y16
	.byte	chr_obj::money+0
	.byte	chr_obj::money+1
; ----------------
actor_render_list_shellcreeper_out_a:
	.byte	actor_render_types::shellcreeper_a
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_b:
	.byte	actor_render_types::shellcreeper_b
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_c:
	.byte	actor_render_types::shellcreeper_c
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_d:
	.byte	actor_render_types::shellcreeper_d
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_e:
	.byte	actor_render_types::shellcreeper_e
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_f:
	.byte	actor_render_types::shellcreeper_f
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_g:
	.byte	actor_render_types::shellcreeper_g
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_h:
	.byte	actor_render_types::shellcreeper_g
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+18
	.byte	chr_obj::shellcreeper+19
	.byte	chr_obj::shellcreeper+20
	.byte	chr_obj::shellcreeper+21
; ----------------
actor_render_list_shellcreeper_out_i:
	.byte	actor_render_types::shellcreeper_h
	.byte	chr_obj::shellcreeper+26
	.byte	chr_obj::shellcreeper+18
	.byte	chr_obj::shellcreeper+19
	.byte	chr_obj::shellcreeper+20
	.byte	chr_obj::shellcreeper+21
; ----------------
actor_render_list_shellcreeper_out_j:
	.byte	actor_render_types::shellcreeper_i
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+18
	.byte	chr_obj::shellcreeper+19
	.byte	chr_obj::shellcreeper+20
	.byte	chr_obj::shellcreeper+21
; ----------------
actor_render_list_shellcreeper_out_k:	.byte	actor_render_types::shellcreeper_j
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_l:
	.byte	actor_render_types::shellcreeper_k
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_m:
	.byte	actor_render_types::shellcreeper_l
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_n:	
	.byte	actor_render_types::shellcreeper_m
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_o:
	.byte	actor_render_types::shellcreeper_n
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_p:
	.byte	actor_render_types::shellcreeper_o
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
; ----------------
actor_render_list_shellcreeper_out_q:
	.byte	actor_render_types::shellcreeper_p
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+26
	.byte	ACTOR_LIST_CHR_ATTR, obj_attr::v_flip, chr_obj::shellcreeper+22
	.byte	chr_obj::shellcreeper+23
	.byte	chr_obj::shellcreeper+24
	.byte	chr_obj::shellcreeper+25
