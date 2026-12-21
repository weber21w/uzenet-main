# Join progress and foreground rendering

Keep 115200 baud and the normal 192-line game picture during a paused join.
`LinkJoinProgress(percent)` replaces the fixed inventory row with
`JOIN SYNC XX%`. Call only when progress changes, with gameplay paused and a
valid world palette/cache. It clamps to 100; the caller must reserve 100 for
completed transfer, world rebuild, and the shared readiness barrier. The next
normal player draw restores inventory. It does not advance simulation.

The default Uzenet integration calls this UI; see [INTEGRATION.md](INTEGRATION.md).
The optional `UZENET=0 LINK_CABLE=1` build retains the legacy cable path. Do not call this UI
from that path without replacing its scratch-buffer ownership: legacy snapshot
loading borrows the palette and disables video. The Uzenet stream must preserve
the live raster buffers and pause RX during non-serviceable operations.

## Joined-player name

`LinkJoined(name, length)` accepts a bounded name payload and shows it for 240
gameplay draws (about four seconds at 60 updates/s). It does not hold the game
in a modal loop. Normal health, movement and actor updates continue while the
cached name pixels replace the inventory row. Expiry redraws current inventory,
not the values from the start of the notice. Loading or menu cache invalidation
cancels it. Names are cosmetic and never enter deterministic snapshots.

The existing 14 HUD tiles permit 13 name characters plus the blank glyph without
reducing sprite capacity. Expect firmware-formatted A-Z, 0-9 and spaces;
truncate to 13 and use PLAYER for empty text. The cartridge no longer converts
lowercase. Its glyph lookup still blanks unsupported bytes defensively.
No NUL terminator or retained name buffer is required. The timer costs one SRAM
byte, and holding the notice adds no SPI reads or glyph composition per frame.

The shared Uzenet v4 API already provides NAME_FORMAT (28) and DISPLAY_NAME (30).
Configure uppercase formatting `[1, ' ']` before START, then request `{remoteSeat, 13}`
when the UART is idle and no input transaction owns it. Validate the response
seat and count before handing its payload to this UI. Unknown names return WAIT;
use the fallback rather than holding gameplay for metadata. That request and
the shared readiness barrier are wired in the opt-in integration. The name is
drawn just before that barrier and remains visible after release; the legacy
cable has no player-name field.
Uppercase mode replaces nonprintable bytes but preserves printable punctuation.
The intended alphanumeric-name policy therefore needs no custom map; if that
policy changes, NAME_FORMAT mode 2 and NAME_MAP can restrict the firmware output.

The HUD borrows `s240_pair_lut` while `s240_busy` is set, then reconstructs it.
Text occupies bytes 0..30, distinct glyph IDs 32..45, and font scratch 48..55.
The 14 HUD tiles occupy bytes 104..159 of each sprite-cache row. Normal gameplay
and the join message use at most 14 distinct glyphs, including the blank.
No new persistent SRAM or SPI allocation is needed. The timer uses scratch
192..199, outside its output pixels, palette, and slot list.

## Assembly changes

- `HudDraw`: deduplicate glyphs and produce the fixed HUD descriptors.
- `MonoTile`: expand eight 1-bit rows using the caller's packed-pixel codec and
  row stride. HUD and treasure-room timer share it.
- `MovingX`: preserve the exact original static/native actor classification.
- `GameCrc16`/`BlockCrc`: preserve the avr-libc CRC16 algorithm and retain the
  pointer/count across byte updates without C register-save overhead.
- `CameraUpdate`: share load-time camera placement and gameplay tracking in
  assembly. Preserve the room wrap flag, edge clamps, opposite-side wrap tie,
  and exactly three one-pixel steps per update. Preserve the original unsigned
  load-time Y clamp separately from the signed gameplay clamp.

HUD font reads fall from eight transactions to one per distinct glyph. A
two-digit treasure-room timer falls from 64 single-byte transactions to two
eight-byte transactions. The CRC block loop also avoids four register saves.
No actor limits, scheduling rules, collision behavior, or raster timing changed.

The camera rewrite saves 106 bytes across the routine and its callers. With
name-notice support included, default flash is 64,942 bytes (58 fewer than the
65,000-byte previous build). Static SRAM is 3,880 bytes, leaving 216 for stack.
TAS_COMPAT=1 builds at 65,366 flash / 3,882 static SRAM. Both still exceed the
existing 61,440-byte application target. The unused progress/name entry points
are garbage-collected from the default cable cartridge until integration;
notice maintenance and the expanded glyph support are already linked.

## Verification

`tools/check_join_hotpaths.py` executes AVR instructions for 655,360 camera
comparisons against the previous C calculations, 65,536 actor
lookups, 8,192 CRC blocks, 512 tile expansions with surrounding-memory guards,
and 14 HUD texts. `tools/check_join_hud.py` links a debugger-only probe and uses
the existing `default/cuzebox.exe`, without making another executable copy.
It checks percentages 0, 9, 42, 99, 100 and clamp input 255, preserved palettes,
sprite pixels, all 131,072 SPI bytes, paused simulation, and restored inventory.
Screenshots must be captured at emulator frame boundaries; a `RUN_TO` stop can
precede presentation of the completed picture. Results and images are under
`build/join-hud/`. These checks are not an end-to-end network join or TAS replay.
The name tests resume the real main loop for 240 updates per case, checking
continued movement and monster ticks, cached pixels, expiry, and current health
and treasure display. Cases include formatted uppercase, 13 unique glyphs, truncation,
and unsupported-byte fallback. `name-0.png` shows the live gameplay notice.

## Further foreground optimization

Camera tracking now computes the result of the three steps directly, preserving
the same wrap tie and clamps. ClearDirection and DiagonalClearance now execute
in assembly, preserving blocked-direction priority and signed clearance rules.
HealthLimit uses AVR multiply with the original character/rank progression;
the generated progression table is shared between translation units.
Fixtures additionally cover all 2,048 direction/probe combinations, 1,050,625
clearance pairs in the gameplay range -512..512, and all 1,024 character/rank-byte
combinations. These are equivalent transformations in both build modes.
Default flash is now 64,928 bytes (14 fewer than the preceding build), with
unchanged 3,880-byte static SRAM. The direct camera calculation favors speed;
this pass is a small net flash reduction, not a solution to the 60 KiB target.
TAS_COMPAT=1 builds at 65,352 flash / 3,882 static SRAM. Both variants compile;
the AVR fixtures and live HUD tests pass. No complete TAS replay or crowded-frame
cycle benchmark was run for this pass.

## Rendering and contact work removal

The next pass caches raw HUD health/treasure, leaving decimal truncation to
the existing digit writer. This removes two modulo divisions from every draw
without changing displayed digits. Enemy projectiles decode their shared art
only once per draw, using scratch byte 255 (outside Shot bytes 248..253).
Projectile priority, clipping, and sprite limits are unchanged. The row
compositor uses one comparison in place of a redundant high-nibble mask.

NearTarget now shares its two-axis calculation in assembly, preserving signed
byte wrapping in gameplay and full-width tile deltas in the fallback. It passes
393,216 comparisons against the previous expressions. No gameplay state,
scheduling, actor limits, or input rules were changed.

Default flash is 64,888 bytes, down 40 from 64,928; static SRAM stays 3,880.
The 16-case before/after emulator comparison covers both player counts, all
eight fine offsets, sprite pixels/descriptors, and HUD values beyond display
widths. Pixels match. Observed draw-to-frame-ready savings range from 462 to
2,526 cycles (mean 1,248.75); these include interrupt timing and are not a
whole-frame or worst-case budget guarantee. See `build/sprite-equivalence.json`
and `build/render-opt/`. No full TAS replay was run for this pass.

The following compositor pass keeps the source in Y and the slot-list pointer
in preserved registers, removing two pointer moves from each source-byte read.
It combines slot and intra-tile offsets before adding the row base, retaining
carry handling for unaligned rows. Default flash is 64,878 bytes (10 saved),
with unchanged SRAM. All 512 targeted compositor cases pass, including
transparency, hurt colors, clipping, both source widths, and AVR register/stack
preservation. All 16 before/after rendered cases match. Observed draw savings
are 557..1,087 cycles, mean 787.75; interrupt timing is included. Results are in
`build/compositor-opt/` and `build/foreground-kernel-check/report.json`.
The focused `--only` kernel check now skips the unrelated gameplay soak and
reuses the existing emulator executable rather than copying executables.

## Flash-target loader consolidation

Shared GuiWriteTile, GuiReadTiles, and GuiReadMap replace duplicated title/route
transfer loops without changing their addresses, byte counts, strides, or order.
HeroRemap and ArrowExpand perform the existing in-place character-art conversion
in assembly. Conversion buffers and palettes retain their previous ownership.
Default flash is 64,752 bytes: 126 saved from 64,878, with 3,312 still to remove
to reach 61,440. Static SRAM remains 3,880 bytes. Broad inlining-option changes
and separating HeroColor increased flash, so neither was retained.

Targeted AVR conversion fixtures cover all source byte values across 16 maps,
with overwrite guards. The live title loader verifies four tile writes, all
eight cached sprite rows, all 28 descriptor rows, and successful title startup.
Before/after gameplay rendering uses the existing 16-case pixel comparison.
Results are in `build/flash-target/`. No full TAS replay or gameplay change
was introduced in this pass; the 60 KiB application budget is not yet met.

## Packet code consolidation

The currently linked legacy transport now shares variable row-gap packet
addressing through LinkPacket. Constant fields remain direct accesses. This
preserves offsets 93, 94, 255 per workspace page and avoids duplicating division
and pointer setup at each variable access. Send writes its existing reversed
ISR queue directly, then computes CRC over exactly that wire byte sequence.
The packet format, queue activation point, UART wait, timeout, and retry rules
are unchanged. This does not complete Uzenet integration.

Default flash is 64,496 bytes: 256 saved from 64,752, with 3,056 still above
61,440. Static SRAM remains 3,880. Targeted AVR tests verify all 256 index values,
guards across the 1,024-byte packet workspace region, and 256 packet/CRC cases
using the actual Send source body (only TxReady is stubbed). See
`build/packet-flash/address-test.json`. No full network or TAS replay was run.

The next consolidation shares the three client snapshot/recovery paths and
four identical JOIN sends. SnapshotAddress selects an adjusted base once,
combining the adjacent base-map/NES-RAM ranges; a compile-time assertion guards
their adjacency. The previous 16-bit offset wrap is preserved.
Default flash is 64,392 bytes (104 saved), with 2,952 bytes remaining to the
61,440 target and unchanged 3,880-byte static SRAM. Targeted AVR tests use the
actual extracted helper bodies to verify all 65,536 sequence addresses and
512 client success/error cases, plus JOIN fields and prior packet checks.
Snapshot I/O and UART waits are stubbed; this is not an end-to-end link test.
Build output and the previous firmware are under `build/link-share/`.

## Audio channel commit assembly

GameAudioApply now selects music/effect channel data and commits the hot mixer
registers in foreground assembly. Buffer reads and noise normalization happen
before CLI; only the ordered register stores are atomic. Each channel restores
the caller's interrupt-enable state, preserving pulse/triangle/noise order and
the previous noise-mode boolean/minimum-one reload rules. No scanline mixer,
music sequencing, envelope, or gameplay logic changed. The longest CLI-through-
SREG-restore path is 12 AVR cycles, counted from the emitted instructions.

Default flash is 64,384 bytes (8 saved), static SRAM stays 3,880, and the gap to
61,440 is 2,944. Targeted AVR execution covers 8,192 combinations of source data,
effect masks, and interrupt-enable states. See `build/audio-apply/test.json`.
This pass does not establish whole-frame timing or constitute a full TAS replay.

## Projectile reader assembly

FireballGet and the shared LobRead adapter now live in foreground.S. Ordinary
demon/dragon records tail-call the existing SPI transfer without saving four
registers. Lobber coordinate conversion shares a carry-based packer and falls
through into the shared byte reader. SPI addresses/read order, reversed lobber
slots, inactive-record fields, fractional coordinates, and life-byte overflow
are preserved. Compile-time assertions guard the assembly storage layout.

Default flash is 64,356 bytes (28 saved from 64,384), leaving 2,916 above the
61,440 target. Static SRAM remains 3,880 bytes with 216 bytes stack headroom.
`tools/check_projectile_read.py` executes 65,536 AVR comparisons against the
previous C reader, including all byte-valued slots and 256 data patterns;
2,560 cases use valid game slots. It checks output guards and SPI access order
and addresses. SPI hardware transfers are stubbed. Results and the prior
firmware are in `build/projectile-read/`. No full TAS or frame-timing run was
performed, and no CUzeBox executable was copied.

## Music decode and effect address assembly

GameMusicDecode replaces the two C music-record unpacking loops with a
stack-free AVR helper. Gameplay masks still select individual state bytes;
menu masks select complete four-byte channels. Untouched channels and the
returned stream advance are unchanged. EffectByte now checks the address high
byte directly, retaining flash below $7000, the $80xx bank-zero arrow tag, and
bank-one offsets for all other tagged addresses. Neither change touches music
timing, cue priority, mixer interrupts, or gameplay scheduling.

Default flash is 64,310 bytes, saving 46 from 64,356; 2,870 remain above the
61,440 target. Static SRAM remains 3,880 with 216 bytes stack headroom.
`tools/check_music_decode.py` passes 65,536 gameplay masks, 4,080 frontend
cases, and all 65,536 effect addresses on the AVR simulator. Checks include
state/output guards, input preservation, consumed byte counts, and SPI bank
and address selection; SPI reads are stubbed. Results, build log, and the
previous firmware are in `build/music-decode/`. No full TAS replay or
whole-frame timing measurement was run, and no emulator executable was copied.

## Hero palette table assembly

HeroTables builds the 64 background-to-overlay pair entries in one assembly
loop, using PairEncodeR22's existing private register contract directly.
It avoids the general C encoder wrapper and saves no registers on the stack.
The four palettes, ordering, pair encoding, and reserved colors are unchanged.
An attempted separate HeroColor allocator increased flash and was discarded;
the original C allocation behavior remains in place.

Default flash is 64,262 bytes (48 saved), leaving 2,822 above the 61,440 goal.
Static SRAM is unchanged at 3,880 bytes, with 216 bytes stack headroom.
`tools/check_hero_tables.py` executes 65,536 table builds on AVR using the
actual PairEncodeR22 section and checks all 4,194,304 output bytes against
the original lookup table. Tests cover every four-color combination, varying
pointer alignment, input preservation, and output guards. See
`build/hero-color/test.json`; the prior firmware and build log are there too.
This is a loader optimization; no whole-frame speedup or full TAS replay is
claimed. No emulator executable was copied.

## Tile descriptor clipping assembly

Descriptor now performs its foreground tile-map update in assembly without
stack saves. It preserves the disabled-cache sentinel, modulo-64 horizontal
position, 31-column visibility, 25-row visibility, and palette mask. Vertical
subtraction checks underflow before the range test, preserving the C behavior
even for origins whose origin+25 exceeds 255. Actor limits and scheduling are
unchanged.

Default flash is 64,246 bytes (16 saved), leaving 2,806 above 61,440. Static
SRAM remains 3,880 bytes with 216 bytes stack headroom. The AVR test
`tools/check_descriptor.py` passes 524,288 coordinate/origin combinations,
including wrapping seams, disabled caches, high vertical origins, all palette
byte values, row gaps, and output guards. Results, build log, and previous
firmware are in `build/descriptor-asm/`. No full TAS or whole-frame timing
test was run; no emulator executable was copied.

## Palette indexing and generator family arithmetic

The hero loader now directly indexes the six occupied palette slots
0,1,2,4,5,6 instead of using repeated division/remainder by three. The sprite
comparison passed all 16 before/after cases using the unchanged default
CUzeBox executable; this covers the default loaded hero, both player counts,
fine offsets, HUD, arrows, and enemy shots, not all hero selections.

GeneratorFamily replaces signed division with an AVR multiply/shift and
preserves C truncation toward zero even for kind values below 28. Generate
computes it once for the direction probes and cooldown; Spawn constructs a
separate actor and does not modify the generator's kind. Generation admission,
direction order, cooldown flags, and deterioration rules are unchanged.
`tools/check_generator_family.py` passes all 256 kind values and all 65,536
kind/health deterioration combinations, including byte overflow and r1
restoration. This is arithmetic equivalence testing, not a full TAS replay.

Default flash is 64,170 bytes, saving 76 from 64,246; 2,730 remain above the
61,440 target. Static SRAM remains 3,880 with 216 bytes stack headroom.
Results, the original source/firmware, and build log are in
`build/palette-index/`. The rendering comparison preceded the independent
generator arithmetic change. No whole-frame speedup is claimed.

## Shared decimal formatting

Decimal and DecimalAscii now share one foreground assembly loop. HUD output
retains numeric tile indices; level/music filenames use the ASCII entry with
the same leading zeros. The formatter preserves least-significant-digit
truncation and uses the existing libgcc unsigned division routine with its
documented-in-source register contract. No new SRAM or stack saves are added.
An attempted shared byte remainder helper increased flash and was discarded.

Default flash is 64,144 bytes, saving 26 from 64,170; 2,704 remain above the
61,440 goal. Static SRAM remains 3,880 bytes with 216 bytes stack headroom.
`tools/check_decimal.py` passes 655,360 AVR formatter cases: every 16-bit
value, widths one through five, numeric and ASCII output, and write guards.
Results, prior firmware, and build log are in `build/decimal-share/`.
No full TAS or frame-timing run was performed, and no emulator was copied.

## Projectile destination slots in assembly

ProjectileSlots replaces the renderer's two-by-two descriptor lookup loop.
It preserves horizontal wrapping, the excluded HUD row, vertical clipping,
existing cache-slot decoding, and 254/255 lazy-allocation/clipping sentinels.
The third slot in each row stays clipped. The helper uses only call-clobbered
registers and adds no stack saves or persistent memory. Projectile allocation,
composition order, flicker parity, and priority rotation remain unchanged.

Default flash is 64,120 bytes (24 saved), leaving 2,680 above 61,440. Static
SRAM remains 3,880 bytes with 216 bytes stack headroom. The targeted AVR check
passes 1,114,112 footprint cases. All 16 emulator sprite/HUD comparisons also
match the prior firmware, including both player counts and fine offsets;
measured draw time improves by 65 to 395 cycles in those fixtures. This is
not a whole-game frame-budget guarantee or full TAS replay. Results and prior
firmware are in `build/projectile-slots/`. The existing emulator executable
was reused. A shell startup memory failure was resolved by retrying through
cmd.exe; the subsequent emulator comparison completed successfully.

## Player/timer destination preparation subsystem

HeroSlots now owns player/timer destination clearing, clipping, descriptor
resolution, and immediate background allocation. It retains row pointers and
destination cursors across background calls rather than rebuilding their C
expressions. The reference C loop is retained in
`tests/reference/hero_slots.c`; no actor rules or allocation order changed.
An initial unaligned-row bug was caught by pixel comparison and fixed before
retaining the change.

Default flash is 64,044 bytes, saving 76 from 64,120; 2,604 remain above the
61,440 target. Static SRAM remains 3,880 bytes. PlayerSpritesDraw's local frame
shrinks from ten to seven bytes; the new helper saves ten registers and adds
a return address, so its background-call path uses nine additional stack
bytes overall. The 16 rendering fixtures retain at least 145 untouched guard
bytes above static SRAM in both builds. This does not establish worst-case
stack usage for every game path.

The retained C comparison passes 46,080 cases across all 64 fine offsets,
eight/sixteen-pixel heights, wrapping, clipping, allocation arguments/order,
and output guards. All 16 emulator sprite/HUD comparisons also match. Draw
time improves by 265 to 1,017 cycles in those fixtures (about 738 on average).
Reports, prior firmware, and build log are in `build/hero-slots/`. No full TAS
replay or whole-game frame-budget certification was performed. The existing
emulator executable was reused.

### Single-file asset container

Historical first implementation below. The current compressed ten-container
GAF2 layout, indexed opens and memory figures are in [INTEGRATION.md](INTEGRATION.md).

Normal BL5 builds now append all 114 runtime assets, including PAUSE.DAT, to
GAUNTLET.UZE. The GAF1 directory starts at sector 121 after the padded 60 KiB
application; records carry uppercase filenames, 32-bit sector offsets and
byte lengths. The byte adapter still supplies asset-relative reads and seeks,
using BL5 for the container's real FAT chain. This does not assume contiguous
clusters. Four extra temporary file-state bytes borrow the inactive video
workspace; static SRAM remains 3,879 bytes. Firmware is 61,418 bytes (22 free).

Only GAUNTLET.UZE is required in the SD root; keep that filename. Exported DAT
files remain build/test inputs. BL5=0 TAS reference builds still use the
original loose-file reader. Reports in build/uze-bundle/ verify all packaged
payloads and actual resident-loader title/gameplay/pause/route/demo loading
without loose DAT files, including level 99 beyond the 32 MiB boundary.
The fragmented-backend AVR fixture retains 12,530 read/seek cases; pause loading
leaves 109 untouched stack-guard bytes in its fixture, not a whole-game bound.

### Assembly corridor guidance

PlayerGuide now lives in foreground.S, with the original C retained in
tests/reference/player_guide.c. It keeps side -1 before +1, the unit probe
before reading diagonal speed, the same descending endpoint probes, movement
accounting, attack reset and facing. Calling PlayerObstruction directly skips
PlayerClear's touch=0 wrapper; that wrapper has no interaction side effects.
The helper saves six registers with no local frame. NES limits, TAS-mode
behavior, SPI transactions, renderer and actor scheduling are unchanged.

Default flash falls from 61,418 to 61,362 bytes, saving 56 and leaving 78 below
61,440. Static SRAM remains 3,879 bytes, with 217 reserved for stack. The
163,840 AVR equivalence cases cover every signed axis byte, every equipment
byte, speed boundaries 0/1/2/3/4/7/8/255, both sides, wrapping coordinates,
callback mutations and exact probe order. Production collision checks match
across 208 cases with all heroes and speed equipment on/off. Of these, 192
calls measured with interrupts temporarily masked in the test fixture save
32..54 cycles (42.375 average); another 16 retain normal interrupts. Gameplay
keeps interrupts enabled. Both runs preserve the world image and return ABI.
Untouched guard bytes rise from 142 to 146 in this fixture, not a whole-game
stack bound. Reports and the prior firmware are in build/player-guide/.
Tests reuse default/cuzebox.exe and the single-file UZE; no executable copies
or full TAS replay were needed for this conversion.

### Assembly wall-neighbor classification

WallPresent now lives in foreground.S. Its original C remains in
tests/reference/wall_present.c. The even-coordinate 32x32 bitmap wrapping,
room-flag bit 7 exclusion of permanent terrain, removable kinds 4/5/7/8/9,
object-ID zero handling and SPI read order/short circuits remain equivalent.
The kernel byte reader preserves r18/r19, so x/y survive the reads without
callee-saved registers or a local frame. Static assertions guard the SPI
layout. The scanline renderer, gameplay limits and TAS-mode rules are unchanged.

Normal flash falls from 61,362 to 61,312 bytes: 50 saved, 128 free. The helper
itself shrinks from 180 to 124 bytes; relocation changes caller sizes and
alignment, so the net firmware saving is 50. Static SRAM remains 3,879 bytes,
with 217 for stack. All 720,896 AVR cases pass, covering every coordinate,
flag, bitmap, object-ID and kind byte with exact read-address/order checks.
Real SPI tests match across 176 cases, including wrapped coordinates and the
solid rows below the visible playfield. For 160 ISR-free timing calls the
saving is 27..72 cycles (49.275 average); 16 additional calls keep interrupts
enabled. Masking interrupts is confined to the timing fixture. The fixture
guard rises from 200 to 203 untouched bytes, consistent with removing three
register saves; this is not a whole-game stack bound. Reports and prior
firmware are in build/wall-present/. Tests reuse default/cuzebox.exe and
the single-file UZE; no full TAS replay was run for this conversion.

### Assembly queued wall redraw

LevelWallTick now lives in foreground.S; the original C is retained in
tests/reference/wall_tick.c. It preserves descending queue search, the queue
write before redraw, the no-stamp rule for rows >=60, all eight ascending
neighbor probes, the compressed NES shape lookup, the brick-art offset, and
interleaved base-palette reads/base-map writes before the final Stamp call.
Existing wall tables and Stamp are exported to assembly, with static layout
assertions. The SPI read/write/probe/stamp sequence is unchanged. No gameplay,
queue capacity, TAS-mode or raster rules were changed.

The dispatcher uses eight shared register saves and the same 11 local bytes,
instead of 15 saves plus 11 locals. Default flash falls from 61,312 to 61,148:
164 saved, 292 free below 61,440. Static SRAM remains 3,879 bytes (217 for
stack). All 177,408 AVR reference cases match exact transfer data and order,
queue state and probe coordinates. Coverage includes every queue coordinate
byte, valid queue lengths 0..8, all neighbor masks, all object-kind bytes,
empty/exhausted searches, seam coordinates and the solid extra rows.

The 102 complete real-SPI redraw comparisons also match ordinary/brick art,
base and visible maps/attributes, panorama pixels including seam mirrors,
visible descriptors, queue state, tile counts and return ABI. ISR-free test
timings save 18..363 cycles (255.549 average). The stack fixture retains 127
untouched bytes versus 120 before, consistent with seven fewer saves; this
is not a whole-game bound. Interrupt masking is confined to the timing fixture.
Reports/prior firmware are in build/wall-tick/. Tests reuse default/cuzebox.exe
and the single-file UZE; no full TAS replay was run for this conversion.

### Assembly backing-tile restoration

LevelRestorePart now lives in foreground.S, retaining the original C in
tests/reference/restore_part.c. It keeps the four ReadWorldRow calls in
tile/palette/next-row tile/palette order, including mask zero, followed by
the same Stamp call. ReadWorldRow still supplies the column-63 split. Adding
64 to the first cell replaces the repeated widened second-row shift; y=255
still selects row 256 rather than wrapping. Static assertions guard the
64-column map and backing addresses. No SPI, raster, TAS-mode or gameplay
rules were changed.

Normal flash falls from 61,148 to 61,108 bytes: 40 saved, 332 free below
61,440. Static SRAM remains 3,879 bytes (217 for stack). The helper saves
eight registers instead of 11 and retains its eight-byte local frame.
All 129,024 AVR cases pass with exact row/stamp traces: every coordinate
byte, all redraw masks, all mask bytes at edge coordinates on y=255, and
the zero-mask read behavior. The 208 complete real-SPI comparisons match
backing/visible maps, palettes, panorama pixels, seam mirrors, descriptors,
tile counts and return ABI. All 192 ISR-free timing calls save 29 cycles;
16 additional calls retain normal interrupts. Only the timing fixture masks
interrupts. Its untouched guard rises from 127 to 130 bytes, consistent with
three fewer saves, not a whole-game stack bound. Reports/prior firmware are
in build/restore-part/. Tests reuse default/cuzebox.exe and the single-file
UZE; no full TAS replay was run for this conversion.

## Shared player preparation and background register work

HeroSlots now shifts both coordinate origins in one loop and derives the
right/bottom edges from the existing alignment and supported 8/16 heights.
The destination cursor uses Y for direct stores/increments; the row pointer
occupies the preserved general register pair. SpriteBackground records its
tile ID directly in its existing foreground cache metadata before fetching
tile bytes, removing a temporary saved register. No persistent memory,
allocation order, or drawing behavior changes.

A separate multi-row composition wrapper was measured at 38 extra flash
bytes and discarded. Its experimental sources remain under
`build/hero-rows/`; production keeps the prior row compositor.

Default flash is 64,030 bytes, saving 14 from 64,044; 2,590 remain above
61,440. Static SRAM stays 3,880 bytes. Background allocation uses one fewer
stack byte than the previous version. All 46,080 retained C-reference cases
and 16 emulator rendering comparisons pass. Draw time improves by 52 to 386
cycles in those fixtures (132 on average); both builds preserve at least
145 stack-guard bytes. See `build/hero-rows/reference.json` and
`build/hero-rows/sprite-equivalence.json`. No full TAS or whole-game timing
run was performed, and no emulator executable was copied.

## Complete projectile composition loop

ComposeProjectile now owns the eight-row projectile drawing loop: destination
preparation, transparency masks, lazy background allocation, cache-limit
sentinels, and row composition. Source, slot and row cursors stay in registers
across those operations. The original C loop is retained in
`tests/reference/projectile_compose.c`. Flicker scheduling, projectile counts,
priority rotation, collision logic, and the 26-slot limit remain unchanged.

Default flash is 63,956 bytes, saving 74 from 64,030; 2,516 remain above the
61,440 target. Static SRAM stays 3,880 bytes. PlayerSpritesDraw's local frame
shrinks from seven bytes to zero, while the helper saves fourteen registers
and adds a return address: the nested projectile path uses nine extra stack
bytes overall. Both emulator builds retain at least 145 untouched guard
bytes in the rendering fixtures; this is not a worst-case whole-game proof.

The retained C reference passes 40,960 cases across every fine offset, four
transparency patterns, seam/clipping cases, and starting sprite counts
0/24/25/26. Tests compare allocation and row-call order/arguments, returned
slots, and scratch guards with background allocation/composition stubbed.
All 16 emulator pixel/HUD comparisons using the actual routines also match;
draw time improves by 763 to 1,378 cycles (about 1,148 average). Reports and
prior firmware are in `build/projectile-compose/`. No full TAS replay or
whole-game frame-budget claim; the existing emulator executable was reused.

## Projectile selection and art loading

DrawShots now owns the outer projectile selection loop as well as dispatch
to the existing assembly compositor. It preserves player-first ordering,
modulo-ten rotation, frame parity, inactive-shot handling, budget decrement,
per-player arrow banks, and once-per-pass enemy art loading. The C reference
is retained in `tests/reference/shot_draw.c`. Arrow address arithmetic assumes
the established direction range 0..7; layout assertions guard shot size,
enemy count, and the arrow bank address.

Default flash is 63,894 bytes, saving 62 from 63,956; 2,454 remain above the
61,440 goal. Static SRAM remains 3,880. This dispatch helper adds seven stack
bytes on the projectile call path. The emulator fixtures retain 138 untouched
guard bytes versus 145 before; broader worst-case stack usage is not proven.

The AVR reference comparison passes 86,016 cases including all 65,536 tick
values, sixteen life masks, eight directions, both player counts, and budgets
0/1/2/255. It checks call order, coordinates, art-read addresses, and scratch
contents with drawing/SPI work stubbed. All sixteen actual emulator rendering
comparisons also match; measured draw time improves by 18 to 299 cycles
(46 average). Reports and previous firmware are in `build/shot-draw/`.
No full TAS replay or whole-game timing run was performed; the existing
emulator executable was reused.

## Inventory text construction

HudInventoryText now builds the inventory and level-up text in assembly,
using the existing decimal loop with its Z cursor directly. Health and
treasure remain snapshots from the caller; key/bomb reads and notice/rank
handling retain their order and byte truncation. The original C text builder
is retained in `tests/reference/hud_inventory_text.c`. HUD caching, glyph
rendering, join notices, and gameplay rules are unchanged.

The helper uses no local stack storage. Treasure stays in r0/r19 across the
private decimal loop and __udivmodhi4, which preserve those registers in the
linked AVR library; r1 stays zero. The private loop entry is shared only
inside foreground.S. A first version using the public decimal entry was
slightly slower and was replaced before final verification.

Default flash is 63,868 bytes, saving 26 from 63,894; 2,428 remain above the
61,440 target. Static SRAM remains 3,880 bytes. All 131,840 AVR reference
cases pass, covering every health/treasure value, every key/bomb combination,
all notice bytes, rank wrapping, and unchanged scratch outside the text.
All 16 actual emulator rendering comparisons also pass. Their complete draw
measurements range from 6 cycles slower to 11 faster (about 1 faster on
average), so this is not a meaningful draw-speed improvement. Both builds
retain 138 untouched stack-guard bytes in these fixtures; that is not a
whole-game stack bound. Reports and prior firmware are in `build/hud-text/`.
No full TAS replay was run and no emulator executable was copied.

## Monster art address selection and teleporter expansion

MonsterArt replaces LevelMonster's C art selection with assembly using the
known SPI bank and 16-bit offset. It retains all object/enemy aliases, the
separate sorcerer/slime/dragon-tail banks, and the teleporter's zero-base and
byte-wrapping tile expansion. Layout assertions tie its constants to the
generated asset header. The original logic remains in
`tests/reference/monster_art.c`; Stamp and gameplay behavior are unchanged.

Default flash is 63,762 bytes, saving 106 from 63,868; 2,322 remain above the
61,440 target. Static SRAM remains 3,880 bytes. Ordinary art reads tail-call
the SPI adapter without a local frame. Teleporter expansion saves three
registers and makes a nested read, adding five stack bytes on that read path;
stack depth at Stamp is unchanged. The sprite fixtures still retain 138
untouched guard bytes, but they do not establish the teleporter path's
worst-case stack margin.

All 131,072 AVR reference cases pass: every kind/direction byte combination,
every teleporter base/direction combination, SPI address/count, resulting art
and palette bytes, zero register, and buffer guards. Twenty-two CUzeBox cases
also compare actual SPI-backed tile/palette arguments at Stamp and verify
the complete LevelMonster return ABI. The art-preparation prefix saves eight
cycles for common enemy kinds 18..20. Across the selected cases it ranges
from nine cycles slower to 51 faster (four faster on average); this is mainly
a flash reduction, not a broad frame-budget fix. All 16 sprite/HUD rendering
comparisons pass. Reports and prior firmware are in `build/monster-art/`.
No full TAS replay was run; the existing emulator executable was reused.

## Floor visibility comparisons in registers

FloorVisibleMask replaces the four temporary two-byte arrays in
LevelFloorFlash with register comparisons using the existing kernel
SpiRamReadU16 routine. It preserves the original read order (backing tile,
visible tile, backing palette, visible palette), including reads whose
tile comparison has already failed. Only cells with both matching bytes
are redrawn. Backing writes, restoration mode, and seam handling are unchanged.
The retained C comparison is `tests/reference/floor_visible.c`.

The helper relies on the kernel word reader's documented preservation of
all registers except r24:r25. It adds no local stack frame and does not alter
SPI or scanline code. Layout assertions cover the four fixed map addresses;
its cell range 0..16639 covers every byte x/y plus the second row. The caller's
local frame shrinks from 17 to nine bytes and its saved-register set from
14 to 13 bytes. Including the helper return address, the comparison read
path uses seven fewer stack bytes than before.

Default flash is 63,720 bytes, saving 42 from 63,762, including the newly
linked kernel word reader. There are 2,280 bytes remaining above 61,440.
Static SRAM remains 3,880 bytes. All 266,240 AVR reference cases pass,
covering the full cell range and all 16 combinations of tile/palette byte
differences, with SPI addresses and read order checked.

Forty-eight CUzeBox comparisons also pass for complete floor updates: all
16 redraw masks, modes 0/1/2, tile and palette mismatches, and seam column 63.
They compare backing/visible maps, palettes, panorama bytes, tile counts,
and the complete return ABI. Test-only firmware copies redirect the first
LevelMonster entry to the unchanged LevelFloorFlash body so each case can
run against initialized level storage; production firmware is not patched.
Measured complete-call savings range from six to 600 cycles, averaging 216.
All 16 sprite/HUD comparisons pass and keep the same 138-byte guard margin;
this is not a whole-game stack proof or frame-budget certification.
Reports and prior firmware are in `build/floor-visible/`. No full TAS replay
was run and no emulator executable was copied.

## Sound-effect stream decoding

GameEffectDecode replaces the inlined C effect decoder. It keeps the stream
cursor, masks, and loop counters in registers across EffectByte calls,
preserving the reader's flash/SPI tag handling. It retains wait-byte updates,
read order, skipped-channel cursor advancement, shared state for channels
0..2, separate channel-3 state, and 16-bit cursor wrapping. The original C
decoder remains in `tests/reference/effect_decode.c`.

The assembly relies on EffectByte's existing preservation of r18..r21 and X;
only Y needs saving. Extracting the loop initially grew the build by eight
bytes because the caller acquired a noncontiguous register-save set and
stopped using shared prologues. An empty r16/r17 clobber in GameAudioTick
keeps that set contiguous, restoring the shared compiler entry/exit. It emits
no instructions and does not change audio state. The caller now saves eight
registers instead of twelve, with the same 19-byte local frame. Its four-byte
reduction offsets the helper's saved Y and return address on the nested
decode path; other audio paths use four fewer stack bytes. No new static
storage or changes to interrupt masking/mixer timing were introduced.

Default flash is 63,694 bytes, saving 26 from 63,720; 2,254 remain above the
61,440 target. Static SRAM remains 3,880 bytes. All 131,072 AVR reference
cases pass, covering every data/channel-mask combination and every cursor
value, wait values, state guards, and exact byte-read order. These use a
reader stub with the actual register-preservation contract.

All 104 complete GameAudioTick comparisons in CUzeBox also pass, using the
real flash/SPI reader and mixer commit. They cover three flash cues, both SPI
tags and their boundary, all channel masks, waiting, pause, absent/terminated
effects, and simultaneous music/effect decoding. Effect/music state, cursor,
waits, mixer control bytes, and return ABI match. Measured savings range from
10 to 229 cycles (47 average) in these fixtures. These are focused control
state comparisons, not a full audio waveform/TAS or whole-game timing test.
Reports and prior firmware are in `build/effect-decode/`. No emulator
executable was copied.

## Player movement dispatch

PlayerAxis now performs endpoint testing, adjacent melee dispatch, slide
selection, and partial-step iteration in assembly. The collision, melee,
and slide-search routines remain the same C routines. Signed multiplication,
16-bit coordinate/move-counter wrapping, monster-before-object priority,
guide conditions, and per-step transition/work checks retain their original
behavior. Coordinates are read again after each partial-step obstruction
check, preserving even callback side effects. The original dispatcher and
PlayerStep remain in `tests/reference/player_axis.c`.

The assembly uses the existing libgcc shared prologue/epilogue to save
r10..r17 and Y. That is ten saved bytes versus the C version's thirteen,
with no local data frame. The private coordinate helper adds a temporary
return address only while computing coordinates; collision and interaction
calls run with three fewer saved stack bytes. The AVR simulator and Windows
emulator both verify the shared entry/exit ABI. No new static storage or
scanline changes were introduced.

Default flash is 63,672 bytes, saving 22 from 63,694; 2,232 remain above the
61,440 goal. Static SRAM remains 3,880 bytes. All 79,360 AVR reference cases
pass, including every signed-byte axis pair on the clear-endpoint path,
speeds 0/1/2/3/4/7/8/255, melee priority, guide outcomes, blocked and clear
partial steps, coordinate wrapping, and callbacks that change coordinates,
move counters, work, or transition state. Full call traces and final state
match the C reference.

Forty-eight CUzeBox cases compare actual movement/collision/interaction
routines at six level-1 origins, four cardinal directions, and speeds 1/3.
They compare player state and all first 108,225 SPI bytes after each call,
plus the complete return ABI. Test-only copies redirect the first drawing
entry to the unmodified movement routine after level initialization.
Measured calls range from 32 cycles slower to 18 faster (about five faster
on average), so this is primarily a small flash/stack saving. All sixteen
sprite/HUD comparisons also match, retaining a 138-byte fixture stack guard.
Reports and prior firmware are in `build/player-axis/`. These focused checks
do not constitute a full TAS replay or whole-game timing/stack proof.
The existing emulator executable was reused.

## Scrolling descriptor window

DescriptorWindow now owns Prepare's changed-camera descriptor update in
assembly. It preserves the 25-row traversal, reverse row order when scrolling
up, overlapping-copy arguments, nine small-scroll reuse directions, signed
Y reuse bounds, speculative lower-row clamp, horizontal seam refills, and
non-wrapped edge handling. Camera/cache counters and the optional projectile
budget flag retain the same updates. Prepare still handles the raster address
and wrapped scanout setup in C. No scanline instructions were changed.
The original changed-camera block is retained in
`tests/reference/descriptor_window.c`.

Prepare no longer needs its original six-byte local frame or eighteen saved
registers. DescriptorWindow saves twelve registers with the existing shared
libgcc entry/exit and has no local frame. Including the added return address,
descriptor transfer paths use ten fewer stack bytes. Fine-scroll frames
that keep the same tile origin avoid the original 24-byte frame entirely.
The two row-pointer lookups are expanded directly; this costs two bytes
versus the first helper-based version and removes its per-row call overhead.

Default flash is 63,592 bytes, saving 80 from 63,672; 2,152 remain above the
61,440 goal. Static SRAM remains 3,880 bytes. All 50,688 AVR reference cases
pass: 25,344 each for wrapped and non-wrapped builds, covering every camera X,
all byte Y values during full refills, all nine reuse directions at vertical
boundaries, every old/new X pair, sentinel handling, exact read/copy order,
row contents/guards, counters, and budget state.

All 208 real Prepare comparisons in CUzeBox also pass. They compare the 25
descriptor rows, cache/counter/budget state, raster setup, wrapped code-table
targets, and return ABI through fine/coarse scrolling, horizontal wrapping,
both vertical directions, lower clamps, and forced refills. Tested Prepare
calls save 109 to 674 cycles (388 average). The sixteen sprite/HUD comparisons
also pass and retain the 138-byte fixture stack guard. This does not establish
a whole-game stack bound or frame-budget certification. Reports and prior
firmware are in `build/descriptor-window/`. No full TAS replay was run; the
existing emulator executable was reused.

## Resident file services and the next assembly boundary

The default build replaces the application's 3,470-byte PetitFatFs/SD code
with a byte-oriented adapter over BL5's existing FAT sector services. Root
8.3 lookup, partial reads, discarded bytes, size checks, seeks, EOF and error
propagation remain in the adapter; cluster traversal and SD commands belong
to the resident loader. BL5 5.0.6+ is required. Missing/incompatible code
produces ERR BOOTLOADER REQUIRED.

The adapter borrows 512 inactive palette bytes, not new static SRAM. Palette
expansion follows the final gameplay/demo SD read. PAUSE.DAT is now sector
aligned (GPS2, 3,840 bytes), allowing the borrowed palette sector to be
restored in the final SD read. Cold link fields in workspace gaps remain
untouched; the deferred 93-byte workspace prefix is restored after file access.
Update PAUSE.DAT together with the firmware.

Bootloader detection and shared SPI setup were then moved to assembly, with
C references retained. The setup merges DDRB's two masked updates while both
peripherals are deselected. Final port/direction/clock values match all 65,536
initial-byte/mode cases; signature/version logic matches 66,560 cases.
Actual resident addresses/API calls are tested in AVR and CUzeBox fixtures.

Default flash is 61,348 bytes: 2,244 saved from 63,592, leaving 92 below the
61,440 limit. Static SRAM is 3,879 bytes (one fewer), leaving 217 for stack.
BL5 builds reject boot-section overlap even with the oversize flag enabled.
TAS_COMPAT=1 defaults to the original reader (BL5=0), preserving oversize
emulator reference runs without resident boot-section overlap. That build is
64,056 bytes and passes the first 320 TAS updates. The default build is restored.

All 12,530 read/seek cases pass over a synthetic fragmented BL5 API, including
high cluster bits, cache invalidation, null reads, aligned buffer aliasing,
EOF and error clock restoration. Real loader tests cover menus, all character
combinations, solo/co-op startup, normal/demo palettes, pause/restore, route
CRC/seeks and missing/corrupt assets. Pause loading leaves 114 untouched guard
bytes in its fixture. Sixteen sprite/HUD comparisons match the prior firmware
(139-byte guard versus 138). These do not certify worst-case stack/frame timing
or a complete TAS. Reports/prior firmware are in build/bl5/; the existing
emulator executable was reused.
