.include	"sys/ppu.i"

.include	"chr.i"

.linecont	+

.if	!.defined(V2)
slipice_TILE_A	= chr_obj::slipice+0
slipice_TILE_B	= chr_obj::slipice+1
.else
slipice_TILE_A	= chr_obj::icicle_a+4
slipice_TILE_B	= chr_obj::blank
.endif	; V2

; ----------------------------------------------------------------------
; oam_slipice_data - initial slipice data
	.export	oam_slipice_data, oam_slipice_data_a, oam_slipice_data_a_end
oam_slipice_data:
oam_slipice_data_a:
	.byte	119, slipice_TILE_A, obj_attr::no_flip|obj_attr::color3, 112
	.byte	119, slipice_TILE_B, obj_attr::no_flip|obj_attr::color3, 120
	.byte	119, slipice_TILE_B, obj_attr::h_flip|obj_attr::color3,  128
	.byte	119, slipice_TILE_A, obj_attr::h_flip|obj_attr::color3,  136
oam_slipice_data_a_end:

oam_slipice_data_b:
	.byte	167, slipice_TILE_A, obj_attr::no_flip|obj_attr::color3, 32
	.byte	167, slipice_TILE_B, obj_attr::no_flip|obj_attr::color3, 40
	.byte	167, slipice_TILE_B, obj_attr::h_flip|obj_attr::color3,  48
	.byte	167, slipice_TILE_A, obj_attr::h_flip|obj_attr::color3,  56
oam_slipice_data_b_end:
	.assert	((oam_slipice_data_b_end-oam_slipice_data_b)=(oam_slipice_data_a_end-oam_slipice_data_a))\
	,error\
	,"oam_slipice_data_b mis-sized"

oam_slipice_data_c:
	.byte	167, slipice_TILE_A, obj_attr::no_flip|obj_attr::color3, 192
	.byte	167, slipice_TILE_B, obj_attr::no_flip|obj_attr::color3, 200
	.byte	167, slipice_TILE_B, obj_attr::h_flip|obj_attr::color3,  208
	.byte	167, slipice_TILE_A, obj_attr::h_flip|obj_attr::color3,  216
oam_slipice_data_c_end:
	.assert	((oam_slipice_data_c_end-oam_slipice_data_c)=(oam_slipice_data_a_end-oam_slipice_data_a))\
	,error\
	,"oam_slipice_data_c mis-sized"

.if	.defined(CLS)
	.export	oam_slipice_data_d, oam_slipice_data_d_end
oam_slipice_data_d:
	.byte	135, slipice_TILE_A, obj_attr::no_flip|obj_attr::color3, 112
	.byte	135, slipice_TILE_B, obj_attr::no_flip|obj_attr::color3, 120
	.byte	135, slipice_TILE_B, obj_attr::h_flip|obj_attr::color3, 128
	.byte	135, slipice_TILE_A, obj_attr::h_flip|obj_attr::color3, 136
oam_slipice_data_d_end:
	.assert	((oam_slipice_data_d_end-oam_slipice_data_d)=(oam_slipice_data_a_end-oam_slipice_data_a))\
	,error\
	,"oam_slipice_data_d mis-sized"
.endif	; CLS
