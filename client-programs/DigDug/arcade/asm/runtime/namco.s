/* Hand-optimized namco.o runtime unit (data + optimized assembly). */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
	.section	.bss.interval_phase,"aw",@nobits
	.type	interval_phase, @object
	.size	interval_phase, 1
interval_phase:
	.zero	1
.include "../asm/optimized/namco.s"
	.text
.global __do_clear_bss
