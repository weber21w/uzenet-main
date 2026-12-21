# Pause menu selection redraw

Previously each BACK/QUIT change cleared all 128 rows of the displayed buffer
and repainted the whole pause menu. The viewer could see the clear before the
labels returned. Initial entry still clears the menu buffer while preserving
the other framebuffer for resume. Subsequent selection changes use menuDirty=3
and update only the two choice labels: ten writes, 80 bytes, versus 13,696 bytes
of clear plus all labels. The PAUSED heading and other rows are untouched.
No framebuffer swap occurs when changing choice. The online pause handler
recognizes both the initial draw and this smaller update.

Menu row addresses are explicitly 16-bit because both framebuffers fit below
32768. The existing 40-byte input adapter is relocated into unused space before
the aligned mixer tables to keep the ROM within budget; its instructions are
unchanged. This build uses 61,426/61,440 flash bytes, 3,601 static SRAM bytes,
and 131,016 bytes of reserved SPI RAM with the user's current artwork.

Normal builds now pack the four ending text PNG halves as persistent inputs.
`tools/build_ending_text.py --generate` is the explicit source-font regeneration
command and overwrites those ending-text PNGs. No graphics import or source-font
regeneration was run for this menu fix. All 97 existing PNG files in
`resources/gfx` were backed up and their SHA-256 hashes remain unchanged.

The focused redraw test exercises both buffers, three camera anchors and
twelve choice changes. It checks exact write addresses/counts, preserved pixels,
and no presentation on a selection change. Native AVR captures also exercise
opening the menu, choosing QUIT, returning to BACK, and resuming, with unchanged
canonical gameplay state throughout the pause. Evidence is in
`build/pause-menu-redraw`. The preceding ROM and PNG backup are in
`build/pause-menu-flicker-before`. This is a local revision, not published, and
does not claim a full gameplay or network regression.

## Death bells during cleanup pause (30 October 2026)

A later local correction freezes the death-bell scheduler during Back/Quit.
`AudioAdvance` previously ran before frontend processing on every elapsed video
field, so the bell continued to schedule chimes while the goblin and corpse
were frozen. The published build 21 reproduced two extra chimes during a
120-field pause: a seven-field delay with five remaining rings became a
59-field delay with three remaining rings.

The main loop now processes local pause input before advancing the bell and
checks the shared canonical pause state. Both pause owners and the held-button
resume gate preserve the countdown and remaining ring count; the same gate
applies to synchronized online pause. Resume continues the remaining delay.
An already playing bell finishes its tail, while music and audio refilling
continue. Quit retains the existing cancellation behavior. Normal eight-chime
timing is unchanged.

The regression uses the real AVR main loop with a headless opponent and an
approaching goblin, exercises both pause owners, resume and Quit, and checks
that the active bell finishes without a replacement and music keeps advancing.
Evidence is collected in `build/pause-bell-summary.json`; the negative control
is `build/pause-bell-negative/results.json` and the corrected native run is
`build/pause-bell-native/results.json`. The change uses eight flash bytes,
bringing the application to 61,440 / 61,440, with static SRAM and SPI allocations
unchanged. Artwork and packed audio are unchanged. This correction is local
and follows published build 21.

## Assembly follow-up and workspace cleanup (31 October 2026)

The pause gate now lives in `AudioAdvance` itself, after its zero-countdown
early return. It preserves the same owner/release-gate behavior and saves the
main loop's eight-byte gate. The 1..8-ring interval selector is shorter;
`LDI` preserves the comparison flags used to select 77, 83 or 86 fields.
The C reference checks the same shared pause state.

Two existing row-bound helpers also lose one instruction: the range result
uses `MOVW`, and the signed upper clamp compares directly against 214.
These changes keep the mixer planes at their original addresses, fit the
pre-mixer alignment area, and reduce total flash to 61,432 / 61,440 bytes.
Static SRAM remains 3,603 bytes; SPI reservations remain 130,986 bytes.

All 38,912 sequential row-preparation comparisons match the previous ROM,
with 49,092 fewer modeled CPU clocks in that workload. This is a small helper
saving, not a whole-frame speed claim. Bell checks cover 5,376 active and
43,008 paused cases. Native Back/Quit, both pause owners, both audio effects
lanes, 24 effect references, online pause and 18/17-clock SPI checks pass.
The clean target followed by a full rebuild produces the identical ROM.

`make clean` now removes reproducible intermediates while preserving the ROM,
symbols and source assets. Normal builds discard stale object indices left
by older source lists/options. Historical README notes are retained in
`development-history.md`; the root README describes the current controls and
build. Frozen evidence is under `build/cleanup-20261031/`.
