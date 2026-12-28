# Pass93 update

The historical score comparison below is superseded for quantities, full labels
and occupation reveal: Pass92 adds original resource/health/cash descriptions;
Pass93 adds the base-then-multiplied sequence and separate acknowledgments.
Pass93 also restores every HGR byte of all eleven static Learn/points/occupation
explanation pages. Other dynamic geometry and progressive print timing remain
adaptations. See [PRESENTATION_POLISH.md](PRESENTATION_POLISH.md) for scope.

# Apple II / Uzebox visual comparison

This is the historical Pass 90 comparison, before the
[Pass 91 section/color corrections](UI_STYLE_AUDIT.md). Use the newer audit for
current menu foreground/background modes and intended colors. The older trail
pair catches different daily drawing phases and must not be treated as a
matching date/food checkpoint.

This audit compares actual output of the unmodified BizHawk 1.10 Virtu Apple II
core with CUzeBox running the published single-file release. Open the offline
[comparison gallery](../tests/results/visual_comparison/index.html) for paired
screens and an adjustable opacity overlay. Individual comparison PNGs and
`manifest.json` are in the same directory.

ROM SHA256: `71a61478249e120590aa26d5f9768fbd604e8594641b504892c0c6cf3cc345af`.
No game code, packaging, timing or release binary changes were made for this
audit.

The six scenes cover the title menu, first travel day, wet-ford result, Fort
Laramie picture, Willamette Valley arrival picture and final score. They
demonstrate recognizable original artwork and matching sampled game values,
but **the port is not visually pixel-identical to the Apple II emulator**.

| Scene | Observation |
| --- | --- |
| Title | Original title/letter forms and menu structure are recognizable. The port replaces the sound toggle with Options and adds controller instructions. Artifact colors and the flourish's appearance differ. |
| Travel drawing | Daily drawing phases and some displayed values differ between these frames. Apple II ground appears solid green; native ground has prominent vertical black gaps. This pair does not establish a matching date/food checkpoint. |
| Wet ford | Both display the same wet-supplies/one-day-loss outcome. Apple II overlays a two-line dialog on the crossing picture; native uses a single-line message between decorative flourishes. |
| Fort Laramie | Same picture, April 29 date and continue prompt. Native output has conspicuous vertical patterning in grass/sky and different RGB colors. Existing independent byte checks cover all 6400 original artwork bytes above row 160; that does not imply identical final RGB output. |
| Arrival drawing | Same Willamette Valley landscape. The original capture precedes caption drawing. Pass 91's completed captures establish that the native caption also had the wrong text mode on its white band; that defect is corrected there. Compare artwork above row 160 in this historical pair. |
| Score | Both total 1798 with matching component point values. Native labels are shorter and omit original quantity/unit/health descriptions; it adds a separate occupation-multiplier line and positions the total differently. |

The large color/pattern difference is broader than the already documented
cross-byte adjacency approximation. The existing 0.55%–2.76% figures compare the
AVR renderer with the project's approximate host renderer, **not** final Virtu
RGB output. They must not be quoted as the size of the Apple II visual mismatch.
This audit observes output differences; it does not establish a complete
electrical/video-filter explanation or select a renderer redesign.

Menu text also needs a separate styling audit. The sampled title menu keeps
white lettering on black, but native glyphs show more conspicuous green/purple
artifact fringes, and the original blue flourishes appear lighter and striped.
Both source and port can show colored fringes; eliminating every colored text
pixel would not establish authenticity. There is also a definite inverse-style
mismatch on the final score page: the original heading is black on a white band,
while the port draws white on black. Native text routines already accept an
inverse flag (`ui/oregon_ui.c`); the score heading is currently emitted through
the ordinary `print_P` path in `raft_stage.c`. Foreground/background and inverse
regions should be checked per screen independently of renderer color calibration.
These observations do not certify all menu, store or information-screen colors.

## Capture provenance and limits

- Apple II uses the locally supplied original disks, firmware and keyboard
  movie, with verified hashes and an unmodified core. The title movie stops
  before selecting Travel. Fort Laramie preserves the TAS through frame 13096,
  answers Y/Return and holds the picture. The river movie preserves the existing
  original wet-ford scenario through frame 7263 and withholds subsequent input.
  No original RAM, RNG or code patches are used.
- Native title and trail images are fresh captures. The trail starts from one
  explicitly labeled original departure checkpoint, then advances through normal
  gameplay. The other native images come from the existing current-ROM continuous
  route/rare-river tests, whose ROM checksums are checked when building the gallery.
- Original video is 560×384. Native screenshots include scanline/cycle borders;
  the active 280×192 area is cropped using render line 36 and PNG capture metadata,
  then normalized to 560×384 with nearest-neighbor scaling. No color adjustment,
  smoothing, image generation or replacement artwork is applied. This comparison
  grid does not claim calibrated physical-TV aspect ratio.
- Fresh native captures use the working CUzeBox binary identified by path/hash
  in `native_capture.json`. The newer local `/home/datastream/dev/cuzebox-ex/cuzebox`
  build did not reach visible startup output in the attempted captures, including
  with bootloader 5 selected. That compatibility issue is not diagnosed here.
- This is a six-scene audit, not all-screen/all-frame coverage or a physical
  composite-video comparison. Hunting and raft output were not added from older
  screenshots with different/uncertain build provenance. Their accepted timing
  adaptations remain unchanged. Images do not independently prove gameplay,
  input, RNG, audio or timing parity.

## Reproduce

Run `python3 tools/compare_emulator_visuals.py --prepare-movies`. Replay each of
`visual-title`, `visual-laramie` and `visual-river` with the existing locally
prepared original-core runner; for example:

```sh
python3 tools/replay_reference_tas.py --movie tests/build/tas-replay/visual-laramie.bk2 --output tests/build/tas-replay/visual-laramie --tail 0 --prepared-runtime --no-publish
```

Capture the native screens, then generate the gallery:

```sh
python3 tools/compare_emulator_visuals.py --capture-native /home/datastream/dev/uzebox-master/tools/CUzeboxEX/cuzebox
python3 tools/compare_emulator_visuals.py
```

The gallery also requires the existing `full` Apple II capture and current-ROM
`port_comparison.json` / `rare_rivers_emulator.json` screenshots. Missing or
hash-mismatched evidence fails generation. Runtime SD input remains only
`OREGON85.UZE`; these captures and reports are development artifacts.
