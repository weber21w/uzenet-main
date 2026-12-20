/*
 * Non-scrolling Mode 13 ROM/RAM shared-page anchor.
 *
 * The stock Uzebox linker script places .uze_progmem_origin immediately after
 * the interrupt vectors. This zero-sized input section raises the output
 * location to the next 256-byte boundary without consuming flash.
 */
	.section .uze_progmem_origin,"a",@progbits
	.balign 256
	.global PoolMode13PageAnchor
PoolMode13PageAnchor:
