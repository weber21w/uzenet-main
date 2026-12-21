.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	oam_kt_load_a_star_data, oam_kt_load_a_star_data_end
oam_kt_load_a_star_data:
	.byte	75, chr_title_obj::star+0, obj_attr::no_flip|obj_attr::color0, 192
	.byte	75, chr_title_obj::star+0, obj_attr::h_flip|obj_attr::color0, 200
	.byte	83, chr_title_obj::star+1, obj_attr::no_flip|obj_attr::color0, 184
	.byte	83, chr_title_obj::star+2, obj_attr::no_flip|obj_attr::color0, 192
	.byte	83, chr_title_obj::star+2, obj_attr::h_flip|obj_attr::color0, 200
	.byte	83, chr_title_obj::star+1, obj_attr::h_flip|obj_attr::color0, 208
	.byte	91, chr_title_obj::star+3, obj_attr::no_flip|obj_attr::color0, 184
	.byte	91, chr_title_obj::star+4, obj_attr::no_flip|obj_attr::color0, 192
	.byte	91, chr_title_obj::star+4, obj_attr::h_flip|obj_attr::color0, 200
	.byte	91, chr_title_obj::star+3, obj_attr::h_flip|obj_attr::color0, 208
	.byte	99, chr_title_obj::star+5, obj_attr::no_flip|obj_attr::color0, 184
	.byte	99, chr_title_obj::star+6, obj_attr::no_flip|obj_attr::color0, 192
	.byte	99, chr_title_obj::star+6, obj_attr::h_flip|obj_attr::color0, 200
	.byte	99, chr_title_obj::star+5, obj_attr::h_flip|obj_attr::color0, 208
oam_kt_load_a_star_data_end:

        .export oam_kt_load_a_data
oam_kt_load_a_data:
	.byte	120, chr_title_obj::player_eyes_c+1, obj_attr::color1, 161
	.byte	128, chr_title_obj::player_eyes_c+3, obj_attr::color1, 161
	.byte	121, chr_title_obj::player_eyes_c+0, obj_attr::color1, 150
	.byte	129, chr_title_obj::player_eyes_c+2, obj_attr::color1, 150

	.byte	151, chr_title_obj::fist_right+0, obj_attr::color1, 136
	.byte	159, chr_title_obj::fist_right+1, obj_attr::color1, 144
	.byte	159, chr_title_obj::fist_right+2, obj_attr::color1, 152
	.byte	159, chr_title_obj::fist_right+3, obj_attr::color1, 160

	.byte	128, chr_title_obj::txt+0, obj_attr::color1, 195
	.byte	128, chr_title_obj::txt+1, obj_attr::color1, 203
	.byte	136, chr_title_obj::txt+2, obj_attr::color1, 195
	.byte	144, chr_title_obj::txt+3, obj_attr::color1, 195
	.byte	144, chr_title_obj::txt+4, obj_attr::color1, 203
	.byte	152, chr_title_obj::txt+5, obj_attr::color1, 195
	.byte	152, chr_title_obj::txt+6, obj_attr::color1, 203

	.byte	143, chr_title_obj::fist_edge+0, obj_attr::color0, 144
	.byte	143, chr_title_obj::fist_edge+1, obj_attr::color0, 160
	.byte	143, chr_title_obj::fist_edge+2, obj_attr::color0, 168

	.byte	183, chr_title_obj::pants+0, obj_attr::color0, 136
	.byte	183, chr_title_obj::pants+1, obj_attr::color0, 144
	.byte	183, chr_title_obj::pants+2, obj_attr::color0, 152
	.byte	183, chr_title_obj::pants+3, obj_attr::color0, 160
	.byte	183, chr_title_obj::pants+4, obj_attr::color0, 168

	.byte	123, chr_title_obj::fist_left+4, obj_attr::color0, 136
	.byte	131, chr_title_obj::fist_left+5, obj_attr::color0, 136
	.byte	120, chr_title_obj::fist_left+2, obj_attr::color0, 177
	.byte	128, chr_title_obj::fist_left+3, obj_attr::color0, 177
	.byte	143, chr_title_obj::fist_left+0, obj_attr::color2, 167
	.byte	151, chr_title_obj::fist_left+1, obj_attr::color2, 167

	.byte	39, chr_title_obj::three+0, obj_attr::color0, 184
	.byte	39, chr_title_obj::three+1, obj_attr::color0, 192
	.byte	39, chr_title_obj::three+2, obj_attr::color0, 200
	.byte	47, chr_title_obj::three+3, obj_attr::color0, 184
	.byte	47, chr_title_obj::three+4, obj_attr::color0, 192
	.byte	47, chr_title_obj::three+5, obj_attr::color0, 200
	.byte	55, chr_title_obj::three+7, obj_attr::color0, 184
	.byte	55, chr_title_obj::three+8, obj_attr::color0, 192
	.byte	OAM_LIST_END
