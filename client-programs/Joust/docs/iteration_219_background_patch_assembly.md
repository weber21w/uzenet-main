# Complete background-patch traversal in assembly, local build 89

`tools/native_view_background_avr.S` replaces the native background-patch
dispatcher, spawn-pad traversal and lava-edge traversal. It calls the existing
bridge assembly first, then visits pads 0..3 and lava rows 22 and 21 in the
original order. A small C adapter passes a six-byte flash pointer triplet for
the existing generated graphics tables; LTO removes the standalone adapter.
Static platform selection, UI and frame orchestration still contain C.

The assembly uses twelve saved registers and no local array or persistent
scratch. Spawn presence is read separately for each pad; pad zero remains
unconditional. Palette-width and graphics-low bytes select the same three
colors. The width/color is sampled before the three callbacks, while later
pads read their live state after earlier callbacks. Lava height and clipping
are sampled once per row; six full cells precede boundary cells 3 and 16.
High bytes A8..AF and X values below 160 or at least 248 remain the only
visible lava states. Source table, output coordinates and tile IDs are
unchanged, including wrapped source coordinates and asymmetric bridge edges.

The builder derives and validates four raw scenery offsets from the original
spawn display-list lookup tables, requiring both bytes to fit one RAM region.
Generated packed/unpacked offset headers change, but kernel implementation
and shared firmware sources do not. The original C visitor remains in
portable builds and under `JOUST_C_VIEW_BACKGROUND_REFERENCE`.

The AVR oracle extracts the complete retained C visitor and C bridge helper.
It compares 65,536 raw byte-pair cases and 2,048 raw/active-color/mutation
cases. These cover every spawn width/low-byte pair, presence-mask byte,
lava high/X pair, all pad colors, null/non-null contexts and callback changes
to future pad, bridge and lava state. Exact callback traces match; callbacks
clobber caller registers, the zero register remains clear, and sampled full
RAM comparisons match. Worst isolated traversal, including test callbacks,
falls from 4,770 to 3,910 cycles. All 67,584 cases pass.

| Measurement | Build 88 | Build 89 |
| --- | ---: | ---: |
| Program bytes | 60,890 | 60,788 |
| Free application flash | 550 | 652 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 185 | 185 |
| Minimum rendering guard | 80 | 80 |
| Worst preparation cycles | 79,826 | 78,870 |
| Worst compositor cycles | 99,996 | 100,004 |

All gameplay preparation maxima improve. The measured compositor maximum is
eight cycles higher, so this pass does not claim a compositor speedup. The
full-pool test has at least 42,902 cycles of scanout headroom with both audio
paths. Work remains on its original fields; nothing is amortized into later
light fields. Automatic RAM selection retains its 240-byte stack reserve;
no additional tile or peak-stack improvement is claimed.

Sixteen SPI scenes and synth maxpool cover 7,620 video fields with no sync,
cadence, image-hold, admission or deadline failures. Independent source
reconstruction and DAC comparison have zero pixel errors. Both audio paths
render fifteen full-pool images; capture independently requires 54 sprite
cells, no background cells, and references every slot 0..53.

The finalizer requires matching-ROM paired networking, prediction, late join,
BACK/QUIT/re-entry, authenticated scores and SD/reset score persistence. It
also verifies packaged flash bytes, unchanged appended audio/score data and
shared kernel inputs. Actual results are in
`default/native/iteration219-verification.json`, with evidence in
`default/native/iteration219-build89/`.

Local only; public remains build 59. Hardware has not been tested.
