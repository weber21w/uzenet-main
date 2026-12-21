.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	kt_flip_script_player_curry
kt_flip_script_player_curry:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7
	.byte	chr_title_bg::kata_ma
	.byte	chr_title_bg::kata_ri
	.byte	chr_title_bg::kata_o
	.byte	chr_title_bg::kata_ka
	.byte	chr_title_bg::kata_re
	.byte	chr_title_bg::kana_dash
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_player_furikake
kt_flip_script_player_furikake:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7
	.byte	chr_title_bg::kata_ma
	.byte	chr_title_bg::kata_ri
	.byte	chr_title_bg::kata_o
	.byte	chr_title_bg::hira_fu
	.byte	chr_title_bg::hira_ri
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_ke
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_ochazuke_nori
kt_flip_script_ochazuke_nori:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7
	.byte	chr_title_bg::hira_o
	.byte	chr_title_bg::hira_chi
	.byte	chr_title_bg::hira_ya_sm
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_tsu
	.byte	chr_title_bg::hira_ke
	.byte	chr_title_bg::hira_no
	.byte	chr_title_bg::hira_ri
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_par_fried_rice
kt_flip_script_par_fried_rice:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7
	.byte	chr_title_bg::kata_chi
	.byte	chr_title_bg::kata_ya_sm
	.byte	chr_title_bg::kana_dash
	.byte	chr_title_bg::kata_ha
	.byte	chr_title_bg::kata_n
	.byte	chr_title_bg::hira_no
	.byte	chr_title_bg::hira_mo
	.byte	chr_title_bg::hira_to
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_sushi_tarou
kt_flip_script_sushi_tarou:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_7
	.byte	chr_title_bg::hira_su
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_ta
	.byte	chr_title_bg::hira_ro
	.byte	chr_title_bg::hira_u
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_eat_up
kt_flip_script_eat_up:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_mo
	.byte	chr_title_bg::hira_ri
	.byte	chr_title_bg::hira_mo
	.byte	chr_title_bg::hira_ri
	.byte	chr_title_bg::hira_ta
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_he
	.byte	chr_title_bg::hira_yo
	.byte	chr_title_bg::hira_u
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_return_from_school
kt_flip_script_return_from_school:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_yu_sm
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_ra
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_e
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_te
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_delicious_secret
kt_flip_script_delicious_secret:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_o
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_sa
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_tsu
	.byte	chr_title_bg::hira_yo
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_no
	.byte	chr_title_bg::hira_hi
	.byte	chr_title_bg::hira_mi
	.byte	chr_title_bg::hira_tsu
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_fluttering
kt_flip_script_fluttering:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_ra
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_ra
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_ra
	.byte	chr_title_bg::hira_ri
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_three_refills
kt_flip_script_three_refills:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_o
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_wa
	.byte	chr_title_bg::hira_ri
	.byte	'3'
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_i
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_all_deliciousness
kt_flip_script_all_deliciousness:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_o
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_ma
	.byte	chr_title_bg::hira_to
	.byte	chr_title_bg::hira_me
	.byte	chr_title_bg::hira_te
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_smooth_delicious
kt_flip_script_smooth_delicious:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_ra
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_ra
	.byte	chr_title_bg::hira_o
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_i
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_had_to_smile
kt_flip_script_had_to_smile:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_o
	.byte	chr_title_bg::hira_mo
	.byte	chr_title_bg::hira_wa
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_su
	.byte	chr_title_bg::hira_ni
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_ko
	.byte	chr_title_bg::hira_ri
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_love_mario_too
kt_flip_script_love_mario_too:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::kata_ma
	.byte	chr_title_bg::kata_ri
	.byte	chr_title_bg::kata_o
	.byte	chr_title_bg::hira_mo
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ta
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_su
	.byte	chr_title_bg::hira_ki
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_munch_munch
kt_flip_script_munch_munch:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_flatter_me_sis
kt_flip_script_flatter_me_sis:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_ne
	.byte	chr_title_bg::hira_e
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_n
	.byte	chr_title_bg::hira_o
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ta
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::hira_te
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_quick_easy
kt_flip_script_quick_easy:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_su
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ku
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::hira_ki
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::kata_ma
	.byte	chr_title_bg::kata_ri
	.byte	chr_title_bg::kata_o
	.byte	chr_title_bg::hira_mo
	.byte	chr_title_bg::hira_u
	.byte	chr_title_bg::hira_re
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_i
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_munching
kt_flip_script_munching:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_ku
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_ku
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_ri
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_finish_homework
kt_flip_script_finish_homework:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_yu_sm
	.byte	chr_title_bg::hira_ku
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ta
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_su
	.byte	chr_title_bg::hira_ma
	.byte	chr_title_bg::hira_se
	.byte	chr_title_bg::hira_te
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_together_family
kt_flip_script_together_family:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_7
	.byte	chr_title_bg::hira_ka
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_so
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_so
	.byte	chr_title_bg::hira_ro
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_te
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_good_luck
kt_flip_script_good_luck:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_tsu_sm
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::hira_ne
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_excitement
kt_flip_script_excitement:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_A
	.byte	LIB_TEXT_SUB_C
	.byte	chr_title_bg::kana_dash
	.byte	'!'
	.byte	LIB_TEXT_SUB_A
	.byte	LIB_TEXT_SUB_C
	.byte	chr_title_bg::kana_dash
	.byte	'!'
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_lets_go
kt_flip_script_lets_go:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_ho
	.byte	chr_title_bg::hira_na
	.byte	chr_title_bg::kana_comma
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_ki
	.byte	chr_title_bg::hira_ma
	.byte	chr_title_bg::hira_hi
	.byte	chr_title_bg::hira_yo_sm
	.byte	chr_title_bg::hira_ka
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_hooray
kt_flip_script_hooray:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::kata_fu_b
	.byte	chr_title_bg::kata_re
	.byte	chr_title_bg::kana_dash
	.byte	'!'
	.byte	chr_title_bg::kata_fu_b
	.byte	chr_title_bg::kata_re
	.byte	chr_title_bg::kana_dash
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_aim
kt_flip_script_aim:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_me
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_se
	.byte	'!'
	.byte	chr_title_bg::kata_ha
	.byte	chr_title_bg::kata_i
	.byte	chr_title_bg::kata_su
	.byte	LIB_TEXT_SUB_C
	.byte	LIB_TEXT_SUB_C
	.byte	chr_title_bg::kata_a
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_now_challenge
kt_flip_script_now_challenge:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::kana_comma
	.byte	chr_title_bg::hira_chi
	.byte	chr_title_bg::hira_yo_sm
	.byte	chr_title_bg::hira_u
	.byte	chr_title_bg::hira_se
	.byte	chr_title_bg::hira_n
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_fight
kt_flip_script_fight:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::kata_fu_b
	.byte	chr_title_bg::kata_a_sm
	.byte	chr_title_bg::kata_i
	.byte	chr_title_bg::kata_to
	.byte	'!'
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_attack
kt_flip_script_attack:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::kata_a
	.byte	chr_title_bg::kata_ta
	.byte	chr_title_bg::kata_tsu_sm
	.byte	chr_title_bg::kata_ku
	.byte	'!'
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_lets_try
kt_flip_script_lets_try:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::kata_re
	.byte	chr_title_bg::kata_tsu_sm
	.byte	chr_title_bg::kata_tsu
	.byte	chr_title_bg::kata_to
	.byte	chr_title_bg::kata_ra
	.byte	chr_title_bg::kata_i
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_aim_20_million
kt_flip_script_aim_20_million:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	"20"
	.byte	chr_title_bg::hira_ma
	.byte	chr_title_bg::hira_n
	.byte	chr_title_bg::hira_te
	.byte	chr_title_bg::hira_n
	.byte	chr_title_bg::hira_me
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_so
	.byte	chr_title_bg::hira_u
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_go_go
kt_flip_script_go_go:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_re
	.byte	'!'
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ha
	.byte	chr_title_bg::hira_re
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_take_it_easy
kt_flip_script_take_it_easy:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_ki
	.byte	chr_title_bg::hira_ra
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_ni
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_ko
	.byte	chr_title_bg::hira_u
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_se
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_shoubuda
kt_flip_script_shoubuda:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_yo_sm
	.byte	chr_title_bg::hira_u
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_fu
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ta
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_hello_nipponichi
kt_flip_script_hello_nipponichi:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_yo
	.byte	chr_title_bg::hira_tsu_sm
	.byte	'!'
	.byte	chr_title_bg::hira_ni
	.byte	chr_title_bg::hira_tsu_sm
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::hira_ho
	.byte	chr_title_bg::hira_n
	.byte	chr_title_bg::hira_i
	.byte	chr_title_bg::hira_chi
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_now_the_challenge
kt_flip_script_now_the_challenge:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_a
	.byte	chr_title_bg::kana_comma
	.byte	chr_title_bg::kata_chi
	.byte	chr_title_bg::kata_ya_sm
	.byte	chr_title_bg::kata_re
	.byte	chr_title_bg::kata_n
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::kata_ji
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_ta
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_mario_master
kt_flip_script_mario_master:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_me
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_se
	.byte	'!'
	.byte	chr_title_bg::kata_ma
	.byte	chr_title_bg::kata_ri
	.byte	chr_title_bg::kata_o
	.byte	chr_title_bg::hira_me
	.byte	chr_title_bg::hira_i
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_shi
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_leave_it_to_you
kt_flip_script_leave_it_to_you:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_ma
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_se
	.byte	chr_title_bg::hira_ta
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_so
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_hawaiian
kt_flip_script_hawaiian:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	LIB_TEXT_SUB_B
	.byte	chr_title_bg::kata_ha
	.byte	chr_title_bg::kata_wa
	.byte	chr_title_bg::kana_dash
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_se
	.byte	chr_title_bg::hira_n
	.byte	chr_title_bg::hira_ka
	.byte	chr_title_bg::hira_i
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_fire
kt_flip_script_fire:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::kata_fu_b
	.byte	chr_title_bg::kata_a_sm
	.byte	chr_title_bg::kata_i
	.byte	chr_title_bg::kata_a
	.byte	chr_title_bg::kana_dash
	.byte	'!'
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_script_do_not_rush
kt_flip_script_do_not_rush:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_7
	.byte	chr_title_bg::hira_a
	.byte	chr_title_bg::hira_se
	.byte	chr_title_bg::hira_ra
	.byte	LIB_TEXT_SUB_A
	.byte	chr_title_bg::hira_su
	.byte	chr_title_bg::hira_ni
	.byte	chr_title_bg::hira_ne
	.byte	chr_title_bg::kana_period
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END
; ----------------------------------------------------------------------
	.export	kt_flip_screen_gender_ptr_m
kt_flip_screen_gender_ptr_m:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_12
	.byte	chr_title_bg::hira_ku
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END

	.export	kt_flip_screen_gender_ptr_f
kt_flip_screen_gender_ptr_f:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_12
	.byte	chr_title_bg::hira_sa
	.byte	chr_title_bg::hira_n
	.byte	LIB_TEXT_BUFFER_END, LIB_TEXT_BUFFER_END
