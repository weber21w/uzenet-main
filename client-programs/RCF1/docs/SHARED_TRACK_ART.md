# Tracks 1–7: sharing the existing artwork

The current flash bank has 195 track tiles. The renamed `track_source1.png`
matches that bank exactly after BBGGGRRR quantization. All seven source images
use the same broad road, curb, grass, dirt, tire and barrier vocabulary.

| Track | New pixel patterns versus source 1 | Cells using those patterns |
|---|---:|---:|
| 1 | 0 | 0 / 16384 |
| 2 | 12 | 1088 / 16384 |
| 3 | 11 | 323 / 16384 |
| 4 | 1 | 22 / 16384 |
| 5 | 2 | 66 / 16384 |
| 6 | 14 | 1145 / 16384 |
| 7 | 14 | 982 / 16384 |

Patterns here ignore the actual RGB values but preserve which pixels share a
color. They are compared before DAC quantization, since quantization can merge
different palette entries and obscure otherwise identical patterns.

Tracks 2, 5 and 6 mainly need their grass, asphalt and other palette entries
normalized before quantization. Tracks 3, 4 and 7 already share almost all
quantized artwork; their remaining differences include edge and texture variants.

A fixed 195-tile bank can support all seven layouts with standardized colors
and explicit substitutions for the remaining patterns. Preserve drivable road
width, curb direction and barrier placement when choosing substitutes; choose
by material and pixel pattern rather than RGB distance alone. Rebuild maps,
physics windows and AI routes from the resulting tile IDs, then inspect every
new pattern replacement and simulate each track. No extra flash artwork is
required for that approach.

`tools/analyze_shared_tracks.py` writes read-only diagnostics to
`assets/track_comparison/`. The nearest-color and heuristic palette previews
are comparison aids, not approved track conversions. The source PNGs remain unchanged. The implemented catalog now uses
`tools/shared_track_tiles.py` to convert tracks 1–7; generated normalized images
and per-pattern substitutions are recorded in `assets/track_catalog.json`.
