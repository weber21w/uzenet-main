# Player opacity allocation: measured, not adopted

The playable firmware is unchanged. Two isolated assembly prototypes were
measured against the existing rectangular player allocation. The lookup
prototype saves some cycles and cache cells, but adds persistent tables. The
runtime prototype needs no tables and is slower over ordinary floor tiles.
Neither is worth enabling in this pass, with only 34 flash bytes free.

## Cell savings from the actual artwork

All four characters, 24 poses each, and all 64 combinations of fine X/Y
were checked: **6,144 cases**. These are uniformly weighted asset cases,
not a gameplay-frequency sample. Rectangular allocation averages 8.265625
cells; exact opacity avoids the following number of cells per player:

| Character | Mean cells avoided | Maximum |
| --- | ---: | ---: |
| Warrior | 1.210 | 5 |
| Valkyrie | 1.125 | 4 |
| Wizard | 2.204 | 5 |
| Elf | 2.265 | 6 |

Avoiding cells frees capacity within the existing 26-cell world sprite
budget. It does not reduce the reserved SRAM. Overlapping sprites can
already share cells through their screen descriptors.

## Actual AVR timing

The same real SPI driver, HeroSlots, background decoder, background-copy
cache and ComposeHeroRow execute in both fixtures. Each draw includes the
128-byte SPI artwork read and all sixteen composed rows. Interrupts are
disabled to measure foreground instructions without raster waits.

The 64 fixture cases cover four heroes, eight directions/fine-offset pairs,
and two terrain reference patterns. Fine X and Y are equal in these timing
samples; this is not an exhaustive timing sweep of the asset matrix.
Each case is also repeated with its destination cells already allocated.

Positive values below are cycles saved per player draw; negative values
are added work:

| Background situation | Precomputed mask | Runtime mask |
| --- | ---: | ---: |
| Repeated floor reference | +543.81 | -404.31 |
| Mixed tile references | +1,635.06 | +686.94 |
| All destination cells already cached | -250.63 | -1,198.75 |

Both new-allocation samples avoid 1.75 cells on average. A repeated floor
lets the existing renderer reuse its decoded background tile, so avoiding
another copy helps less than avoiding a fresh decode. The cached-cell case
has no background copies to avoid, leaving mask processing as overhead.
These are isolated player drawings, not whole-frame or missed-frame results.

The lookup helper reads one exact nine-bit mask from SPI and expands it to
nine flags in composition scratch. A complete table costs 12,288 raw bytes
for all four heroes, or **4,914 bytes** with the existing GLZ encoder, before
an asset header and sector padding. Keeping the raw tables for two selected
heroes would consume another **6,144 SPI bytes**. That requires a new layout
or a different representation to retain 128 KiB compatibility.

The runtime helper ORs packed artwork bytes over each destination tile-row
band, then applies two existing ProjectileRowMask probes per band. It uses
no persistent table and adds no static SRAM. The same artwork read occurs
before allocation, so no additional SPI artwork transfer was charged.

The allocation gate adds 12 instruction bytes. The lookup helper is another
54 bytes; the runtime helper is 204 bytes. These are object-code sizes,
excluding production call-site changes and checkpoint handling. Neither
fits the current 34-byte flash margin as written.

## Verification and scope

All 64 completed player images match the original allocation for both
prototypes, including background-only cells omitted by a mask. The fixture
also checks fetched and runtime masks against the offline opacity result,
allocation counts, saved registers, zero r1, return stack and guards.
The untouched fixture stack guard is 136 bytes for all three paths.

These are disposable fixtures, not playable builds. GameError and GameSound
are stubbed to make room for measurement code; audio is outside this test.
The production raster, SPI waits and compositor are unchanged. Only the
canonical default/cuzebox.exe is launched; no executable copies are made.

Integration would also need to preserve/rebuild artwork and masks across
RenderCheckpoint publication, retain the timer's separate scratch use, and
test clipping, overlapping different poses and cache exhaustion. Those
changes were deliberately not made after the measurements.

Reproduce with `tools/measure_player_opacity.py`. The exact reports, masks,
assembly/C fixture sources, objects and firmware fixtures are under
`build/player-opacity/`; see `report.json`. No full TAS replay or level-9
frame benchmark was run because the playable firmware was not modified.

Default UZE SHA-256 remains:
`09e2f418a8b1786b9f241c0ac7470008b8d8eb992dedd2aa1f5973492b22a013`.

## Current demon, dragon and lobber shot drawing

DrawShots in foreground.S draws player shots first, without parity flashing.
The ten enemy shot slots combine six fireball slots (demons use four;
the dragon can use six) and four lobber slots.

Enemy drawing selects even slots on even monster_tick updates and odd slots
on odd updates. The starting slot also rotates by monster_tick modulo ten,
wrapping to the beginning, so it is not just a reversed iteration order.

There is an additional composition budget: normally two live enemy shot
attempts per update in single player and one in two player. An invalid HUD
or s240_busy == 2 suppresses enemy shot drawing for that draw. A live shot
consumes its drawing attempt before screen clipping, and actual visible
pixels also depend on the shared 26-cell cache. Consequently this is not a
promise that every shot appears on every other physical video frame.

Parity is based on game updates, not the video-frame counter. Deadline
handoffs can extend one update across multiple video frames. Movement and
collision processing still visit all ten slots independently of render
parity. No shot policy was changed by this measurement.
