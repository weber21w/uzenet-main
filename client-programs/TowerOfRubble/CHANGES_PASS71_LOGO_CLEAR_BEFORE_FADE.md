# Pass 71: retire the narrow logo frame before fade-out

The corrected 18-step D3thAdd3r sequence ends on valid reverse frame 0, which
contains only a narrow remnant of the logo. Fading out while that frame remained
visible made the intro appear to hang on the remnant.

The EX teardown now replaces every visible VRAM cell with a ROM blank tile
immediately after the animation, waits one complete frame so Mode 3 cannot
retain an in-flight RAM-tile reference, and then performs the palette fade.
This is the safe Mode 3 equivalent of `ClearVram()`; ordinary `ClearVram()`
would point the screen at mutable RAM tile 0 and could reintroduce garbage when
the title preload reuses `ram_tiles[]`.
