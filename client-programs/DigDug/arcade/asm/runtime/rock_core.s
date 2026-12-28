/* Compiler-emitted assembly baseline, not a hand optimization.
 * Original source: ../rock_core.c; SHA256 08565b2d4f7a35070c777cc748c5650c39f45cf6ccde49e772a0a70c3019c3c0.
 * Maintained assembly input for the assembly-only game target.
 */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
.global	arcade_rocks
	.section	.bss.arcade_rocks,"aw",@nobits
	.type	arcade_rocks, @object
	.size	arcade_rocks, 18
arcade_rocks:
	.zero	18
.global	arcade_rock_popup
	.section	.bss.arcade_rock_popup,"aw",@nobits
	.type	arcade_rock_popup, @object
	.size	arcade_rock_popup, 3
arcade_rock_popup:
	.zero	3
/* Hand replacement: ../optimized/rock_access.s (ArcadeRockY). */
/* Hand replacement: ../optimized/rock_access.s (ArcadeRockFlags). */
/* Hand replacement: ../optimized/rock_access.s (ArcadeRockX). */
/* Hand replacement: ../optimized/rock_access.s (ArcadeRockHit). */
/* Hand replacement: ../optimized/rock_access.s (ArcadeRockTimer). */
/* Hand replacement: ../optimized/rock_access.s (ArcadeRockSprite). */
.include "../asm/optimized/rock_core.s"
	.text
.Letext0:
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
