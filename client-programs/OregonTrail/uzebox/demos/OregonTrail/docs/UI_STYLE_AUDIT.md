# Pass93 follow-up

All eleven static Learn/points/occupation-explanation pages now match every
original HGR byte in the actual AVR framebuffer, including wrapping, colors
and rectangle geometry. Both startup and journey menu tours guard program/SPM
entry points and preserve complete FLASH/EEPROM. Source provenance is in
`data/runtime/menu_pages/manifest.json`; current captures use the current ROM
SHA. Dynamic screens and physical-TV fringes retain the limitations below.

# Menu sections and intended colors — Pass91 / Pass92 follow-up

For new captures, use the [current emulator and ROM-hint configuration](EMULATOR_VERIFICATION.md).
This page records the historical section/color audit and its original emulator
provenance; current display exports are kept separately from raw-cycle diagnostics.

This audit addresses incorrect text/background modes and colored sections.
It deliberately leaves RGB fringes and artifact-color filtering alone.
Open the [screen comparison gallery](../tests/results/ui_style_audit/after/index.html)
or the [before-fix gallery](../tests/results/ui_style_audit/before/index.html).

The frozen color-audit ROM is [OREGON85.UZE](../tests/build/parity-ui91/OREGON85.UZE), 356,864 bytes,
SHA256 `20a8f35bee5a40963f5b857bbb449fbd6a3c25ce49455107191909eef1703565`.
This audit does not update the previously published Pass 90 release. A later
title-alignment follow-up restores option 4's missing 16-pixel indent; see its
[comparison](../tests/results/title_indent/comparison.png). The latest local
[release file](../default/OREGON85.UZE) includes that correction.

## Confirmed and corrected

| Section | Original requirement | Correction |
| --- | --- | --- |
| Main-menu Top Ten headings | MENU2005: black text in three solid white panels | Replaced black-centered frames with white fills; retained inverse text. |
| Points explanation tables | MENU2207/2222: solid white inverse heading panels | Replaced black-centered frames on both pages. |
| Monitor color swatches | MENU7410: HCOLOR5/1/6/2 = orange/green/blue/violet | Preserved phase bit 7 and alternated seven-bit byte parity; removed added white outlines. Orange and Blue previously used incorrect patterns. |
| Pace explanation underlines | PACE50100: HCOLOR6 blue | Restored phase and parity in dependency-resident fill records. The compact decoder now supports all 256 HGR byte values. |
| Matt's store separators | BUY SUPPLIES3000: color 1 green | Alternated source-byte parity across the rules instead of changing intended hue at every byte boundary. |
| Travel status numbers | OREGON TRAIL315/320: black-on-white status text throughout | Food, remaining distance and traveled distance now use inverse glyphs; removed white-on-black numeric patches. |
| Arrival caption/date | WIN601: black-on-white caption and date | Corrected the caption, month, day, comma and year. The earlier damaged-looking caption was a text-mode defect, not merely a transient capture. |
| Arrival score heading | WIN606: black text on a white band | Added the white band and inverse heading; ordinary score rows remain white-on-black. |
| Hunting instruction key panel | HUNT50010: original IMAGE1 inverse keyboard diagram | Restored the original bitmap from the resident OREGON.IMA cache. |
| Post-game Top Ten headings | WIN2000: ordinary white-on-black headings | Kept this separate from MENU2005's inverse headings. Returning to the main-menu viewer restores its white panels. |

The post-game name editor and epitaph editor also stop clearing/redrawing the
whole screen on idle fields. This was an observed black-frame defect, not a
color-filter issue. Keyboard and joypad editing and confirmation semantics stay
the same. Both editors receive three successive visible-idle capture checks; epitaph
confirmation and saved-record contents are also tested.

## Evidence

The gallery covers 34 paired screen contexts: title, seven Learn pages, main
Top Ten, three points pages, occupation and explanation, naming, month, Matt,
general store and four purchase pages, trail commands/supplies/map, pace and
explanation, rations, rest, hunting instructions, travel status, arrival,
congratulations and score. Two supplemental native captures check the post-game
Top Ten and the main-menu viewer after saving. Their original styles are checked
directly against WIN2000 and MENU2005; they are not presented as emulator image
pairs.

Original captures run the supplied disks and keyboard movies in the unmodified
Virtu core. Input-only variants hold screens long enough to finish drawing;
no guest RAM, code, RNG or core patches are used. Movies preserve the relevant
original TAS prefix. `tools/verify_ui_styles.py` also decodes the named BASIC
programs directly from the supplied disks and records program hashes/line numbers.

Native captures run the packed ROM in CUzeBox, with only `OREGON85.UZE` on the
isolated SD card. The resident menu tour starts from one labeled original party
checkpoint. Menus use normal logical keyboard inputs; no later party corrections
are made. There are zero programming/SPM hits and unchanged FLASH/EEPROM during
the resident menu tour. Completed HGR bytes verify inverse glyphs, white panels,
intended color patterns and the restored keyboard bitmap. The compact fill
decoder is independently exercised for all 256 raw HGR byte values.

An intermediate audit build (`8a9f435f…`) also passes all three occupation score
tests and three resident hunts, including mixed controls, pause and abort. The
final changes separate post-game heading styling and stop idle editor redraws
in the menu executable. Both
embedded programs and the entire appended dependency are byte-identical between
that build and the final ROM; component hashes are retained. The final ROM is
captured again and its score/save/return-to-viewer path is tested directly.

Machine-readable records are in
[verification.json](../tests/results/ui_style_audit/verification.json),
[capture.json](../tests/results/ui_style_audit/after/capture.json) and
[score_rules_emulator.json](../tests/results/score_rules_emulator.json).
Frozen evidence and binaries are under `tests/build/parity-ui91/`.

## Limits and known presentation differences

The checked normal/inverse styles and intended color classes agree with the
original in these contexts. This is not an all-screen/all-branch certification.
Different seeded dates, names and quantities occur in some pairs; this audit
compares sections and colors, not those game-state values or animation phases.
Exact wrapping, spacing, box geometry, physical TV color calibration and timing
are separate. Source and native frames are normalized to a common active area
without color adjustment or image generation.

Pass92 subsequently preserves river-result backdrops, restores the full hunting
page/rifle and expands score quantities/descriptions. These follow-up checks are
documented in PRESENTATION_POLISH.md; the historical color audit alone did not
close those gaps. River frame geometry and progressive score reveal remain
adaptations. Uzebox options, online menus and controller hints
are intentional additions without Apple II counterparts.

Pass92 uses nine-row store spacing so the last item no longer overlaps the
lower green rule. Current checks cover the whole rule; other geometry is not
asserted identical.
Raft and hunting timing remain at their previously accepted settings.

## Reproduce

`python3 tools/audit_ui_styles.py --prepare` writes input-only development movies.
Replay `ui-style-startup`, `ui-style-journey`, `ui-style-store`, `ui-style-matt`
and `ui-style-arrival` with `tools/replay_reference_tas.py`, selecting matching
output directories, `--tail 0 --prepared-runtime --no-publish`. Existing `full`
and `visual-title` captures are also used.

```sh
python3 tools/audit_ui_styles.py --capture /home/datastream/dev/uzebox-master/tools/CUzeboxEX/cuzebox --label after
python3 tools/test_score_rules_emulator.py --emulator /home/datastream/dev/uzebox-master/tools/CUzeboxEX/cuzebox --style-output tests/results/ui_style_audit/after --occupation 1
python3 tools/verify_ui_styles.py
python3 tools/audit_ui_styles.py --label after
```

Intermediate screenshots, movies and reports are development evidence. The only
runtime release file is the padded `.uze` with its appended dependency.
