.include	"sys/cpu.i"
.include	"sys/ppu.i"

.include	"chr.i"

cutscene_oam_shellcreeper_a:
	.byte	72, chr_obj::shellcreeper+0, obj_attr::color1, 56
	.byte	72, chr_obj::shellcreeper+1, obj_attr::color1, 64
	.byte	80, chr_obj::shellcreeper+2, obj_attr::color1, 56
	.byte	80, chr_obj::shellcreeper+3, obj_attr::color1, 64

cutscene_oam_shellcreeper_b:
	.byte	72, chr_obj::shellcreeper+4, obj_attr::color1, 56
	.byte	72, chr_obj::shellcreeper+5, obj_attr::color1, 64
	.byte	80, chr_obj::shellcreeper+6, obj_attr::color1, 56
	.byte	80, chr_obj::shellcreeper+7, obj_attr::color1, 64

cutscene_oam_shellcreeper_c:
	.byte	72, chr_obj::shellcreeper+0, obj_attr::color1, 56
	.byte	72, chr_obj::shellcreeper+1, obj_attr::color1, 64
	.byte	80, chr_obj::shellcreeper+8, obj_attr::color1, 56
	.byte	80, chr_obj::shellcreeper+9, obj_attr::color1, 64

cutscene_oam_shellcreeper_d:
	.byte	72, chr_obj::shellcreeper+10, obj_attr::color1, 184
	.byte	72, chr_obj::shellcreeper+11, obj_attr::color1, 192
	.byte	80, chr_obj::shellcreeper+12, obj_attr::color1, 184
	.byte	80, chr_obj::shellcreeper+13, obj_attr::color1, 192

cutscene_oam_shellcreeper_e:
	.byte	72, chr_obj::shellcreeper+14, obj_attr::color1, 184
	.byte	72, chr_obj::shellcreeper+15, obj_attr::color1, 192
	.byte	80, chr_obj::shellcreeper+16, obj_attr::color1, 184
	.byte	80, chr_obj::shellcreeper+17, obj_attr::color1, 192

cutscene_oam_sidestepper_a:
	.byte	72, chr_obj::sidestepper+0, obj_attr::color2, 56
	.byte	72, chr_obj::sidestepper+1, obj_attr::color2, 64
	.byte	80, chr_obj::sidestepper+2, obj_attr::color2, 56
	.byte	80, chr_obj::sidestepper+3, obj_attr::color2, 64

cutscene_oam_sidestepper_b:
	.byte	72, chr_obj::sidestepper_b+0, obj_attr::color2, 56
	.byte	72, chr_obj::sidestepper+4, obj_attr::color2, 64
	.byte	80, chr_obj::sidestepper+5, obj_attr::color2, 56
	.byte	80, chr_obj::sidestepper+6, obj_attr::color2, 64

cutscene_oam_sidestepper_c:
	.byte	72, chr_obj::sidestepper+7, obj_attr::color2, 56
	.byte	72, chr_obj::sidestepper+8, obj_attr::color2, 64
	.byte	80, chr_obj::sidestepper+9, obj_attr::color2, 56
	.byte	80, chr_obj::sidestepper+10, obj_attr::color2, 64

cutscene_oam_sidestepper_d:
	.byte	72, chr_obj::sidestepper_agro+0, obj_attr::color2, 176
	.byte	72, chr_obj::sidestepper_agro+1, obj_attr::color2, 184
	.byte	80, chr_obj::sidestepper_agro+2, obj_attr::color2, 176
	.byte	80, chr_obj::sidestepper_agro+3, obj_attr::color2, 184

cutscene_oam_sidestepper_e:
	.byte	72, chr_obj::sidestepper_agro+4, obj_attr::color2, 176
	.byte	72, chr_obj::sidestepper_agro+5, obj_attr::color2, 184
	.byte	80, chr_obj::sidestepper_agro+6, obj_attr::color2, 176
	.byte	80, chr_obj::sidestepper_agro+7, obj_attr::color2, 184

cutscene_oam_sidestepper_f:
	.byte	72, chr_obj::sidestepper_agro+0, obj_attr::color2, 176
	.byte	72, chr_obj::sidestepper_agro+1, obj_attr::color2, 184
	.byte	80, chr_obj::sidestepper_agro+8, obj_attr::color2, 176
	.byte	80, chr_obj::sidestepper_agro+9, obj_attr::color2, 184

cutscene_oam_fighterfly_a:
	.byte	72, chr_obj::fighterfly+0, obj_attr::color0, 56
	.byte	72, chr_obj::fighterfly+1, obj_attr::color0, 64
	.byte	80, chr_obj::fighterfly+2, obj_attr::color0, 56
	.byte	80, chr_obj::fighterfly+3, obj_attr::color0, 64

cutscene_oam_fighterfly_b:
	.byte	72, chr_obj::fighterfly+4, obj_attr::color0, 56
	.byte	72, chr_obj::fighterfly+5, obj_attr::color0, 64
	.byte	80, chr_obj::fighterfly+6, obj_attr::color0, 56
	.byte	80, chr_obj::fighterfly+7, obj_attr::color0, 64

cutscene_oam_fighterfly_c:
	.byte	72, chr_obj::fighterfly+8, obj_attr::color0, 56
	.byte	72, chr_obj::fighterfly+9, obj_attr::color0, 64
	.byte	80, chr_obj::fighterfly+10, obj_attr::color0, 56
	.byte	80, chr_obj::fighterfly+11, obj_attr::color0, 64

cutscene_oam_fighterfly_d:
	.byte	72, chr_obj::fighterfly+12, obj_attr::color0, 176
	.byte	72, chr_obj::fighterfly+13, obj_attr::color0, 184
	.byte	80, chr_obj::fighterfly+14, obj_attr::color0, 176
	.byte	80, chr_obj::fighterfly+15, obj_attr::color0, 184

cutscene_oam_fighterfly_e:
	.byte	72, chr_obj::fighterfly+16, obj_attr::color0, 176
	.byte	72, chr_obj::fighterfly+17, obj_attr::color0, 184
	.byte	80, chr_obj::fighterfly+18, obj_attr::color0, 176
	.byte	80, chr_obj::fighterfly+19, obj_attr::color0, 184

cutscene_oam_slipice_a:
	.byte	72, chr_obj::slipice+0, obj_attr::color3, 56
	.byte	72, chr_obj::slipice+1, obj_attr::color3, 64
	.byte	80, chr_obj::slipice+2, obj_attr::color3, 56
	.byte	80, chr_obj::slipice+3, obj_attr::color3, 64

cutscene_oam_slipice_b:
	.byte	72, chr_obj::slipice+4, obj_attr::color3, 56
	.byte	72, chr_obj::slipice+5, obj_attr::color3, 64
	.byte	80, chr_obj::slipice+6, obj_attr::color3, 56
	.byte	80, chr_obj::slipice+7, obj_attr::color3, 64

cutscene_oam_slipice_c:
	.byte	72, chr_obj::slipice+8, obj_attr::color3, 56
	.byte	72, chr_obj::slipice+9, obj_attr::color3, 64
	.byte	80, chr_obj::slipice+10, obj_attr::color3, 56
	.byte	80, chr_obj::slipice+11, obj_attr::color3, 64

cutscene_oam_slipice_d:
	.byte	72, chr_obj::slipice+0, obj_attr::color3, 176
	.byte	72, chr_obj::slipice+1, obj_attr::color3, 184
	.byte	80, chr_obj::slipice+2, obj_attr::color3, 176
	.byte	80, chr_obj::slipice+3, obj_attr::color3, 184

cutscene_oam_slipice_e:
	.byte	72, chr_obj::slipice+4, obj_attr::color3, 176
	.byte	72, chr_obj::slipice+5, obj_attr::color3, 184
	.byte	80, chr_obj::slipice+6, obj_attr::color3, 176
	.byte	80, chr_obj::slipice+7, obj_attr::color3, 184

cutscene_oam_slipice_f:
	.byte	72, chr_obj::slipice+8, obj_attr::color3, 176
	.byte	72, chr_obj::slipice+9, obj_attr::color3, 184
	.byte	80, chr_obj::slipice+10, obj_attr::color3, 176
	.byte	80, chr_obj::slipice+11, obj_attr::color3, 184

	.export	cutscene_oam_tbl
cutscene_oam_tbl:
cutscene_oam_tbl_shellcreeper:
	.addr	cutscene_oam_shellcreeper_a
	.addr	cutscene_oam_shellcreeper_b
	.addr	cutscene_oam_shellcreeper_c

cutscene_oam_tbl_shellcreeper_agro:
	.addr	cutscene_oam_shellcreeper_d
	.addr	cutscene_oam_shellcreeper_e

cutscene_oam_tbl_sidestepper:
	.addr	cutscene_oam_sidestepper_a
	.addr	cutscene_oam_sidestepper_b
	.addr	cutscene_oam_sidestepper_c

cutscene_oam_tbl_sidestepper_agro:
	.addr	cutscene_oam_sidestepper_d
	.addr	cutscene_oam_sidestepper_e
	.addr	cutscene_oam_sidestepper_f

cutscene_oam_tbl_fighterfly:
	.addr	cutscene_oam_fighterfly_a
	.addr	cutscene_oam_fighterfly_b
	.addr	cutscene_oam_fighterfly_c

cutscene_oam_tbl_fighterfly_agro:
	.addr	cutscene_oam_fighterfly_d
	.addr	cutscene_oam_fighterfly_e

cutscene_oam_tbl_slipice:
	.addr	cutscene_oam_slipice_a
	.addr	cutscene_oam_slipice_b
	.addr	cutscene_oam_slipice_c

cutscene_oam_tbl_slipice_agro:
	.addr	cutscene_oam_slipice_d
	.addr	cutscene_oam_slipice_e
	.addr	cutscene_oam_slipice_f
cutscene_oam_tbl_end:

	.export	cutscene_actor_ani_base_tbl
cutscene_actor_ani_base_tbl:
	.byte	6
	.byte	<((cutscene_oam_tbl_shellcreeper-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_shellcreeper_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*52)

	.byte	6
	.byte	<((cutscene_oam_tbl_sidestepper-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_sidestepper_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*52)

	.byte	10
	.byte	<((cutscene_oam_tbl_fighterfly-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_fighterfly_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*52)

	.byte	6
	.byte	<((cutscene_oam_tbl_slipice-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_slipice_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*52)

	.export	cutscene_actor_ani_agro_tbl
cutscene_actor_ani_agro_tbl:
	.byte	13
	.byte	<((cutscene_oam_tbl_shellcreeper_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_sidestepper-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*48)

	.byte	6
	.byte	<((cutscene_oam_tbl_sidestepper_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_fighterfly-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*48)

	.byte	10
	.byte	<((cutscene_oam_tbl_fighterfly_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_slipice-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*48)

	.byte	6
	.byte	<((cutscene_oam_tbl_slipice_agro-cutscene_oam_tbl)/WORD_SIZE)
	.byte	<((cutscene_oam_tbl_end-cutscene_oam_tbl)/WORD_SIZE)
	.byte	(OBJ_SIZE*48)
