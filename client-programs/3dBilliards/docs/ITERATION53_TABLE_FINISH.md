# Walnut table finish

The SPI bitmap table replaces the bright yellow rail bands with darker walnut
woodwork, restrained grain, smaller ivory diamonds and cloth-covered green
cushion lips. Mirrored bottom and right rail tiles keep the cushion highlights
and shadows facing the playing area on every side. Arbitrary bright specks on
the felt are removed, leaving a cleaner surface behind the balls and aim guide.

The original black well masks, leather liners, jaw/felt transitions and playing
surface footprint are retained. The wood surrounding each pocket picks up the
matching rail finish. Ball colours, white stripe caps, outlines and the HUD
background palette remain unchanged. The darker rail tones also apply to the
cue's existing wood pixels. Physics and pocket coordinates are unchanged.

The [racked comparison](previews/iteration53_table_racked_comparison.png) and
[empty-table comparison](previews/iteration53_table_empty_comparison.png) are
host fixtures using the actual ROM tiles, palette and SPI compositor. The
[AVR capture](previews/iteration53_table_avr.png) shows the working cartridge.

## Rendering and validation

`tools/gen_spi_table_art.py` generates the new base tiles from the preserved
original table branch. It changes wood pixels around the pocket assemblies and
verifies that every tile retains its original black mask. Four extra tiles
supply mirrored bottom/right rails and diamond variants. Legacy Mode 13 builds
retain their previous table artwork and palette.

The compositor follows the same tile path and keeps its existing solid-felt
fast path. No additional drawing pass, SRAM allocation or per-frame processing
is introduced. The new palette is shared by the SPI renderer and host preview
to prevent the two from drifting apart.

The following checks pass:

- Host gameplay, rules, collision, audio, ball art and joypad aiming suites.
- Pocket-geometry tests built with both legacy and production SPI table art.
- Network framing, retries, confirmed controls, state checks and packaging.
- Both bitmap buffers match the independent complete-frame pixel oracle,
  including restoration beneath all sixteen balls and interrupted SPI retries.
- A rendered before/after comparison checks all 18,432 table pixels: black
  well masks and cloth footprint are unchanged, as are ball palette entries.
- The actual AVR passes five independent one-degree taps and the slow/fast
  aiming checks. Its controller-driven test shot settles without writing to
  the 64-byte static guard or sixteen-byte main-stack margin watch.

Receipts: [art comparison](validation/iteration53_art.json),
[host/build checks](validation/iteration53_units.json), and
[AVR controls](validation/iteration53_emulator.json).

For future recording analysis, pass
`--palette-json docs/validation/iteration53_palette.json` to
`tools/analyze_bitmap_video.py`. The resulting report records its palette;
`tools/review_pocket_video.py` uses that recorded palette for contact sheets.
The default remains the original palette for historical recordings.

This local revision has not yet completed a fresh two-copy full match on
uzenet.us or physical hardware validation. The published build-5 reports remain
evidence for their original cartridge.

## Cartridge

The online cartridge remains one 61,992-byte padded `.uze`, including its
40-byte dependency manifest through `packrom dependency=`. Copy only the `.uze`
to the SD card. It requires 128 KiB SPI RAM.

Program size is 59,326 bytes; static SRAM is 3,263 bytes. Static data ends at
`0x0dbf`, leaving 65 bytes before the reserved palette, including the 64-byte
guard. The main-stack region remains 400 bytes.

Tested SHA-256:
`b9f534020760913ba798177732d63dc10b05c7219db36b8a3f28d9b65ce38226`.
