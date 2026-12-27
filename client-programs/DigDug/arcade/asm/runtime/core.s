/* Hand-optimized core.o runtime unit (data tables + optimized assembly). */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
.global	joypadsConnectionStatus
	.section	.bss.joypadsConnectionStatus,"aw",@nobits
	.type	joypadsConnectionStatus, @object
	.size	joypadsConnectionStatus, 1
joypadsConnectionStatus:
	.zero	1
.global	eeprom_format_table
	.section	.progmem.data.eeprom_format_table,"a",@progbits
	.type	eeprom_format_table, @object
	.size	eeprom_format_table, 32
eeprom_format_table:
	.byte	90
	.byte	85
	.byte	1
	.byte	32
	.byte	1
	.byte	1
	.byte	0
	.byte	56
	.byte	8
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
.global	debug_port1
	.section	.rodata.debug_port1,"a",@progbits
	.type	debug_port1, @object
	.size	debug_port1, 2
debug_port1:
	.word	57
.global	debug_port2
	.section	.rodata.debug_port2,"a",@progbits
	.type	debug_port2, @object
	.size	debug_port2, 2
debug_port2:
	.word	58
.global	io_table
	.section	.uzepgmorigin,"a",@progbits
	.type	io_table, @object
	.size	io_table, 50
io_table:
	.word	129
	.word	69
	.word	-163
	.word	4190
	.word	-217
	.word	-11734
	.word	32555
	.word	3105
	.word	-1246
	.word	133
	.word	132
	.word	905
	.word	-29304
	.word	2433
	.word	623
	.word	16964
	.word	71
	.word	325
	.word	-31824
	.word	179
	.word	433
	.word	-18140
	.word	22309
	.word	7562
	.word	907
.include "../asm/optimized/core_sys.s"
	.text
.global __do_copy_data
.global __do_clear_bss
