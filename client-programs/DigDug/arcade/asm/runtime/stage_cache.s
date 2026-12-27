/* Hand-optimized stage_cache.o runtime unit (data + optimized assembly). */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
.global	arcade_spiram_banks
	.section	.bss.arcade_spiram_banks,"aw",@nobits
	.type	arcade_spiram_banks, @object
	.size	arcade_spiram_banks, 1
arcade_spiram_banks:
	.zero	1
.global	arcade_spiram_ready
	.section	.bss.arcade_spiram_ready,"aw",@nobits
	.type	arcade_spiram_ready, @object
	.size	arcade_spiram_ready, 1
arcade_spiram_ready:
	.zero	1
.global	arcade_cache_lookup
	.section	.bss.arcade_cache_lookup,"aw",@nobits
	.type	arcade_cache_lookup, @object
	.size	arcade_cache_lookup, 1
arcade_cache_lookup:
	.zero	1
.include "../asm/optimized/stage_cache.s"
	.text
.global __do_clear_bss
