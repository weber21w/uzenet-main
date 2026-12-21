.include	"sys/ppu.i"

.include	"chr_ext.i"

.segment	"PRG_OSHIRASE_CODE"

; ----------------------------------------------------------------------
; oam_name_reg - player sprite for name registration screen
	.export	oam_name_reg, oam_name_reg_end
oam_name_reg:
	.byte	63, chr_title_obj::player_a+18, obj_attr::color1, 36
	.byte	63, chr_title_obj::player_a+19, obj_attr::color1, 44
	.byte	71, chr_title_obj::player_a+20, obj_attr::color1, 36
	.byte	71, chr_title_obj::player_a+21, obj_attr::color1, 44
	.byte	79, chr_title_obj::player_a+22, obj_attr::color1, 36
	.byte	79, chr_title_obj::player_a+23, obj_attr::color1, 44
oam_name_reg_end:
