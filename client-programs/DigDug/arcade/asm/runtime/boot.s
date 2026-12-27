/* Hand-optimized boot.o runtime unit (data + optimized assembly). */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
.include "../asm/optimized/boot.s"
	.section	.progmem.data.ok.2395,"a",@progbits
	.type	ok.2395, @object
	.size	ok.2395, 6
ok.2395:
	.byte	-15
	.byte	-32
	.byte	-20
	.byte	-1
	.byte	-18
	.byte	-22
	.text
