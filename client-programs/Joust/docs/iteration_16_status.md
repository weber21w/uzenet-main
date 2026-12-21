# Iteration 16 status

This pass replaces the remaining display-side ES no-ops with RAM-side translations for the lava sparkle, flame, and platform dissolve event sequences.

## Added

- ES `$01-$04` lava sparkle state machine:
	- random clamped sprite position byte at pointer+3
	- forward frame step
	- reverse frame step
	- random restart delay after cancellation
- Exact lava sparkle pointer LUTs for `$1FB2`, `$1FC9`, `$1FCD`, `$1FDF`, `$1FE3`.
- ES `$05-$06` flame animation writes into the same display-list bytes used by the original.
- Flame top/bottom graphics low-byte LUTs.
- Full platform dissolve/shake sequences:
	- platform 4: `$1C-$2C`
	- platforms 5/6: `$2D-$3D`
	- platform 0: `$3E-$4E`
- Per-platform two-particle dissolve initialization, motion, animation-frame advance, and cleanup.
- Buzzard-bait warning delay/text ES `$12-$13`.

## Still stubbed / later

- Actual MARIA display output is still stubbed. These routines now update the intended RAM/display-list bytes so a later renderer or 7800/Uzebox backend can consume them.
- The generated sprite graphics data themselves are still represented by low-byte identifiers, not converted art assets.
