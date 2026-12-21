.linecont	+

.segment	"PRG_OIWAI_1_CODE"

.if	.defined(OG_PAD)
	.res	106, $FF
.endif	; OG_PAD

	.export	chr_oiwai
	.export	chr_oiwai_hira_a
	.export	chr_oiwai_hira_i
	.export	chr_oiwai_hira_u
	.export	chr_oiwai_hira_e
	.export	chr_oiwai_hira_o
	.export	chr_oiwai_hira_ka
	.export	chr_oiwai_hira_ki
	.export	chr_oiwai_hira_ku
	.export	chr_oiwai_hira_ke
	.export	chr_oiwai_hira_ko
	.export	chr_oiwai_hira_sa
	.export	chr_oiwai_hira_shi
	.export	chr_oiwai_hira_su
	.export	chr_oiwai_hira_se
	.export	chr_oiwai_hira_so
	.export	chr_oiwai_hira_ta
	.export	chr_oiwai_hira_chi
	.export	chr_oiwai_hira_tsu
	.export	chr_oiwai_hira_te
	.export	chr_oiwai_hira_to
	.export	chr_oiwai_hira_na
	.export	chr_oiwai_hira_ni
	.export	chr_oiwai_hira_nu
	.export	chr_oiwai_hira_ne
	.export	chr_oiwai_hira_no
	.export	chr_oiwai_hira_ha
	.export	chr_oiwai_hira_hi
	.export	chr_oiwai_hira_fu
	.export	chr_oiwai_hira_he
	.export	chr_oiwai_hira_ho
	.export	chr_oiwai_hira_ma
	.export	chr_oiwai_hira_mi
	.export	chr_oiwai_hira_mu
	.export	chr_oiwai_hira_me
	.export	chr_oiwai_hira_mo
	.export	chr_oiwai_hira_ya
	.export	chr_oiwai_hira_yu
	.export	chr_oiwai_hira_yo
	.export	chr_oiwai_hira_ra
	.export	chr_oiwai_hira_ri
	.export	chr_oiwai_hira_ru
	.export	chr_oiwai_hira_re
	.export	chr_oiwai_hira_ro
	.export	chr_oiwai_hira_wa
	.export	chr_oiwai_hira_wo
	.export	chr_oiwai_hira_n
	.export	chr_oiwai_dakuten
	.export	chr_oiwai_handakuten
	.export	chr_oiwai_hira_a_sm
	.export	chr_oiwai_hira_i_sm
	.export	chr_oiwai_hira_u_sm
	.export	chr_oiwai_hira_e_sm
	.export	chr_oiwai_hira_o_sm
	.export	chr_oiwai_hira_ya_sm
	.export	chr_oiwai_hira_yu_sm
	.export	chr_oiwai_hira_yo_sm
	.export	chr_oiwai_hira_tsu_sm
	.export	chr_oiwai_hira_u_spec
	.export	chr_oiwai_blank
	.export	chr_oiwai_end
chr_oiwai:
chr_oiwai_hira_a:		.incbin	"./oiwai/tile_00.bin"
chr_oiwai_hira_i:		.incbin	"./oiwai/tile_01.bin"
chr_oiwai_hira_u:		.incbin	"./oiwai/tile_02.bin"
chr_oiwai_hira_e:		.incbin	"./oiwai/tile_03.bin"
chr_oiwai_hira_o:		.incbin	"./oiwai/tile_04.bin"
chr_oiwai_hira_ka:		.incbin	"./oiwai/tile_05.bin"
chr_oiwai_hira_ki:		.incbin	"./oiwai/tile_06.bin"
chr_oiwai_hira_ku:		.incbin	"./oiwai/tile_07.bin"
chr_oiwai_hira_ke:		.incbin	"./oiwai/tile_08.bin"
chr_oiwai_hira_ko:		.incbin	"./oiwai/tile_09.bin"
chr_oiwai_hira_sa:		.incbin	"./oiwai/tile_0A.bin"
chr_oiwai_hira_shi:		.incbin	"./oiwai/tile_0B.bin"
chr_oiwai_hira_su:		.incbin	"./oiwai/tile_0C.bin"
chr_oiwai_hira_se:		.incbin	"./oiwai/tile_0D.bin"
chr_oiwai_hira_so:		.incbin	"./oiwai/tile_0E.bin"
chr_oiwai_hira_ta:		.incbin	"./oiwai/tile_0F.bin"
chr_oiwai_hira_chi:		.incbin	"./oiwai/tile_10.bin"
chr_oiwai_hira_tsu:		.incbin	"./oiwai/tile_11.bin"
chr_oiwai_hira_te:		.incbin	"./oiwai/tile_12.bin"
chr_oiwai_hira_to:		.incbin	"./oiwai/tile_13.bin"
chr_oiwai_hira_na:		.incbin	"./oiwai/tile_14.bin"
chr_oiwai_hira_ni:		.incbin	"./oiwai/tile_15.bin"
chr_oiwai_hira_nu:		.incbin	"./oiwai/tile_16.bin"
chr_oiwai_hira_ne:		.incbin	"./oiwai/tile_17.bin"
chr_oiwai_hira_no:		.incbin	"./oiwai/tile_18.bin"
chr_oiwai_hira_ha:		.incbin	"./oiwai/tile_19.bin"
chr_oiwai_hira_hi:		.incbin	"./oiwai/tile_1A.bin"
chr_oiwai_hira_fu:		.incbin	"./oiwai/tile_1B.bin"
chr_oiwai_hira_he:		.incbin	"./oiwai/tile_1C.bin"
chr_oiwai_hira_ho:		.incbin	"./oiwai/tile_1D.bin"
chr_oiwai_hira_ma:		.incbin	"./oiwai/tile_1E.bin"
chr_oiwai_hira_mi:		.incbin	"./oiwai/tile_1F.bin"
chr_oiwai_hira_mu:		.incbin	"./oiwai/tile_20.bin"
chr_oiwai_hira_me:		.incbin	"./oiwai/tile_21.bin"
chr_oiwai_hira_mo:		.incbin	"./oiwai/tile_22.bin"
chr_oiwai_hira_ya:		.incbin	"./oiwai/tile_23.bin"
chr_oiwai_hira_yu:		.incbin	"./oiwai/tile_24.bin"
chr_oiwai_hira_yo:		.incbin	"./oiwai/tile_25.bin"
chr_oiwai_hira_ra:		.incbin	"./oiwai/tile_26.bin"
chr_oiwai_hira_ri:		.incbin	"./oiwai/tile_27.bin"
chr_oiwai_hira_ru:		.incbin	"./oiwai/tile_28.bin"
chr_oiwai_hira_re:		.incbin	"./oiwai/tile_29.bin"
chr_oiwai_hira_ro:		.incbin	"./oiwai/tile_2A.bin"
chr_oiwai_hira_wa:		.incbin	"./oiwai/tile_2B.bin"
chr_oiwai_hira_wo:		.incbin	"./oiwai/tile_2C.bin"
chr_oiwai_hira_n:		.incbin	"./oiwai/tile_2D.bin"
chr_oiwai_dakuten:		.incbin	"./oiwai/tile_2E.bin"
chr_oiwai_handakuten:	.incbin	"./oiwai/tile_2F.bin"
chr_oiwai_hira_a_sm:		.incbin	"./oiwai/tile_30.bin"
chr_oiwai_hira_i_sm:		.incbin	"./oiwai/tile_31.bin"
chr_oiwai_hira_u_sm:		.incbin	"./oiwai/tile_32.bin"
chr_oiwai_hira_e_sm:		.incbin	"./oiwai/tile_33.bin"
chr_oiwai_hira_o_sm:		.incbin	"./oiwai/tile_34.bin"
chr_oiwai_hira_ya_sm:		.incbin	"./oiwai/tile_35.bin"
chr_oiwai_hira_yu_sm:		.incbin	"./oiwai/tile_36.bin"
chr_oiwai_hira_yo_sm:		.incbin	"./oiwai/tile_37.bin"
chr_oiwai_hira_tsu_sm:		.incbin	"./oiwai/tile_38.bin"
chr_oiwai_hira_u_spec:		.incbin	"./oiwai/tile_39.bin"
; ----------------
	.incbin	"./oiwai/tile_3A.bin"
	.incbin	"./oiwai/tile_3B.bin"
chr_oiwai_blank:	.incbin	"./oiwai/tile_3C.bin"
; ----------------
	.incbin	"./oiwai/tile_3D.bin"
	.incbin	"./oiwai/tile_3E.bin"
	.incbin	"./oiwai/tile_3F.bin"
; ----------------
	.export	chr_oiwai_digit_spec
chr_oiwai_digit_spec:
	.incbin	"./oiwai/tile_40.bin"
	.incbin	"./oiwai/tile_41.bin"
	.incbin	"./oiwai/tile_42.bin"
	.incbin	"./oiwai/tile_43.bin"
; ----------------
	.export	chr_oiwai_border
chr_oiwai_border:
	.incbin	"./oiwai/tile_44.bin"
	.incbin	"./oiwai/tile_45.bin"
	.incbin	"./oiwai/tile_46.bin"
	.incbin	"./oiwai/tile_47.bin"
	.incbin	"./oiwai/tile_48.bin"
	.incbin	"./oiwai/tile_49.bin"
; ----------------
	.export	chr_oiwai_dialog
	.export	chr_oiwai_dialog_nw
	.export	chr_oiwai_dialog_n
	.export	chr_oiwai_dialog_ne
	.export	chr_oiwai_dialog_w
	.export	chr_oiwai_dialog_blank
	.export	chr_oiwai_dialog_e
	.export	chr_oiwai_dialog_sw
	.export	chr_oiwai_dialog_s
	.export	chr_oiwai_dialog_se
chr_oiwai_dialog:
chr_oiwai_dialog_nw:	.incbin	"./oiwai/tile_4A.bin"
chr_oiwai_dialog_n:	.incbin	"./oiwai/tile_4B.bin"
chr_oiwai_dialog_ne:	.incbin	"./oiwai/tile_4C.bin"
chr_oiwai_dialog_w:	.incbin	"./oiwai/tile_4D.bin"
chr_oiwai_dialog_blank:	.incbin	"./oiwai/tile_4E.bin"
chr_oiwai_dialog_e:	.incbin	"./oiwai/tile_4F.bin"
chr_oiwai_dialog_sw:	.incbin	"./oiwai/tile_50.bin"
chr_oiwai_dialog_s:	.incbin	"./oiwai/tile_51.bin"
chr_oiwai_dialog_se:	.incbin	"./oiwai/tile_52.bin"
; ----------------
	.export	chr_oiwai_a_spec
chr_oiwai_a_spec:	.incbin	"./oiwai/tile_53.bin"
; ----------------
	.export	chr_oiwai_hira_a_spec
	.export	chr_oiwai_hira_n_spec
	.export	chr_oiwai_hira_ko_spec
	.export	chr_oiwai_hira_u_spec_b
	.export	chr_oiwai_hira_o_spec
	.export	chr_oiwai_hira_me_spec
	.export	chr_oiwai_dakuten_spec
	.export	chr_oiwai_hira_ha_spec
	.export	chr_oiwai_hira_ka_spec
	.export	chr_oiwai_hira_ki_spec
	.export	chr_oiwai_hira_te_spec
	.export	chr_oiwai_hira_to_spec
chr_oiwai_hira_a_spec:		.incbin	"./oiwai/tile_54.bin"
chr_oiwai_hira_n_spec:		.incbin	"./oiwai/tile_55.bin"
chr_oiwai_hira_ko_spec:		.incbin	"./oiwai/tile_56.bin"
chr_oiwai_hira_u_spec_b:	.incbin	"./oiwai/tile_57.bin"
chr_oiwai_hira_o_spec:		.incbin	"./oiwai/tile_58.bin"
chr_oiwai_hira_me_spec:		.incbin	"./oiwai/tile_59.bin"
chr_oiwai_dakuten_spec:		.incbin	"./oiwai/tile_5A.bin"
chr_oiwai_hira_ha_spec:		.incbin	"./oiwai/tile_5B.bin"
chr_oiwai_hira_ka_spec:		.incbin	"./oiwai/tile_5C.bin"
chr_oiwai_hira_ki_spec:		.incbin	"./oiwai/tile_5D.bin"
chr_oiwai_hira_te_spec:		.incbin	"./oiwai/tile_5E.bin"
chr_oiwai_hira_to_spec:		.incbin	"./oiwai/tile_5F.bin"
chr_oiwai_end:
	.assert	(chr_oiwai.MOD$100=0)\
	,error\
	,"chr_oiwai must be page aligned"
