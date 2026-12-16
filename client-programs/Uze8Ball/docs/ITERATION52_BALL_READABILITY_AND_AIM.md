# Ball readability and precise joypad aiming

The seven-pixel artwork previously allowed a stripe's belt to cover most of its
face in some poses. Solids had large white number patches, making those two
groups harder to distinguish at gameplay size.

The generated seven-pixel assets now give solids a coloured interior with one
small highlight. Every striped pose retains two white caps around a coloured
belt. The belt still changes orientation while rolling; its visible white area
no longer disappears through foreshortening. The cue ball and eight retain
their existing art. Full-size contours, image bounds, colours, physics and
collision geometry remain intact. The pre-break static rack is regenerated
from the same assets. Preserved eight-pixel legacy art is unchanged.

[Before/after rolling poses](previews/iteration52_ball_comparison.gif) and
[matched solid/stripe pairs](previews/iteration52_ball_identity.png) are host
fixtures rendered through the actual SPI bitmap compositor and ROM assets.
The [AVR aiming capture](previews/iteration52_aim_avr.png) shows the working
cartridge in the emulator.

Left/Right now moves one degree immediately, waits twelve accepted input ticks,
then repeats every four ticks. At 60 Hz this is a 200 ms settling pause and
15 degrees/second, one quarter of the earlier held speed. Releasing and tapping
again gives another immediate one-degree adjustment. Reversing direction also
responds immediately. Holding B restores a one-degree-per-tick fast sweep; the
aiming HUD displays `B FAST`. Up/Down power controls are unchanged.

The repeat counter advances only with confirmed gameplay input. Transport waits
do not consume its delay, and the counter is included in the peer state hash.
It resets outside aiming, including pause and rack transitions. The saved resume
state now uses one byte, keeping the repeat counter within the existing SRAM
budget without reducing the stack or its guard.

## Validation

- `sh tools/run_host_tests.sh`: passes, including tap/hold/release/reversal,
  angle wrap, conflicting directions, fast modifier and existing gameplay tests.
- `sh tools/run_uzenet_tests.sh`: passes, including the new repeat controls in
  confirmed input exchanges and frozen state during missing/corrupt grants.
- `sh tools/run_bitmap_tests.sh`: passes. Both hidden buffers still match the
  independent full-frame pixel oracle, including dirty restoration and swaps.
- `tools/test_ball_identity.py`: all 420 solid/stripe poses and position offsets
  retain their group signature and paired hue. Every stripe has at least ten
  white pixels and five coloured pixels inside its contour; solids have twenty
  coloured pixels and one white highlight.
- `tools/test_joypad_aim_emulator.py`: five independent one-degree taps pass in
  the actual AVR. Over 120 video fields, ordinary held aim turns 28 degrees and
  B-modified aim turns 119 degrees. A controller-driven test shot settles. The
  64-byte static-data guard and sixteen-byte main-stack margin watch receive
  zero writes. All observations are read-only; no game-state writes are used.

This revision has a local AVR smoke test and host network tests. It has not yet
had a fresh two-copy full match on uzenet.us or physical hardware validation.
The published build-5 race-to-three report remains evidence for that earlier
cartridge. Test receipts are [host checks](validation/iteration52_units.json)
and [AVR controls](validation/iteration52_emulator.json).

## Cartridge

`make -C default uzenet` builds one 61,992-byte padded `Uze8Ball.uze` containing
the 40-byte dependency manifest via `packrom dependency=`. Only this `.uze`
is required on the SD card. The cartridge requires 128 KiB SPI RAM.

The online build uses 59,326 program bytes and 3,263 static SRAM bytes. Static
data ends at `0x0dbf`, leaving 65 bytes before the reserved palette, with a
400-byte main-stack region. The 64-byte guard still fits.

Tested SHA-256:
`57928313b3e57fc5d880f8eb51ff3a8912ac9125bc64408494c738dd8e158afb`.
