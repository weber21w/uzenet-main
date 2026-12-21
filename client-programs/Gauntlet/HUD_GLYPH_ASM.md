# HUD glyph loading in assembly

HudGlyph now runs in `foreground.S`. Its original C remains in
`tests/reference/hud_glyph.c` for differential checks. Normal and TAS builds
share the assembly; no supported glyph, palette or gameplay rule changes.

IDs 0..19 retain the eight-byte SPI font read, IDs 20..45 retain the flash
A..Z rows shifted left by two with a blank final row, and ID 46 retains
the exact eight percent-sign bytes. Scratch remains at pair_lut[48..55].
The destination retains its byte-truncated slot*4 offset and eight-row,
256-byte cache stride. MonoTile and the four-color pair table are unchanged.

The kernel bulk reader preserves r0, so the slot can survive that SPI call
without saving a register on the stack. Flash rows advance through pointers
instead of reconstructing their addresses. The final expansion tail-calls
MonoTile. The existing font and pair table are exported for assembly access;
there are no table copies in SRAM. The percent bytes move from their private
C literal into the assembly section. SPI protocol, raster and interrupt
settings are unchanged.

The initially considered marker routine remains C: LevelMarker is only
referenced by the stress-test configuration and is absent from the normal
firmware, so converting it would not recover normal-build flash.

## Build and regression results

Normal BL5 flash falls from 60,872 to **60,830 / 61,440 bytes**, recovering
42 bytes and leaving **610 free**. Static SRAM remains **3,881 bytes**,
with the same 215-byte stack reserve. The single-file UZE retains all 114
runtime assets and its 38,704,128-byte size. Removing the percent-copy call
also drops the last linked memcpy_P dependency. UZE SHA-256:
`d5d5715a180d783b6f5ed1b18535698c8cda4f7e49da2317c994fe8287de8a6e`.

`tools/check_hud_glyph.py` passes **65,536 AVR comparisons**. All 47 supported
glyph IDs are checked at every slot byte, including byte-wrapped offsets.
SPI addresses, raw glyph bytes, expansion arguments, pair-encoded pixels
and every byte of the 256-byte scratch area match. A padded flash-font
fixture additionally tests address arithmetic for IDs 47..255; those IDs
remain outside the production HUD's supported set. Padding is test-only,
and is not added to the firmware.

`tools/check_hud_glyph_emulator.py` passes **114 production comparisons**.
All supported glyphs are checked with actual SPI/flash bytes and MonoTile,
including first/last normal slots, percent and safe byte-wrapped slots.
Every byte of the 1,952-byte reserved cache region and 256-byte scratch area
matches independent expected pixels, with no unintended writes. The final
96 bytes of the logical cache address range are live globals; the fixture
respects that boundary and separately checks those globals during ISR-free
calls. The entire 128 KiB SPI image remains unchanged. Return ABI passes.
All **98 ISR-free calls save 14..74 cycles**, averaging **47.31**; sixteen
additional calls retain interrupts. Masking occurs only in the timing
fixture. Its minimum untouched stack guard improves from 200 to 201 bytes,
which is not a whole-game stack bound. The tested fixture matches the final
UZE after undoing its drawing-entry jump and CRC. The complete sprite/HUD
composition comparison also passes all sixteen one/two-player cases.

## Level-nine benchmark

At the user's request, `tools/check_level10_render.py` now defaults to
**level 9**, using one-based `--level` selection. Its historical filename
is retained; use `--level 10` to reproduce earlier level-ten reports.

The before/after 300-update two-player walking/shooting runs match all 52
serialized gameplay fields plus actor/NES/projectile hashes on every
update, and six full SPI snapshots. Both builds record **66 missed frames**;
this pass preserves that existing performance limit. Average measured
update time falls from 188,100.03 to 188,097.61 cycles; maximum is 528,125.
Reports are `build/hud-glyph/level9.json` and
`build/monster-animation/hud-glyph-level9-{before,after}/`.

Update 37's instruction profile is retained in
`build/monster-animation/level9-hot-profile/`, summarized in
`build/hud-glyph/level9-profile.json`. SPI operations, PlayerObstruction,
MoveMask and PlayerSwap are larger foreground targets than glyph loading.
That older instruction profile is incomplete: byte-limited READ_PROFILE
replies omitted addresses from its 128-entry requests. Elapsed timing and
missed-frame measurements were independent of that collection issue.
The collector now uses 64-entry reads and verifies all 32,768 PC addresses.
A complete current-build capture is in
`build/monster-animation/cycle-layout-level9-worst/summary.json`; its recorded
cycles exactly equal the measured 526,418-cycle update. Use that breakdown
instead of percentages from the older partial instruction profile.

The original firmware and sources are in `build/hud-glyph/before/`.
Reports are in `build/hud-glyph/`. Every emulator run reuses
`default/cuzebox.exe`. No full TAS replay or hardware timing certification
was performed for this equivalent conversion. The uzenet.us publication
is unchanged.
