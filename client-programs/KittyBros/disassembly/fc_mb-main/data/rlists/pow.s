.include	"chr.i"
.include	"charmap.i"

; ----------------------------------------------------------------------
; rlist_pow_blocks - pow block frames
	.export	rlist_pow_blocks
rlist_pow_blocks:
	.byte	(2<<4)|(2<<0)
	.byte	' '
	.byte	' '
	.byte	' '
	.byte	' '

	.byte	(2<<4)|(2<<0)
	.byte	chr_bg::pow_top+4
	.byte	chr_bg::pow_top+5
	.byte	chr_bg::pow_bottom+4
	.byte	chr_bg::pow_bottom+5

	.byte	(2<<4)|(2<<0)
	.byte	chr_bg::pow_top+2
	.byte	chr_bg::pow_top+3
	.byte	chr_bg::pow_bottom+2
	.byte	chr_bg::pow_bottom+3

	.byte	(2<<4)|(2<<0)
	.byte	chr_bg::pow_top+0
	.byte	chr_bg::pow_top+1
	.byte	chr_bg::pow_bottom+0
	.byte	chr_bg::pow_bottom+1
