# Iteration 278: respawn feet behind platforms (local build 148)

Emerging birds previously painted their separate feet sprites over the respawn
platform. A scene using the actual four pad coordinates reproduces 20 incorrect
foot pixels in build 147. Build 148 preserves those platform pixels while
retaining the two exposed foot pixels and their original tint. The screenshots
are archived as `baseline147-spawn.png` and `spawn_preview.png`.

The generated rider/egg remap identifies three feet tiles, currently 11..13.
The build checks their contiguous range and rejects aliases with any other
source tile. The assembly dispatcher sets bit 7 of the existing color argument
only for these three tiles in that bank. The cell renderer preserves opaque
destination pixels when this bit is set; the low bits still select the original
normal or flashing ink. Color zero retains the existing source-color underlay
behavior used by flames. Other birds, riders and normal sprite layering retain
their previous behavior.

Feet always use the special rendering path, including their untinted phase.
Admission charges 40 work units for this path. A private marker in an existing
saved register identifies feet during planning and is removed before a command
is published. The test expansion caught an early attempt that reread the sprite
type through a pointer already reused for cell coordinates; the final code
keeps the marker in the saved register. All extended admission cases now pass.
No SRAM, local stack storage or register saves were added.

Production changes are assembly in the private Joust compositor and candidate
generator, plus generated classification and the compatibility revision. The
existing noncompiled C references mirror the change; original references are
preserved in `docs/reference/native_renderer_build147.c.txt` and
`docs/reference/tint_cell_build147.c.txt`. The all-assembly conversion remains
ongoing. No shared kernel, shared firmware, production services or published
ROM changed. The original Beginner rule that eggs never hatch, including egg
waves, remains untouched as requested.

| Measure | Build 147 | Build 148 |
| --- | ---: | ---: |
| Program bytes | 61272 | 61322 |
| Free application flash | 168 | 118 |
| Game / fixed SRAM | 972 / 1935 | 972 / 1935 |
| RAM tiles | 62 | 62 |
| Available / required stack | 177 / 176 | 177 / 176 |
| Measured peak / untouched stack | 145 / 32 | 145 / 32 |

Validation uses AVR GCC 7.3.0 and the user's current CUEX fork, isolated OpenSSL
build at commit `70a80ad5dff491d4dab2b171fa5c2160883f5085`, executable SHA-256
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
Remote HEAD matches. All runtime tests explicitly use a 16-byte stack guard.

- 61,440 AVR cell comparisons cover the original and clipped modes, all 64
  alignments, both facings, four tint choices, source patterns, mixed/opaque/
  black backdrops, missing and aliased destination slots, guards and r1.
- 130,217 candidate-generator comparisons include 16,384 new feet cases:
  all 256 flag bytes, all 64 alignments, all three feet assets and varied
  command limits. Full command tails, guards, work costs and callback traces
  match the C model, including rejection and wrap behavior.
- 65,575 dispatcher comparisons cover all coordinate byte pairs, command
  counts and changing limits, bank/row/tint arguments, callback ordering,
  scratch guards and r1. The new occlusion flag is checked independently.
- 384 AVR gameplay updates compare all 972 physical RAM bytes plus emulated
  carry against build 147. Portable packed/unpacked parity covers 19,200 frames.
- 9,520 video fields cover all 18 scenes and both audio backends. Source pixels,
  cadence, sync, image holds and compositor deadlines pass. Both backends cover
  all 62 RAM tiles and the real-pad feet scene, including protected player and
  enemy birds, rise offsets, facing and tint phases. Observed maximum preparation
  and composition costs are 75,985 and 98,061 cycles; these are suite observations,
  not exhaustive worst-case guarantees.
- Paired play, late join, both-seat menus/reentry, prediction, attract mode,
  sampled/fallback sound, all 19 synthesized effects, explicit no-SPI boots and
  an offline 62-tile build pass. Physical hardware is untested. Current live TLS
  and end-to-end authenticated scores were not retested; the existing adapter
  limitation remains in the evidence.

`tools/finalize_spawn148.py` audits build 147's immutable manifest, old/current
source provenance, exact changed production inputs, generated tile aliases,
all four unit SRAM dumps, unchanged gameplay sources/map, shared kernel hashes,
final ROM/HEX identity, embedded payload, runtime reports and guard results.
Evidence and source snapshots are in `default/native/iteration278-build148/`;
the manifest/report is `default/native/iteration278-verification.json`.

Latest local ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`38e43e448bf34e5be9b4ac41728a44bbf3d04e7d31d2ff9c71beb7f6438b9242`.
Only this single padded file is needed: packrom `dependency=` includes all
assets/data. Asset and score-sector offsets remain 61952 and 185856, and the
payload is unchanged. Both online peers must use build 148. Nothing was
published; the public ROM remains build 147.
