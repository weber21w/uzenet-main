.include	"sys/ppu.i"

.include	"const.i"
.include	"chr_ext.i"

.segment	"PRG_OWARI_2_CODE"

; ----------------------------------------------------------------------
	.export	kt_owari_oam_list
kt_owari_oam_list:
	.byte	138, chr_cge_obj::actors+81, obj_attr::no_flip|obj_attr::color1, 136
	.byte	138, chr_cge_obj::actors+82, obj_attr::no_flip|obj_attr::color1, 144
	.byte	138, chr_cge_obj::actors+83, obj_attr::no_flip|obj_attr::color1, 152
	.byte	146, chr_cge_obj::actors+84, obj_attr::no_flip|obj_attr::color1, 136
	.byte	146, chr_cge_obj::actors+85, obj_attr::no_flip|obj_attr::color1, 144
	.byte	146, chr_cge_obj::actors+86, obj_attr::no_flip|obj_attr::color1, 152
	.byte	154, chr_cge_obj::blank, obj_attr::no_flip|obj_attr::color1, 136
	.byte	154, chr_cge_obj::actors+87, obj_attr::no_flip|obj_attr::color1, 144
	.byte	154, chr_cge_obj::actors+88, obj_attr::no_flip|obj_attr::color1, 152
	.byte	138, chr_cge_obj::actors+81, obj_attr::no_flip|obj_attr::color0, 96
	.byte	138, chr_cge_obj::actors+82, obj_attr::no_flip|obj_attr::color0, 104
	.byte	138, chr_cge_obj::actors+83, obj_attr::no_flip|obj_attr::color0, 112
	.byte	146, chr_cge_obj::actors+84, obj_attr::no_flip|obj_attr::color0, 96
	.byte	146, chr_cge_obj::actors+85, obj_attr::no_flip|obj_attr::color0, 104
	.byte	146, chr_cge_obj::actors+86, obj_attr::no_flip|obj_attr::color0, 112
	.byte	154, chr_cge_obj::unk, obj_attr::no_flip|obj_attr::color0, 96
	.byte	154, chr_cge_obj::actors+87, obj_attr::no_flip|obj_attr::color0, 104
	.byte	154, chr_cge_obj::actors+88, obj_attr::no_flip|obj_attr::color0, 112
	.byte	202, chr_cge_obj::actors+113, obj_attr::h_flip|obj_attr::color1, 216
	.byte	202, chr_cge_obj::actors+112, obj_attr::h_flip|obj_attr::color1, 224
	.byte	202, chr_cge_obj::actors+111, obj_attr::h_flip|obj_attr::color1, 232
	.byte	210, chr_cge_obj::actors+116, obj_attr::h_flip|obj_attr::color1, 216
	.byte	210, chr_cge_obj::actors+115, obj_attr::h_flip|obj_attr::color1, 224
	.byte	210, chr_cge_obj::actors+114, obj_attr::h_flip|obj_attr::color1, 232
	.byte	218, chr_cge_obj::actors+102, obj_attr::h_flip|obj_attr::color1, 216
	.byte	218, chr_cge_obj::unk, obj_attr::h_flip|obj_attr::color1, 224
	.byte	218, chr_cge_obj::unk, obj_attr::h_flip|obj_attr::color1, 232
	.byte	202, chr_cge_obj::actors+113, obj_attr::h_flip|obj_attr::color0, 24
	.byte	202, chr_cge_obj::actors+112, obj_attr::h_flip|obj_attr::color0, 32
	.byte	202, chr_cge_obj::actors+111, obj_attr::h_flip|obj_attr::color0, 40
	.byte	210, chr_cge_obj::actors+116, obj_attr::h_flip|obj_attr::color0, 24
	.byte	210, chr_cge_obj::actors+115, obj_attr::h_flip|obj_attr::color0, 32
	.byte	210, chr_cge_obj::actors+114, obj_attr::h_flip|obj_attr::color0, 40
	.byte	218, chr_cge_obj::actors+102, obj_attr::h_flip|obj_attr::color0, 24
	.byte	218, chr_cge_obj::unk, obj_attr::h_flip|obj_attr::color0, 32
	.byte	218, chr_cge_obj::unk, obj_attr::h_flip|obj_attr::color0, 40
	.byte	170, chr_cge_obj::actors+151, obj_attr::no_flip|obj_attr::color1, 64
	.byte	170, chr_cge_obj::actors+152, obj_attr::no_flip|obj_attr::color1, 72
	.byte	170, chr_cge_obj::blank, obj_attr::no_flip|obj_attr::color1, 80
	.byte	178, chr_cge_obj::actors+153, obj_attr::no_flip|obj_attr::color1, 64
	.byte	178, chr_cge_obj::actors+159, obj_attr::no_flip|obj_attr::color1, 72
	.byte	178, chr_cge_obj::actors+160, obj_attr::no_flip|obj_attr::color1, 80
	.byte	186, chr_cge_obj::actors+161, obj_attr::no_flip|obj_attr::color1, 64
	.byte	186, chr_cge_obj::actors+162, obj_attr::no_flip|obj_attr::color1, 72
	.byte	186, chr_cge_obj::blank, obj_attr::no_flip|obj_attr::color1, 80
	.byte	170, chr_cge_obj::actors+151, obj_attr::no_flip|obj_attr::color0, 160
	.byte	170, chr_cge_obj::actors+152, obj_attr::no_flip|obj_attr::color0, 168
	.byte	170, chr_cge_obj::blank, obj_attr::no_flip|obj_attr::color0, 176
	.byte	178, chr_cge_obj::actors+153, obj_attr::no_flip|obj_attr::color0, 160
	.byte	178, chr_cge_obj::actors+159, obj_attr::no_flip|obj_attr::color0, 168
	.byte	178, chr_cge_obj::actors+160, obj_attr::no_flip|obj_attr::color0, 176
	.byte	186, chr_cge_obj::actors+161, obj_attr::no_flip|obj_attr::color0, 160
	.byte	186, chr_cge_obj::actors+162, obj_attr::no_flip|obj_attr::color0, 168
	.byte	186, chr_cge_obj::blank, obj_attr::no_flip|obj_attr::color0, 176
	.byte	OAM_LIST_END
