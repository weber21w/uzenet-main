.include	"sys/cpu.i"

.include	"const.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

	.export	nmi_addrs_kt_b, nmi_addrs_kt_b_end
	.export	nmi_addrs_kt_b_vec_00
	.export	nmi_addrs_kt_b_vec_01
	.export	nmi_addrs_kt_b_vec_02
	.export	nmi_addrs_kt_b_vec_03
	.export	nmi_addrs_kt_b_vec_04
	.export	nmi_addrs_kt_b_vec_05
	.export	nmi_addrs_kt_b_vec_06
	.export	nmi_addrs_kt_b_vec_07
	.export	nmi_addrs_kt_b_vec_08
	.export	nmi_addrs_kt_b_vec_09
	.export	nmi_addrs_kt_b_vec_0A
	.export	nmi_addrs_kt_b_vec_0B
	.export	nmi_addrs_kt_b_vec_0C
	.export	nmi_addrs_kt_b_vec_0D
	.export	nmi_addrs_kt_b_vec_0E
	.export	nmi_addrs_kt_b_vec_0F
	.export	nmi_addrs_kt_b_vec_10
	.export	nmi_addrs_kt_b_vec_11
	.export	nmi_addrs_kt_b_vec_12
	.export	nmi_addrs_kt_b_vec_13
	.export	nmi_addrs_kt_b_vec_14
	.export	nmi_addrs_kt_b_vec_15
	.export	nmi_addrs_kt_b_vec_16
	.export	nmi_addrs_kt_b_vec_17
	.export	nmi_addrs_kt_b_vec_18
	.export	nmi_addrs_kt_b_vec_19
	.export	nmi_addrs_kt_b_vec_1A
	.export	nmi_addrs_kt_b_vec_1B
	.export	nmi_addrs_kt_b_vec_1C
	.export	nmi_addrs_kt_b_vec_1D
	.export	nmi_addrs_kt_b_vec_1E
	.export	nmi_addrs_kt_b_vec_1F
	.export	nmi_addrs_kt_b_vec_20
	.export	nmi_addrs_kt_b_vec_21
	.export	nmi_addrs_kt_b_vec_22
	.export	nmi_addrs_kt_b_vec_23
	.export	nmi_addrs_kt_b_vec_24
nmi_addrs_kt_b:
nmi_addrs_kt_b_vec_00:	.addr	kt_dlist_slot_window
nmi_addrs_kt_b_vec_01:	.addr	dlist_load_a_flip_f_2
nmi_addrs_kt_b_vec_02:	.addr	dlist_load_a_flip_f_3
nmi_addrs_kt_b_vec_03:	.addr	dlist_load_a_flip_a_2
nmi_addrs_kt_b_vec_04:	.addr	dlist_load_a_flip_a_3
nmi_addrs_kt_b_vec_05:	.addr	dlist_load_a_flip_b_2
nmi_addrs_kt_b_vec_06:	.addr	dlist_load_a_flip_b_3
nmi_addrs_kt_b_vec_07:	.addr	dlist_load_a_flip_c_lo
nmi_addrs_kt_b_vec_08:	.addr	dlist_load_a_flip_c_hi
nmi_addrs_kt_b_vec_09:	.addr	dlist_load_a_sign_a
nmi_addrs_kt_b_vec_0A:	.addr	dlist_load_a_sign_b
nmi_addrs_kt_b_vec_0B:	.addr	dlist_load_null
nmi_addrs_kt_b_vec_0C:	.addr	dlist_load_null
nmi_addrs_kt_b_vec_0D:	.addr	dlist_load_null
nmi_addrs_kt_b_vec_0E:	.addr	dlist_load_null
nmi_addrs_kt_b_vec_0F:	.addr	dlist_load_null
nmi_addrs_kt_b_vec_10:	.addr	dlist_load_null
nmi_addrs_kt_b_vec_11:	.addr	dlist_load_null
nmi_addrs_kt_b_vec_12:	.addr	dlist_load_c_dash
nmi_addrs_kt_b_vec_13:	.addr	dlist_load_c_coin
nmi_addrs_kt_b_vec_14:	.addr	dlist_name_null
nmi_addrs_kt_b_vec_15:	.addr	dlist_name_null
nmi_addrs_kt_b_vec_16:	.addr	dlist_name_attr_a
nmi_addrs_kt_b_vec_17:	.addr	dlist_name_attr_b
nmi_addrs_kt_b_vec_18:	.addr	dlist_name_attr_c
nmi_addrs_kt_b_vec_19:	.addr	dlist_name_otoko
nmi_addrs_kt_b_vec_1A:	.addr	dlist_name_onna
nmi_addrs_kt_b_vec_1B:	.addr	dlist_name_player_0_1
nmi_addrs_kt_b_vec_1C:	.addr	dlist_name_null
nmi_addrs_kt_b_vec_1D:	.addr	dlist_name_null
nmi_addrs_kt_b_vec_1E:	.addr	dlist_name_null
nmi_addrs_kt_b_vec_1F:	.addr	dlist_name_null
nmi_addrs_kt_b_vec_20:	.addr	dlist_name_null
nmi_addrs_kt_b_vec_21:	.addr	dlist_load_b_blossom_a
nmi_addrs_kt_b_vec_22:	.addr	dlist_name_player_1_0
nmi_addrs_kt_b_vec_23:	.addr	dlist_name_screen_null
nmi_addrs_kt_b_vec_24:	.addr	dlist_kt_wait
nmi_addrs_kt_b_end:
; ----------------
	.assert	(((nmi_addrs_kt_b_end-nmi_addrs_kt_b)/WORD_SIZE)=nmi_addr_kt_b::count)\
	,error\
	,"nmi_addrs_kt_b mis-sized"
