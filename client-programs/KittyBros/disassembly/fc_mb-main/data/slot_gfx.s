.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.slot.i"
.include	"slot.i"

.segment	"PRG_SLOT_CODE"

; ----------------------------------------------------------------------
	.export	kt_slot_string_congrats
kt_slot_string_congrats:
	.byte	chr_slot_bg::hira_o
	.byte	chr_slot_bg::hira_me
	.byte	chr_slot_bg::dakuten_lo
	.byte	chr_slot_bg::hira_te
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::hira_u
	.byte	'!'
	.byte	"          "
	.byte	KT_SLOT_STRING_END

	.export	kt_slot_string_lives_2
kt_slot_string_lives_2:
	.byte	'2'
	.byte	chr_slot_bg::kata_ki
	.byte	chr_slot_bg::kata_ya_sm
	.byte	chr_slot_bg::kata_ra
	.byte	chr_slot_bg::kata_ku
	.byte	chr_slot_bg::kata_ta_b
	.byte	'-'
	.byte	chr_slot_bg::hira_fu
	.byte	chr_slot_bg::hira_tsu_sm
	.byte	chr_slot_bg::hira_ka
	.byte	chr_slot_bg::hira_tsu
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ma
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::kana_period
	.byte	KT_SLOT_STRING_END

	.export	kt_slot_string_lives_1
kt_slot_string_lives_1:
	.byte	'1'
	.byte	chr_slot_bg::kata_ki
	.byte	chr_slot_bg::kata_ya_sm
	.byte	chr_slot_bg::kata_ra
	.byte	chr_slot_bg::kata_ku
	.byte	chr_slot_bg::kata_ta_b
	.byte	'-'
	.byte	chr_slot_bg::hira_fu
	.byte	chr_slot_bg::hira_tsu_sm
	.byte	chr_slot_bg::hira_ka
	.byte	chr_slot_bg::hira_tsu
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ma
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::kana_period
	.byte	KT_SLOT_STRING_END

	.export	kt_slot_string_unfortunate
kt_slot_string_unfortunate:
	.byte	"    "
	.byte	chr_slot_bg::dakuten_lo
	.byte	chr_slot_bg::hira_sa
	.byte	chr_slot_bg::hira_n
	.byte	chr_slot_bg::hira_ne
	.byte	chr_slot_bg::hira_n
	.byte	chr_slot_bg::dakuten_lo
	.byte	chr_slot_bg::hira_te
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::kana_period
	.byte	"    "
	.byte	KT_SLOT_STRING_END

	.export	kt_slot_string_lives_4
kt_slot_string_lives_4:
	.byte	'4'
	.byte	chr_slot_bg::kata_ki
	.byte	chr_slot_bg::kata_ya_sm
	.byte	chr_slot_bg::kata_ra
	.byte	chr_slot_bg::kata_ku
	.byte	chr_slot_bg::kata_ta_b
	.byte	'-'
	.byte	chr_slot_bg::hira_fu
	.byte	chr_slot_bg::hira_tsu_sm
	.byte	chr_slot_bg::hira_ka
	.byte	chr_slot_bg::hira_tsu
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ma
	.byte	chr_slot_bg::hira_shi
	.byte	chr_slot_bg::hira_ta
	.byte	chr_slot_bg::kana_period
	.byte	KT_SLOT_STRING_END

	.export	kt_slot_string_try_again
kt_slot_string_try_again:
	.byte	' '
	.byte	chr_slot_bg::hira_mo
	.byte	chr_slot_bg::hira_u
	.byte	chr_slot_bg::hira_i
	.byte	chr_slot_bg::hira_chi
	.byte	chr_slot_bg::dakuten_lo
	.byte	chr_slot_bg::hira_to
	.byte	chr_slot_bg::kata_chi
	.byte	chr_slot_bg::kata_ya_sm
	.byte	chr_slot_bg::kata_re
	.byte	chr_slot_bg::kata_n
	.byte	chr_slot_bg::kata_ji
	.byte	"!!"
	.byte	KT_SLOT_STRING_END

	.export	kt_slot_string_blank
kt_slot_string_blank:
	.byte	"                "
	.byte	KT_SLOT_STRING_END
; ----------------------------------------------------------------------
	.export	kt_slot_shortlist_logo_a
kt_slot_shortlist_logo_a:
	.byte	chr_cge_obj::logo+0, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+1, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+2, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+3, obj_attr::priority_low|obj_attr::color1

	.export	kt_slot_shortlist_logo_b
kt_slot_shortlist_logo_b:
	.byte	chr_cge_obj::logo+4, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+5, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+6, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+7, obj_attr::priority_low|obj_attr::color1

	.export	kt_slot_shortlist_logo_c
kt_slot_shortlist_logo_c:
	.byte	chr_cge_obj::logo+8, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+9, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+10, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::logo+11, obj_attr::priority_low|obj_attr::color1

	.export	kt_slot_shortlist_player_a
kt_slot_shortlist_player_a:
	.byte	chr_cge_obj::player_a+0, obj_attr::priority_low|obj_attr::color0
	.byte	chr_cge_obj::player_a+1, obj_attr::priority_low|obj_attr::color0
	.byte	chr_cge_obj::player_a+2, obj_attr::priority_low|obj_attr::color0
	.byte	chr_cge_obj::player_a+3, obj_attr::priority_low|obj_attr::color0

	.export	kt_slot_shortlist_player_b
kt_slot_shortlist_player_b:
	.byte	chr_cge_obj::player_a+0, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::player_a+1, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::player_a+2, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::player_a+3, obj_attr::priority_low|obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_low
kt_slot_shortlist_shellcreeper_low:
	.byte	chr_cge_obj::shellcreeper_a+0, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+1, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+2, obj_attr::priority_low|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+3, obj_attr::priority_low|obj_attr::color1
; ----------------------------------------------------------------------
	.export	kt_slot_oam_shellcreeper_basic
kt_slot_oam_shellcreeper_basic:
	.byte	191, chr_cge_obj::shellcreeper_a+10, obj_attr::color1, 120
	.byte	191, chr_cge_obj::shellcreeper_a+11, obj_attr::color1, 128
	.byte	199, chr_cge_obj::shellcreeper_a+12, obj_attr::color1, 120
	.byte	199, chr_cge_obj::shellcreeper_a+13, obj_attr::color1, 128
	.byte	OAM_LIST_END
; ----------------------------------------------------------------------
	.export	kt_slot_shortlist_shellcreeper_a
kt_slot_shortlist_shellcreeper_a:
	.byte	chr_cge_obj::shellcreeper_a+11, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+10, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+13, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+12, obj_attr::h_flip|obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_b
kt_slot_shortlist_shellcreeper_b:
	.byte	chr_cge_obj::shellcreeper_a+15, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+14, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+17, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+16, obj_attr::h_flip|obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_c
kt_slot_shortlist_shellcreeper_c:
	.byte	chr_cge_obj::shellcreeper_a+0, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+1, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+2, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+3, obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_d
kt_slot_shortlist_shellcreeper_d:
	.byte	chr_cge_obj::shellcreeper_a+4, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+5, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+6, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+7, obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_e
kt_slot_shortlist_shellcreeper_e:
	.byte	chr_cge_obj::shellcreeper_a+4, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+5, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+8, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+9, obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_f
kt_slot_shortlist_shellcreeper_f:
	.byte	chr_cge_obj::shellcreeper_b+0, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_b+1, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_b+2, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_b+3, obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_g
kt_slot_shortlist_shellcreeper_g:
	.byte	chr_cge_obj::shellcreeper_b+1, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_b+0, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_b+3, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_b+2, obj_attr::h_flip|obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_h
kt_slot_shortlist_shellcreeper_h:
	.byte	chr_cge_obj::shellcreeper_a+18, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+19, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+20, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+21, obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_i
kt_slot_shortlist_shellcreeper_i:
	.byte	chr_cge_obj::shellcreeper_a+19, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+18, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+21, obj_attr::h_flip|obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+20, obj_attr::h_flip|obj_attr::color1
; ----------------------------------------------------------------------
	.export	kt_slot_oam_shellcreeper_a
kt_slot_oam_shellcreeper_a:
	.byte	191, chr_cge_obj::shellcreeper_a+22, obj_attr::color1, 24
	.byte	191, chr_cge_obj::shellcreeper_a+23, obj_attr::color1, 32
	.byte	199, chr_cge_obj::shellcreeper_a+24, obj_attr::color1, 24
	.byte	199, chr_cge_obj::shellcreeper_a+25, obj_attr::color1, 32
	.byte	199, chr_cge_obj::shellcreeper_a+30, obj_attr::color1, 40
	.byte	OAM_LIST_END

	.export	kt_slot_oam_shellcreeper_b
kt_slot_oam_shellcreeper_b:
	.byte	191, chr_cge_obj::shellcreeper_a+26, obj_attr::color1, 24
	.byte	191, chr_cge_obj::shellcreeper_a+27, obj_attr::color1, 32
	.byte	199, chr_cge_obj::shellcreeper_a+28, obj_attr::color1, 24
	.byte	199, chr_cge_obj::shellcreeper_a+29, obj_attr::color1, 32
	.byte	199, chr_cge_obj::shellcreeper_a+30, obj_attr::color1, 40
	.byte	OAM_LIST_END
; ----------------------------------------------------------------------
	.export	kt_slot_shortlist_shellcreeper_spec_a
kt_slot_shortlist_shellcreeper_spec_a:
	.byte	chr_cge_obj::shellcreeper_a+22, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_a+23, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+0, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+1, obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_spec_b
kt_slot_shortlist_shellcreeper_spec_b:
	.byte	chr_cge_obj::shellcreeper_c+2, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+3, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+4, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+5, obj_attr::color1

	.export	kt_slot_shortlist_shellcreeper_spec_c
kt_slot_shortlist_shellcreeper_spec_c:
	.byte	chr_cge_obj::shellcreeper_c+6, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+3, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+7, obj_attr::color1
	.byte	chr_cge_obj::shellcreeper_c+8, obj_attr::color1
; ----------------------------------------------------------------------
	.export	kt_slot_oam_shellcreeper_flipped
kt_slot_oam_shellcreeper_flipped:
	.byte	191, chr_cge_obj::shellcreeper_a+1, obj_attr::h_flip|obj_attr::color1, 120
	.byte	191, chr_cge_obj::shellcreeper_a+0, obj_attr::h_flip|obj_attr::color1, 128
	.byte	199, chr_cge_obj::shellcreeper_a+3, obj_attr::h_flip|obj_attr::color1, 120
	.byte	199, chr_cge_obj::shellcreeper_a+2, obj_attr::h_flip|obj_attr::color1, 128
	.byte	248, chr_cge_obj::shellcreeper_a+13, obj_attr::h_flip|obj_attr::color1, 128
	.byte	OAM_LIST_END
; ----------------------------------------------------------------------
	.export	kt_slot_oam_splash_a
kt_slot_oam_splash_a:
	.byte	240, 0, obj_attr::color2, 120
	.byte	240, 0, obj_attr::color2, 128
	.byte	231, chr_cge_obj::splash+0, obj_attr::color2, 120
	.byte	231, chr_cge_obj::splash+1, obj_attr::color2, 128
	.byte	OAM_LIST_END

	.export	kt_slot_oam_splash_b
kt_slot_oam_splash_b:
	.byte	223, chr_cge_obj::splash+2, obj_attr::color2, 120
	.byte	223, chr_cge_obj::splash+3, obj_attr::color2, 128
	.byte	231, chr_cge_obj::splash+4, obj_attr::color2, 120
	.byte	231, chr_cge_obj::splash+5, obj_attr::color2, 128
	.byte	OAM_LIST_END

	.export	kt_slot_oam_splash_c
kt_slot_oam_splash_c:
	.byte	223, chr_cge_obj::splash+6, obj_attr::color2, 120
	.byte	223, chr_cge_obj::splash+7, obj_attr::color2, 128
	.byte	231, chr_cge_obj::splash+8, obj_attr::color2, 120
	.byte	231, chr_cge_obj::splash+9, obj_attr::color2, 128
	.byte	OAM_LIST_END

	.export	kt_slot_oam_splash_d
kt_slot_oam_splash_d:
	.byte	240, chr_cge_obj::splash+6, obj_attr::color2, 120
	.byte	240, chr_cge_obj::splash+7, obj_attr::color2, 128
	.byte	240, chr_cge_obj::splash+8, obj_attr::color2, 120
	.byte	240, chr_cge_obj::splash+9, obj_attr::color2, 128
	.byte	OAM_LIST_END
; ----------------------------------------------------------------------
	.export	kt_slot_oam_player_stand
kt_slot_oam_player_stand:
	.byte	183, chr_cge_obj::player_a+19, obj_attr::h_flip|obj_attr::color0, 120
	.byte	183, chr_cge_obj::player_a+18, obj_attr::h_flip|obj_attr::color0, 128
	.byte	191, chr_cge_obj::player_a+21, obj_attr::h_flip|obj_attr::color0, 120
	.byte	191, chr_cge_obj::player_a+20, obj_attr::h_flip|obj_attr::color0, 128
	.byte	199, chr_cge_obj::player_a+23, obj_attr::h_flip|obj_attr::color0, 120
	.byte	199, chr_cge_obj::player_a+22, obj_attr::h_flip|obj_attr::color0, 128
	.byte	OAM_LIST_END
; ----------------------------------------------------------------------
	.export	kt_slot_chr_player_step_a
kt_slot_chr_player_step_a:
	.byte	chr_cge_obj::player_a+1
	.byte	chr_cge_obj::player_a+0
	.byte	chr_cge_obj::player_a+3
	.byte	chr_cge_obj::player_a+2
	.byte	chr_cge_obj::player_a+5
	.byte	chr_cge_obj::player_a+4

	.export	kt_slot_chr_player_step_b
kt_slot_chr_player_step_b:
	.byte	chr_cge_obj::player_a+7
	.byte	chr_cge_obj::player_a+6
	.byte	chr_cge_obj::player_a+9
	.byte	chr_cge_obj::player_a+8
	.byte	chr_cge_obj::player_a+11
	.byte	chr_cge_obj::player_a+10

	.export	kt_slot_chr_player_step_mid
kt_slot_chr_player_step_mid:
	.byte	chr_cge_obj::player_a+13
	.byte	chr_cge_obj::player_a+12
	.byte	chr_cge_obj::player_a+15
	.byte	chr_cge_obj::player_a+14
	.byte	chr_cge_obj::player_a+17
	.byte	chr_cge_obj::player_a+16

	.export	kt_slot_chr_player_hold_on
kt_slot_chr_player_hold_on:
	.byte	chr_cge_obj::player_b+1
	.byte	chr_cge_obj::player_b+0
	.byte	chr_cge_obj::player_b+3
	.byte	chr_cge_obj::player_b+2
	.byte	chr_cge_obj::player_a+29
	.byte	chr_cge_obj::player_a+28
