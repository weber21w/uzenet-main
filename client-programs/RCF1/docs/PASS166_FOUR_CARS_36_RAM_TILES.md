# Pass 166 - four bouncing cars / 36 RAM tiles

Pass 166 keeps the pass 162 scrolling fix, pass 164 HSync cadence correction,
and pass 165 RAM-to-RAM chain fix.

## RAM tile pool

`RCPROAM_VM_RAM_TILES` is raised from 24 to 36. A 16x16 car can touch a 3x3
source-tile rectangle when both fine-X and fine-Y are non-zero. Four disjoint
cars therefore require at most 36 current-frame RAM tiles.

The increase costs exactly 816 bytes of static SRAM in this mode:

- 12 * 64 = 768 bytes of pixel storage
- 12 * 2 = 24 bytes in `ram_tiles_list[]`
- 12 * 2 = 24 bytes in the compact row stream

Starting from the user's measured 2814-byte pass-165 build, the same build
configuration should therefore land near 3630 bytes of static data before any
toolchain-layout differences, leaving about 466 bytes below the ATmega644's
4096-byte SRAM ceiling. The four `TestCar` states are automatic variables, not
additional BSS.

## Four-car compositor

The compositor resets the single RAM-tile pool once per frame, computes the
union of all four current sprite rectangles, and allocates that union in strict
row-major order. This preserves the fast sorted stream builder. Overlapping
cars share the same RAM tile; later cars composite over earlier cars only where
the sprite mask is opaque.

No old sprite positions are retained, restored, or adjusted for camera scroll.
User code updates all four current coordinates before publishing the frame.
