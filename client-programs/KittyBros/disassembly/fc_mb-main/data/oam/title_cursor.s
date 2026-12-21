.include	"sys/ppu.i"

.include	"const.i"
.include	"chr.i"

; ----------------------------------------------------------------------
; oam_title_cursor - title cursor initial properties
	.export	oam_title_cursor, oam_title_cursor_end
oam_title_cursor:
	.byte	OAM_INIT_SCANLINE, chr_obj::cursor, obj_attr::color0, 56
oam_title_cursor_end:
