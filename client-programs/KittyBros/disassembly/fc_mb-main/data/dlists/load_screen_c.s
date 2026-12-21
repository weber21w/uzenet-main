.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	nmi_addrs_kt_load_c, nmi_addrs_kt_load_c_end
	.export	nmi_addrs_kt_load_c_vec_00
	.export	nmi_addrs_kt_load_c_vec_01
	.export	nmi_addrs_kt_load_c_vec_02
	.export	nmi_addrs_kt_load_c_vec_03
	.export	nmi_addrs_kt_load_c_vec_04
	.export	nmi_addrs_kt_load_c_vec_05
	.export	nmi_addrs_kt_load_c_vec_06
	.export	nmi_addrs_kt_load_c_vec_07
	.export	nmi_addrs_kt_load_c_vec_08
	.export	nmi_addrs_kt_load_c_vec_09
	.export	nmi_addrs_kt_load_c_vec_0A
	.export	nmi_addrs_kt_load_c_vec_0B
	.export	nmi_addrs_kt_load_c_vec_0C
	.export	nmi_addrs_kt_load_c_vec_0D
	.export	nmi_addrs_kt_load_c_vec_0E
nmi_addrs_kt_load_c:
nmi_addrs_kt_load_c_vec_00:	.addr	LA767
nmi_addrs_kt_load_c_vec_01:	.addr	LA76C
nmi_addrs_kt_load_c_vec_02:	.addr	LA771
nmi_addrs_kt_load_c_vec_03:	.addr	LA77A
nmi_addrs_kt_load_c_vec_04:	.addr	LA790
nmi_addrs_kt_load_c_vec_05:	.addr	LA7C6
nmi_addrs_kt_load_c_vec_06:	.addr	LA7FC
nmi_addrs_kt_load_c_vec_07:	.addr	LA814
nmi_addrs_kt_load_c_vec_08:	.addr	LA84A
nmi_addrs_kt_load_c_vec_09:	.addr	LA884
nmi_addrs_kt_load_c_vec_0A:	.addr	LA8A3
nmi_addrs_kt_load_c_vec_0B:	.addr	LA8BE
nmi_addrs_kt_load_c_vec_0C:	.addr	LA8CB
nmi_addrs_kt_load_c_vec_0D:	.addr	LA8DF
nmi_addrs_kt_load_c_vec_0E:	.addr	LA8FC
nmi_addrs_kt_load_c_end:
; ----------------
	.assert	(((nmi_addrs_kt_load_c_end-nmi_addrs_kt_load_c)/WORD_SIZE)=nmi_addr_load_c::count)\
	,error\
	,"nmi_addrs_kt_load_c mis-sized"
; ----------------------------------------------------------------------
LA767:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_0+PPU_BG_COL_0
	.byte	NMI_REPEAT|48, chr_pr_sidea_c::blank_03_c

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA76C:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_1+PPU_BG_COL_16
	.byte	NMI_REPEAT|48, chr_pr_sidea_c::blank_03_c

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA771:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_3+PPU_BG_COL_0
	.byte	NMI_REPEAT|32, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_0
	.byte	NMI_REPEAT|8, chr_pr_sidea_c::blank_03_c

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA77A:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_4+PPU_BG_COL_24
	.byte	NMI_REPEAT|16, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_5+PPU_BG_COL_24
	.byte	NMI_REPEAT|16, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_6+PPU_BG_COL_24
	.byte	NMI_REPEAT|10, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+203
	.byte	chr_pr_sidea_c::base+204
	.byte	chr_pr_sidea_c::base+205
	.byte	chr_pr_sidea_c::base+206
	.byte	chr_pr_sidea_c::base+207
	.byte	chr_pr_sidea_c::blank_03_c
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA790:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_7+PPU_BG_COL_24
	.byte	NMI_REPEAT|8, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::base+219
	.byte	chr_pr_sidea_c::base+220
	.byte	chr_pr_sidea_c::base+221
	.byte	chr_pr_sidea_c::base+222
	.byte	chr_pr_sidea_c::base+223
	.byte	chr_pr_sidea_c::base+213
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+203
	.byte	chr_pr_sidea_c::base+204
	.byte	chr_pr_sidea_c::base+205
	.byte	chr_pr_sidea_c::base+206
	.byte	chr_pr_sidea_c::base+207
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::base+237
	.byte	chr_pr_sidea_c::base+238
	.byte	chr_pr_sidea_c::base+239
	.byte	chr_pr_sidea_c::base+215
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_9+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+219
	.byte	chr_pr_sidea_c::base+220
	.byte	chr_pr_sidea_c::base+221
	.byte	chr_pr_sidea_c::base+222
	.byte	chr_pr_sidea_c::base+223
	.byte	chr_pr_sidea_c::base+213
	.byte	chr_pr_sidea_c::base+214
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA7C6:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_10+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::base+237
	.byte	chr_pr_sidea_c::base+238
	.byte	chr_pr_sidea_c::base+239
	.byte	chr_pr_sidea_c::base+215
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::base+204
	.byte	chr_pr_sidea_c::base+205
	.byte	chr_pr_sidea_c::base+206
	.byte	chr_pr_sidea_c::base+207
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_24
	.byte	NMI_REPEAT|8, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+220
	.byte	chr_pr_sidea_c::base+221
	.byte	chr_pr_sidea_c::base+222
	.byte	chr_pr_sidea_c::base+223
	.byte	chr_pr_sidea_c::base+213
	.byte	chr_pr_sidea_c::base+214
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::base+237
	.byte	chr_pr_sidea_c::base+238
	.byte	chr_pr_sidea_c::base+239
	.byte	chr_pr_sidea_c::base+215
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	.byte	chr_pr_sidea_c::blank_03_c
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA7FC:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_13+PPU_BG_COL_24
	.byte	NMI_REPEAT|16, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_14+PPU_BG_COL_24
	.byte	NMI_REPEAT|16, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_15+PPU_BG_COL_24
	.byte	NMI_REPEAT|8, chr_pr_sidea_c::blank_03_c

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::base+189
	.byte	chr_pr_sidea_c::base+190
	.byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::base+189
	.byte	chr_pr_sidea_c::base+190
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA814:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_16+PPU_BG_COL_24
	.byte	NMI_REPEAT|8, chr_pr_sidea_c::blank_03_b

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+11
	.byte	chr_pr_sidea_c::base+12
	.byte	chr_pr_sidea_c::base+13
	.byte	chr_pr_sidea_c::base+14
	.byte	chr_pr_sidea_c::base+11
	.byte	chr_pr_sidea_c::base+12
	.byte	chr_pr_sidea_c::base+13
	.byte	chr_pr_sidea_c::base+14
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_17+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::base+189
	.byte	chr_pr_sidea_c::base+190
	.byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::blank_03_b
	.byte	chr_pr_sidea_c::base+189
	.byte	chr_pr_sidea_c::base+190
	.byte	chr_pr_sidea_c::base+27
	.byte	chr_pr_sidea_c::base+28
	.byte	chr_pr_sidea_c::base+29
	.byte	chr_pr_sidea_c::base+30
	.byte	chr_pr_sidea_c::base+27
	.byte	chr_pr_sidea_c::base+28
	.byte	chr_pr_sidea_c::base+29
	.byte	chr_pr_sidea_c::base+30
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_18+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+11
	.byte	chr_pr_sidea_c::base+12
	.byte	chr_pr_sidea_c::base+13
	.byte	chr_pr_sidea_c::base+14
	.byte	chr_pr_sidea_c::base+11
	.byte	chr_pr_sidea_c::base+12
	.byte	chr_pr_sidea_c::base+13
	.byte	chr_pr_sidea_c::base+14
	.byte	chr_pr_sidea_c::base+32
	.byte	chr_pr_sidea_c::base+33
	.byte	chr_pr_sidea_c::base+149
	.byte	chr_pr_sidea_c::base+188
	.byte	chr_pr_sidea_c::base+32
	.byte	chr_pr_sidea_c::base+33
	.byte	chr_pr_sidea_c::base+149
	.byte	chr_pr_sidea_c::base+188
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA84A:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_19+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+27
	.byte	chr_pr_sidea_c::base+28
	.byte	chr_pr_sidea_c::base+29
	.byte	chr_pr_sidea_c::base+30
	.byte	chr_pr_sidea_c::base+27
	.byte	chr_pr_sidea_c::base+28
	.byte	chr_pr_sidea_c::base+29
	.byte	chr_pr_sidea_c::base+30
	.byte	chr_pr_sidea_c::base+163
	.byte	chr_pr_sidea_c::base+166
	.byte	chr_pr_sidea_c::base+167
	.byte	chr_pr_sidea_c::base+168
	.byte	chr_pr_sidea_c::base+163
	.byte	chr_pr_sidea_c::base+166
	.byte	chr_pr_sidea_c::base+167
	.byte	chr_pr_sidea_c::base+168
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_20+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+32
	.byte	chr_pr_sidea_c::base+33
	.byte	chr_pr_sidea_c::base+149
	.byte	chr_pr_sidea_c::base+188
	.byte	chr_pr_sidea_c::base+32
	.byte	chr_pr_sidea_c::base+33
	.byte	chr_pr_sidea_c::base+149
	.byte	chr_pr_sidea_c::base+188
	.byte	chr_pr_sidea_c::base+159
	.byte	chr_pr_sidea_c::base+175
	.byte	chr_pr_sidea_c::base+186
	.byte	chr_pr_sidea_c::base+187
	.byte	chr_pr_sidea_c::base+159
	.byte	chr_pr_sidea_c::base+175
	.byte	chr_pr_sidea_c::base+186
	.byte	chr_pr_sidea_c::base+187
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_21+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+163
	.byte	chr_pr_sidea_c::base+166
	.byte	chr_pr_sidea_c::base+167
	.byte	chr_pr_sidea_c::base+168
	.byte	chr_pr_sidea_c::base+163
	.byte	chr_pr_sidea_c::base+166
	.byte	chr_pr_sidea_c::base+167
	.byte	chr_pr_sidea_c::base+168
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::blank_01
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA884:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_22+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+159
	.byte	chr_pr_sidea_c::base+175
	.byte	chr_pr_sidea_c::base+186
	.byte	chr_pr_sidea_c::base+187
	.byte	chr_pr_sidea_c::base+159
	.byte	chr_pr_sidea_c::base+175
	.byte	chr_pr_sidea_c::base+186
	.byte	chr_pr_sidea_c::base+187
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	:

	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_23+PPU_BG_COL_24
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::blank_01
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA8A3:
	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_0
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_03_a
	.byte	chr_pr_sidea_c::blank_03_a
	.byte	chr_pr_sidea_c::base+198
	:

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_7
	.byte	NMI_REPEAT|18, chr_pr_sidea_c::base+199

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_25
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+200
	:

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_26
	.byte	NMI_REPEAT|2, chr_pr_sidea_c::blank_03_a

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_24+PPU_BG_COL_28
	.byte	NMI_REPEAT|8, chr_pr_sidea_c::blank_01

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA8BE:
	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_25+PPU_BG_COL_4
	.byte	NMI_REPEAT|12, chr_pr_sidea_c::blank_03_a

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_25+PPU_BG_COL_16
	.byte	NMI_REPEAT|12, chr_pr_sidea_c::blank_03_a

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_25+PPU_BG_COL_28
	.byte	NMI_REPEAT|8, chr_pr_sidea_c::blank_01

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA8CB:
	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_26+PPU_BG_COL_2
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	:

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_26+PPU_BG_COL_6
	.byte	NMI_REPEAT|14, chr_pr_sidea_c::blank_02

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_26+PPU_BG_COL_20
	.byte	NMI_REPEAT|18, chr_pr_sidea_c::blank_01

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_27+PPU_BG_COL_6
	.byte	NMI_REPEAT|14, chr_pr_sidea_c::blank_02

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA8DF:
	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_27+PPU_BG_COL_20
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	:

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_28+PPU_BG_COL_0
	.byte	NMI_REPEAT|10, chr_pr_sidea_c::blank_01

	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_28+PPU_BG_COL_10
	.byte	(:++)-(:+)
	: .byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::base+201
	.byte	chr_pr_sidea_c::base+202
	.byte	chr_pr_sidea_c::blank_01
	.byte	chr_pr_sidea_c::blank_01
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
LA8FC:
	.dbyt	PPU_VRAM_BG4+PPU_BG_ROW_28+PPU_BG_COL_16
	.byte	NMI_REPEAT|48, chr_pr_sidea_c::blank_01

	.byte	NMI_LIST_END_FDS
