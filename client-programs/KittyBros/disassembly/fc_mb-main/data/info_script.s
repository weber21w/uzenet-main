.include	"oshirase.i"
.include	"chr_ext.i"
.include	"charmap.oshi.i"

.segment	"PRG_OSHIRASE_CODE"

; ----------------------------------------------------------------------
; info_script - promotional info script
	.export	info_script
info_script:
	.byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::hira_ni
	.byte	chr_oshirase_b::hira_e
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::kata_wa
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ru
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::kata_to
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::kata_ma
	.byte	chr_oshirase_b::kata_ri
	.byte	chr_oshirase_b::kata_o
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::kata_ku
	.byte	chr_oshirase_b::kata_tsu_sm
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::kata_su
	.byte	chr_oshirase_b::hira_wo
	.byte	chr_oshirase_b::hira_mo
	.byte	chr_oshirase_b::hira_ra
	.byte	chr_oshirase_b::hira_tsu_sm
	.byte	chr_oshirase_b::hira_chi
	.byte	chr_oshirase_b::hira_ya_sm
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_u
	.byte	'!'
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::kata_ke
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_mu
	.byte	chr_oshirase_b::hira_no
	.byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ni
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::hira_ru
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_ko
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::hira_wo
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::hira_ha
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ki
	.byte	chr_oshirase_b::hira_ni
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_ho
	.byte	chr_oshirase_b::hira_ke
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_wo
	.byte	chr_oshirase_b::hira_ha
	.byte	chr_oshirase_b::hira_tsu_sm
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::hira_ru
	.byte	chr_oshirase_b::hira_to
	.byte	','
	.byte	INFO_SCRIPT_PAGE_BREAK

	.byte	"100000"
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	','
	.byte	chr_oshirase_b::kata_su_b
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::handakuten_lo, chr_oshirase_b::kata_ha
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ma
	.byte	chr_oshirase_b::kata_ri
	.byte	chr_oshirase_b::kata_o
	.byte	'3'
	.byte	chr_oshirase_b::kata_to
	.byte	chr_oshirase_b::kata_ra
	.byte	chr_oshirase_b::kata_n
	.byte	chr_oshirase_b::handakuten_lo, chr_oshirase_b::kata_fu
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	"200000"
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	','
	.byte	chr_oshirase_b::kata_su_b
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::handakuten_lo, chr_oshirase_b::kata_ha
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ma
	.byte	chr_oshirase_b::kata_ri
	.byte	chr_oshirase_b::kata_o
	.byte	'3'
	.byte	chr_oshirase_b::kata_ka
	.byte	chr_oshirase_b::kata_se
	.byte	chr_oshirase_b::kata_tsu_sm
	.byte	chr_oshirase_b::kata_to
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::hira_ka
	.byte	','
	.byte	chr_oshirase_b::hira_ni
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::hira_shi
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_sa
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::kata_ka
	.byte	chr_oshirase_b::kata_se
	.byte	chr_oshirase_b::kata_tsu_sm
	.byte	chr_oshirase_b::kata_to
	.byte	chr_oshirase_b::hira_no
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_chi
	.byte	chr_oshirase_b::hira_ra
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_ka
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::hira_chi
	.byte	chr_oshirase_b::hira_yu_sm
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::hira_ru
	.byte	chr_oshirase_b::hira_yo
	.byte	chr_oshirase_b::kana_period
	.byte	INFO_SCRIPT_PAGE_BREAK

	.byte	chr_oshirase_b::hira_so
	.byte	chr_oshirase_b::hira_no
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::hira_e
	.byte	','
	.byte	chr_oshirase_b::hira_o
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_ho
	.byte	chr_oshirase_b::hira_shi
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::hira_re
	.byte	chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::hira_hi
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::hira_no
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::hira_na
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ra
	.byte	','
	.byte	chr_oshirase_b::hira_chi
	.byte	chr_oshirase_b::hira_yu_sm
	.byte	chr_oshirase_b::hira_u
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	','
	.byte	chr_oshirase_b::kata_su_b
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::handakuten_lo, chr_oshirase_b::kata_ha
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ma
	.byte	chr_oshirase_b::kata_ri
	.byte	chr_oshirase_b::kata_o
	.byte	'3'
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::kata_ki
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kata_ho
	.byte	chr_oshirase_b::kata_ru
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::kata_ta
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::hira_mo
	.byte	','
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::hira_ru
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_ta
	.byte	chr_oshirase_b::kana_period
	.byte	INFO_SCRIPT_PAGE_BREAK

	.byte	"88"
	.byte	chr_oshirase_b::year
	.byte	"11"
	.byte	chr_oshirase_b::month
	.byte	"30"
	.byte	chr_oshirase_b::day
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_ra
	.byte	','
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	"89"
	.byte	chr_oshirase_b::year
	.byte	" 5"
	.byte	chr_oshirase_b::month
	.byte	"31"
	.byte	chr_oshirase_b::day
	.byte	chr_oshirase_b::hira_ma
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	','
	.byte	chr_oshirase_b::hira_ya
	.byte	chr_oshirase_b::hira_tsu_sm
	.byte	chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_ru
	.byte	chr_oshirase_b::hira_yo
	.byte	chr_oshirase_b::kana_period
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::hira_wa
	.byte	chr_oshirase_b::hira_shi
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::hira_ko
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_ha
	.byte	','
	.byte	chr_oshirase_b::hira_to
	.byte	chr_oshirase_b::hira_ri
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::hira_tsu
	.byte	chr_oshirase_b::hira_ka
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::hira_se
	.byte	chr_oshirase_b::hira_tsu
	.byte	chr_oshirase_b::hira_me
	.byte	chr_oshirase_b::hira_i
	.byte	chr_oshirase_b::hira_shi
	.byte	chr_oshirase_b::hira_yo_sm
	.byte	chr_oshirase_b::hira_wo
	.byte	INFO_SCRIPT_LINE_BREAK

	.byte	chr_oshirase_b::hira_yo
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::hira_ku
	.byte	chr_oshirase_b::hira_yo
	.byte	chr_oshirase_b::hira_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::hira_te
	.byte	chr_oshirase_b::hira_ne
	.byte	'!'
	.byte	"     "
	.byte	chr_oshirase_b::hira_sa
	.byte	chr_oshirase_b::hira_a
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::kata_ka
	.byte	chr_oshirase_b::kata_n
	.byte	chr_oshirase_b::dakuten_lo, chr_oshirase_b::kata_ha
	.byte	chr_oshirase_b::kata_ro
	.byte	chr_oshirase_b::kana_dash
	.byte	'!'
	.byte	INFO_SCRIPT_PAGE_BREAK

	.byte	INFO_SCRIPT_END
