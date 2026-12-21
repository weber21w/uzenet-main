# Full-color / 256 KiB experiment

Work branch: `experiment/full-color-256k`.
Original implementation: `baseline/nes-128k` at `a475106`.
These are local branches; no remote or publication has been created.

The full-color port is a **separate version requiring 256 KiB SPI RAM**.
Its cartridge is `build/full-color-256k/game/GAUNT256.UZE`; the normal 128K
cartridge is `default/GAUNT128.UZE`. Retain those names on the SD card.
Each loader selects its own cartridge, so both can coexist with independent
embedded save slots. Older measurement notes below retain their original filenames.
The normal 128 KiB game remains the `default/Makefile` build. Full color has
its own component entry point, `experiments/full-color/Makefile`, and writes
only beneath `build/full-color-256k/`. It is not an automatically selected
graphics mode of the 128K cartridge. Asset/module reports identify it as
`gauntlet-full-color-256k`; the cold loader rejects fewer than four 64K banks.
The streamed-word renderer now has an integrated experimental cartridge.
Controller-driven checks reach the first room through the real menus/BL5,
move and fire, and resume after the stats screen. It is not release-ready:
composition misses many deadlines, and special presentation remains pending.

From the game directory (override `PYTHON` for the local interpreter):

```
make -f experiments/full-color/Makefile assets
make -f experiments/full-color/Makefile renderer
make -f experiments/full-color/Makefile verify-assets
make -f experiments/full-color/Makefile bench
make -f experiments/full-color/Makefile word-assets
make -f experiments/full-color/Makefile game
make -f experiments/full-color/Makefile game-check
```

The `game` target writes `build/full-color-256k/game/Gauntlet.uze`; it uses
normal progression, Uzenet, saves and the original simulation. A testing
preset is available through `tools/build_full_color_game.py --test-preset 1`.
The other targets build assets/components; none publishes a release. The renderer target retains the local
frame-fixture prerequisites described below. Avoid parallel execution of
asset regeneration and renderer/benchmark targets.

The folder previously had no Git repository. The baseline records source,
kernel, tools, tests, the supplied alternate sheet and the current packed game
assets. ROM inputs, emulator executables, captures and build outputs remain
local ignored inputs. Older tests also depend on local `build/` reference
fixtures. The sections below record successive measurements; later entries
supersede earlier snapshots. The normal `default/Gauntlet.uze` is rebuilt only
for the gameplay/menu corrections explicitly noted below.

## What works so far

* Full-sheet export: all 616 cells (592 nonempty), preserving the source's
  16 opaque RGB colors as their 15 distinct Uzebox DAC colors. Transparency
  and opaque black stay distinct. No room-dependent shade reduction.
* All-level material exporter: 354 level/exit records, including weakened
  generators, hidden contents, wall joins and both native CHR phases. This
  is a validated asset catalog, **not all-level playable firmware**; see
  the final section for the remaining renderer/bank limitation.
* Contiguous 16x16 frame bank: 78,848 bytes, verified at SPI address 131072
  on a 256 KiB CUzeBox configuration, without aliasing lower memory.
* Alternative direct-tile bank: 1,988 unique 8x8 tiles, 63,616 pixel bytes
  plus a 4,928-byte cell directory: **68,544 bytes total**. Every frame
  reconstructs exactly. Pixels are pre-encoded for the current pair LUT.
  The frame and tile banks are alternative formats, not simultaneous loads.
* Existing assembly compositor: **744** real-emulator comparisons match a
  pixel oracle across source artwork and original hero poses, including
  aligned and unaligned positions and untouched cache guards.
* New direct SPI-to-striped-cache assembly uploader: **198 flash bytes**,
  **681 cycles per 8x8 tile**, zero static SRAM or temporary image buffer.
  All 40 physical cache slots and a 64 KiB SPI-bank crossing pass: 120 cases.
* Proposed 64-slot layout: another 192 upload cases pass at the same 681
  cycles/tile, including bank crossings and surrounding SRAM guards. The
  uploader remains 198 bytes and adds no static SRAM.

## Live-view cache audit

The audit captures 24 consecutive updates for each of four real game
fixtures after 30 warmup updates. It retains normally generated enemies;
players are positioned in the lower courtyard with testing health. The host
reconstruction provisionally replaces ghosts, grunts, demons and heroes with
alternate artwork. Other terrain and objects remain native.

| Level | Players | Native world patterns, maximum | Candidate patterns, maximum |
|---|---:|---:|---:|
| 9 | 1 | 81 | 85 |
| 9 | 2 | 81 | 89 |
| 10 | 1 | 37 | 41 |
| 10 | 2 | 37 | 45 |

Patterns cover a 31-by-25 guard window. A RAM-only 64-slot cache overflows
every sampled level-9 view; it fits all sampled level-10 views. HUD and
projectile overlays are excluded, and player two uses a fixed pose in this
capacity model. The mixed native/alternate colors are not yet constrained to
a final shared 16-entry palette. These are neither final art mappings nor
whole-game performance measurements.

A greedy host model placing 37 common terrain patterns in flash fits all 96
views within 52 RAM tiles, leaving 12 slots as a provisional projectile
reserve. Those flash pixels would occupy 1,184 bytes at four bits per pixel,
before addressing, alignment and renderer code. This is not a validated
worst-case projectile budget. Without that reserve, 25 flash patterns (800
pixel bytes) suffice for the sampled views. A mixed flash/RAM scanline still
needs a cycle-exact implementation; fitting the pattern count alone does not
prove it can maintain the current pixel timing.

`cache-layout.h` proposes reusing the existing 3,328-byte video allocation:
744 descriptor bytes at 0x0100, a 257-byte pair palette at 0x0400, a separate
240-byte monochrome HUD bitmap at 0x0501, and 2,048 bytes of striped tile
cache at 0x0600. The descriptor guard row uses the existing last-row buffer.
Only the isolated cache uploader has been tested against this layout; the
game's HUD and renderer have not been replaced.

The existing game borrows video workspace during logic updates. Thus warm
cache retention is hypothetical: a cold refill of 52 tiles costs 35,412
cycles for upload alone. Descriptor construction, background/sprite
composition, logic and interrupts are additional. The next experiment must
prove mixed flash/RAM scanline timing and budget this workspace reuse before
claiming full-color frame rates. The normal build has only 42 flash bytes
free, so the hybrid also requires code/data replacement or savings.

The upload probe is deliberately linked into an inactive function in a
disposable cartridge and executed through the isolated call harness. It is
not installed into the normal game. It requires the same exclusive SPI/cache
ownership as existing foreground drawing; caller-side scheduling is not yet
implemented. Always reuse `default/cuzebox.exe`; do not copy it.

## Measured component costs

All counts are CPU cycles measured in CUzeBox, including the call harness's
entry/return overhead. Audio/video interrupts were disabled for isolated
component measurements. These are not gameplay FPS or frame-deadline tests.

| Hero | Original composition mean | Full-color composition mean |
|---|---:|---:|
| Warrior | 5,695.7 | 5,663.1 |
| Valkyrie | 5,710.0 | 5,624.6 |
| Wizard | 5,278.8 | 5,578.4 |
| Elf | 5,182.9 | 5,556.9 |

There are 24 poses and three fine-position pairs per hero. Differences reflect
opaque-pixel patterns, not a new per-color rendering penalty. The overall
hero mean delta is +138.9 cycles; individual cases range from -469 to +906.
Full-color samples from across the sheet range from 3,114 to 7,944 composition
cycles. Fetching a 128-byte frame adds 2,391 cycles in the existing SPI reader;
allocation and copying the underlying backgrounds are additional costs.

The generic SPI reader measures 375 cycles for 16 bytes, 663 for 32 bytes,
2,391 for 128 bytes and 9,303 for 512 bytes. Its sustained rate is 18 cycles
per byte including the loop, consistent with its assembly schedule.

## Architecture decision still open

### Mixed-source pixel-loop timing proof

`mixed-scanline.S` now implements a 124-byte inner loop with 64 packed RAM
tiles and 64 direct-color flash tiles. `check_full_color_scanline.py` compiles
and disassembles it, then models the linked instructions with AVR instruction
cycle costs. All 20,224 cases / 380,928 pixels pass exact color and six-cycle
output-spacing checks. Coverage includes every descriptor pair, every tile
row, LUT page crossings, the last RAM/flash slots, and randomized 240-pixel
lines. This is a host instruction model, not yet a CUzeBox video capture or
hardware timing measurement.

The flash path uses eight-bit DAC pixels, avoiding a palette lookup. Each
tile row is split into two four-pixel halves in separate 256-byte pages.
That costs 64 payload bytes per flash tile instead of 32: the proposed 37
terrain patterns have 2,368 payload bytes. The simple fixed layout reserves
4,096 bytes for all 64 slots, plus any required alignment padding. This cost
has not been fitted into the cartridge. Direct-color flash tiles may retain
colors outside the RAM sprite palette; the RAM palette policy remains open.

Both paths prepare the next descriptor while emitting the current tile.
Two shifts produce its byte offset and its flash/RAM flag together, avoiding
a multiply and separate comparison. The final pair lookup explicitly resets
the LUT high byte, including when encoded pair 255 crosses the page boundary.
The loop has no stack or SRAM writes. It deliberately has no bounded line
tail: the caller must supply an entry and exit path before it can be used by
the kernel. Fine-scroll heads, line tails, sync/audio, HUD and foreground
cache construction remain to be implemented and measured. Thus the current
width is supported by the inner-loop schedule, not yet proven for a complete
game frame.

### Bounded line and native execution

The initial `generate_full_color_line.py` expanded the same core into an aligned 240-pixel
line with a black leading guard sample, exactly 240 visible pixels, a black
trailing sample, and a return. It reads 30 subsequent descriptors including
one guard descriptor. This first bounded version deliberately unrolls the
tiles instead of adding an exit test to the saturated pixel schedule. It is
3,736 code bytes; that is a prototype cost, not an accepted final cartridge
layout. The normal renderer remains untouched.

The bounded instruction model passes 3,072 cases / 737,280 visible pixels,
including every tile row and RAM/flash boundary slot, with six cycles between
all outputs including the black edges. Execution from the leading guard
output through return takes 1,451 cycles. The first visible pixel appears six
cycles after that guard, and black resumes six cycles after the last pixel.

`bench_full_color_line.py` builds a separate minimal AVR cartridge and runs
40 cases through the existing CUzeBox executable. Every case returns in
1,455 cycles including the four-cycle debugger call gate, or 1,451 cycles
for the line itself. It verifies descriptor consumption, stack return and
PORTC ending black. Pixel colors and individual output spacing are checked
by the linked-instruction model; the native benchmark checks total execution
time and end state. The disposable ROM has no game, sync or interrupts.

Against an approximately 1,820-cycle complete line, this leaves roughly 369
cycles before accounting for call/setup overhead, sync and audio. Fine-scroll
heads, the fixed HUD and whole-frame integration remain outstanding. The
benchmark does not establish full-game 60 Hz operation or cache-update cost.
Its report is `build/full-color-256k/line-probe/result.json`.

### Fine scrolling, all eight phases

The generator now accepts fine offsets 0 through 7. It suppresses pixels on
the left, emits exactly 240 source pixels, and returns after the correctly
timed black edge on the right. Unaligned views consume part of a 31st tile.
The descriptor fixture includes a guard entry because the flash and RAM
paths fetch their next descriptors at different pixel phases.

A compensating `(7 - fine) * 6`-cycle prefix makes the first visible pixel
appear at cycle 48 and trailing black at cycle 1,488 for every phase. The
complete routine therefore now takes **1,493 cycles**, including its return,
for every offset. These figures supersede the initial unpadded aligned
routine's 1,451-cycle total above. The prefix is a scheduling placeholder
that can later be combined with line setup; no such saving is assumed yet.

All eight phases pass 24,576 model cases / 5,898,240 visible pixels with exact
color, fixed screen-edge timing and six-cycle pixel spacing. CUzeBox passes
320 native cases at 1,497 cycles including the four-cycle call gate, with
correct stack return, descriptor consumption and black output. Each phase
is compiled and tested separately. This does not put eight expanded copies
in the game: that would be too expensive. Sharing or otherwise reducing the
expanded scanout code remains necessary before integration. Horizontal
scroll phase timing is tested, but continuous video sync, HUD, audio and
live foreground cache updates are still absent from this standalone ROM.

Per-phase model reports are `bounded-scanline[-fineN]-check.json`; native
reports are `line-probe/result[-fineN].json`. Both are under
`build/full-color-256k/`. Run the following pair for each offset 0 through 7:

```
python tools/check_full_color_scanline.py --bounded --fine 7
python tools/bench_full_color_line.py --fine 7
```

### Compact paths for every scroll offset

The generator's `--compact` test path replaces the expanded aligned routine
with a **178-byte** bounded loop, including the delay prefix and both ending
paths. The equivalent expanded phase-zero routine with that prefix is 3,820
bytes: a reduction of 3,642 bytes (95.3%). This is a saving in the experimental
renderer, not recovered space in the normal cartridge.

The next-descriptor pointer begins at low address 0x22. After the thirtieth
postincrement read it reaches 0x40, clearing bit 5. BST samples that bit in an
existing spare cycle; the AVR T flag survives subsequent pointer operations.
Balanced BR[T]S/BR[T]C paths finish the line without lengthening any pixel.
The flash half-row pointer uses ANDI instead of SUBI to preserve the carry
flag that identifies the next tile's source. A small counted delay replaces
the expanded prefix, outside the visible pixel stream.

All eight compact offsets now pass: 24,576 model cases / 5,898,240 pixels and
320 native CUzeBox cases, at the unchanged 1,493 line cycles (1,497 with call
gate), first pixel cycle 48 and black cycle 1,488. The expanded generator
remains available as a reference.

For offsets 1 through 7, the head decodes the first tile into registers before
visible output begins. Its remaining pixels then share one output path for
RAM and flash, allowing a correctly timed jump into the middle loop. That
loop handles 29 full tiles; separate short ending paths emit the requested
fraction of the 31st tile and return to black. The phase-zero path loops over
all 30 tiles directly. The shifted paths additionally clobber r3 through r9;
the future video interrupt wrapper must preserve the game's registers.

| Fine offset | Compact code bytes |
|---|---:|
| 0 | 178 |
| 1 | 364 |
| 2 | 384 |
| 3 | 404 |
| 4 | 428 |
| 5 | 448 |
| 6 | 468 |
| 7 | 492 |

`generate_full_color_line.py --all-compact` emits all eight uniquely named
entries plus a 16-byte word-address entry table. The combined AVR assembly
links successfully at **3,182 bytes**, with no static data or BSS allocation.
Native execution tests above use each phase's standalone fixture; the bundle
has been linked and sized, but not installed in the game. Entry selection and
register preservation happen outside these measured routines. The 4,096-byte
flash terrain bank and any alignment padding are additional costs.

The standalone fixture places the lookahead descriptor buffer at
0x0522, within the proposed HUD workspace, clear of the tile map, pair LUT and
cache. It holds 30 descriptors plus one guard for shifted views. No integration
policy is implemented yet: filling that buffer and
restoring/rebuilding the HUD before its next scanout have costs that must be
budgeted. The loop must not be given an arbitrary descriptor address, and its
read-only behavior does not remove this caller-side requirement. It also
clobbers r24 and T in addition to the original core's registers/flags.

```
python tools/check_full_color_scanline.py --bounded --compact
python tools/bench_full_color_line.py --compact
python tools/check_full_color_scanline.py --bounded --compact --fine 7
python tools/bench_full_color_line.py --compact --fine 7
python tools/generate_full_color_line.py --all-compact
```

Reports: `bounded-scanline[-fineN]-compact-check.json` and
`line-probe/result[-fineN]-compact.json` under `build/full-color-256k/`.

### Combined sync/audio and descriptor-copy probe

`timed-line.S` now wraps compact scanout with the existing kernel HSYNC/mixer
and incremental descriptor copying. Copying an entire 31-byte row during one
blanking interval would exceed the remaining budget. Instead, the next row
is filled four bytes per scanline and three on the eighth line. Two buffers
begin at 0x0521 and 0x0561; their lookahead pointers begin at low addresses
0x22/0x62 and both satisfy the compact loop's bit-5 termination rule. Each
buffer has a guard byte, so this borrows 64 bytes of the proposed HUD area.
The active buffer remains untouched while the inactive one is filled.

`bench_full_color_hsync.py` builds a disposable cartridge that preserves the
normal cartridge's actual HSYNC and mixer machine code, including speech
branches. It invokes the new wrapper against all eight compact entries. All
**2,048 stateful native line cases** pass at **1,820 cycles including the four-cycle call
gate**, equivalent to CALL plus the routine's 1,816 cycles. Tests cover both
buffer directions, all eight tile rows, silent channel amplitudes, active
noise with both divider/tap paths, speech bits and speech-byte refill. They
verify incremental copy contents, active-buffer preservation, sync-counter
decrement, pulse-phase advancement, output of the previous audio sample,
speech refill, stack return and final black video output. UART queues are
empty in this probe; network receive/transmit branches are not covered.

The wrapper is now 120 code bytes and contains **60 padding cycles** available
for remaining line bookkeeping. Tile-row advancement and buffer swapping
consume a balanced ten cycles after scanout. On row 7 it resets the RAM/flash
tile-row pages, selects the newly filled buffer, and points the copy destination
at the old buffer. The source pointer already addresses the next contiguous
31-byte map row. Other rows increment the tile-row pages with matching timing.
The probe uses a compile-selected entry for each fine offset: runtime entry
selection and frame-level register preservation still need implementation.
There is no VSYNC sequence or full displayed frame yet, and no HUD rebuild or
foreground full-color cache updates. Thus this establishes a combined active
scanline budget with real audio, not full-game 60 Hz operation.

```
python tools/bench_full_color_hsync.py
python tools/bench_full_color_hsync.py --burst-only
```

Evidence: `build/full-color-256k/hsync-probe/result.json`. The normal UZE hash
remains unchanged, and the tool always reuses `default/cuzebox.exe`.

The stateful tests execute 32 successive lines per scenario, initializing the
renderer pointers only before the first line. They verify every partial copy,
source/destination pointer, page advance and buffer swap. An additional
uninterrupted 32-CALL driver runs once at each of the eight fine offsets, with
no debugger interventions between lines. Each burst takes **58,248 cycles**:
32 x 1,820 plus the four-cycle test gate and final four-cycle driver return.
All four swaps, the sync counter, oscillator phase, final buffer contents and
black output match. The burst-only evidence is `hsync-probe/result-burst.json`;
the regular command also runs these bursts after the detailed line checks.

### Vertical fine-scroll entry

`prime-rows.S` adds a **62-byte** pre-visible setup routine. Given the current
map-row source, active buffer, base tile pages and fine Y from zero through
seven, it copies the current 31-byte descriptor row and `fineY * 4` bytes of
the next row. This compensates for the shortened first tile: its remaining
visible lines finish the next buffer just before the first swap. It clears
both guard bytes and leaves all source/destination pointers and tile pages
ready for `timed-line.S`.

Native execution measures **246 to 440 cycles** for setup, including RET but
excluding the four-cycle call gate. Setup occurs before visible scanout;
every following line still takes 1,820 cycles including CALL. The burst test
now runs **128 uninterrupted 32-line bursts**, covering all 8 horizontal x 8
vertical offsets and both initial buffer banks: 4,096 native scanlines. All
bursts pass the exact 58,248-cycle total and checks for primed contents, both
guard bytes, four buffer swaps, final partially loaded next row, source and
destination pointers, tile pages, sync counter, oscillator advancement and
black output. The renderer state is not reset between lines. Current evidence
is `hsync-probe/result-burst.json`; use `--burst-only` for this focused check.

The map source remains finite fixture data, not a scrolling world-stream
producer. HUD rebuilding, VSYNC, frame boundaries and real game cache traffic
remain outstanding. A full displayed frame and full-game 60 Hz performance
have not yet been demonstrated.

### Fixed one-row HUD scanout

`hud-line.S` supplies a separate monochrome HUD path: 240 pixels per scanline,
eight lines per bitmap, white DAC 255 on black. It consumes 30 bytes per row
from the proposed 240-byte bitmap and reads one harmless lookahead byte. The
read pointer is corrected before return, so eight calls advance exactly 240
bytes. It does not allocate RAM tiles or write the bitmap.

The pixel routine is **116 bytes**, and its sync/audio wrapper is 32 bytes:
**148 bytes total**. Pixel-only timing is 1,495 cycles including return; visible
pixels start at cycle 48 and black resumes at 1,488, matching world scanout.
The wrapper compensates for setup differences so HUD and world have the same
horizontal placement relative to HSYNC and the same 1,820-cycle CALL interval.
It calls the same actual cartridge mixer as the world probe.

The linked-instruction checker passes **384 patterns / 92,160 visible pixels**,
including every uniform byte value and randomized rows. Native execution
passes an uninterrupted eight-line HUD burst at **14,568 cycles**, including
the test gate and final driver return. It checks the exact 240-byte pointer
advance, bitmap and lookahead preservation, sync counter and final black.
The existing 128 vertical/horizontal world bursts still pass in the same
fixture. Evidence is `hud-check.json` and `hsync-probe/result-burst.json`.

```
python tools/check_full_color_hud.py
python tools/bench_full_color_hsync.py --burst-only
```

### HUD-to-world handoff

`hud-handoff.S` now joins the eight HUD lines directly to world scanout,
using existing line padding to prime the overlapping descriptor buffers.
After HUD line 2 it copies 12 descriptors into bank 0x0521, then another
12 after line 3 and the final 7 plus guard after line 4. The second bank at
0x0561 is filled in chunks of 14, 14 and 3 after lines 5, 6 and 7. Each
destination's HUD pixels have already been displayed before it is written.
Both next-row pointers then rewind to fineY*4, allowing ordinary world
streaming to continue from any vertical fine offset. World starts in bank
0x0521; subsequent rows alternate banks normally.

This is **648 bytes** of assembly, with **no additional static SRAM**.
It falls through into world scanout, avoiding a CALL/RET gap at the boundary.
The native probe passes **64 joined bursts**, all eight horizontal and eight
vertical fine offsets, each with eight HUD and 32 world lines. Each burst is
**72,808 cycles**, including the test gate and final return. Native checkpoints
also verify every HUD line boundary at **1,820 cycles** and confirm that all
not-yet-displayed bitmap bytes remain intact. The existing 128 standalone
world bursts still pass. Evidence: `hsync-probe/result-burst.json`.

Production HUD text drawing, VSYNC/full-frame timing, runtime horizontal
entry selection and gameplay cache updates remain to be integrated. The HUD
bitmap must be rebuilt before each frame because world descriptors reuse
it. These tests do not yet demonstrate a playable full-color game at 60 Hz.
Normal cartridge behavior is unchanged.

### Full-height visible-area loop

The joined native test now covers **192 visible lines** (8 HUD + 184 world)
for all 64 fine-X/fine-Y combinations. `world-loop.S` replaces an unrolled
CALL list with a **12-byte counted loop**. Its timed-line variant is 150 bytes,
including a balanced source-pointer redirect to the existing `s240_last_map`
after the 744-byte main descriptor map. This avoids streaming through the
palette area when the final row is prefetched. The frame variant reserves
three tail cycles for DEC/BRNE, preserving **1,820 cycles per line** including
the final iteration. It uses r20 as the line count and adds no static SRAM.

All 64 full-height runs pass at **349,448 cycles**, including the test gate
and final return. Checks include the ending row buffers, fine-scroll state,
source redirect, loop count, sync count and black output. The 128 shorter
world-only bursts also still pass. Both timed-line variants are linked only
in the probe for comparison; a production renderer needs just its frame
variant. This is a complete visible-area test with the actual mixer, **not
yet full-frame/VSYNC or gameplay integration**.

### Kernel interrupt and VSYNC integration probe

`frame-entry.S` adapts the full-height renderer to the real kernel's VMODE
call. It reuses the ISR's existing register preservation and keeps Timer1 in
CTC mode throughout scanout, with interrupts disabled inside the ISR. After
the visible area it generates the normal trailing HSYNC, updates frame/field
flags, clears pending timer flags and returns to the kernel. No additional
static SRAM or second register-save frame is needed.

`tools/bench_full_color_frame.py` patches only a disposable probe cartridge:
it retains the normal interrupt vectors, Timer1 ISR, mixer and VSYNC routines,
redirecting VMODE to the experimental adapter. It seeds a pre-EQ sequence and
then lets actual timer interrupts drive the renderer. The calibrated entry
wait is 1,328 cycles for this kernel/mixer and this fixed entry setup; changing
that setup requires rechecking alignment. All eight fine-Y offsets pass at
fine-X zero: **476,840 cycles per field (262 x 1,820)**, first visible HSYNC
at timer count 47, matching the displaced kernel sync phase. Checks cover
foreground register and stack preservation, map/palette boundaries, frame
flags, sync counters and eight VSYNC counter increments.

```
python tools/bench_full_color_hsync.py --burst-only
python tools/bench_full_color_frame.py
```

Evidence: `build/full-color-256k/frame-probe/result.json`. This establishes
full-field timing through the real kernel, but still uses synthetic cache
contents and host-refilled HUD bytes at debugger stops. It does not measure
gameplay, asset streaming, automatic HUD rebuilding or runtime horizontal
phase selection. The normal cartridge remains unchanged.

### Runtime horizontal phase selection

The frame probe now changes fine X and fine Y together through all eight
phases without recompiling. The last HUD line uses 14 existing padding cycles
to read the fine-X value, mask it to 0..7 and fetch its flash entry pointer.
The world loop keeps its line count in r1 while r20:r21 hold that pointer.
The adapter clears r1 before returning to the kernel. No static SRAM is added.

Each generated runtime entry restores the tile pointer with one MOVW before
falling into its existing pixel core. That one cycle exactly replaces the
cycle saved by ICALL versus CALL. Thus both pixel placement and line duration
stay unchanged. The alternate generator mode adds eight two-byte entry
instructions; the original direct-call probe retains its original entries.

The actual-interrupt test checks the selected phase and restored first-tile
pointer, register/stack preservation, map buffers, palette boundaries, frame
flags and VSYNC. All eight changing phases pass at **476,840 cycles per
field**, with first HSYNC at timer count 47. The runtime adapter's entry wait
is **1,327 cycles**, allowing for its extra line-count move. Gameplay cache
production and automatic HUD rebuilding remain the next integration work.

### Automatic foreground HUD rebuilding

`hud-build.S` adds a **52-byte C-ABI assembly routine** to expand 30 glyph
IDs into the 240-byte monochrome HUD bitmap. It reads eight bytes per glyph
from flash and writes directly in scanline order, using no temporary image,
SPI transfers or new static SRAM. The probe reuses the existing 30-byte
`s240_hud_map` for glyph IDs. The measured rebuild is **2,777 cycles** through
RET, excluding CALL (about 0.58% of a field).

The probe's foreground loop consumes the frame-ready flag and rebuilds the
bitmap after the ISR releases its overlapping descriptor buffers. It also
builds the initial HUD before enabling interrupts. No debugger bitmap writes
occur between frames. The actual-interrupt run still passes all eight
changing horizontal/vertical phases at 476,840 cycles per field, checking
the rebuilt pixels before every frame, map/palette boundaries, C-ABI saved
registers and stack, and VSYNC progression.

The fixture uses a synthetic 256-glyph flash bank to exercise every bitmap
bit and glyph indexing; game HUD text/font conversion and live gameplay
cache production are still pending. The earlier all-register idle-loop test
remains evidence for ISR preservation; the active foreground test checks
C-ABI saved registers because its polling and drawing use scratch registers.

### Real status formatter and HUD glyphs

The frame fixture now imports the existing `HudInventoryText` and decimal
assembly directly from `foreground.S`, redirecting its output into the
existing HUD ID map instead of the live palette LUT. It calls the existing
`DivideByTen` implementation. Thus the formatter's truncation and inventory
rules are shared with the game, rather than independently reimplemented.
Its foreground refresh loads actual health, treasure, key and bomb globals
before building the bitmap.

The synthetic font is replaced by the 20 original HUD glyphs from
`tools/hud_font.json`, the game's 26 shifted letter glyphs and percent glyph:
**47 glyphs / 376 bytes** in the disposable probe's flash bank. This is an
experimental font placement; the baseline continues to stream its first
20 glyphs from SPI RAM. Production flash/SPI placement remains to be chosen.

Native tests change real status values between frames, including zero,
65535, inventory 255, and decimal-width boundaries, and compare all 240
bitmap bytes against independently formatted expected text. All eight
changing scroll phases retain the 476,840-cycle field period. Complete
format-and-rebuild costs **3,303 cycles** for the initial normal HUD,
including its final return (about 0.69% of a field); this measurement excludes
the caller's CALL. Normal status display is now exercised; level notices,
join text and live world cache production are still integration work.

### Real level-9 terrain and foreground SPI uploads

`full_color_scene.py` builds a 31x25 descriptor window from actual level-9
terrain at the earlier two-player audit camera, adding one alternate elf
pose. This view uses **49 flash terrain patterns and four RAM composite
patterns**. A scene palette retains every RAM pixel's DAC color; encoding
and descriptor reconstruction are checked against source tiles.

`python tools/bench_full_color_frame.py --scene` installs that flash terrain
bank and seeds the four packed composite tiles in upper SPI RAM. The actual
foreground code calls `FullColorTileLoad` for all four tiles on every frame,
then formats and rebuilds the real HUD. No debugger cache refills occur
between frames. Native checks compare every uploaded cache row and descriptor
buffer, and verify the selected scroll entry, palette, register/stack contract
and VSYNC. All eight changing phases pass at **476,840 cycles per field**.
The measured foreground upload plus HUD refresh is **6,046 cycles** for this
small scene, excluding its caller's CALL. Report: `frame-probe/result-scene.json`.

This starts the cache producer integration with a real terrain/hero view.
Scene planning/composition and descriptor generation still run on the host,
and the same four tiles are deliberately uploaded every frame. It does not
yet measure crowded enemy composition, moving cameras, gameplay scheduling,
cache eviction or all-level flash terrain selection.

### Crowded level-9 cold-refill test

`python tools/bench_full_color_frame.py --crowded` now uses the earlier
two-player level-9 host composition capture: two heroes and 12 mapped
ghost/grunt/demon actors, with other artwork remaining native. The capture
is decoded back to exact DAC bytes and combined with terrain guard cells.
It is a static mixed-art snapshot, not a live enemy simulation or final art
mapping.

This window needs **49 flash terrain patterns and 40 RAM patterns**, leaving
24 of the 64 RAM slots unused. Foreground AVR code uploads all 40 tiles from
SPI RAM on each frame and refreshes the real HUD. The native test poisons
the cache between frames, then checks every uploaded row, so stale contents
cannot conceal an incomplete refill. Eight changing scroll phases pass
through the real interrupt/VSYNC sequence at **476,840 cycles per field**.

The initial upload plus normal HUD refresh measures **30,706 cycles**,
excluding its caller's CALL: approximately **6.44% of a field**. That covers
transfers and HUD work only; enemy scheduling, host composition, descriptor
planning, shots and moving-camera updates are not in that number. Probe
code now places its uploader/fixture load sequence in separate disposable
flash space to keep the original kernel entry and divider intact. Evidence:
`frame-probe/result-crowded.json`.

### AVR descriptor-window loading and camera changes

`window-load.S` adds a **36-byte assembly wrapper** around the existing bulk
SPI reader. It loads the main 744-byte map and separate 31-byte guard row
from a staged packet at SPI address 240000, above the exported atlas. It
uses the existing descriptor SRAM, with no new scratch buffer or static RAM.

`python tools/bench_full_color_frame.py --windows` alternates two distinct
level-9 windows at cameras (32,280) and (40,280), sharing the same 49 flash
patterns, 40 RAM patterns and exact-color palette. The host stages each
775-byte packet in SPI; foreground AVR code transfers it, uploads all 40
tiles and rebuilds the HUD. The test invalidates both descriptor SRAM and
RAM tiles between frames, then verifies their reconstructed contents.
All eight fine-scroll phases retain the 476,840-cycle frame period through
real Timer1 interrupts and VSYNC.

The measured initial complete refresh is **44,847 cycles**, excluding CALL,
approximately **9.40% of a field**. This includes descriptor transfers,
tile transfers, status formatting and HUD pixels. Report:
`frame-probe/result-windows.json`. Packets and composition remain host-built;
this is a camera-window transfer test, not live gameplay. The saved crowded
capture supplies actors inside its original bounds; newly exposed cells
and guard cells use native terrain, without extrapolated enemies. Live
world-to-descriptor planning, composition, actor updates and cache reuse
remain to be integrated and timed.

### In-place AVR pattern-ID resolution

`window-resolve.S` adds **32 bytes of assembly** that translate the loaded
744 main-map bytes and 31 guard bytes from pattern IDs into flash/RAM
renderer descriptors. It uses a page-aligned **256-byte flash dictionary**
and rewrites the map in place, adding no static SRAM or temporary window.
All incoming IDs must have dictionary allocations established beforehand.
The fixture dictionary assigns its 49 flash and 40 RAM patterns directly;
this pass does not allocate slots, evict cache entries or compose pixels.

`python tools/bench_full_color_frame.py --resolve` sends raw pattern IDs
through SPI for both alternating camera windows. The AVR loads and resolves
them, cold-refills the tile cache, then rebuilds the HUD. Native comparisons
verify the resolved map and separate guard row against the expected renderer
descriptors, including after deliberate invalidation between frames.
All eight fine-scroll phases retain the 476,840-cycle field period.

The measured initial refresh is **53,395 cycles**, excluding CALL, or about
**11.20% of a field**. The lookup adds **8,548 cycles** relative to the
descriptor-packet path, including its call. Evidence:
`frame-probe/result-resolve.json`. This moves descriptor translation onto
the AVR; host composition, camera-window extraction and dictionary/slot
allocation are still explicit fixture inputs, not measured gameplay work.

### AVR cold-window slot allocation

`window-allocate.S` adds **134 bytes of assembly** to replace fixed RAM slot
assignment and the unrolled upload list. For each incoming pattern ID, the
AVR emits its flash descriptor or assigns the next RAM slot on first use,
uploads that pattern from SPI, and reuses the slot for later occurrences.
Both the main map and separate guard row share the same allocation pass.
The function returns its number of allocated RAM slots.

The ID dictionary borrows **128 bytes of the HUD bitmap** before HUD rebuild,
so it adds no static SRAM or persistent metadata. This prototype requires
at most 128 pattern IDs and 64 unique RAM patterns; the fixture validates
those bounds before execution. It does not yet provide a production cache
overflow policy, persistent reuse across frames, or sprite composition.

`python tools/bench_full_color_frame.py --allocate` feeds raw IDs for both
adjacent crowded windows. An independent first-use oracle checks every
resolved descriptor and uploaded cache row against its newly assigned slot;
the native return count is 40. Deliberate poisoning still forces cold
refills. Eight changing fine-scroll phases pass at 476,840 cycles per field,
including real kernel VSYNC and foreground HUD rebuilding after metadata use.

The initial complete refresh measures **55,616 cycles**, excluding CALL,
approximately **11.66% of a field**. This is 2,221 cycles above the fixed
dictionary path while eliminating its 256-byte flash dictionary and fixture
upload list. Report: `frame-probe/result-allocate.json`. Pattern identities,
pixel composition and packet staging remain host-generated inputs.

### Aligned transparent tile composition on AVR

`tile-blend.S` adds a **94-byte C-ABI assembly compositor** for one aligned
8x8 source piece. It accepts raw 4bpp pixels and a 16-entry flash remap,
preserves destination pixels where the source index is zero, and blends
opaque source colors even when their remapped destination index is zero.
It decodes/re-encodes cache pixel pairs using the same codec tables as the
game. The standalone probe relocates those tables because its startup
overwrites their original addresses; this is not a new codec format.

`python tools/bench_full_color_frame.py --compose` builds on cold allocation:
one packed pattern is loaded with deliberately changed background pixels,
then a 32-byte transparent overlay is fetched from SPI into HUD scratch at
0x581. The AVR compositor restores the expected pattern in its dynamically
allocated slot. The independent expected cache still contains the original
source pixels, so either lost transparency or incorrect blending fails the
native comparison. The HUD is rebuilt after scratch use. No extra static
SRAM is allocated.

The mixed-transparent aligned piece measures **1,215 cycles**, excluding
CALL. The complete initial refresh, including overlay transfer, measures
**57,511 cycles**, approximately **12.06% of a field**. Both camera windows
and all eight fine-scroll phases retain correct frame/VSYNC timing.
Evidence: `frame-probe/result-compose.json`.

This introduces actual AVR pixel composition for one piece. Remaining
snapshot patterns are still host-composited. Clipping, unaligned piece
placement, flash-background-to-RAM promotion and applying draw commands for
all actors remain integration work; this measurement is not the total cost
of composing every actor in a crowded scene.

### Full aligned draw-list workload and remaining deadline miss

`python tools/bench_full_color_frame.py --jobs` now reconstructs all 40 RAM
patterns on AVR from their original native terrain backgrounds plus overlay
commands. The host derives commands by comparing captured final pixels to
the actual background; this preserves exact source colors, but does not yet
generate commands from live actor state. The existing first-use allocator
chooses slots; `tile-jobs.S` fetches and blends each overlay into that slot.

The initial straightforward list took **130,630 cycles** and missed the
next HUD deadline. `tile-blend-mask.S` adds explicit opacity, fast opaque
rows/pairs, and skipped empty rows; fully opaque encoded pairs copy directly.
The SPI command stream omits pixel bytes for empty rows. These changes lower
the initial complete refresh to **109,538 cycles** (about 16.1% less).
No draw command or actor content is dropped.

**This full-list case still fails the next-frame deadline.** The first
rendered frame's 40 reconstructed tiles pass the pixel comparisons; the
second reaches scanout before foreground HUD rebuilding finishes. The
benchmark deliberately raises an assertion and records `passed:false` in
`frame-probe/result-jobs.json`. Initial timing is measured with interrupts
disabled; subsequent foreground work also pays normal blank-line interrupt
cost, which is why field-percentage alone cannot establish available budget.
Further transfer/composition optimization is required before treating this
as a working sustained renderer. The smaller `--compose` case still passes.

### Within-window background reuse closes the fixture deadline miss

`background-load.S` adds **104 bytes of assembly** to avoid duplicate SPI
background uploads during cold allocation. A per-pattern alias identifies
an equal terrain background. If that alias already has a slot in this
window, the routine copies its 32 striped cache bytes into the new slot.
Otherwise it falls back to the validated SPI tile uploader. Composition is
applied only after allocation, so these copies contain clean backgrounds.
The copy preserves the allocator's dictionary pointer and C-ABI registers.
The alias table costs 40 flash bytes for this scene; no new SRAM is used.

`python tools/bench_full_color_frame.py --reuse` passes the full aligned
40-pattern draw list over both adjacent windows and all eight scroll phases.
Native checks cover every final cache row, descriptors, HUD, palette,
register/stack contract and 476,840-cycle field period. The cache and maps
are still poisoned between frames; this optimization does not assume
persistent cache ownership across gameplay updates.

Initial complete refresh falls from **109,538 to 95,150 cycles**, saving
**14,388 cycles (13.1%)**, and the prior next-HUD deadline miss no longer
occurs in this fixture. Evidence: `frame-probe/result-reuse.json`. A tested
replacement SPI reader did not improve the validated timing and was removed.

This establishes timing for host-generated aligned commands reconstructed
on AVR, not live game scheduling or arbitrary sprite placement. Generating
commands from actor state, handling unaligned pieces and dynamically
identifying equal backgrounds remain integration work. The failing
`--jobs` path remains available as the no-reuse comparison.

### Unaligned 8x8 piece compositor

`piece-blend.S` adds a **176-byte C-ABI assembly implementation** for fine
X/Y offsets 0..7. It accepts eight source rows (opacity byte plus four raw
pixel pairs), already remapped to the destination palette, and a four-slot
array for the top-left/right and bottom-left/right cache tiles. It preserves
transparent pixels, supports opaque palette index zero and writes directly
into the striped cache without extra scratch SRAM. Destination slots must
already be allocated with their backgrounds ready.

`python tools/bench_full_color_frame.py --pieces` runs isolated AVR calls
for all 64 fine-offset combinations with randomized mixed-opacity and
fully opaque source pieces: **128 cases**. An independent per-pixel oracle
checks all 2,048 cache bytes, including untouched slots, and the call harness
checks C-ABI saved registers and stack. All pass. Measured calls range from
**2,131 to 4,180 cycles**, including the test call gate.

This is a correctness-first per-pixel implementation; it is slower than
the aligned row/pair path and has not been added to the crowded frame loop.
The next integration must select the aligned fast path where possible,
allocate the actual touched cells and measure the extra unaligned work.
Evidence: `frame-probe/result-pieces.json`.

### Unaligned command in the crowded frame loop

`piece-job.S` adds a **132-byte fixture command adapter** that prepares four
reserved destination slots, fetches an opacity-bearing source piece from
SPI, invokes the unaligned compositor at offset (3,5), and replaces the
four affected map descriptors. The command reuses an actual captured art
fragment and is placed over a verified clear 2x2 terrain region common to
both camera windows. It is an additional stress piece, not an extra actor
introduced into game logic. This fixture reserves four slots explicitly;
general touched-cell allocation from live actor commands is still pending.

`python tools/bench_full_color_frame.py --piece-frame` runs that command
after the existing 40-pattern aligned draw list, using **44/64 RAM slots**.
An independent pixel oracle checks each of its four background-plus-piece
tiles, and descriptor checks ensure the reserved slots are actually used
by visible scanout. The normal cache, palette, HUD, C-ABI/stack and VSYNC
checks remain enabled, with maps and tiles poisoned between frames.

Both camera windows and all eight fine-scroll phases pass at 476,840
cycles per field. Initial complete refresh measures **102,371 cycles**,
adding **7,221 cycles** to the aligned/background-reuse fixture. This includes
four background uploads, source transfer, unaligned blending and descriptor
replacement. No static SRAM is added; the command reuses HUD scratch after
the aligned job list and before rebuilding the HUD. Evidence:
`frame-probe/result-piece-frame.json`. This proves one extra unaligned piece
fits this fixture; multiple moving actors and live command generation still
need implementation and timing.

### Opacity-aware touched-cell allocation for the unaligned command

`piece-job.S` now reads fine X/Y with the source packet and computes the
four-quadrant occupancy mask on AVR from the eight source opacity rows.
It allocates consecutive slots only for occupied quadrants, prepares only
those backgrounds and replaces only their map descriptors. Empty quadrant
slot entries are marked 255; the pixel compositor never dereferences them
because their source pixels are transparent. The adapter returns the number
of slots allocated. Its code is now **262 bytes**, using existing HUD scratch
for the 42-byte command packet and four slot entries, with no new static RAM.

The frame test varies piece offsets between frames. Its eight cases require
1, 4, 4, 2, 2, 4, 4 and **0** cells respectively, the last using an entirely
transparent source. Native map and pixel comparisons verify compact slot
numbering and preservation of terrain descriptors for unused quadrants.
The first returned allocation count is checked independently. Cache demand
is 40..44 slots, and every case retains the 476,840-cycle field period.

The initial one-cell refresh measures **100,569 cycles** without interrupts.
The test now also times real foreground refreshes with ordinary blank-line
interrupts enabled: **114,732..120,971 elapsed cycles** across these cases.
The smallest measured gap from completed foreground work to the next kernel
render entry is **4,615 cycles**. Thus this fixture fits, but has little room
for game logic; more optimization is needed before claiming a complete game
at this speed. The metadata is rebuilt each window, and commands are still
host-staged rather than generated from live actor state. Evidence remains
`frame-probe/result-piece-frame.json`.

### Wider foreground margin through clean-background preparation

Background reuse now records the **first allocated clean slot per background
group**, rather than waiting for a particular canonical pattern to appear.
The group table borrows HUD scratch at 0x581 during allocation; the aligned
job source later reuses that same memory. For this scene the allocator
initializes 128 ID entries plus 40 group entries, still inside the existing
HUD bitmap. No persistent SRAM is added. Group identities remain fixture
metadata derived from the host's exact background bytes.

`FullColorCacheCopy` is shared with the unaligned command. It copies striped
rows using displacement loads/stores, advancing only the high pointer bytes.
The unaligned command uploads its first touched background once, copies it
into any additional touched cells, then blends. Fully transparent pieces
skip blending altogether. These copies are made before the relevant overlays
are applied, so previously drawn actors cannot leak into new backgrounds.

With unchanged content and cold-refill checks, the changing-offset frame
test still passes all eight cases. Worst measured foreground elapsed time
including interrupts falls from **120,971 to 115,917 cycles**. The minimum
ready-to-render-entry margin grows from **4,615 to 9,670 cycles**; the initial
one-cell refresh is **97,758 cycles** without interrupts. The empty-piece
case now completes in 110,111 elapsed cycles. The combined background
loader/copy code is 110 bytes and the command adapter is 314 bytes.
Evidence: updated `frame-probe/result-piece-frame.json`. This improves the
fixture's available margin; live actor command generation and game logic
cost are still absent from it.

### Runtime projection from live world coordinates

`piece-project.S` adds **76 bytes of assembly** that read the actual
`player_px/player_py` and `s240_x/s240_y` globals. It subtracts the camera
rounded down to a tile boundary, leaving fine camera scroll to the raster.
The command adapter computes tile row/column and the descriptor address
on AVR, then uses the projected low bits for opacity occupancy and blending.
Its map destination is no longer a compile-time constant. The adapter is
now 376 bytes. SPI supplies only the 40-byte source artwork; its former
two coordinate bytes are eliminated. No static SRAM is added.

The frame fixture moves the player coordinates between eight verified clear
terrain positions while changing fine offsets and camera windows. The
independent expected map uses indices 259, 268, 290, 299, 320, 321, 351 and
352. All descriptor, pixel, allocation, ABI and frame-period checks pass.
Ten isolated projection cases additionally cover fine camera origins,
16-bit byte boundaries, the last supported coordinates, negative relative
positions and out-of-region rejection.

The initial refresh measures **97,797 cycles**; worst interrupt-inclusive
foreground elapsed time is **115,967 cycles**, leaving a minimum measured
ready-to-entry margin of **9,620 cycles**. Evidence remains
`frame-probe/result-piece-frame.json`. This connects one piece's placement
to live player state; pose selection, actor-list traversal and general draw
command generation remain fixture inputs. The projector rejects pieces
outside the supported coarse-window region (X 0..239, Y 0..183), rather than
clipping partially visible pieces. Production clipping/wrap handling still
needs implementation before replacing the game's actor renderer.

### Live elf pose selection and source conversion

`hero-source.S` adds **180 bytes of C-ABI assembly** that read live
`player_class/player_pose`, select the elf's atlas frame (including the
direction ordering), and compute its 24-bit SPI address. The routine reads
the 128-byte frame, converts its top-left 8x8 piece to explicit opacity and
the active cache palette, and passes it through runtime projection,
touched-cell allocation and blending. It borrows the existing HUD bitmap
for the frame, source piece, projected coordinates and slot map; no static
SRAM is added. Its palette remap is 16 flash bytes.

`python tools/bench_full_color_frame.py --live-pose` varies live poses
0, 1, 7, 8, 9, 15, 16 and 23 while moving between the tested map locations.
These cover animation groups, directions and the atlas's 64 KiB crossing.
Expected pixels are independently extracted from source atlas bytes. The
export checks that all 24 elf poses fit the active palette without color
substitution. All frame/pixel/map/allocation checks and ten projection edge
cases pass. Initial refresh measures **98,981 cycles**; worst measured
interrupt-inclusive foreground elapsed time is **118,727 cycles**, leaving
a minimum ready-to-entry margin of **6,862 cycles**.

Evidence: `frame-probe/result-live-pose.json`. The disposable fixture places
the raw atlas at SPI address zero to keep it separate from its background
pattern bank; production memory layout is not changed or finalized. This
prototype accepts elf class 3 and poses below 24, rejecting other classes
or unsupported poses. It draws only one 8x8 part of the selected frame.
Remaining frame parts, other heroes, live monster traversal and production
clipping still need integration before this can replace gameplay drawing.

### Complete four-piece hero integration and measured deadline miss

`hero-job.S` coordinates all four 8x8 pieces of the selected 16x16 elf frame.
The frame is fetched **once in one sequential SPI read** into HUD scratch;
each piece is converted from that same buffered frame. Its position adds
the relevant eight-pixel quadrant offset to the live projected position.
Map descriptors act as the within-hero slot dictionary, so adjoining pieces
share already allocated cells instead of erasing each other. A separate
clean-background cache slot supplies newly touched cells before blending.
Maximum reservation is nine output cells plus one clean background slot,
in addition to the crowded fixture's 40 patterns. No static SRAM is added.

`python tools/bench_full_color_frame.py --full-hero` checks the first full
hero against independently reconstructed 16x16 source pixels, including
cells shared between pieces and preservation of its clean background slot.
**Those first-frame pixels pass, but continuous frame timing does not.**
The next field deadline is missed and the measured render-entry interval
becomes **953,680 cycles (two fields)**. The benchmark raises an assertion
and records `passed:false` in `frame-probe/result-full-hero.json`.

The initial complete refresh is **109,748 cycles** with interrupts disabled.
A 512-byte pair-conversion/opacity lookup reduces repeated per-nibble work
in this full-hero prototype. The unaligned compositor now prepares row
pointers once, walks destination pairs across tile boundaries, and skips
empty rows. Its 128 isolated pixel/ABI cases pass at **2,175..3,076 cycles**
per call; the previous maximum was 4,180. The smaller `--live-pose` test
still passes. The interrupted miss trace includes time blocked inside a
render ISR, so it is not a pure foreground CPU-work measurement.

Further optimization is required for the full hero's deadline. This fixture
uses verified clear floor cells; general overlap with other actors, clipping,
other character palettes and production SPI layout remain unfinished.

### Pair blending and replacement-hero frame test

`piece-blend-pairs.S` replaces the per-pixel path in the probes with a
pair-based implementation. Even-X pieces consume four source pairs per row;
odd-X pieces assemble five shifted destination pairs. Explicit opacity
preserves both transparency and opaque index zero. The 128 isolated native
pixel/ABI cases pass at **1,548..2,515 cycles**. The four-piece path also
prepares its clean backgrounds together before applying any overlays.

The earlier full-hero stress fixture contained the capture's two heroes
plus the new complete hero. `--full-hero` now restores the captured primary
hero's 16x16 rectangle to native terrain, and the live full-hero command
replaces it. It retains 36 captured RAM patterns plus up to nine live hero
output cells and one reserved clean background slot: at most **46/64 slots**.
The active palette explicitly includes every elf pose color even when that
color no longer appears in the remaining captured patterns. No colors or
game actor limits are reduced.

All eight live poses, moving positions and camera windows pass complete
pixel/map/allocation checks and the 476,840-cycle field period. Initial
refresh is **99,715 cycles**. Interrupt-inclusive foreground refreshes take
**117,430..122,042 cycles**; the minimum ready-to-render-entry margin is
**3,544 cycles**. Evidence: `frame-probe/result-full-hero.json`.

`--extra-hero` retains the prior three-hero stress fixture separately. It
still fails the deadline and records `passed:false` in
`frame-probe/result-extra-hero.json`, with an initial 106,268-cycle refresh
and a doubled field interval. The passing result therefore reflects both
the compositor optimization and a different, explicitly recorded fixture.
Restoring the captured rectangle cannot reconstruct actors occluded beneath
that hero. This remains a rendering fixture, not a gameplay-equivalence
test; live actor traversal and gameplay costs are still unmeasured here.

### One sequential read across aligned overlay commands

`tile-stream.S` adds foreground Begin/Read/End helpers. The full-hero fixture
now opens one read for the contiguous aligned overlay data and keeps CS
asserted while each piece is blended in SRAM. The next chunk consumes the
pending sequential byte; the final pending byte is discarded before CS is
released. The byte loop retains validated 18-cycle timing. The blender must
not access SPI while the stream is open. There is no extra scratch SRAM,
and crossing 64 KiB does not require a new transaction.

The replacement-primary-hero test passes all eight complete poses and pixel,
map, ABI and frame-period checks. Initial refresh drops from **99,715 to
96,528 cycles**; worst interrupt-inclusive refresh drops from **122,042 to
118,308 cycles**. Minimum ready-to-entry margin grows from **3,544 to 7,278
cycles**. Evidence: updated `frame-probe/result-full-hero.json`.

The extra-rendered-hero stress test now completes three fields before its
next deadline miss, recorded separately in `result-extra-hero.json`. Its
third hero is only additional rendering workload; the game is still scoped
to two players, and this does not implement three-player support. These
measurements still exclude live gameplay updates and networking work.

### Scene-bounded metadata initialization and conversion loop

The full-hero probe now clears only its allocated RAM-pattern ID range and
its background-group metadata, rather than unused flash-ID entries and the
remainder of the 128-entry dictionary. This is valid for the fixture's
validated catalog bounds; the generic allocator keeps its original clearing
path. The hero converter also unrolls its four source pairs per row.

All eight full-hero tests pass. Initial refresh is **95,686 cycles**, worst
interrupt-inclusive refresh is **117,194 cycles**, and minimum ready-to-entry
margin increases from 7,278 to **8,392 cycles**. No new static SRAM is used.

Feasibility assessment: the experimental display and this rendering workload
can sustain the normal field rate, but full-game speed is unproven. Gameplay
and network work are absent, and the remaining margin is only about 0.3 ms
at the Uzebox clock. Rendering uses more CPU work than low-color drawing
unless other savings compensate; this is not yet an apples-to-apples game
benchmark. Integrated flash fit is also unproven: the existing normal ELF
uses 61,384 text + 14 initialized-data bytes, or 61,398 application flash
bytes, leaving 42 bytes under its 61,440-byte limit. The disposable probe
patches existing code space, so its success does not establish release flash
fit. Replacing the old renderer and relocating/reducing assets must be
evaluated in an integrated build before declaring the port viable.

### Compiled component flash audit

`python tools/measure_full_color_flash.py` compiles the candidate runtime
components separately and records their actual object sizes. It excludes
the probe drivers, duplicated reference entries and synthetic call gates.
It is a component audit, **not an integrated executable or fit proof**.

Candidate code is **6,256 bytes**, and counted scene/font/table data is
**5,144 bytes**, totaling **11,400 bytes before alignment**. The existing
normal ELF uses 61,398 flash bytes. Adding the candidate alongside the old
code would reach 72,798 bytes and cannot fit the 61,440-byte application area.

The old raster span from `s240_render` to the kernel ISR is **11,262 bytes**.
Replacing that entire span gives a conditional estimate of **61,536 bytes**,
96 bytes over budget before alignment. Allowing 1,276 bytes of conservative
alignment padding gives **62,812 bytes**, or 1,372 bytes over. That span also
supports frontend screens, so removing it requires porting those paths.

An additional **2,090 bytes** of separately sized old foreground drawing
functions are listed as port candidates, including HUD drawing, descriptor
window generation, stamping and player composition. None are credited as
removed yet: their callers must actually switch to the new implementation.
This identifies a possible replacement route rather than a guaranteed fit.
The audit uses one scene's data tables; all-level terrain selection, final
relocations, menu adapters, audio/network integration and actual linking
remain unresolved. Report: `full-color-256k/flash-audit/result.json` under
the build directory.

### Linked renderer module and real HUD caller adapter

The native fixture now compiles `foreground.S` itself with
`GAUNTLET_FULL_COLOR=1`. `HudInventoryText` writes the existing persistent
31-byte `s240_hud_map`, and `HudDraw` calls the bitmap adapter instead of the
old color-tile glyph cache. The adapter pads short text, clips to 30 columns,
defines the guard byte, and rebuilds the bitmap after composition. The probe
no longer extracts or rewrites the formatter/decimal assembly as text.
The normal build does not enable this option; its HUD, inventory formatter,
decimal and divide object sections were compared unchanged, and the normal
UZE SHA-256 remains `c40e4cf099c4896cc78be6ad23dea7082db5dd0798512beb8b56047922875ac7`.

`tools/link_full_color_renderer.py` links the renderer, bitmap HUD and actual
scene assets as one module. Terrain, hero remap/opacity, codec, draw-list and
font references now resolve to linker symbols. The module imports the
existing kernel/SPI functions and game-global addresses; it is **not a
complete game link**. The frame entry and hero source accept relocatable
table symbols without changing the timed instruction schedules.

Splitting the include-based prototype into objects exposed an important
link dependency: the HUD falls directly into the counted world loop. With
no CALL relocation, garbage collection discarded that loop and, in turn,
the timed-line routine. The module layout now retains the loop explicitly
and asserts that it immediately follows `fc_hud_handoff_end`. The native
linked-module test passes with these routines present.

The final linked module occupies **12,194 flash bytes**, including **5,640
asset bytes**, the existing 512-byte pair codec, and HUD/formatter routines
that replace 388 bytes of old code. It adds **zero static SRAM bytes**.
Actual placement needs no internal alignment gaps in this fixture. Counting
the shared/replaced functions only once gives an incremental **11,294
bytes**. If the complete old 11,262-byte raster span could be removed, the
conditional application estimate is **61,430 bytes**, only **10 bytes**
below 61,440. This is not a whole-game fit result: frontend conversion and
the final whole-game layout are still required, and such little headroom
is insufficient for the remaining integration work without more savings.
Other old world/composition routines remain uncredited as removable.

`frame-probe/result-linked-module.json` records eight fine-X/Y phases,
changing live elf poses and camera windows, exact cache/descriptor checks,
C-ABI preservation, and six HUD padding/boundary cases. All fields remain
**476,840 cycles**, with worst interrupt-inclusive refresh **117,271 cycles**
and minimum ready-to-entry margin **8,316 cycles**. Initial refresh is
**95,767 cycles**. These are renderer-fixture measurements: monsters and the
other hero are still captured art, and live gameplay, network processing,
speech refill, frontend support, all-level terrain selection, and live actor
traversal are not integrated.

Run from the game directory:

```
python tools/bench_full_color_frame.py --full-hero
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
```

The successful unlinked fixture saves `frame-probe/link-source.uze`; the
linker verifies its SHA-256 against the fixture report before copying asset
bytes. Linked tests use a separate result file, so they cannot accidentally
become the next source fixture. All tests reuse `default/cuzebox.exe`.
The module's ELF, binary, symbols, map, linker assertions and size report
are under `build/full-color-256k/renderer-link/`.

### Compact title/character-select raster

The full-color renderer module now includes a separate unscrolled frontend
path compatible with the existing title, player-count and character-select
assets. It retains the old four background expansion pages, 257-byte pair
palette and 32 striped cached tiles, so the artwork does not need another
format or reduced palette. `FullColorFrontPixels` is **186 bytes**;
`FullColorFrontLine` is **160 bytes**; the fixed 224-line frame entry is
**122 bytes**, for **468 bytes total**. This replaces the need for scrolling
heads, wraparound and a timer-overflow ISR in these screens. Wiring actual
menu/game mode dispatch remains future work; the default game is unchanged.

Two 31-byte descriptor buffers occupy **0x0ce1..0x0cff** and
**0x0de1..0x0dff**, within gaps left unused by the frontend's 32 cache slots.
The first row is primed before the picture; four descriptors per scanline
(three on the eighth) prime the next row. Existing menu descriptor rows keep
their layout and remain writable by the cursor, mouth/typewriter and portrait
wipe code. Native tests stage existing assets rather than run that UI logic.
There is **no additional static SRAM**.

The pixel loop has the same 48-cycle first pixel, six-cycle pixel spacing,
1488-cycle black edge and 1493-cycle return contract as the gameplay core.
`check_full_color_front.py` checks **384,000 pixels in 1,600 cases**: all
224 rows of captured screens 0/1/2/5/6/22, plus 256 mixed randomized rows.
It checks palette-index wrapping, cached pair index 255, exact descriptor
consumption and SPI launch/read timing. Minimum modeled SPI launch gap is
**19 cycles**. This is an instruction/SPI model, not hardware validation.

`bench_full_color_front.py` then executes the real kernel Timer1 ISR, SPI
mixer hook, UART service porch, VSYNC and the new 224-line raster in CUzeBox.
All six staged screens retain **1,820 cycles/line** and **476,840 cycles/field**.
The SPI mixer begins at timer count 44, putting its SYNC edge at 47 as in
the gameplay path. Foreground registers/stack are preserved and r1 returns
to zero. The fixture panorama begins at SPI **0x1ff00**, so the display
crosses a 64 KiB boundary without a special restart within the crossing line.
Actual emulator screenshots of title/player-count/elf selection were inspected:
`front-probe/menu-0.png`, `menu-1.png`, `menu-5.png`. Capturing after RUN_FRAMES
lets CUzeBox publish the drawn image; breakpoint-only stepping leaves the
presentation texture stale. Neither default UZE nor the installed emulator
executable is changed or copied.

The module omits the unused standalone HUD-line wrapper, recovering **32
bytes**. Adding frontend support therefore grows it by **436 bytes**, to
**12,630 bytes**. The conditional whole-application estimate is now **61,866
bytes**, **426 over** the 61,440-byte goal; this supersedes the earlier
61,430-byte gameplay-only estimate. Further old compositor removal is still
uncredited, and this remains a module link, not a complete game fit proof.
The linked gameplay fixture still passes with worst refresh **117,271 cycles**
and minimum deadline margin **8,316 cycles** after the menu code is included.

This 32-slot buffering scheme must **not** be selected for pause: the pause
screen uses all 40 slots, including these gaps. Pause needs a separate adapter
(its RAM-only artwork fits the new gameplay cache layout), along with blank
and error rendering and mode selection. Those are still necessary before
the complete legacy raster can be deleted. The title/select raster has fixed
224-line geometry and is not a generic replacement for every modal screen.

```
python tools/check_full_color_front.py
python tools/bench_full_color_front.py
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
```

### Forty-slot pause adapter

Pause now has its own SRAM-only entry using the **existing gameplay pixel
core, timed line and counted world loop**, with no HUD overlay. It displays
the original 240x192 image rather than using the 224-line title raster.
This avoids borrowing the title renderer's descriptor gaps, which overlap
pause slots 32..39. All forty pause slots remain available.

`FullColorPauseConvert` runs while the display is black, after the existing
GPS2 loader, number formatting and second-player panel preparation finish.
It first copies the 24 scattered descriptor rows to **0x100..0x3e7**, changing
descriptor `(value-96)/4` to the new slot index. It then shifts the 257-byte
pair palette from **0x500 to 0x400**, and each 160-byte tile row from **xx60
to xx00**. Forward copying is safe in that order. There is no new asset
format, SPI transfer, color remapping, tile loss or temporary SRAM allocation.
The converter is **96 bytes** and takes **18,795 cycles** including the native
test's return gate, approximately **0.66 ms** before interrupt overhead.

The `GAUNTLET_FULL_COLOR` branch of `PauseScreen` calls this converter after
the existing preparation. The assembly `PauseMenu` branch writes blank slot
8 and cursor slots 38/39 to the new contiguous map, preserving BACK/QUIT
selection and action results. The normal branch's object code was compared
unchanged. The ordinary cartridge remains unchanged by this pause work.

`FullColorPauseFrame` is **58 bytes** and shares the gameplay frame epilogue.
Its fixed setup primes descriptor buffers and sets fine scrolling to zero.
It pushes the shared epilogue's return address before the visible interval,
so the counted world loop returns directly there, without adding cycles to
the last HSYNC gap. Register/stack preservation and r1 restoration are checked
across repeated real kernel interrupts. Its first HSYNC is at timer count
**47**, with **1,820 cycles/line** and **476,840 cycles/field**.

`bench_full_color_pause.py` checks the normal and TAS GPS2 assets and a
randomized fixture exercising all forty slots. It compares the entire
3,328-byte video workspace to an independent conversion reference, including
bytes outside the converted regions. Six native cursor/action cases pass.
Three consecutive 192-line fields pass through the real kernel ISR, mixer
and VSYNC; `pause-probe/pause.png` was visually inspected. The test stages
the loader's prepared image and does **not** exercise SD loading or the
complete in-game pause/unpause path. Blank/error rendering and automatic
mode dispatch remain necessary before the old raster can be removed.

With conversion, pause entry, descriptor priming and the replacement menu
included, the linked module is **12,914 bytes**, with no added static SRAM.
After crediting the existing 68-byte menu only once, pause adds **216 net
bytes** to the previous module estimate. The conditional application estimate
is **62,082 bytes**, **642 over** 61,440, before remaining C glue and any further
old compositor removal. It remains a module estimate, not a whole-game fit
proof. The combined gameplay fixture still passes at worst **117,271 cycles**
per refresh and minimum **8,316 cycles** before the next visible entry.

```
python tools/bench_full_color_pause.py
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
```

### Opacity calculation and fixed pause setup savings

The normal pause asset no longer draws **SELECT SAVE**. Its original border
row is retained instead, and the exporter no longer reserves label-only
glyphs. BACK/QUIT and their cursor descriptors remain stable, as do all number
glyphs. GPS2 remains 3,840 bytes and still supports all forty cache slots;
removing the label avoids one extra border-tile merge rather than shrinking
the fixed-layout asset. The normal cartridge was repacked with this artwork.

The full-hero source no longer needs the **256-byte opacity lookup table**.
For each raw source byte it appends the high/low nibble's zero flags with
compare/ROL operations, then inverts the completed row mask. The original
source byte remains in ZL for the color-remap lookup, so there is no extra
copy. This preserves opaque black pixels independently of transparent index
zero. The unrolled source grows by two code bytes but saves the entire page:
**254 net flash bytes** and **224 cycles per full 16x16 hero conversion**.

Pause's descriptor primer now uses `FC_PRIME_FIXED_ZERO`, dropping the
unused fine-Y prefetch/page-adjust path. The generic fine-scrolling variant
remains available for other probes. This saves **24 bytes**; the pause entry
wait compensates for its nine fewer setup cycles so SYNC remains at timer
47 and fields remain 476,840 cycles. No visible raster instruction schedule,
game rule, capacity, resolution or static SRAM allocation changes.

The combined module is now **12,636 bytes**, **278 bytes smaller** than the
previous pause-capable module. Scene assets total **5,384 bytes**. The
conditional whole-application estimate falls from 62,082 to **61,804 bytes**,
still **364 over** the 61,440-byte goal before remaining integration glue and
further old-code removal. This continues to be a module estimate, not a
complete game link or memory-fit result.

Native pause conversion/cursor/frame checks pass with the new artwork and
fixed primer. Both unlinked and linked gameplay fixtures pass all eight
poses/scroll phases. The linked fixture's initial refresh is **95,543
cycles**, worst interrupt-inclusive refresh **117,049 cycles**, and minimum
ready-to-entry margin **8,538 cycles** (222 cycles better in the tightest
sample). The usual fixture limitation remains: live game/network work is
not included in these rendering margins.

### Blank/text raster and compact frame padding

`service-frame.S` now covers blank pictures and the existing six-bit text
bitmap format used for errors/save menus. It also reads the final bitmap row
for the one-line white/red loading bar. Blank mode writes neither the video
workspace nor SPI controls, so a loader can retain ownership of both. The
text raster retains the low-bit red tag and all six visible glyph bits.
This is a rendering adapter; the full game's mode dispatch is still pending.

The title/select entry shares gameplay's `frame-finish.S` epilogue. Its
three-cycle jump replaces three padding NOPs, preserving the final HSYNC
position while removing **30 bytes** of duplicated code. Pause and service
entries return directly into the same finish through a prepared stack PC.

`raster-wait.h` replaces repeated eight-bit padding loops with a single
16-bit loop for long waits. It uses X rather than r24:r25, preserving the
gameplay fine-Y value in r25. Short two-cycle padding uses one RJMP instead
of two NOPs. All call sites have dead X values at this point. This removes
another **26 bytes**, with identical delays and no foreground-cycle saving.

After both reductions and the new **202-byte** blank/text driver, the linked
module is **12,794 bytes**. Assets remain **5,384 bytes** and added static
SRAM remains zero. The conditional whole-application estimate is **61,962
bytes**, **522 over** the 61,440-byte goal. The added raster coverage raises
the module by 158 bytes compared with the previous 12,636-byte module;
this is still an estimate, not a complete game link or flash-fit proof.

Focused native checks pass for six title/select screens, three pause
fields, eight gameplay scroll/pose phases, and seven service configurations:
blank at 1/8/192/224 lines, error/tagged text at eight lines, and one-line
loading. Fields remain **476,840 cycles** (nominal 60 Hz), with **1,820
cycles/line** and unchanged first-HSYNC positions. Service tests preserve
all 3,328 video bytes and SPI chip-select ownership. An instruction-level
text check covers 288 cases / 55,296 pixels. Native checks also verify the
saved registers, stack and zero register. The linked gameplay fixture's
worst refresh remains **117,049 cycles**, with **8,538 cycles** minimum
ready-to-entry margin; live game/network work is excluded.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_service.py
python tools/bench_full_color_front.py
python tools/bench_full_color_pause.py
python tools/bench_full_color_frame.py --linked-module
```

The normal cartridge is unchanged by this pass (SHA-256
`d0c6f7f3977aab37a671f98af166aeb1c8898e63f85eb5de3e59dd83d7d6e742`).
Whole-game mode dispatch, live world/actor traversal, all-level terrain-bank
selection, SD pause/unpause integration and speech refill integration remain
open. These fixtures establish raster timing, not complete-game 60 Hz.

### Compact streamed jobs and faster pause conversion

The linked module's sequential overlay stream now uses `FC_JOB_LENGTHS_ONLY`:
one length byte per job instead of an unused offset word plus length. The
36-entry fixture table shrinks by **72 bytes**; removing the offset skip saves
two code bytes and two cycles per job. The older random-access and three-byte
streamed formats remain available for their existing probes. Asset payloads
total **5,312 bytes** and the linked module is **12,720 bytes**, a **74-byte
reduction** with no new SRAM or changed pixels.

Pause conversion copies its 257-byte pair palette using a byte-counted
256-byte loop plus the guard byte. This retains the 96-byte converter and
all forty slots while saving **261 cycles**: **18,534 cycles** per conversion.
Normal, TAS and randomized all-slot conversion oracles, six cursor cases and
three real-kernel 60 Hz pause fields pass.

The normal game's dead-player targeting correction raises its actual flash
baseline to **61,432 bytes** (see `../../ACTOR_DISPATCH_ASM.md`). Using that
baseline, the full-color conditional estimate is **61,922 bytes**, **482
over** 61,440. This remains a renderer-module estimate, not a full game link.

The source gameplay fixture was refreshed against the rebuilt kernel before
relinking. All eight linked phases pass at 476,840 cycles/field. Worst refresh
is **116,976 cycles**, with **8,610 cycles** minimum ready-to-entry margin.
The isolated initial refresh is **95,471 cycles**. Live gameplay/network
work remains outside these figures, and the integration gaps above remain.

### Shared SPI waits and an eight-line status raster

`spi-wait.h` replaces repeated inline foreground SPI delays with a shared
DEC/BRNE/RET loop. LDI/RCALL and the loop/return total exactly `3*N+7`
cycles; one- or two-cycle padding handles the remainder. r25 is scratch at
every call site. Source/destination registers and the uploader's row counter
remain intact. This is foreground code, not a scanout delay routine.

The tile uploader plus its shared wait shrinks from **198 to 128 bytes**,
while preserving **681 cycles/tile** and every transfer interval. Sequential
stream setup/end shrink by another **68 bytes**, for **138 bytes recovered**
in the linked renderer. The helper adds one temporary two-byte return PC,
with no static SRAM. All 120 original-layout and 192 page-aligned-layout
upload cases pass, including all 40/64 slots, surrounding memory guards,
ABI preservation, and sequential reads across a 64 KiB boundary. The native
uploader fixture leaves a minimum **172-byte stack guard**. Linked crowded
frame checks also exercise the waits with real mixer interrupts enabled.

`FullColorHudFrame` adds the missing eight-line join/status raster, reusing
the gameplay HUD pixel routine and the service-frame loop. It reads the
240-byte bitmap at 0x501 with no world lines, SPI traffic or SRAM writes.
The shared callback moves to r4:r5 because HUD pixels consume r21. The
kernel already preserves those registers. Entry padding compensates for
the extra register move. The driver takes its line count from the existing
render parameters; HUD callers must publish eight lines.

This costs **36 bytes** beyond the prior service driver. The resulting module
is **12,618 bytes**, a **102-byte net reduction** this pass. Asset bytes stay
at 5,312, with zero added static SRAM. Against the current normal baseline,
the conditional application estimate is **61,820 bytes**, **380 over** the
61,440-byte goal. This remains a module estimate, not a whole-game link.

Eight native service configurations pass at **476,840 cycles/field**, with
**1,820 cycles/line** and first HSYNC at timer 47. The HUD test checks its
first two source pointers (0x501, 0x51f), unchanged video SRAM and chip-select,
and the kernel's register/stack contract. The 288-case text pixel oracle
also passes. The final linked gameplay fixture passes all eight scroll/pose
phases; its refresh timings remain 95,471 cycles initially, 116,976 worst,
and 8,610 minimum margin. These figures exclude live simulation/network work.

The normal cartridge retains SHA-256
`a079e0d561973d450b687c5ae254c93b6453f35136dc6b838465c5e9b3ad5e08`.
No gameplay rules, actor limits or network protocol changed. The status
adapter closes another raster gap, but automatic mode dispatch, speech
refill integration and the other whole-game integration work remain open.

```
python tools/bench_color_tile_load.py
python tools/bench_color_tile_load.py --slots 64
python tools/link_full_color_renderer.py
python tools/bench_full_color_service.py
python tools/bench_full_color_frame.py --linked-module
```

### Automatic mode admission and world speech refill

`render-dispatch.S` now supplies the linked module's VMODE entry. It derives
the picture type from existing globals, with no extra mode byte or SRAM:

| Published state | Selected raster |
|---|---|
| `s240_enabled == 2` | Legacy text/error/loading bitmap, even if busy |
| Disabled | Blank |
| Enabled and busy (including value 2) | Blank; increment missed counter |
| Ready, eight lines | HUD/status bitmap |
| Ready, 224 lines | Existing 32-cache-slot panorama layout |
| Ready, 192 lines, `hud_valid` bit7 set | Converted forty-slot pause layout |
| Ready, 192 lines, bit7 clear | Full-color world/HUD |
| Other published heights | Blank |

Ready frames retain the existing wrapping frame counter. Each admission path
takes exactly **1,024 cycles**, including the final indirect jump. The frame
entries deduct those cycles from their original pre-HSYNC waits. This uses
existing blanking time; it adds neither a scanline nor a field delay. The
wait macro now accepts parenthesized arithmetic expressions and rejects
negative allowances at assembly time. Direct standalone probes keep the
zero-dispatch default and retain their original timing.

An admitted world picture calls the existing **951-cycle `SpeechRefill`**
inside that allowance. Its active, inactive and paused paths preserve the
same deadline. Busy, disabled and modal pictures never call it, so they
cannot take SPI ownership from a foreground loader. Modal callers remain
responsible for `SpeechPause`; the dispatcher does not change speech state.
The 37-byte FIFO and partially consumed packed byte remain unchanged in size.

`bench_full_color_dispatch.py` passes twelve real-kernel cases, including
counter wrapping, error precedence over busy, both busy values, unknown
height, all picture families, and active/disabled/paused world speech.
All admissions take 1,024 cycles; every field takes **476,840 cycles**, with
**1,820 cycles/line** and the original first-HSYNC position (47, or 44 for
the SPI panorama hook). Busy/blank cases hold an actual SPI READ open and
preserve both chip-select and its pending SPDR byte across the picture.
Blank, text and HUD cases preserve the full 3,328-byte video workspace.
Active speech checks the consumed-byte address advance and every refilled
byte, including a sequential transfer across a 64 KiB boundary. Saved
registers, stack return and r1 restoration are checked too.

The linked crowded gameplay fixture now enters through `FullColorRender`,
rather than bypassing admission. All eight poses/scroll phases still pass.
Refresh figures remain **95,471 cycles** initially, **116,976 cycles** worst,
and **8,610 cycles** minimum ready-to-entry margin. Simulation/network work
remains excluded from these rendering measurements.

The dispatcher occupies **210 bytes**; shorter entry waits recover twelve,
for **198 net added bytes**. The module is **12,816 bytes** and the conditional
whole-application estimate is **62,018 bytes**, **578 over** 61,440. Assets
remain 5,312 bytes and added static SRAM is zero. This is still a module
estimate, not a complete game link. The normal cartridge remains unchanged.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_dispatch.py
python tools/bench_full_color_frame.py --linked-module
```

Raster admission and speech refill are now integrated within the experimental
module. Foreground SD loaders, palette/layout publication and live actor
traversal are still separate integration work. The panorama contract remains
32 cached slots; assigning route/ending screens to it is not proof that all
their assets meet that limit. The normal kernel still uses its existing
renderer; only the disposable native fixtures install this entry so far.

### AVR palette initialization and guarded scene publication

`palette-build.S` removes the linked scene's dependency on a host-populated
257-byte pair lookup. `FullColorPaletteBuild` takes sixteen DAC colors in
SRAM and constructs the complete lookup at **0x400..0x500**. It reuses the
already linked pair decoder's high nibbles for the cyclic pair sequence,
then writes the final color-zero guard. This adds no palette-sequence flash
table, persistent palette buffer or static SRAM. The source may cross a
page boundary but must not overlap the destination lookup.

`FullColorPaletteLoad` reads the sixteen colors from the SPI camera packet's
new trailer at **240775** into **0x5f0..0x5ff**, then expands them. The camera
packet is now **791 bytes**: 744 main descriptors, 31 guard descriptors and
16 colors. Scratch borrows the last HUD byte and otherwise unused bytes
below the tile cache. HUD construction runs afterward and restores its
overlapping byte. Ordinary descriptor loads still read only 775 bytes.

`FullColorSceneInit` acquires the busy guard, loads the palette and performs
the normal complete scene refresh. Use this entry for a new scene or after
a modal layout replaces the world palette. Ordinary `FullColorSceneRefresh`
retains that palette, acquires busy before touching descriptors/cache, and
clears it only after the HUD has been rebuilt. The new compositor does not
borrow the pair lookup as scratch, so palette expansion is absent from the
ordinary per-frame path. Foreground callers must stage a stable palette
matching their encoded tile/hero catalog before initialization.

The palette builder is **46 bytes** and its SPI loader **26 bytes**. Their
native call timings are **4,120** and **4,507 cycles**, respectively. Scene
initialization adds **4,510 cycles** before ordinary refresh in the linked
fixture. The guarded entry/publication changes bring this pass to **94 net
added flash bytes**. The module is **12,910 bytes**, assets remain **5,312
bytes**, and added static SRAM is zero. The conditional application estimate
is **62,112 bytes**, **672 over** 61,440; this is not a whole-game fit result.

Native palette checks pass 64 palettes through both direct and SPI paths:
**128 calls / 32,768 pair comparisons**, including duplicate colors, black,
white, randomized DAC bytes and a source page crossing. Every call compares
the complete 3,328-byte video region with a reference, not just the output
lookup. The SPI path starts with deliberately incorrect scratch colors.
C ABI and untouched memory checks pass with a **172-byte minimum stack
guard** in that isolated fixture.

The linked frame fixture now begins with a poisoned lookup and obtains its
colors exclusively through the SPI initializer. Eight phases still pass at
**476,840 cycles/field**, including one forced modal-return rebuild after
the lookup is overwritten. Busy remains set during composition and clears
on complete publication. The initial ordinary refresh is **95,481 cycles**;
the tightest ordinary sample is **116,988 cycles** with **8,591 cycles**
minimum margin. The forced rebuild takes **122,316 cycles**, leaving **3,262
cycles** before the next visible entry. Interrupts are included in these
refresh samples; live simulation/network work remains excluded. All twelve
automatic raster-dispatch cases also pass after relinking.

```
python tools/bench_full_color_palette.py
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_dispatch.py
```



The normal cartridge is unchanged. These entries now implement the world
palette/publication portion of the experimental handoff; the real SD loaders
still need to produce the camera/catalog packet, and live actor traversal,
all-level palette/catalog policy and actual pause/return UI integration
remain open. The forced rebuild is a native initializer test, not a complete
SD-backed pause-screen test.

### AVR camera selection from a complete world grid

The linked scene no longer receives a new 775-byte host-selected camera
packet each frame. `world-map-load.S` selects the **31x25** window directly
from a **64x60 pattern-ID grid** in SPI RAM. It reads the actual camera
words, publishes their fine X/Y values, wraps horizontal tile indices at
64, and clamps each vertical row to 59. The first 24 rows go to the main
744-byte map and row25 to the existing separate guard buffer. A row uses
one SPI read, or two when crossing the horizontal seam. Existing SPI read
timing is retained. The routine is **188 bytes**, with six saved registers
and no static SRAM. The older packet-only path remains for older component
probes; the linked renderer selects `FC_WORLD_MAP`.

Level 9's complete base terrain has **64 unique DAC tiles**, so it fills the
existing fixed 4,096-byte flash bank without increasing that bank's size.
The fixture now exports the entire grid rather than only two visible windows.
It retains 36 captured RAM patterns and the existing 46-slot upper bound
including live-hero scratch. The fixture grid still includes captured enemy
and second-hero graphics; live actor-list composition is not implemented by
this change. This is not a proof that every level fits the same dictionary.

The scene payload is now **3,856 bytes** at SPI **220000**: 3,840 pattern IDs
followed by sixteen DAC colors at **223840**. `FullColorPaletteLoad` reads
that new trailer. The native frame fixture writes
`frame-probe/level9-map-fixture.dat` and stages it once. Its obsolete camera
packet area is deliberately poisoned, and is never updated as the camera
moves. All eight composed windows match the reference, including their fine
scroll phases. The raw scene file is ready for a loader, but it is still
staged through the debugger in this fixture, not loaded from SD by the game.

Aligned draw jobs now skip blending when their pattern is absent from the
current window (dictionary value255), while still consuming their sequential
SPI command bytes. A native all-absent case checks all 36 jobs and confirms
unchanged map, palette, dictionary and RAM tiles outside the source scratch.
The ordinary frame cases continue exercising the present jobs.

The map reader adds enough work to expose a deadline miss in the forced
modal-rebuild case. Palette construction was optimized without changing its
API or accepted colors: a shorter generic indexed lookup plus an aligned
source path for the loader's scratch. Page-crossing sources retain the generic
path. Direct palette construction now takes **3,615..3,869 cycles**, and the
SPI loader takes **4,002 cycles** instead of 4,507. Its two routines total
**100 bytes**, up from 72. All 128 native palette cases / 32,768 pair checks
still pass, including source page crossing and full video-memory guards.

The isolated map-reader test passes **224 camera pairs**, including every
map byte value, sub-tile offsets, the seam, row59 and large word coordinates.
It compares all 3,328 video bytes plus the separate guard row and checks ABI.
Reads take **16,921..16,969 cycles** without a seam crossing, or
**19,546..19,594 cycles** with one. Its minimum isolated stack guard is
**171 bytes**. These are component timings, not complete wrapped-camera
composition benchmarks.

The linked crowded fixture again passes all eight fields at **476,840
cycles/field** with no misses. Its initial ordinary refresh is **98,381
cycles**. The tightest ordinary sample takes **120,428 cycles**, leaving
**5,151 cycles** before visible entry. The forced palette/modal rebuild takes
**124,981 cycles**, leaving only **599 cycles** in this rendering-only test.
The initialized palette phase costs **4,005 cycles**. Actual simulation,
network work and a crowded seam-crossing composition remain unmeasured here.

This pass adds **184 flash bytes** overall: the larger map reader, four bytes
for absent-job protection and the faster palette path. The module is
**13,094 bytes**, with 5,312 asset bytes and no added static SRAM. The
conditional whole-game estimate is **62,296 bytes**, **856 over** 61,440.
It remains an estimate, not a complete game link. The normal cartridge is
unchanged. No gameplay rules, scheduling or actor/projectile limits changed.

```
python tools/bench_full_color_world_map.py
python tools/bench_full_color_palette.py
python tools/bench_full_color_frame.py --full-hero --world-map
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_dispatch.py
```

Remaining integration includes SD scene/catalog loading, a shared terrain-bank
and palette policy across levels, live actor traversal and actual modal UI
transitions. Camera selection is now AVR code; scene generation and the
captured actor catalog are still fixture inputs.

More SPI RAM fixes capacity, not transfer bandwidth. The current panorama
streams two-bit pixels at six CPU cycles per displayed pixel. A naive
four-bit panorama needs twice the bytes. At the measured 18-cycle byte rate,
240 full-color pixels require 2,160 transfer cycles alone; a complete scanline
has about 1,820 cycles, including synchronization and audio. Even the ideal
16-cycle SPI transfer lower bound requires 1,920 cycles. A direct replacement
cannot preserve the current width and line timing on this single SPI bus.

The preferred next experiment is a **full-color RAM tile cache**: fetch and
deduplicate patterns during foreground time, then retain SRAM scanout at the
current width. The present layout has only 26 world-overlay slots plus 14 HUD
slots. Full-color terrain needs a new cache/descriptor layout, a visible-tile
working-set audit, and an explicit policy for exhausted slots. Merely treating
all enemies as ordinary sprites risks heavy overflow and is not a solution.

The whole source atlas fits above the current 128 KiB map in a 256 KiB device.
That does not prove a full four-bit world panorama also fits: its memory must
be budgeted separately or replace the old panorama. A tiled world map is the
more promising capacity/bandwidth combination.

No resolution, gameplay scheduling, actor limits or normal build behavior
has been changed. A narrower streaming raster can be measured as another
experiment if needed, but is not an accepted gameplay tradeoff.

## Run the current experiment

From the game directory, using Python with Pillow and the existing WSL AVR
toolchain:

```
python tools/full_color_assets.py
python tools/bench_full_color.py
python tools/bench_color_tile_load.py
python tools/bench_color_tile_load.py --slots 64
python tools/audit_color_cache.py
python tools/check_full_color_scanline.py
python tools/check_full_color_scanline.py --bounded
python tools/bench_full_color_line.py
```

Outputs go to `build/full-color-256k/`: converted atlas preview, both bank
formats, memory report, composition timings and tile-upload checks. The normal
packed cartridge remains unchanged. The next implementation milestone is
live full-color world rendering, followed by level 9 crowded/two-player timing
and level 10 visual comparisons. Semantic mappings for enemies, terrain,
objects, projectiles and UI remain to be completed; this is not yet a playable
full-color port.

## Bundled scene loading through resident BL5

The experimental `scene-load.S` now reads the world grid and palette through
the actual resident BL5 filesystem into SPI RAM. It uses the existing
`ReadExact`, `StreamAsset` and CRC implementation. The adapter costs **190
flash bytes**, adds **no static SRAM**, and keeps `fc_busy` set throughout
loading and on every return. A successful caller must run `FullColorSceneInit`
to rebuild and publish the display; a failed caller must handle its status
without publishing the partially loaded scene.

`tools/full_color_scene_asset.py` appends `FCLEVEL.DAT` in spare GAF2 record
12 without moving any existing asset sectors. `asset-catalog.h` permits that
index only with `GAUNTLET_FULL_COLOR=1`. The normal eleven-asset exporter,
catalog bound and cartridge remain unchanged. This avoids restoring the
filename lookup routine that the normal linker removes.

The scene record is **3,864 bytes**: `FCM1`, a little-endian 16-bit payload
length, the existing CRC16/IBM with seed `ffff`, then the **3,856-byte**
64x60 map/palette payload. It adds **4,096 bytes** to the sector-aligned UZE.
The payload still occupies SPI **220000..223855**. No separate loose SD file
is required. The record format is experimental and contains one fixture
scene, not a completed all-level scene catalog.

The native test reuses `default/cuzebox.exe` and its real resident bootloader.
Only disposable cartridges are patched. It compiles the exact production
`BootFsOpen` body with the twelve-record bound; all FAT traversal, SD reads,
CRC, bulk SPI writes and kernel interrupts use the existing firmware and
bootloader. The 646-byte test overlay includes the opener, map/palette
helpers and the new loader; only the **190-byte loader** is new module code.

All **eight cases** pass: the level-9 payload, synthetic data covering all
byte values, wrong magic, wrong length, short header, short payload, bad CRC,
and a missing scene record. The missing record is rejected as a header error:
the indexed opener exposes its empty directory record as a zero-byte asset.
The test checks the entire **256 KiB SPI image** for writes outside the scene
range, checks that header failures write nothing, and checks that every return
leaves rendering blocked. CRC/read failures may leave a partial scene within
that range, which remains unpublished.

Both successful SD payloads then feed **eight camera-window checks** and
**eight palette rebuilds**, including sub-tile coordinates, horizontal wrap
and the bottom guard row. The debugger supplies only destination sentinels,
not the scene bytes. Repeated SD loads also pass after those helpers have
borrowed the video workspace. Minimum observed stack guard is **75 bytes**.
The cold level-9 load takes **17,750,392 cycles**, about **0.62 seconds** in
CUzeBox including mounting; this is not a physical-SD latency guarantee.

The linked renderer module is now **13,284 bytes**. Its conditional whole-game
estimate is **62,486 bytes**, **1,046 over** 61,440, still not a full game link.
The focused crowded frame test retains all eight **476,840-cycle fields**,
with **5,151 cycles** left in its tightest ordinary refresh and **599 cycles**
in the forced palette/modal rebuild. The cold SD loader is tested separately
with rendering disabled; those frame margins do not include SD transfer,
actual simulation or networking.

The linked module still imports normal firmware addresses. Its imported
normal `BootFsOpen` accepts eleven records, so calling the new loader in that
particular frame fixture would reject record 12. The separate SD fixture
uses the correctly recompiled opener. A real full-color game build must
compile both with the full-color flag, connect transition/error callers,
load the other art assets and replace captured actor commands with live
traversal. No playable full-color cartridge or complete-game 60 Hz claim is
made by these component tests.

```
python tools/bench_full_color_scene_load.py
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
```

## Smaller and faster foreground assembly

This batch saves **106 flash bytes** and foreground cycles without changing
pixel output, resolution, RAM cache capacity or gameplay/actor limits. No
static SRAM is added. The normal cartridge remains unchanged.

Background reuse now tail-calls the cache copier and leaves Z caller-scratch,
as permitted by the C ABI. Its callers already commit their dictionary entry
before the call and rebuild any later Z pointer. Redundant nested Z saves are
gone. Page-aligned cache pointers use the known 0..63 slot range directly.
Unaligned composition keeps temporary pixels and pair counters in scratch
registers, eliminating four saved registers and reducing stack use by four
bytes. Empty aligned rows skip cancelling pointer adjustments. Known-bounded
dictionary offsets no longer propagate carries that cannot occur.

Hero source addressing uses MUL plus a carry-aware addition instead of
twenty-one shifts/rotates. It still reads seamlessly across the atlas's 64K
boundary. The remap-table page is selected once per source row rather than
once per pair.

World scenes now use **FCM2**: flash patterns are already **64..127**, exactly
their scanout descriptor values, and canonical RAM pattern IDs are **0..63**.
The allocator's common flash path only tests bit six and copies the byte;
only RAM patterns need translation. The new dictionary starts at 0x501 and
uses at most 64 bytes. Older standalone camera-packet probes retain their
original representation; they are not a supported cartridge compatibility
format. FCM1 is rejected by the new SD header check. Payload and padded
cartridge sizes remain **3,856 / 4,096 bytes**. The source-fixture metadata
records the encoding and the module linker rejects stale fixtures.

| Assembly object | Before | After | Saved |
| --- | ---: | ---: | ---: |
| background-load | 110 | 78 | 32 |
| hero-source | 240 | 200 | 40 |
| piece-blend-pairs | 284 | 264 | 20 |
| tile-blend-mask | 130 | 124 | 6 |
| window-allocate | 146 | 140 | 6 |
| tile-jobs | 82 | 80 | 2 |

The linked module shrinks **13,284 -> 13,178 bytes**. The conditional
whole-game estimate is now **62,380 bytes**, **940 over** 61,440. This remains
a conditional replacement estimate rather than a complete game link.

The focused crowded renderer retains eight **476,840-cycle fields** at
60 Hz, with exact pixel checks and no misses. Timings include kernel
interrupts but exclude simulation and networking:

| Refresh | Before cycles | After cycles | Remaining before visible entry |
| --- | ---: | ---: | ---: |
| Initial ordinary refresh | 98,381 | 95,484 | Not measured for initial setup |
| Slowest ordinary sample | 120,428 | 116,860 | 5,151 -> 8,719 |
| Forced palette/modal rebuild | 124,981 | 121,406 | 599 -> 4,172 |

Native component checks pass **128 unaligned cases**, **256 aligned opacity
mask cases** across all 64 slots, and **128 cache-copy cases**, including
self-copy and every source/destination slot. They compare the entire tile
cache and enforce C-ABI register preservation. Unaligned cases improve from
**1,548..2,515** to **1,524..2,459 cycles** with the same inputs; the isolated
cache copy takes **194 cycles**. The frame fixture additionally checks all
**24 elf poses x four pieces = 96 source cases**, comparing buffered atlas
frames, opacity/palette bytes and scratch guards. Live-global source calls
use a manual ABI trampoline because the generic fixture's stack guard would
otherwise overwrite those globals.

All eight real-BL5 scene loading/error cases also pass with FCM2, along with
eight SD-fed camera windows and palette rebuilds. No full TAS run was needed
for these renderer-only changes. Complete game integration, live actor
traversal and the shared all-level art policy remain open.

```
python tools/bench_full_color_frame.py --pieces
python tools/bench_full_color_frame.py --full-hero --world-map
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_scene_load.py
```

## Shared HUD font and safe foreground call shortening

The high-color module saves another **240 flash bytes**, from **13,178 to
12,938**. Its conditional whole-game replacement estimate falls from **62,380
to 62,140 bytes**, still **700 over** 61,440. This is not an integrated game
link or a flash-fit result. The normal low-color Uzenet cartridge remains
unchanged at **61,432 bytes**; these are separate measurements.

The dedicated HUD font shrinks **376 -> 147 bytes**. Glyphs 0..19 and percent
retain seven stored rows and generate their blank eighth row. Letters share
the existing **130-byte, five-column alphabet** used by the error screen.
That table is already outside the legacy raster span being replaced, so it
remains in the baseline and is not credited as another saving. The compact
builder grows by 74 bytes and the linker adds one alignment byte, yielding
**154 bytes net**. Its working columns use caller-scratch registers, with no
new static SRAM or extra saved-register frame.

The previous experimental exporter incorrectly read that alphabet as 26
seven-byte row records. The normal BL5 font is 26 five-byte column records.
The exporter now transposes the correct columns, matching the reference
seven-row alphabet for all 26 letters. The linked builder expands those same
original column bytes. All **47 glyphs** pass complete 30-column bitmap and
C-ABI checks, along with the existing six clipping/padding cases. The
disposable frame fixture drops unused handoff/world-loop copies so they no
longer overwrite the original shared font; an address assertion guards it.

Foreground calls/jumps now use linker relaxation, saving **44 bytes**.
Raster, frame entry, dispatch and modal scanout calls are sealed with the
same fixed-width instruction wrapper as the normal kernel. The counted SPI
waits retain their existing relative-call instruction timing. The module
linker explicitly aligns instructions after the now odd-sized font and
asserts that alignment. All **12 dispatch modes** retain their calibrated
1,024-cycle dispatch, physical HSYNC positions and 476,840-cycle fields,
including active speech and foreground SPI-ownership checks.

The scene loader compares its six fixed header bytes in a compact loop,
saving **12 bytes**, including the six-byte constant. Its component is now
**178 bytes**: 172 instruction bytes plus six constants. The real resident
BL5 test still passes eight loading/error cases, full 256 KiB SPI guards,
eight SD-fed camera windows and eight palette rebuilds. It adds no static
SRAM and retains its blocked/unpublished state on every return.

Full-hero piece allocation saves the remaining **30 bytes**. Newly allocated
cells reuse their still-live Z pointer, and opacity scanning uses caller
scratch Z instead of saving Y. This reduces that routine's stack use by two
bytes and removes repeated work; opacity, shared-cell allocation and all
cache capacities are unchanged. All 96 elf source cases and crowded frame
pixel checks pass.

The ordinary crowded renderer still completes eight **476,840-cycle fields**
at 60 Hz. Initial refresh is **95,265 cycles**; its slowest ordinary sample
is **116,622 cycles**, leaving **8,957 cycles** before scanout. A forced
palette/modal rebuild with the ordinary HUD takes **121,191 cycles**, leaving
**4,389 cycles**. These include kernel interrupts, not gameplay or networking.

Alphabet expansion costs more than copying pre-expanded letter rows. A full
30-glyph HUD takes **2,767..5,347 cycles**, depending on glyph type. A separate
stress fixture combines the modal rebuild with **30 alphabet glyphs** in the
same frame, verifies the resulting displayed bitmap and retains 60 Hz:
**124,313 cycles**, **1,267 cycles** remaining. This narrow rendering-only
margin is not a whole-game performance guarantee. No actor limits, resolution
or gameplay rules changed, and no full TAS run was needed for this batch.

```
python tools/bench_full_color_frame.py --full-hero --world-map
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_frame.py --linked-module --hud-letter-stress
python tools/bench_full_color_dispatch.py
python tools/bench_full_color_scene_load.py
```

## Shared quadrant allocation and dispatcher padding

The high-color module shrinks another **122 bytes**, from **12,938 to 12,816**.
The conditional whole-game estimate is now **62,018 bytes**, **578 over**
61,440. No fit claim is made: live actor/game integration is still pending.
The normal low-color Uzenet cartridge remains unchanged.

Full-hero allocation visits TL, TR, BL and BR in one loop instead of four
expanded copies. It initializes unused quadrant slots in the same pass,
reuses previously allocated hero cells, and allocates new cells in the same
order as before. The full-hero object shrinks **334 -> 238 bytes**, saving
**96 bytes**. Cache capacity, opacity decisions, colors, descriptors and
the nine-output-cell limit plus clean background cell are unchanged.

This is a measured small flash/cycle trade: the entire native hero command
costs **104..168 additional cycles** with identical inputs. Its observed
range is **13,229..17,370 cycles**, compared with **13,061..17,257** before.
No additional static SRAM or stack frame is used.

The native allocation probe checks **88 complete hero commands**: all 64
fine X/Y offsets, then all 24 poses at (7,7). It compares all 2,048 cache
bytes, both descriptor regions, allocated slot counts/order and C-ABI
register preservation against the independent host pixel compositor. The
same cases passed before and after the change; the before report is retained
under `build/full-color-256k/allocator-before/` for paired cycle comparisons.

Dispatcher paths now share one 16-bit delay loop; disabled, busy and unknown
height paths also share the blank target setup after calibrated padding.
That component shrinks **210 -> 184 bytes**, saving **26 bytes**. Every path
still takes exactly **1,024 cycles** through IJMP. All **12 native dispatch
cases** pass, including active speech, modal routing, busy miss accounting
and preservation of an open foreground SPI transaction. A compile-time guard
rejects a future padding budget too short for the shared loop.

Ordinary and text-stress fixtures still pass eight **476,840-cycle fields**
each at 60 Hz. Initial ordinary refresh takes **95,433 cycles**. The slowest
ordinary sample takes **116,741 cycles**, leaving **8,840 cycles** before
visible entry. The ordinary modal/palette rebuild takes **121,342 cycles**,
leaving **4,238 cycles**. Combining that rebuild with the 30-letter stress
HUD takes **124,465 cycles**, leaving **1,115 cycles**. These remain
renderer-only measurements, including kernel interrupts and excluding game
simulation/networking. No resolution or gameplay/actor limits changed.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module --hero-allocations
python tools/bench_full_color_dispatch.py
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_frame.py --linked-module --hud-letter-stress
```

## Shared SPI setup and smaller foreground register frames

The next batch saves **60 linked bytes**, reducing the renderer module from
**12,816 to 12,756 bytes**. The conditional whole-game estimate becomes
**61,958 bytes**, **518 over** 61,440. This remains an estimate for replacement
of the legacy renderer, not a complete high-color game link. The normal Uzenet
cartridge is unchanged, and gameplay/live actor integration is still pending.

Tile upload can now reuse the overlay stream's SPI read setup through
`FC_SHARED_STREAM_BEGIN`. Its striped row cadence is unchanged; the shared
entry leaves the first byte ready and preserves the destination pointer.
The standalone test passes **192 uploads** across all 64 cache slots and
three source locations, including a sequential read across 64K. The isolated
unrelaxed shared upload costs **697 cycles** versus 681 for the separate setup.
No extra static SRAM is used. The legacy standalone path remains available.

Hero background fan-out uses scratch Z instead of saving Y, and the full-hero
piece allocator keeps its temporary map pointer in scratch X through opacity
scanning instead of saving r12:r13. These remove two stack bytes from the
piece call and two from background fan-out. Complete hero composition is
**25 cycles faster** in each of the 88 paired native cases, now
**13,204..17,345 cycles**. All cache bytes, allocation order/counts, descriptors
and C-ABI assertions still match the independent compositor.

The SD loader keeps its stack-local CRC pointer in the already-saved r16:r17,
which `StreamAsset` preserves, eliminating the separate Y frame. Its component
shrinks **178 -> 172 bytes**, including the six-byte header constant, and uses
two fewer stack bytes. Eight valid/error cases, complete SPI guards, eight
SD-fed camera windows and eight palette checks pass. The minimum successful
load stack guard improves from 75 to **77 bytes**.

Both eight-phase real-kernel frame fixtures retain **476,840-cycle fields**
at 60 Hz. Initial refresh takes **95,423 cycles**. The slowest ordinary sample
takes **116,730 cycles**, leaving **8,848 cycles**. Ordinary modal/palette
rebuild takes **121,324 cycles**, leaving **4,256 cycles**; the same rebuild
with 30 alphabet glyphs takes **124,448 cycles**, leaving **1,132 cycles**.
These include kernel interrupts and exclude gameplay/networking. A separate
six-byte cache-copy reduction was rejected because it added eight cycles to
every repeated background copy. No colors, resolution or actor limits change.

```
python tools/link_full_color_renderer.py
python tools/bench_color_tile_load.py --slots 64 --shared-stream
python tools/bench_full_color_scene_load.py
python tools/bench_full_color_frame.py --linked-module --hero-allocations
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_frame.py --linked-module --hud-letter-stress
```

## Smaller and faster command preparation

This batch saves another **34 bytes**, taking the linked high-color module
from **12,756 to 12,722 bytes**. The conditional whole-game estimate is now
**61,924 bytes**, **484 over** the 61,440-byte target. This is still a renderer
module estimate; full-game integration, live actor traversal and all-level
asset selection remain unfinished. The normal cartridge is unchanged.

The changes all reduce work as well as flash:

- Length-only aligned commands derive their catalog ID from the existing
  flash-table pointer. The separate saved counter is eliminated, along with
  unused bank/remap argument setup. The command routine shrinks **80 -> 68
  bytes**, with one fewer saved stack byte. The dictionary calculation works
  modulo 256 across table-page boundaries; catalogs are limited to 1..64 jobs.
- Hero source validation shares its rejection return. MUL results receive
  the frame-address constant with a subtract/borrow sequence seeded for the
  64K crossing. Quadrant offsets use bits known clear in the frame-buffer
  base. This routine shrinks **200 -> 190 bytes**; all 96 source-piece cases
  still match, including all 24 poses on both sides of the atlas boundary.
- The unaligned compositor caches X parity in AVR's T flag, which its pixel
  arithmetic leaves intact. Direct conditional branches replace repeated
  skip/jump pairs. It shrinks **264 -> 262 bytes** and saves one cycle per
  visible row plus one per processed pair, before the one-cycle entry setup.
- Piece admission splits coarse/fine coordinates from one load per axis and
  scans destination rows directly over `[fineY,fineY+8)`. It shrinks
  **230 -> 224 bytes** and avoids repeated coordinate additions/loads.
- The world selector copies camera-X bit eight into tile bit five after
  three byte shifts, instead of shifting a full word then masking. It
  shrinks **188 -> 184 bytes** and saves two cycles per selected window.

All **88 complete hero cases** pass pixel, descriptor, allocation and C-ABI
checks against the host compositor. Their paired savings are **212..272
cycles per hero**, with an observed range of **12,984..17,073 cycles**.
The focused native blend probe passes 128 unaligned cases, all 256 aligned
opacity masks and 128 cache-copy cases; the world selector passes 224 camera
positions, including wrapping, clamping and complete video guards.

Ordinary and alphabet-stress fixtures each retain eight **476,840-cycle
fields at 60 Hz** with the real kernel interrupts. Initial refresh takes
**95,088 cycles**. The slowest ordinary sample takes **116,348 cycles**,
leaving **9,230 cycles**; its modal/palette rebuild takes **120,937 cycles**,
leaving **4,640 cycles**. The 30-letter modal rebuild takes **124,064 cycles**,
leaving **1,513 cycles**. These remain renderer-only timings, excluding game
simulation and networking. No colors, resolution, cache or actor limits change.
Paired reports are in `build/full-color-256k/command-before/` and
`command-result.json`.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module --pieces
python tools/bench_full_color_world_map.py
python tools/bench_full_color_frame.py --linked-module --hero-allocations
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_frame.py --linked-module --hud-letter-stress
```

## Shared fine-scroll tails with unchanged pixel timing

The generated raster's five fine-X phases **3..7** now share the duplicate
tail reached after a RAM tile with the corresponding tail reached after a
flash tile. This saves **344 linked bytes**, reducing the renderer module
from **12,722 to 12,378 bytes**. The conditional whole-game estimate becomes
**61,580 bytes**, **140 over** the 61,440-byte target. This remains a renderer
estimate; full-game/live-actor integration and all-level asset policy are
unfinished. The normal Uzenet cartridge is unchanged.

Each tail used to read an unused next descriptor while displaying its final
partial tile. Its value is not needed by any visible pixel. Moving that
two-cycle Y advance into otherwise spare instructions allows the second
entry to spend the old load interval on a two-cycle RJMP into the shared
tail. Flash tails merge after pixel zero; RAM tails merge after pixel two.
The shorter RAM tails advance Y during work preparing an already-clipped
pixel; longer tails replace unused descriptor shifts. There are no new
calls, stack use, static SRAM, per-pixel cycles or changes to visible art.
The final descriptor pointer and trailing black position are preserved.

The linked-instruction checker passes **15,360 lines / 3,686,400 pixels**
across the five changed phases, all eight source rows, every tile ID and
mixed/random source transitions. Every pixel remains six cycles apart,
with first visible output at cycle **48**, trailing black at **1488** and
return at **1493**. It also checks the final Y pointer. Its instruction
model now implements the actual two-cycle ADIW used by these tails.

The native AVR line fixture passes **504 cases** over fine-X 3, 4 and 7.
These explicitly include all 16 transitions between the extreme RAM/flash
descriptors at the right edge, exercising both tail entry sites for both
tile sources. Line return, stack pointer, descriptor pointer and final black
output all pass. No emulator executable was copied.

Ordinary and alphabet-stress fixtures still pass eight **476,840-cycle
fields at 60 Hz** each, with real kernel interrupts and pixel comparisons.
Their measured timings are unchanged: initial refresh **95,088 cycles**,
slowest ordinary sample **116,348 cycles** with **9,230 cycles** remaining,
ordinary modal rebuild **120,937 / 4,640**, and 30-letter modal rebuild
**124,064 / 1,513** (elapsed / remaining cycles). These exclude gameplay
and networking. No colors, resolution, cache capacity or actor limits change.
Before/after artifacts are `build/full-color-256k/tails-before/` and
`tails-result.json`.

```
python tools/check_full_color_scanline.py --bounded --compact --fine N
# N = 3,4,5,6,7
python tools/bench_full_color_line.py --compact --fine N
# N = 3,4,7
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_frame.py --linked-module --hud-letter-stress
```

## One shared first-tile decoder

Fine-X phases **1..7** now call one **74-byte** decoder instead of embedding
seven copies. The linked module saves **528 bytes**, shrinking from
**12,378 to 11,850 bytes**. The conditional whole-game estimate is
**61,052 bytes**, **388 below** the 61,440-byte target. This crosses the
conditional target only: the full-color game has not been completely linked
or integrated. Live actors, all-level asset policy and simulation/network
timing still need integration. The normal Uzenet cartridge is unchanged.

The helper decodes the first RAM or flash tile into the same registers and
prepares the following descriptor exactly as before. Placing the RAM path
last makes both source paths one cycle shorter. That cycle plus six existing
padding cycles pay for the three-cycle RCALL and four-cycle RET. The first
visible pixel remains at cycle **48**, every pixel remains six cycles apart,
black starts at **1488** and the scanline returns at **1493**. Phase zero
does not call the helper. The generated bundle verifies that all seven
decoder bodies agree before emitting a single shared copy.

There is **no added static SRAM or scanline cycle cost**. The call uses
**two temporary stack bytes**, released before visible pixels begin. Native
line tests observe that depth and verify the restored stack. The real-kernel
frame fixture also stops inside the helper for each nonzero phase and checks
the exact two-byte difference from line entry. Its stack pointer there is
**0x10cf**; this is a fixture observation, not a full-game stack bound.
The frame still preserves the caller's saved registers and stack pointer.

Checks pass for **21,504 modeled lines / 5,160,960 pixels** across all seven
changed phases, all source rows and every tile ID, including mixed/random
RAM/flash transitions. **1,176 native AVR lines** additionally check cycle
count, final black, descriptor position, stack depth/return, and all 16
extreme source transitions at the right edge. The linked-instruction model
now follows the actual RCALL/RET path and BRCC source selection.

Both eight-field real-kernel fixtures retain **476,840 cycles per field /
60 Hz**, with pixel comparisons. Their measured timings are identical to
the previous batch: initial refresh **95,088 cycles**, slowest ordinary
sample **116,348 / 9,230**, ordinary modal rebuild **120,937 / 4,640**, and
30-letter modal rebuild **124,064 / 1,513** (elapsed / remaining cycles).
These exclude gameplay/networking. Colors, resolution, cache and actor
limits are unchanged. Reports are in `build/full-color-256k/heads-before/`
and `heads-result.json`; the linker report now records decoder size and
temporary stack use explicitly.

```
python tools/check_full_color_scanline.py --bounded --compact --fine N
# N = 1..7
python tools/bench_full_color_line.py --compact --fine N
# N = 1..7
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_frame.py --linked-module --hud-letter-stress
```

## SPI placement that can coexist with the game

Integration review found that the renderer fixture's atlas at SPI zero would
overwrite the normal game's level/state image, and its background bank at
131072 would overlap the exported atlas. `spi-layout.h` now owns the proposed
production reservations, shared by AVR sources and Python tools. The linked
module enables these through `FC_PRODUCTION_SPI=1`; older isolated fixtures
retain their original addresses. This is an integration prerequisite, not a
completed gameplay build or an SD art loader.

| Region | Start | Reserved bytes | End, exclusive |
|---|---:|---:|---:|
| Existing game/state/music/speech/menus | 0 | 131072 | 131072 |
| Full-color atlas | 131072 | 78848 | 209920 |
| 64 background patterns | 209920 | 2048 | 211968 |
| World grid and palette | 220000 | 3856 | 223856 |
| Camera-packet scratch | 240000 | 775 | 240775 |
| 64 aligned overlay commands | 241000 | 2560 | 243560 |
| Unaligned command scratch | 244000 | 40 | 244040 |

The old unaligned command address at 243000 also overlapped the maximum
aligned command reservation. It moves to 244000. Live atlas-based hero
drawing does not need that fallback packet, so the fixture stops staging
unused full-hero packets there. Host staging now checks each payload against
its declared reservation. AVR and Python bounds checks reject overlaps and
overflow beyond 256 KiB; the atlas exporter checks its length against the
same header.

The hero reader selects the correct upper SPI bank, including poses crossing
196608 in one sequential read. Background uploads select bank three and add
the page-aligned 0x3400 offset. The latter needs only **one extra instruction**
per newly allocated pattern: **two flash bytes / one cycle**, with no new
SRAM or stack frame. The module becomes **11,852 bytes**; the conditional
whole-game estimate is **61,054 bytes**, **386 below** the target. Normal
cartridge bytes and asset file sizes are unchanged.

The native allocator passes flash-only, all-64, permuted-64 and sparse cases.
It checks every descriptor, dictionary byte and cache byte, both map regions,
C ABI and all **262,144 SPI bytes**. This exercises the last background
pattern as well as the first, with unrelated lower-game data and all gaps
guarded. All **96 hero source cases** and **88 complete hero commands** pass
at the relocated addresses, with unchanged hero cycle counts. These tests
still stage art through the debugger; production SD art loading remains open.

Ordinary and 30-letter-stress real-kernel fixtures each pass eight
**476,840-cycle fields at 60 Hz**, including full SPI guards. Initial refresh
is **95,124 cycles**, 36 more for the 36 new pattern addresses. The slowest
ordinary sample takes **116,384 / 9,194**, ordinary modal rebuild
**120,977 / 4,603**, and alphabet modal rebuild **124,101 / 1,479**
(elapsed / remaining cycles). Colors, resolution and actor/cache limits are
unchanged. These timings exclude gameplay and networking. The next work is
loading this art layout from the cartridge and connecting live game callers.
Reports are `build/full-color-256k/spi-layout-before/`, `spi-layout-result.json`
and `allocator-probe/result.json`.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_allocator.py
python tools/bench_full_color_frame.py --linked-module --hero-allocations
python tools/bench_full_color_frame.py --linked-module
python tools/bench_full_color_frame.py --linked-module --hud-letter-stress
```

## Bundled atlas and complete scene loading

The crowded level-9 renderer now runs with **all SPI art and map data loaded
by the AVR through resident BL5 from the bundled cartridge**. The fixture no
longer supplies atlas, backgrounds, map/palette or overlay bytes through the
debugger. Both the ordinary and 30-letter-stress SD fixtures retain eight
**476,840-cycle fields at 60 Hz**, with pixel comparisons and complete SPI
guards. This is an end-to-end asset/render fixture; live gameplay, all-level
art selection and normal transition callers remain unfinished.

Two spare GAF2 records keep persistent art separate from per-level data:

| Record | File | Format | Header | Payload |
|---|---|---|---:|---:|
| 12 | FCLEVEL.DAT | FCM3 | 8 bytes | 6316 bytes for this scene |
| 13 | FCART.DAT | FCA1 | 10 bytes | 78848 atlas bytes |

FCM3 contains magic, little-endian 16-bit payload length and CRC16/IBM. Its
payload is the 3856-byte world/palette, 1152 background bytes and 1308 overlay
command bytes, streamed directly to their three production SPI reservations.
FCA1 uses a 32-bit length for the atlas and the same 16-bit CRC. Each CRC is
seeded with ffff and covers the complete payload, including every scene
segment. The atlas record is **78858 bytes**, the scene **6324 bytes**; sector
padding adds **86016 bytes (84 KiB)** to the experimental cartridge. No normal
asset file or released/normal cartridge is modified.

`FullColorArtLoad()` is a separate entry so a game caller can load the atlas
once and retain it across level changes. `FullColorSceneLoad()` leaves that
atlas untouched. Both use one assembly `FullColorAssetLoad` implementation.
Trusted flash descriptors specify asset index, expected header, segment count,
destinations and lengths; file bytes never direct arbitrary SPI writes.
Header comparisons finish before the first payload write. The CRC continues
across segment boundaries without a staging allocation. Both entries leave
`fc_busy=1` on every return; the caller may run `FullColorSceneInit()` only
after all required loads succeed. Caller state must contain the SPI bank
count obtained during hardware initialization.

Return codes are **0 success, 1 mount, 2 open, 3 header, 4 payload read,
5 CRC, 6 insufficient SPI RAM**. The capacity check rejects fewer than four
64K banks before filesystem access or asset writes. A native 128K case verifies
code 6 and that its entire RAM remains unchanged. Failure may leave a partial
payload inside its allowed ranges, but never publishes it. The existing
normal 128K build remains unchanged.

The linked loader and its descriptors occupy **276 bytes** (278 in the
unrelaxed cold probe), replacing the former 172-byte map-only loader. It adds
no static SRAM; its saved-register/local frame grows by four stack bytes.
The minimum observed cold-load stack guard is **73 bytes**. The actual
production `BootFsOpen` is compiled with the thirteen-record bound and included
in the renderer module; the normal opener is credited once as replaced.
The module is now **12123 bytes**, and the conditional whole-game estimate
is **61183 bytes**, **257 below** 61440. This remains a conditional estimate,
not a complete game link or gameplay/network timing guarantee.

Native loading tests pass **15 valid/error cases**: real and synthetic scene
data, malformed/missing/truncated scene records (including the second segment),
bad CRCs, complete/truncated/missing atlas data, incorrect 32-bit atlas length
and 128K rejection. They check C ABI, unpublished state, all SPI guards,
eight SD-fed camera windows, eight palette builds and repeated scene loading.
The combined ordinary fixture additionally seeds every callee-saved register
with nonzero test values before both SD entries and verifies their preservation
with kernel interrupts active.

The combined fixture then checks all 96 hero source pieces, actual aligned
commands, HUD/glyphs, camera windows and displayed pixels using the SD bytes.
Initial refresh remains **95124 cycles**; the slowest ordinary sample is
**116384 / 9194**, ordinary modal rebuild **120977 / 4603**, and alphabet
modal rebuild **124101 / 1479** (elapsed / remaining cycles). Timings exclude
game simulation/networking. With its full-height blocked loading raster, the
fixture measures about **3.01 seconds** for the atlas and **0.93 seconds** for
the scene, including mounting and interrupts. These are emulator measurements;
caller loading-height policy and physical SD timing remain separate work.

The disposable ROM overlay moves to **0xa000** so BL5's existing libc
dependencies remain intact. Its displaced `INTRO_LOGO=0` RET stub is relocated
in the fixture and the kernel CALL retargeted with identical cycles. Unused
burst-test helpers are omitted to preserve BL5's original filename constants.
Bounds/assertions cover these dependencies; the normal kernel is untouched.
All twelve native dispatcher paths still pass their exact 1024-cycle entry
and SPI ownership checks. No emulator executable was copied.

Reports are `build/full-color-256k/sd-art-before/`, `sd-art-result.json`,
`scene-load-probe/result.json` and the frame probe's `*-sd.json` files.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_scene_load.py
python tools/bench_full_color_frame.py --linked-module --sd-assets
python tools/bench_full_color_frame.py --linked-module --sd-assets --hud-letter-stress
python tools/bench_full_color_dispatch.py
```

### Production player-view entry

`DrawPlayerView` now has a `GAUNTLET_FULL_COLOR` route to
`FullColorSceneRefresh`, between the existing `PlayerViewSwap` calls. The
normal build retains its original `Prepare` and `PlayerSpritesDraw` calls.
The renderer module compiles the real view entry and the unchanged full
`PlayerSwap` implementation from the production assembly sources; it does not
import the old swap address displaced by the disposable ROM overlay.

The native `--game-view` fixture alternates the selected player. It places
different camera, position, pose and inventory values in the nonselected
context so a missing swap cannot pass the displayed map, hero and HUD checks.
Both complete 37-byte contexts, the view selector, callee-saved registers and
stack are checked after every refresh. Every SPI byte is guarded. Assets are
read by resident BL5 from the cartridge with `--sd-assets`, without debugger
art staging. The modal palette rebuild still enters the initializer directly
on the primary view; it does not yet prove a secondary-view modal caller.

The ordinary test passes eight context checks (four per side) and eight
476840-cycle fields, with the existing fine-scroll, tile, glyph and hero-source
checks. The slowest ordinary refresh is **117318 cycles**, leaving **8260**
cycles before the next raster entry; the modal rebuild is **120987 / 4591**.
The all-alphabet modal stress case also passes at **124109 / 1469**.
These timings include interrupts and the real view entry's swaps, but exclude
game simulation and networking. Captured enemies and the second background
hero remain static artwork; this is not a playable two-player full-color build.

The linked module is **12243 bytes** with no added static SRAM. Its conditional
whole-game estimate is **61175 bytes**, **265 below** 61440. This replaces the
old view/swap functions once and verifies the old 52-byte trailing swap table
before crediting its removal. This estimate remains conditional on completing
the renderer replacement and live actor/terrain integration. The normal
cartridge is unchanged.

Reports: `build/full-color-256k/renderer-link/result.json` and
`frame-probe/result-linked-module-sd-game-view.json` under the same build root.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module --sd-assets --game-view
python tools/bench_full_color_frame.py --linked-module --sd-assets --game-view --hud-letter-stress
```

### Native terrain restoration into the full-color grid

The full-color `LevelRestorePart` now reads the actual native base references
and attributes through the production seam-aware `ReadWorldRow`, then calls
the assembly `FullColorTerrainStamp`. It bypasses legacy tile expansion,
panorama and compositor-workspace writes. The normal build still calls its
original `Stamp` implementation. No gameplay rules or limits change.

A 2048-byte SPI lookup maps all eight native CHR phase/palette combinations
and 256 references to the current scene's flash pattern IDs. It occupies
**212000..214048**, between the reserved background bank and world grid.
Reference numbers below 128 retain their first phase, matching `ReadTile`.
The exporter verifies that every base cell in level 9 is represented. The
table covers all 64 patterns in this scene bank, but other dynamic states and
levels still require coverage audits; it is not an all-level terrain policy.

The assembly preflights every selected, in-bounds cell before writing any
descriptor. Return **0** means success; **1** means an unavailable pattern,
with the complete four-cell update left unchanged. Unselected cells do not
consume lookup entries. X wraps from column 63 to zero; rows at or below 60
are clipped, including the widened y=255 bottom-row case. Caller owns busy.
The experimental playable-game callers must handle this return status before
this renderer can be enabled in the full game; the existing normal void
caller is not an error-handling implementation.

The scene container is now **FCM4**: its fourth CRC-covered scatter segment
loads this lookup through BL5 after the world/palette, backgrounds and overlay
commands. Scene payload is **8364 bytes**, record **8372 bytes**. Combined
atlas/scene bundle growth is **88064 bytes (86 KiB)**. The separate atlas
format and normal cartridge/catalog remain unchanged. Old experimental scene
formats are not retained.

The SD-fed native test passes **109 terrain cases**: all sixteen masks across
ordinary/seam/bottom/outside positions, unavailable last-cell atomicity, all CHR phases/palettes (including ignored
high attribute bits), and a visible changed patch. It checks the real restoration entry's C ABI, all SPI
guards and untouched compositor workspace. Calls take **333..2387 cycles**
with interrupts disabled. After the mutation, both camera selections and
their tile/HUD checks pass eight **476840-cycle fields**. Foreground timings
remain **117318 / 8260** for the slowest ordinary sample and **120987 / 4591**
for the modal rebuild. Terrain calls are measured separately; these numbers
do not include gameplay simulation, pickups or live monster updates.

The terrain translator is **176 linked bytes**, with four stack-local bytes
and no added static SRAM. The complete linked module is **12557 bytes**;
conditional whole-game estimate **61363**, **77 below** 61440, crediting the
replaced normal restoration function once. The revised loader also passes
all **15** native valid/error cases, including truncated lookup data, CRC
failure and physical 128K rejection. Full-height combined SD loading measures
**86295192 cycles** for the atlas and **28602191** for the scene; physical SD
timing and loading-raster policy remain separate.

Reports are `frame-probe/result-linked-module-sd-game-view-terrain.json`,
`scene-load-probe/result.json` and `renderer-link/result.json` under
`build/full-color-256k/`.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module --sd-assets --game-view --terrain-updates
python tools/bench_full_color_scene_load.py
```

### Native common-monster art source

`FullColorMonsterSource(const Monster *)` now accepts the production eight-byte
record and selects ghost (kind 18), grunt (19) or demon (20) walking art. It
uses saved drawn-phase flag bit 2, wraps the direction modulo eight and rejects
undrawn or unsupported records before touching source scratch. The atlas
frame is `(kind-18)*24 + phase*8 + ((direction+4)&7)`. The third eight-frame
bank in each family is not selected by this two-phase walking path.

The new **60-byte assembly adapter** shares the elf source's frame reader,
palette conversion and explicit opacity generation. Piece zero reads one
128-byte frame from the atlas; pieces one through three reuse it. Source
counter `0x5e1` must be visited in order for the same record. Frame and output
scratch remain `0x520..0x59f` and `0x5a0..0x5c7`; no static RAM or additional
asset data is allocated. All colors needed by these walking frames are
already present in this scene's 13-color RAM palette. This is a component
API, not yet a replacement for `LevelMonster` or visible-list traversal.

The SD-fed probe checks **192 source pieces**, **192 native compositor
calls**, **48 complete walking frames** and **12 rejected records**. An
independent pixel oracle composes each complete 16x16 frame across shared
destination cells, using varied offsets and discontiguous slots including
slot 63. It checks opacity, every cache byte, source-scratch guards, C ABI,
native phase/direction bits and unsupported-record nonmutation. SPI assets
remain read-only. First-piece selection/fetch/conversion takes **2994 cycles**;
each reused piece takes **579**. Measured per-piece blending is **605..2368**
cycles. These are interrupt-disabled component timings, excluding visibility,
allocation, background initialization and actor traversal.

The subsequent original fixture still passes eight **476840-cycle fields**,
both view contexts and all 109 terrain-update cases. Its enemies remain a
captured snapshot; the new source/blend checks run before those fields, so
this does not establish a frame budget for live monsters. Next work is actor
traversal and cache admission/composition in the refresh path, including
clipped actors and non-floor backgrounds.

The linked module is **12617 bytes**, and the conditional whole-game estimate
is **61423 bytes**, **17 below** 61440. The new adapter is fully charged;
unported legacy monster drawing has not been credited as removed. The normal
cartridge remains unchanged. The host graphics-audit tool also now reads the
animation phase from bit 2 rather than bit 0; existing captures are not
silently regenerated by this change.

The component report is the `monster_sources` object in
`build/full-color-256k/frame-probe/result-linked-module-sd-game-view-terrain.json`.
The independent probe is `tools/full_color_monster_probe.py`.

```
python tools/link_full_color_renderer.py
python tools/bench_full_color_frame.py --linked-module --sd-assets --game-view --terrain-updates
```

### Live-record renderer profile and first actual-field measurements

`link_full_color_renderer.py --live-monsters` builds the separate
`renderer-live/` module. Its refresh starts from a clean native terrain grid,
traverses native records and composes ghosts, grunts and demons on AVR before
drawing one live elf and the HUD. It removes the captured aligned-job path
from this profile. The normal cartridge and the earlier SD-fed snapshot
profile are unchanged. This is still a renderer experiment, not a playable
whole-game build.

`FullColorLiveMonsters` reads all 128 entries in the production kind mirror at
SPI 15808, which `Put` and `PutMotion` maintain. It converts them to a 16-byte
candidate bitmap, then fetches the native eight-byte records at SPI 96064.
Filtering empty/other-family slots avoids the former 128 small SPI reads and
128 compositor calls. It does not lower the actor limit. The candidate bitmap
uses `0x501..0x510`, record scratch `0x5e8..0x5ef`; existing source scratch is
reused afterward. No static SRAM is added and the renderer never writes SPI.

`FullColorMonsterDraw(record,next_slot)` projects tile coordinates against the
selected coarse camera, including modulo-64 X. Flash descriptors acquire RAM
cells; an existing RAM descriptor lets another monster share that destination.
All four cells are preflighted. Return low byte is the next free slot; high
byte is **0 success/skipped, 1 cache full, 2 unavailable background**. Rejected
actors leave map/cache unchanged. Slots 0..53 serve monster cells; 54..63
remain reserved for the existing hero path, including its clean background.
This is a cache-admission bound, not a simulation actor cap. No pattern
deduplication across separate cells is implemented yet.

This scene's RAM palette can represent only one complete native terrain
pattern: its floor, native flash index 33. Other native terrain remains
full-color flash art but cannot yet be blended with these RAM sprites. The
asset builder checks this and generates a single-background specialization
only when its coverage table proves exactly one representable pattern. A
clean floor tile is loaded once into slot 63, copied into newly allocated
monster cells, and reused by the subsequent hero setup. No unsupported color
is replaced with a floor color. Multi-background scenes retain the general
availability lookup and last-background cache path.

Only fully contained common-monster records are drawn in this profile.
Partial actor clipping, other families, drawing both heroes together and
complete background/palette coverage remain open. Per-frame admission failure
increments the existing missed-frame counter; the busy raster also records
deadline failures. This profile still blanks on a missed deadline, so it is
not enabled in the normal game.

The native probe checks five admission cases: atomic cache exhaustion, atomic
background failure, undrawn records, clipped-record skipping and two actors
sharing two cells. It then changes actual SPI record positions, directions and
drawn phases during **32 measured updates**, checking every displayed tile's RGB
pixels, every SPI byte, callee-saved registers and stack preservation. Assets
and record changes are debugger-staged in this new probe; the separate
SD-fed source/snapshot tests still pass. There is no gameplay simulation,
networking or second hero in these measurements.

| Live common monsters | Cold initial refresh, no IRQs | Slowest ordinary elapsed update | Deadline result |
| --- | ---: | ---: | --- |
| 0 | 41982 cycles | 48893 cycles | 8/8 at 476840 cycles, no misses |
| 4 | 87790 | 103132 | 8/8 at 476840 cycles, no misses; minimum margin 22459 |
| 8 | 134115 | 510126 | One missed field per update, 8 misses |
| 12 | 179819 | 565369 | One missed field per update, 8 misses |

Elapsed overrun measurements include the kernel's blank busy field. The probe
clears a ready flag accumulated during an overrun before measuring the next
visible field, preventing immediate catch-up work from hiding its completion;
periods and miss counters still include the blanked field. `passed` and
`functional_passed` mean pixel/state checks pass; `all_profiles_60hz` is
explicitly **false**. These results do not establish a full-game frame budget.
The first unfiltered per-record version needed 75740 cold cycles even with no
monsters and missed fields at four; filtering and background reuse recover
that case without changing actor state or limits.

The live module is **12599 bytes**; its conditional whole-game estimate is
**61405**, **35 below** 61440. The snapshot module remains **12617 / 61423**.
Uncalled stream/background helper sections are discarded by the linker.
The live native background bank occupies the existing 2048-byte reservation;
no additional SPI range is introduced. Its BL5 loader is compiled for that
larger background bank, but loading this live profile through SD remains to
be exercised. The earlier bundled snapshot loader remains independently tested.

Reports are `build/full-color-256k/live-probe/result.json`,
`result-unbatched.json`, `result-kind-bitmap.json` and
`renderer-live/result.json`. Next performance work is aligned monster blending
and source conversion, with the eight-monster case as the immediate target.

```
python tools/link_full_color_renderer.py --live-monsters
python tools/bench_full_color_live.py
```

### Aligned monster blending and preconverted walking commands

The live profile now uses an aligned assembly blender instead of the player's
general unaligned compositor. Walking commands are generated from the original
atlas against the scene's RAM palette. Each 16x16 frame has four 40-byte pieces:
eight rows of explicit opacity plus four pair-encoded bytes, including padding
for empty rows. Fully opaque rows copy their encoded pairs directly; partial
pairs retain background pixels, including when an opaque source color maps to
palette index zero. There is no color reduction or change to actor rules,
animation phase, direction or the 128-slot traversal.

The **48 walking frames occupy 7680 bytes** at SPI **224000..231680**, in a
previously unused gap. An admitted actor fetches its entire 160-byte command
frame once into existing scratch **0x520..0x5bf**; the caller advances by 40
between pieces. This leaves candidate bits and admission metadata intact.
`FullColorMonsterEncodedSource` is **56 linked bytes**,
`FullColorMonsterBlend` **128 bytes**. No static AVR SRAM is added. The older
raw source adapter remains available in the snapshot profile; its public
source format is not changed by this private live-profile path.

The live scene is now **FCM5**, with a fifth CRC-covered scatter segment for
the command bank. Its record is **16948 bytes**; atlas plus scene add **96768
bytes** to the experimental bundle. The live linker emits `FCLEVEL.DAT`, and
it is byte-identical to the record exercised by the native loader probe.
Five focused live loading cases pass: real data, synthetic byte coverage,
truncated final segment, CRC failure and physical 128K rejection. They verify
all SPI guards and repeated loading. The snapshot's fifteen valid/error cases
also pass. This tests live asset loading separately from the live renderer
probe, whose initial assets remain debugger-staged.

Flash savings keep the extra compositor within the conditional target. Trusted
loader destinations/counts now store three bytes apiece; the unchanged 32-bit
streaming ABI receives explicit zero top bytes. Compiler checks reject values
outside 24 bits. This saves ten descriptor bytes in the snapshot profile and
twelve in the live profile without changing their on-disk lengths. The live
hero's pair-conversion loop and background-copy helper also use compact loops;
their small constant cycle increase is included in the following results.

| Live monsters + one elf | Previous cold initial cycles | Current cold initial cycles | Current slowest elapsed update | Result |
| --- | ---: | ---: | ---: | --- |
| 0 | 41982 | 43220 | 50205 | 60 Hz, no misses |
| 4 | 87790 | 70165 | 82333 | 60 Hz, no misses |
| 8 | 134115 | 97347 | 114787 | **60 Hz, no misses; minimum margin 10804 cycles** |
| 12 | 179819 | 123557 | 498473 | One missed field per update |

Each profile covers eight measured updates with moving/animated native records,
freshly poisoned cache, independent displayed-pixel checks, full SPI guards,
register/stack preservation and six admission/overlap cases, including a draw
from native slot 127 through the complete bitmap traversal. All 48 walking
frames are selected across the measured profiles.
The twelve-monster elapsed value includes a blanked busy field. The eight
monster cold initial refresh improves by **36768 cycles (27.4%)**. Gameplay
simulation, networking, active speech, both heroes together, clipped actors
and general background coverage are still outside this budget.

The live module is now **12631 bytes**, with conditional whole-game estimate
**61437**, **3 bytes below** 61440. The snapshot module is **12607 / 61413**.
Neither figure is a complete game link or proof of final flash fit. The normal
cartridge is unchanged. Reports are the current `live-probe/result.json`,
`result-before-aligned.json`, `result-aligned-before-flash.json`,
`scene-load-live-probe/result.json`, and both renderer module reports beneath
`build/full-color-256k/`. Twelve moving monsters are the next timing target.

```
python tools/link_full_color_renderer.py --live-monsters
python tools/bench_full_color_live.py
python tools/bench_full_color_scene_load.py --live-monsters
```

### Copy finished floor composites for newly allocated monster cells

Walking commands now keep the exact floor pixels in their transparent source
positions, while retaining their original opacity masks. This changes no
opaque source color. For a newly allocated cell, the complete encoded tile is
already the correct sprite-over-floor result: `FullColorMonsterCopy` copies it
without first copying a background and then blending. A previously allocated
cell still uses `FullColorMonsterBlend`, so transparent pixels preserve earlier
actors. This optimization is enabled only for the proven single-background
profile; other backgrounds retain the existing masked path.

The original next-free-slot value identifies new cells: prior actors own slots
below that value; the current actor's new slots start there. Preflight still
checks every cell before committing and the 128-record traversal is unchanged.
The copy entry is four bytes and shares setup, row copying and teardown with
the masked blender. SREG T selects the internal mode; the kernel preserves it
across interrupts. There is no added mode byte, static RAM, SPI allocation or
asset-size increase. Both mask and full-copy modes preserve opaque palette
index zero. Admission scratch no longer stores unused original descriptors
in the single-background build.

The changed transparent-pixel representation uses **FCM6**, replacing the
experimental FCM5 header. The snapshot profile remains FCM4. The new record
remains **16948 bytes**, its walking bank **7680**, and bundle growth **96768**.
All five live SD loading checks pass with the new representation, including
CRC, truncation and physical 128K rejection. The old live header is not accepted.

| Live monsters + one elf | Cold initial cycles before | Cold initial cycles now | Slowest elapsed update | Smallest margin |
| --- | ---: | ---: | ---: | ---: |
| 0 | 43220 | 43220 | 50205 | 75383 |
| 4 | 70165 | 62560 | 72927 | 52661 |
| 8 | 97347 | 81900 | 95528 | 30060 |
| 12 | 123557 | **101240** | **118407** | **7181** |

All four profiles now pass eight updates apiece at **476840 cycles per visible
field, with zero misses**. Tests cover all 48 walking frames, moving/animated
records, poisoned caches, displayed-pixel equality and complete SPI guards.
The six admission/overlap cases pass, including alternating shared/new cells
and slot 127 through the full bitmap traversal. The twelve-monster cold initial
refresh improves by **22317 cycles (18.1%)**. The earlier busy-field misses are
eliminated in this renderer test; gameplay simulation, networking, active
speech, both heroes together and clipping are still outside its scope.

The live module shrinks by eight bytes to **12623**; conditional whole-game
estimate **61429**, **11 below** 61440. The snapshot estimate remains **61413**.
These remain conditional replacement estimates. The normal cartridge is
unchanged. Reports: `live-probe/result.json`,
`live-probe/result-before-floor-copy.json`, `renderer-live/result.json` and
`scene-load-live-probe/result.json`, all beneath `build/full-color-256k/`.

### Recolor native terrain with the sheet palette, preserving its geometry

`--recolor-terrain` adds a separate level-9 live preview. It recolors existing
terrain instead of importing the sheet's wall/floor shapes, shadows or edge
transitions. The native bank keeps **64 unique tiles and identical pattern
IDs**. A canonical color-region comparison verifies every tile's pixel regions
are unchanged; the native reference/palette lookup is reused byte-for-byte.
The collision map and other gameplay data are untouched.

The preview chooses the native blue-wall palette from its color characteristics
(palette 3 in level 9), including its corner patterns. Its black/dark-blue/light
blue regions become DAC **136/216/168**, taken from sheet frame 564. Ground
becomes warm tan **103**, with the existing floor marks in brown **19** from
the sheet's material palette (frame 583). Other object artwork is retained;
its universal ground pixels follow the new floor color. No new marks or lines
are drawn. These are initial palette choices, separate from the unchanged
native-terrain profile.

The working RAM palette is rebuilt from all supported walking/elf poses and
the recolored floor: **12 entries**, compared with 13 before. Terrain flash,
hero remap, packed native backgrounds and floor-precomposited monster commands
are regenerated together. The matched **FCR6** header prevents loading a
native-color FCM6 scene into the recolored module. It adds no data fields or
runtime selection code.

The twelve-monster capture passes all eight measured updates at **476840
cycles**, zero misses, slowest foreground **118407** and minimum margin
**7181**—identical to the native-color profile. Both modules are **12623
bytes**, with conditional whole-game estimate **61429**. Static RAM, SPI
reservations and asset sizes are unchanged: the scene record is **16948 bytes**
and total experimental bundle growth **96768**. All five focused SD cases
pass, with full guards, repeated loads and physical 128K rejection. The normal
cartridge and existing snapshot/native-color reports remain unchanged.

Artifacts are `renderer-recolor/terrain-recolor.json`,
`renderer-recolor/result.json`, `live-recolor-probe/result-capture.json` and
`scene-load-recolor-probe/result.json` under `build/full-color-256k/`.
The 3x image `live-recolor-probe/high-color-level9-live.png` is exported from
actual AVR flash/map/cache/LUT/HUD buffers, with the unscaled version beside it.
This remains a level-9 renderer preview, not an all-level playable build.

```
python tools/link_full_color_renderer.py --live-monsters --recolor-terrain
python tools/bench_full_color_live.py --recolor-terrain --capture
python tools/bench_full_color_scene_load.py --live-monsters --recolor-terrain
```

### Patterned terrain, beyond a palette swap

`--texture-terrain` builds a separate level-9 preview with new floor and brick
surface pixels. The Atari ST screenshots at
https://www.atarilegend.com/games/gauntlet supplied the material reference:
small patterned stone surfaces rather than the NES's sparse floor dots.
The palette-only preview is retained for comparison.

The editable definition is
`assets/alternate-graphics/terrain-textures.json`: one repeating 8x8 pattern
whose stepped, interlocking stones cross the storage-tile boundaries. A visible
stone occupies an **11x7** bounding box with **43 face pixels**, rather than
forming an 8x8 square slab. Sparse face marks and warm flecks keep the stone
faces quiet. Its three DAC colors are **19, 103, 164**. The entire supplied
sprite-sheet palette plus this floor uses at most
**16 colors**; the present elf/common-monster view uses **13**. No supplied
hero colors have to be discarded to accommodate the material.

The exporter flood-fills the repeated paving to verify a bounded, nonsquare,
nonrectangular stone crossing storage tiles. This particular design needs no
larger phase bank: its 8x8 repeat works with the existing aligned monster
backgrounds and unaligned hero compositor. The visible shape is larger than
one storage tile; the period itself remains 8x8. More elaborate 16x16 materials
would still require separate phase handling and have not been implemented.

The compiler paints that floor into the existing floor pattern and background
pixels of the other native tiles. It adds 74 brick-grain pixels across the 13
existing wall patterns, using an existing sheet color. The wall's original
ground/solid mask is explicitly checked as unchanged. Other foreground pixels
are retained except for the separate item-color pass described below.
Floor interiors have new pixel regions, as intended; this profile
does not use the palette-only preview's stronger unchanged-color-regions rule.
The bank still contains **64 unique patterns**, with the same IDs and unchanged
native reference lookup. There are no new wall silhouettes, cast-shadow tiles,
transition tiles or collision changes.

Native background packets, palette LUT, hero pair remap and precomposited monster
commands are rebuilt together, including floor pixels beneath unaligned hero
pieces and overlapping actors. **FCT6** distinguishes the matched scene record
from FCM6 native color and FCR6 palette-only data. File size and SPI reservations
are unchanged: **16948-byte scene**, **7680-byte walking bank**, **96768-byte
experimental bundle growth**. No additional static SRAM or flash is allocated;
the module remains **12623 bytes**, conditional whole-game estimate **61429**.

All 32 measured updates across 0/4/8/12 moving monsters pass at **476840 cycles**
with **zero misses**, all 48 walking frames, six admission/overlap cases and full
pixel/SPI/register/stack checks. Twelve monsters plus one elf still have a
slowest elapsed update of **118407 cycles** and minimum margin **7181**, identical
to the earlier artwork. All five focused SD cases pass, and the SD-tested
record is identical to the module builder's scene file. The normal cartridge
is unchanged. Full-game simulation, networking, other actor families, both
heroes together and clipping remain outside this renderer preview.

Reports are `renderer-texture/terrain-texture.json`, `renderer-texture/result.json`,
`live-texture-probe/result.json` and `scene-load-texture-probe/result.json` under
`build/full-color-256k/`. The texture report includes the material definition's
SHA256. The preview image is `live-texture-probe/high-color-level9-live.png`,
exported from AVR render buffers with nearest-neighbor 3x enlargement.

```
python tools/link_full_color_renderer.py --live-monsters --texture-terrain
python tools/bench_full_color_live.py --texture-terrain
python tools/bench_full_color_scene_load.py --live-monsters --texture-terrain
```

### Richer colors for native items

The texture preview now colors the native treasure chest, key, food jug,
porridge, potion, health crate, steel door and exit sign. Gold/white coin glints,
brown wood, amber food jugs, cream porridge, blue glass and shaded crate faces
use the supplied sheet's existing DAC colors. The original object silhouettes,
font, floor pixels, pattern IDs and collision data are retained. This initial
item pass left the generator art unchanged; the following pass shades it too.

`assets/alternate-graphics/item-colors.json` selects the eight object materials
and named colors. `tools/full_color_items.py` applies the paint during asset
generation, rejecting unexpected native colors or conflicting uses of a shared
pattern. The bank still has **64 unique patterns**: **29** are painted across
**32 item/door/exit instances**, changing **1113 foreground pixels**. No new
runtime routines, tile slots, flash, SRAM, SPI reservations or file bytes are
required. The RAM working palette remains **13 entries**, and every new item
color already exists in the supplied sheet palette. This conversion currently
covers the level-9 preview; absent item types and other levels are not yet
converted.

Item recoloring made additional native patterns encodable with the existing
RAM palette. Palette representability is now recorded separately from actor
background admission: this preview still admits plain floor only, as before.
Without that distinction, the asset-dependent linker selector chose the
general compositor, adding 130 module bytes and causing all eight crowded
updates to miss. The explicit floor policy retains the existing precomposited
copy path; it does not add actor-over-item support or remove prior coverage.
The benchmark also verifies atomic rejection of an encodable item pattern
outside that policy.

The module remains **12623 bytes**, with conditional replacement estimate
**61429**. All 32 updates in the 0/4/8/12-monster renderer profiles retain
**476840-cycle fields**, **zero misses**, slowest crowded elapsed update
**118407 cycles**, minimum margin **7181**. All 48 walking frames and seven
admission/overlap cases pass pixel, SPI and ABI checks. The five focused SD
cases pass with the exact same generated scene record as the module builder:
**16948 bytes**, experimental bundle growth **96768 bytes**. The normal
cartridge hash remains unchanged. These are renderer/loader measurements,
not a complete game's simulation/network budget.

The nested `item_colors` field in `renderer-texture/terrain-texture.json`
records the definition hash, converted kinds and pixel/shape checks. The AVR
render-buffer capture is `live-texture-probe/high-color-level9-items.png`;
`item-colors.png` in the build root compares the native and painted 16x16 art.

### Skull and generator shading

The same asset pass now shades the three bone-pile stages (kinds 28/29/30)
and the two skull-generator stages present in level 9 (35/36). White upper-left
edges, pale bone faces and warm recessed edges give the skulls depth. Dark eye
sockets remain distinct; generator frames use bronze highlights with brown
and dark-red recesses. Neighbor tests use the original complete 16x16 object,
so lighting does not restart at an 8x8 storage boundary. Added colors 246 and
12 already exist in the supplied sheet palette.

These five generator kinds add **20 painted patterns** and **26 instances**.
Together with the previous items, **49 of the existing 64 unique patterns**
are painted across **58 instances**, changing **1929 foreground pixels**.
Native silhouettes, floor pixels, reference lookup and shared-pattern
consistency checks still pass. No runtime code, palette capacity, RAM, SPI
space or file size is added. The level-9-only scope and floor-only live-actor
admission policy remain the same; stages absent from this bank are not yet
converted.

The renderer and focused SD checks retain the preceding pass's sizes and
timings: **12623-byte module**, conditional estimate **61429**, **13 working
RAM colors**, **16948-byte scene**, all 32 measured updates at **476840 cycles**
with **zero misses**, and seven admission/overlap checks. The comparison is
`build/full-color-256k/skull-shading.png`; the AVR render-buffer capture is
`live-texture-probe/high-color-level9-skulls.png` below the same build root.

### All-level material catalogs and the remaining renderer limit

`tools/full_color_levels.py` removes the level-9-only assumptions from a new
material exporter. It reads all 101 captured rooms (100 numbered plus attract),
including all **354** stored exit variants. Source kind/state mirrors identify
hidden-wall and closed-chest contents. Each generator family includes its
reachable lower strengths, every wall-join reference is included, and both
native CHR phases are represented. Static references alias between phases;
animated references retain their distinct pixels. Original game files are
read only. The separately exercised level-9 renderer profile is retained.

Source pixel roles are interpreted before applying the room palette, avoiding
the merged colors some NES palettes produce. The exporter reuses the approved
item painter and interlocking floor, colors the wall families with the preview's
blue material, and handles additional generator/potion forms. Unsupported
native objects retain their source shapes with DAC colors fitted to the sheet
palette. Native actors are separate from these clean background catalogs;
this does not port the remaining actor families or add game simulation.
There are **zero unsupported paint recipes and zero conflicting shared paint
assignments** in the exported rooms.

The checked catalogs have **479 globally unique colored tiles**, a maximum of
**113 tiles per numbered non-debug room**, or **126 including room 100**.
The debug room is audited for completeness, not required for release.
Every coarse 31x25 window of every initial map is checked, including all X
seams and clamped bottom rows: at most **64 background patterns**. These are
initial-map counts and exclude composited actors; they are not proof that
the existing 64-entry flash bank or 64-slot RAM cache can render gameplay.
Dynamic-state catalogs are deliberately larger than any initial view.

`build/full-color-256k/levels/FCLEVELS.DAT` is one **2671096-byte**, uncompressed
indexed prototype asset, not an addition to the normal cartridge. It preserves
native level/variant identities so the existing exit selection need not be
redefined. FCX1 starts with magic, two little-endian words (room/record count),
then eight-byte `(u8 level,u8 variant,u32 offset,u16 size)` entries, zero padding
to a sector boundary and consecutive FCL1 records. FCL1 has a twelve-byte
`(magic,u8 level,u8 variant,u16 patterns,u16 payload_bytes,u16 CRC16/IBM)` header.
Its payload is 16 DAC colors, 3840 byte grid IDs, 2048 native phase/palette/ref
lookup IDs and `patterns*32` standard packed-nibble 4bpp tile bytes. Lookup 255
means unavailable; it never appears in the grid or required mutation forms.
These nibble bytes are not yet the pair-encoded striped-cache upload format.
The new catalog format is not consumed by the existing FCT6 scene loader.

The largest per-room payload plus the existing atlas and walking command bank
totals **96464 upper-SPI bytes**, leaving **34608** of the upper 128K before
other scratch reservations and eventual layout integration. Thus catalog data
capacity is not the current obstruction. This is content accounting, not a
new verified SPI destination layout or an integrated SRAM/flash budget.

`tools/check_full_color_levels.py` independently reads the serialized container,
checks offsets, lengths and CRCs (including corruption), covers **18125 native
lookup/phase pairs** and **13880 mutable object quadrants**, and verifies every
wall-join form. Packed pixels round-trip losslessly to the chosen 16-color
palette. The approved level-9 flash artwork matches the previously AVR-tested
module byte-for-byte; the normal UZE hash is unchanged. The reports are
`levels/report.json` and `levels/check.json`, with `levels/overview.png` and
individual full-map PNGs for visual review. These PNGs are host asset renders,
not new emulator screenshots.

**Remaining work:** the current raster uses a fixed 64-pattern direct-color
flash bank and 64 shared RAM slots. Exporting more patterns does not make them
resident, and flash cannot be treated as an ordinary per-frame upload cache.
A larger or different bank/cache scheme, complete actor coverage, transition
loader integration and actual gameplay/network timing still need to be
implemented and measured. The level-9 60 Hz result remains valid for that
renderer test; it is not an all-level 60 Hz claim. No resolution, enemy-limit,
art-detail or gameplay tradeoff has been applied to bypass this work.

```
python tools/full_color_levels.py
python tools/check_full_color_levels.py
```

### Runtime residency and streamed-color raster integration (in progress)

The separate 256K version is now the active implementation target; the 128K
cartridge remains stable. `full_color_resident.py` builds a shared 64-tile flash
bank plus FCX2/FCP2 catalogs. `catalog-load.c` selects level/exit variant through
actual resident BL5 and streams only bounded segments; the file bank tag must
match ROM, lengths/counts are validated and CRC is checked. `catalog-window.S`
resolves native IDs and uploads nonresident backgrounds once per frame. The
native check passes eight selected room/variant loads and 24 wrapped/clamped
viewports with pixel equality and full SPI guards; absent-record/128K checks
write nothing. It uses 1402 probe bytes (658 loader /156 pager), zero BSS and
65 bytes minimum stack guard. Reports are `resident/` and `resident-probe/`.

That cache is adequate for backgrounds, but backgrounds plus actors can
exceed its 64 slots. A new **streamed-color raster** removes that image-cache
requirement without changing resolution or color detail. Each four-pixel
lookup code names four arbitrary DAC values, not a four-color palette. A row
group stores one left/right page selector and two pixel codes: **three bytes
per eight pixels**. Twelve 256-byte lookup pages occupy the same 3328-byte
video workspace as before, excluding page 5 for HUD/foreground scratch. No
new SRAM is allocated. This is the selected path for gameplay integration;
the earlier hybrid raster remains a measured reference.

The transmit/receive buffers are independent, allowing the next SPI transfer
to start before reading the previous byte. `spi-pipeline.S` checks that on the
actual CUzeBox AVR core, including sequential 64K crossings: 16-cycle transfer
spacing with no collisions. `word-stream-line.S` outputs **240 pixels at six
cycles each**, all sampled natively; its isolated wrapper is 364 bytes.
Microchip documents the independent buffering in AVR151 (section 1.1):
https://ww1.microchip.com/downloads/en/Appnotes/Atmel-2585-Setup-and-Use-of-the-SPI_ApplicationNote_AVR151.pdf

`full_color_words.py` losslessly encodes all 101 room catalogs plus all 48
ghost/grunt/demon walking frames per room into at most nine static lookup
pages, leaving at least three for dynamic composites. A second audit uses
each room's actual reachable families. Static material lookup generation is
on the host; the runtime must still support dynamically combined words for
heroes, shots and overlapping graphics. These are capacity checks, not game
performance claims. The abandoned per-4x2-band packing path is not selected.

`word-frame.S` joins the original 8-line HUD to **184 streamed world lines**.
The native burst runs the actual 2A03 mixer/UART hook on every HSYNC. All HUD,
world, handoff and final intervals are **1820 cycles**; the first world pixel
matches the HUD at offset **293 cycles** from HSYNC. Circular viewport rows
wrap from 199 to 0 without timing drift. `word-frame-probe/result.json` checks
addresses, selected pixels, ABI and timing. A 32x25 tile SPI viewport with 31
duplicated columns occupies **37800 bytes** inside the old panorama gap
(16384..80703), preserving all native game-state addresses. Horizontal fine
scroll, the kernel/VSYNC entry, cold word-catalog loading, incremental view
updates, all actor drawing and full gameplay/network verification are still
being connected. **There is not yet a playable all-level high-color UZE.**

Current next steps are to wire the streamed frame through the real kernel,
load the per-room lookup/templates into SPI and RAM, add all hero/NPC/special
drawing against that viewport, then use the existing game/menu/save/network
flow. The original simulation and NES limits must remain intact. Do not spend
time rerunning full TAS prefixes for graphics-only changes. Keep using the
single `default/cuzebox.exe`; all disposable firmware stays under `build/`.

### Native streamed renderer, camera and composition (2026-10-31)

The word raster now runs through the **real kernel IRQ/VSYNC**, rather than
only a manually called burst. Level 10, the demanding level 38 and level 99
hold **476840 cycles per field**, with the first HSYNC at timer 47. All eight
fine-X phases output 240 correct pixels at six cycles each, including SPI
64K crossings. HUD and world move together seven output pixels to the right
inside the existing porch; width, world coordinates and resolution are
unchanged. All line/handoff/row-wrap periods remain 1820 cycles. The normal
128K cartridge remains byte-identical (SHA256
`8402c4f2d87ddb9c2067656ad5f09f8adc50dd374141758af835b4304e6f8935`).

`word-load.c` selects FCX3/FCP3 by level plus the original final game asset
CRC, retaining all 354 exit variants. Its native BL5 checks cover eight
rooms/variants, bounded payload writes, all twelve RAM lookup pages,
page-five preservation and absent-record/128K rejection. The 38192-byte room
blob starts at SPI 209920. `word-view.c` and `word-tile-write.S` build the
32x25 circular viewport at 16384, including the 31 mirrored columns. Native
full-SPI comparisons cover bottom clamping and both seams. `ViewMove` uploads
only an exposed row/column for one-tile camera moves; jumps rebuild the
viewport. A cold full build currently costs about 2.47 million cycles, so it
belongs behind a transition, never in the ordinary per-frame path.

`word-compose.c` now draws arbitrary transparent atlas frames over detailed
terrain, items and prior actors, at unaligned positions and across seams.
It preserves opaque black, inserts exact four-pixel words into the SPI hash,
and updates both the SRAM lookup and its SPI shadow. Native exhaustive pixel
comparisons pass **two heroes, another enemy and six shots** in each of the
three kernel test rooms. No hero/enemy/projectile limit has been reduced.
The context is caller-owned (13 bytes); the fixture borrows page five for
it only until HUD generation. A real game context must survive HUD writes.

The first ten-static-page catalog failed that stress case in level 38.
The selected builder now admits at most **eight static pages**, leaving at
least four dynamic pages in every room. Backgrounds always stay resident;
rarer enemy families fall back to exact atlas composition when preloading
all their walking poses would exceed that budget. The per-room resident mask
must be checked before using their pre-encoded templates. This is a cache
policy, not missing artwork. The asset file is still 13527800 bytes before
compression. All room palettes are checked for equality; generated flash
DAC/alpha remap tables avoid linear color searches. The ROM/catalog tag now
includes palette and atlas identity.

`word-actor-blit.S` provides the aligned 16x16 floor path. The C preflight
checks resident family, both rows/columns of floor, bounds and visibility;
the caller must also exclude overlapping foreground actors. Actual poses
0/7/15 pass pixel comparisons in all three rooms at **9182–10046 cycles per
actor**, including source read and preflight. Unaligned and overlapping
objects retain the general compositor. Its current C implementation costs
roughly 97–131 thousand cycles per full-size tested object; **two-player
composition does not yet fit the gameplay frame budget**. Kernel display
timing by itself is not a whole-game 60 Hz result.

The simulator also borrows lookup RAM. `word-nes-cache.S` maps regular
mode-2 loads to the exact full mode-1 transfer: retaining a suffix would
mistake DAC pixels for NES state. Compile the original `nes-cache.S` with
`-DNesCache=NativeNesCache -DGAUNTLET_COLOR_WORDS=1` in this version.
`FullColorWordLutRepair` restores only eight borrowed 64-byte bands from the
SPI shadow after the final simulator writeback, at **10011 cycles**, rather
than copying all 3072 lookup bytes. Native tests explicitly invalidate those
bands and cache-prefix ownership and verify the NES load plus restored LUTs.
The ordinary build keeps its original short jump and persistent cache path.

Reports:

* `build/full-color-256k/word-line-probe/result-scroll.json`
* `build/full-color-256k/word-frame-probe/result-fine7.json`
* `build/full-color-256k/word-load-probe/result.json`
* `build/full-color-256k/word-kernel-probe/result.json`

`make -f experiments/full-color/Makefile word-assets` regenerates the selected
catalog and palette assembly. `word-check` runs its component checks, using
the existing `default/cuzebox.exe`. The kernel fixture stages scene/atlas
data through the debugger; native BL5 loading is verified separately. Its
5641-byte linked probe includes copied cache/access helpers and is **not an
integrated game flash measurement**. The minimum guard in this fixture is
139 bytes against the existing game's BSS boundary.

Still required before calling the 256K version playable:

* Wire the separate build's world raster/load/refresh hooks into the actual
  menu, pause, save, transition and Uzenet flow. Load by the final native CRC
  after HeroesLoad. Preserve the existing 128K build/output.
* Connect the implemented foreground restoration/occupancy lifecycle to game
  callbacks. Redraw changed/overlapped actors with the fast path only where
  safe. Mutations must update the clean word grid and visible circular cells,
  including wall joins.
* Connect all hero/effect/shot/dragon drawing to the existing simulation, with
  death/exit/treasure-timer/ending presentation. Atlas access is implemented;
  those gameplay draw callbacks have not yet been replaced.
* Speed up the general compositor/hash path, then measure real crowded and
  two-player updates. Keep partial/deadline misses visible in diagnostics.
* Link/package and run a genuine all-level UZE, including pause/resume,
  late-join, saving and the ending. **The fixture UZE is not that release.**

### Assembly composition and actor-frame lifecycle (2026-11-01)

`word-row-keys.S`, `word-merge.S`, `word-find.S`, `word-colors.S` and
`word-encode.S` now implement alpha-key expansion, exact background merging,
dictionary probing/allocation and DAC expansion in assembly. The row driver
batches each viewport read/write across two or three tiles, splitting writes
at the physical and mirrored ends. Empty alpha groups skip SPI work.
Representative level-10 hero draws now cost **67655 / 75137 cycles**, including
new dirty tracking, versus the previous **108318 / 115370**. This measures
sprite drawing, not the complete gameplay update. A small direct lookup
cache was measured and removed because it increased these costs.

Dynamic words shadow only the simulator's borrowed `[136,200)` bands in
physical pages 6..13. Other dynamic DAC values remain in SRAM. Consequently,
**restore footprints and reset dynamic hash entries before a full LUT reload**
after a modal screen. The normal 512-byte band repair preserves the complete
live SRAM dictionary. Allocator checks exercise both band edges, code252,
page rollover, all suffix overlap lengths, full LUT/list rejection and all
2048 probes in a full hash table.

Foreground SPI reads now consume RX **before** launching the next byte.
An HSYNC interrupt between an OUT-next/IN-previous pair could otherwise lose
the unread byte. The raster may overlap those operations because it executes
with interrupts disabled. The native check injects a real kernel interrupt
at each of the three foreground inter-byte boundaries, enters the actual
audio hook, then verifies the lookup result, ABI and absence of SPI collision.

`word-dirty.c` records opaque destination cells in **100 bytes of SPI RAM**
at 54184, immediately after the viewport. No asset-file bytes or MCU BSS are
added. Restoration reads the current clean grid, gathers up to four adjacent
templates, and shares their row writes. Tests cover sprite overlap, all
horizontal fine offsets, both horizontal seams, row199 wrap, viewport clipping,
a changed background under a sprite, and restoration of all **800** cells
with clamped bottom guards. This completes restoration before the next
dynamic lookup reset. Restoring a stress frame still costs substantial time;
the next optimization must retain unchanged actors and redraw affected cells,
rather than interpreting this as a whole-game 60 Hz result.

The floor fast path now checks the dirty bitmap itself and rejects occupied
cells without changing the picture. `word-monsters.S` consumes the real
128-slot kind mirror/native actor records. It clips before fetching atlas art,
honors drawn flag0 and saved phase flag2, and uses exact alpha composition for
unresident, clipped, non-floor or overlapping actors. Two native updates in
levels10/38/99 check movement, pose changes, hidden/offscreen actors, removal,
and a visible slot127. These checks stage actor state directly; they do not
run the NES simulation or constitute a playable game test.

`word-scratch.h` defines source/packet/key/record/candidate scratch explicitly.
The fixture context now lives at **0x5f1**, beyond the world HUD bitmap, and
must be reinitialized after modal loading. Ordinary frame order is:

1. Restore the preceding foreground against its old camera.
2. Run the unchanged simulation with full NES-cache loads and redirected
   word-grid mutations; legacy panorama stamping must not run in this mode.
3. Repair borrowed LUT bands, reset unused dynamic words and move the camera.
4. Render actors/heroes/shots, rebuild the HUD and publish only after SPI and
   shared scratch are released. Partial-frame handoffs need the same ownership
   guarantees; do not bypass the busy guard.

The kernel fixture now links with **`--relax`**, while the three timed raster
objects seal CALL/JMP encodings through `fixed-raster-calls.h`. Six camera
profiles still hold **476840 cycles/field** and first-HSYNC timer47. The linked
probe is **8211 bytes**, including copied cache helpers and checks' supporting
functions; this is not a final game flash figure. Its minimum stack guard is
**93 bytes** against the normal game's BSS boundary. The normal 128K UZE hash
is unchanged. Full game/menu/save/Uzenet/ending integration and actual update
budget measurements remain pending.

## 2026-11-01: first integrated streamed-word game

`tools/build_full_color_game.py` obtains the normal source/flag selection
with a Make dry run, then compiles all objects into the separate `game/`
directory. It neither runs default exporters nor overwrites the 128K build.
The finished cartridge has thirteen checked GAF2 entries, including FCX3
room data and the tagged atlas. Every entry's source bytes, extent, padding,
firmware CRC and the resident loader's 65535-sector limit are checked before
writing the UZE. Current file size is **14,257,664 bytes**. Catalog compression
is still an opportunity; this is not the old compact 128K asset trailer size.

The actual game now dispatches native front/pause/route/ending screens and
the word-color world raster from the same kernel. Native simulation stamps
retain their original metadata while static mutations update the colored
clean grid. Monsters, heroes and rotating/parity-multiplexed enemy shots use
the word compositor. The retired 32-byte hero-background array owns the
13-byte persistent renderer context, avoiding extra static SRAM; the hero
loader preserves that context across modal loads. Full NES-cache reloads
replace the normal retained suffix optimization because those bytes now
also hold DAC lookup data. Neither actor limits nor simulation rules change.

Two integration defects were corrected:

* GLZ1 excludes the native panorama from its compressed image. Its original
  whole-image CRC still requires native reconstruction, before the color
  viewport replaces that space. A separate cold `LegacyStamp` entry preserves
  validation rather than bypassing the checksum or using an old color scene.
* The title animation's 24-bit pointer used ADC after subtract-negative
  low-word arithmetic. On 256K that selected bank2 instead of bank1 and
  blackened the title. The word build completes the matching 24-bit SBCI.
  The default cartridge/source path remains unchanged.

`tools/check_full_color_game.py` uses the existing `default/cuzebox.exe`,
an isolated four-bank config and the actual packaged assets. Apart from
controller input and emulator boot setup, access is read-only. It passes
title, count, elf selection, save-menu/new-game entry, level1 loading,
movement, fire input, pause, resume and movement after resume. Captures and
the SHA256-keyed report live in `build/full-color-256k/game-check/`.
It checks that a visible frame occurs, not just that state advances; retries
while capturing do not count as deadline success. The room sample records
**161 missed fields / 240**, with **79 admitted pictures** (about20/s).
This is an integration milestone, **not whole-game 60Hz**.

Current linked usage is **54,394 / 61,440 flash bytes**, **3,837 / 4,096 static
SRAM bytes**, leaving **259 bytes** for the stack. This is a static allowance,
not a measured worst-case whole-game stack guarantee. The updated component
oracle also passes negative top/left shot clipping, dirty restoration,
128-slot actor rendering, allocator capacity boundaries and interrupted SPI
reads. Six raster profiles retain **476,840 cycles/field** and first-HSYNC
timer47; that component is now 8217 bytes, with a 94-byte probe stack guard.

Remaining work includes reducing restore/redraw cost and establishing safe
partial publication (the word build currently blanks busy fields), dragon
heads/tail/explosion and special-object rendering, treasure timer and hurt
presentation, and live coverage of transitions, saves, two-player/Uzenet and
the ending. Those systems compile with the original game flow; their presence
in the binary is not a runtime validation claim. The native all-level asset
audit remains separate from actual all-level play tests.

## 2026-11-01: composition and missed-field throughput

The selected word path now uses `word-blend-keys.S` for the per-row
merge/encode loop and `word-restore-rows.S` for transposing clean tile
templates into mirrored viewport bursts. The same pixel oracle covers all
fine offsets, clipping, both viewport seams, overlapping actors, changed
ground under actors and all 800 dirty cells. No opacity, draw-order or
simulation-limit simplification was introduced.

Dynamic dictionary entries now use the unused high nibble of their page
byte as a generation tag. Tag 0 remains static; tags 1..15 identify transient
codes. A reset sweeps 137 consecutive slots, in batches of at most 128 bytes,
and discards any dynamic entries it visits. Since 15*137 exceeds 2048, every
stale slot is cleared before its tag can repeat. Lookup treats another
generation as an empty insertion slot; the physical page returned to the
compositor remains 1..13. This removes the per-allocation insertion-list
write without changing hash capacity or word-code limits. The former 1 KiB
list reservation remains unused; assets and their layout are unchanged.

The renderer context grows from 13 to 16 bytes inside the same retired
32-byte hero-background array. No additional static SRAM is allocated.
Native checks exercise dense stale tables at three sweep cursors, 192 live
allocations and 192 duplicate lookups across 48 generations, including keys
repeated when their generation tag repeats. Static entries, allocation
failure behavior and interrupted foreground SPI reads remain checked.

Across the retained component scenarios, total transparent composition
cycles drop **7.8%**, dirty restoration **8.9%**, and the 128-slot actor
renderer **5.6%**. The component is 8159 bytes versus 8217 before this pass;
its probe stack guard is 100 bytes. A small direct lookup cache was measured
and removed because its overhead outweighed its hits.

The custom word kernel also accelerates **enabled/busy** fields: admit a
picture only at its first visible line, count a busy field once, then return
to the foreground between ordinary HSYNC interrupts. A picture completed
mid-field waits until the next first line. The ordinary sync flag still
advances modal/network waits; an additional bit in the existing sync byte
identifies a displayed color picture and paces gameplay publication. This
prevents a sequence of updates from overwriting every prepared picture
before any can be admitted. No extra ISR state byte is needed.

Disabled/SD loading retains the full blank raster: BL5 card initialization
depends on its original timeout cadence. Prepared world/front/text entry
paths compensate the added admission instructions, preserving raster phase.
The integrated game check measures first-HSYNC timer 47, 1820-cycle lines and
admitted pictures on 476840-cycle field boundaries. Audio, controller and
UART servicing continue on every normal scanline during a busy field.

The controller-driven room sample now records **120 missed / 240 fields**
and **120 admitted pictures**, versus 161 misses and 79 pictures before this
pass: 25.5% fewer misses and about 30 displayed pictures per second. Every
miss remains counted; busy fields still blank and this is **not 60Hz gameplay**
or a crowded/two-player timing claim. The same smoke test passes the real
BL5 menus, movement/fire input, pause/resume and post-resume movement.

Current integrated usage is **54,528 / 61,440 flash bytes**, **3,837 / 4,096
static SRAM bytes**, with the same 14,257,664-byte cartridge. The original
128K UZE is byte-identical. Restoring/redrawing unchanged foreground and
safe partial publication remain the next significant performance avenues.

## 2026-11-01: floor batching and exact retained pictures

Floor residency, clipping and occupancy checks now use
`word-actor-floor.S` and `word-occupied-pair.S`. Horizontal cell pairs usually
share one dirty-bitmap read; clean tile IDs are fetched in row pairs, and
room metadata is loaded once per monster pass. Empty eight-slot groups are
skipped while preserving the complete 128-slot scan and original draw order.
The readable actor path remains behind `FC_WORD_ACTOR_C_REFERENCE`; the
component runner accepts `--actor-c-reference` and isolates that output.

Restoration reads up to four contiguous clean tile IDs per transaction,
splitting at the camera's world-half boundary. Repeated IDs reference a
single staged template through four byte offsets at 0x574. The assembly row
gather uses these offsets directly, avoiding repeated SPI fetches and RAM
copies. IDs at 0x570 and offsets at 0x574 fit existing page-five scratch;
they overlap neither templates, row packets, dirty bits nor renderer context.
Completely clipped objects return before fetching atlas or palette data.

Against the preceding pass, component totals improve **6.2% for floor
actors**, **2.7% for the 128-slot actor renderer**, and **17.2% for restoration**.
The last figure includes the dense 800-cell stress case (about 20% faster);
ordinary footprint restoration improves about 3–9% in these camera cases.
The pixel oracle additionally checks 512 paired-occupancy combinations and
18 offscreen returns whose atlas/palette scratch must remain untouched.

The next gain comes from retaining an **exactly unchanged** picture.
Foreground restoration is deferred until after simulation. Native collision
and actor state remain separate from the streamed viewport, so simulation
still executes every accepted update. After repairing the eight borrowed
LUT bands, the renderer compares camera/hero/projectile inputs and normalized
visible actor commands against the preceding picture. It compares bytes,
not hashes. Draw commands include visibility, kind, coordinates and saved
animation phase; projectile priority/parity are included when relevant.
HP/cooldown metadata alone does not invalidate unchanged monster pixels.

The actor renderer saves eight normalized commands per nonempty group during
full draws. Their explicit visibility bit also handles a raw kind0 record
without confusing it with an invisible command. A sixteen-bit presence mask
lets the comparison skip empty groups and ignore stale snapshot bytes for
groups which no longer contain visible actors. Any mismatch uses the full
restoration/composition path; equality retains the viewport and dictionary.
The inventory HUD is rebuilt independently, including health changes.

Colored terrain stamps invalidate reuse; cold loads, modal rebuilding and
unsupported presentation modes invalidate the snapshot. This first path is
limited to **offline single-player**, with no player projectile in flight,
and no active exit/treasure-timer/dragon transition. Other cases keep full
rendering and prediction. Future hurt, timer and special-world overlays must
extend the comparison key or eligibility guard before they can be retained.
No enemy limits, targeting, movement, collision or timing rules are reduced.

Snapshots use 512 actor-command bytes plus a 48-byte prefix in the former
1024-byte insertion-list reservation at 248112. Control bytes occupy unused
positions 25..30 of the existing 32-byte hero-background array. There is no
new static SRAM, asset data or external file. Use
`tools/build_full_color_game.py --no-picture-reuse` to force full redraws.

`tools/check_full_color_reuse.py` stages the actual 256K ELF/renderer and
compares retained results with forced full redraws through the real DAC
tables: **75 cases pass** across rooms 10/38/99, including horizontal wrap,
all hero classes, animation, last-slot birth/movement/removal, invisible
actors, death/revival, terrain beneath a hero, borrowed NES-cache bytes,
projectile birth/parity/priority/removal, modal rebuilding and unsupported
mode fallbacks. World pixels and the HUD match exactly. This is a renderer
fixture, not an entire gameplay/TAS replay; its measured stack guard is
144 bytes. The fixture writer now correctly splits SRAM writes crossing the
API's 4096-byte boundary, including the stack canary at BSS end 0xffd.

The controller/BL5 smoke check separately passes the real menu/new-game flow,
movement/fire, pause/resume and post-resume movement. The same idle-room
sample now reports **17 missed fields, 223 admitted pictures and 206 retained
pictures / 240 fields**, versus 120 misses and 120 pictures before this pass:
about **56 displayed pictures/s**, with **86% fewer misses**. Misses remain
counted. This is neither universal 60Hz nor a moving/crowded/co-op/Uzenet
performance claim. The eight profiled stationary updates take about 75k
cycles including interrupt service, versus about 305k before retention.

Current usage: **56,204 / 61,440 flash bytes**, **3,837 / 4,096 static SRAM
bytes**, unchanged **14,257,664-byte UZE**. The normal 128K cartridge hash is
unchanged. Snapshotting lays groundwork for redrawing only changed regions;
currently any visual change still triggers complete foreground composition.

### Exact changed-region composition

The next pass retains the foreground dictionary across ordinary actor
movement, animation, births and removals. When the camera/hero/projectile
prefix is unchanged, comparison accumulates the old and new actor bounds
in a 100-byte region bitmap at SPI address 249136. The bitmap is built in
existing page-five scratch and committed in one burst. Canonical commands
are saved during comparison, avoiding another scan of native actor records.

Only those cells are restored. All intersecting actors then draw in native
slot order, followed by heroes and projectiles. Alpha composition masks out
cells outside the region; pre-baked floor actors are eligible only when
their entire footprint belongs to it. A cached four-cell mask avoids repeated
SPI reads for aligned actors. Unchanged overlapping sprites therefore retain
the same priority and pixels as a full redraw. The HUD is rebuilt normally.

Dynamic words remain immutable while referenced outside the region. If the
hash or LUT fills, the renderer restores the complete foreground, resets the
dictionary and retries the full picture. Dirty ownership is cleared only
inside restored cells, so this fallback is safe after a partially completed
region draw. Camera/hero/projectile changes, actual terrain changes and the
existing unsupported-mode guards still select full redraws.

Native monster restoration also used to invalidate a picture when stamping
the clean floor tile already present. Identical clean IDs now skip the
viewport write and invalidation; native collision metadata still updates.
This removes false terrain invalidations without changing simulation rules.

Verification passes **202 cases**, including **155 complete pixel/HUD
comparisons** against forced full redraws. The remaining 47 steps are part
of a 48-update retained-dictionary sequence whose final picture is compared
in full. Coverage includes four room/camera setups across rooms 10/38/99,
world and bitmap seams, native row59, overlapping actors and heroes, a
projectile crossing the negative screen edge, visibility changes, all-actor
removal, unchanged/changed terrain stamps, and forced hash/LUT exhaustion.
There are 116 successful region draws and three full reclamations in this
fixture; its minimum stack guard is 134 bytes with interrupts disabled.
The separate component IRQ/raster, allocator and pixel checks also pass.

Across the nine matching animation/birth/removal cases from the preceding
fixture, renderer cycles fall from **2,248,833 to 1,112,134 in aggregate
(50.5%)**. This is a component result, not a gameplay frame-rate claim.
The controller/BL5 boot, play/fire, pause/resume and post-resume movement
check passes. Its 240-field idle sample still has **17 misses and 223
admitted pictures**, with 206 retained pictures and 17 region draws. All
changed pictures in this sample now take the region path, but still exceed
the available foreground window. Misses remain counted and busy fields
remain blanked; this pass does **not** establish continuous 60Hz or improve
the measured miss count. One profiled changed update takes 210,056 cycles,
including interrupt service, while stationary retained updates take about
76k. SPI transfers dominate that changed-update profile.

Current usage is **57,772 / 61,440 flash bytes**, with static SRAM unchanged
at **3,837 / 4,096 bytes** and the UZE unchanged at **14,257,664 bytes**. The
region bitmap adds 100 bytes of SPI state and no asset data or static SRAM.
The normal 128K cartridge remains byte-for-byte unchanged. Reports and the
experimental cartridge are under `build/full-color-256k/`; the game and
pixel reports identify cartridge SHA256
`45a36b06578d8e1208614386d2a238902161c0b28a30ce2793cc82795abb7fae`.

### Visible foreground copies and assembly row transfers

The raster reads one contiguous 32-column window of the 63-column circular
viewport. Foreground composition now writes only the copy selected by that
camera window. An aligned floor actor needs one six-byte write per row,
including when crossing physical column31. Alpha composition reads and
writes only the packet span touched by opaque source groups. Empty edge
cells are omitted. Full foreground restoration still cleans both copies
before dictionary retirement; clean background loading/stamping maintains
both copies for subsequent camera movement. No gameplay rules or limits
change, and no partially composed picture is admitted.

Context bit5 selects this path and survives dictionary reset. The existing
dual-copy path remains available for native pixel comparisons. The assembly
floor blitter now accepts the renderer context. New `word-row-io.S` helpers
calculate the clipped packet span and camera-selected SPI address using only
call-clobbered registers. Their three-byte transfer descriptor occupies the
existing 0x599..0x59b scratch gap between packets and encoder colors, with a
compile-time overlap guard. This adds no static SRAM or SPI allocation.

The real-game renderer check passes **234 cases**, including **159 complete
camera-window/HUD comparisons** against forced full redraws using the old
dual-copy path. It compares all 256x200 coarse-window pixels, including the
guard cells beyond the 240x184 world raster. Unused mirrored cells may now
remain clean. Consecutive camera moves are additionally checked through
physical and world wrap, without inserting reference redraws between steps.
The retained-dictionary, overlap, terrain, clipping, modal and allocation
exhaustion cases still pass. Its IRQ-disabled stack guard is 133 bytes.

The independent component pixel oracle and actual IRQ/raster tests pass in
visible-copy mode, including floor/alpha composition, 128-slot actor drawing,
full dirty restoration, camera movement, allocator generation/capacity tests,
512 occupancy checks and 18 early offscreen culls. The retained C floor
reference also passes with the new blitter ABI. Minimum component stack
guard is 98 bytes. `word-check` now selects `--visible-copy`; use
`--visible-copy --actor-c-reference` for the additional C reference run.

Against the preceding component baseline, aggregate floor-blit cycles fall
**29.2%**, alpha composition **7.6%**, and actor-plane rendering **8.2%**.
The controller/BL5 boot, play/fire and pause/resume check passes. Its profiled
changed update falls from **210,056 to 200,991 cycles** including interrupts,
while retained stationary updates remain around 76k. The 240-field idle
sample still reports **17 missed fields, 223 admitted pictures, 206 retained
pictures and 17 region draws**. This saves work but does not yet reduce that
sample's misses or establish continuous 60Hz. SPI reads remain the largest
single category in the changed-update profile.

Current usage: **58,042 / 61,440 flash bytes**, unchanged **3,837 / 4,096
static SRAM bytes**, unchanged **14,257,664-byte UZE**. The assembly row
helpers recover 26 flash bytes compared with the initial C span calculation
in this pass. The normal 128K cartridge remains byte-for-byte unchanged.
Game and pixel reports identify cartridge SHA256
`113ac515e4795864639508f0b731f5f872391df354ab13d63fde67525888970b`.

### Actor comparison assembly and bounded LUT repair

`word-compare.S` now compacts the 128-slot kind mirror into sixteen per-slot
eligibility bytes in existing comparison scratch. This avoids rereading
eight kind bytes for every candidate group. Assembly converts each native
record group into the same canonical draw commands as before, preserving
clipping, saved animation and slot-order rules. Record reads cover only the
span from the first eligible slot to the last. The final two timer bytes
are skipped because the visual key does not use them. Sparse one-slot
groups transfer six record bytes instead of 64; dense groups transfer 62.
No native actor state, scheduler, collision, population or timing rules change.

The simulator still borrows eight 64-byte DAC bands. A new live-page repair
uses the existing dictionary context to restore only pages referenced by
static words and this epoch's allocated dynamic words. Unallocated bytes
are written before a new word can reference them. Reused/region pictures
repair their live dynamic pages; full redraws retire old references first
and repair only static pages before fresh allocation. The original full
eight-page repair remains available to component fixtures.

The game renderer check passes **243 cases**, including **162 full
camera-window/HUD comparisons**, six before/after checks of simulator LUT
borrowing during a 48-update retained-dictionary sequence, dense eight-slot
groups, and sparse endpoint groups with stale records in their holes.
Forced hash/LUT exhaustion still restores and redraws correctly. The native
component IRQ/pixel suite also passes, with **29 live-page boundary cases**
covering zero through eight repaired bands, static/dynamic limits and a
nonzero high byte of the allocation count. Fixture stack guards are 132
bytes with interrupts disabled and 98 bytes in the component suite.

Across matching native-renderer cases from the preceding pass, retained
draws use **30.9% fewer cycles** and region draws **7.2% fewer cycles** in
aggregate. These are component totals, not whole-game frame rates. The
controller/BL5 smoke check passes boot, menus, play/fire and pause/resume.
Its profiled retained updates take about **57k cycles**, versus about 76k
before this pass; a changed update takes **181,432 cycles**, versus 200,991.
The idle sample still has **17 misses / 240 fields**, with 223 admitted
pictures, 206 retained pictures and 17 region draws. Work is reduced, but
the changed updates still exceed the foreground window. Misses remain
counted; this does not establish continuous 60Hz or a co-op/network result.
`--profile-stages --profile-patch` now locates an actual region update for
the PC profile instead of relying on a fixed update index.

Current usage: **58,072 / 61,440 flash bytes**, unchanged **3,837 / 4,096
static SRAM bytes**, unchanged **14,257,664-byte GAUNT256.UZE**. The assembly
comparison initially recovers 98 flash bytes; selective repair and the
trimmed-read helper put the complete pass 30 bytes above its starting size.
There is no new static SRAM, SPI allocation or asset data. GAUNT128.UZE is
unchanged. Game and renderer reports identify cartridge SHA256
`8b13486c7778d088872239336542dc02113cdeca29e70a1daaea87988d2482cf`.

### Patch planning and occupied-cell restoration

`word-patch-masks.S` calculates the four-cell masks for eight canonical
actors directly from the region bitmap. It handles X-byte/column wrap,
physical row24 wrap, hidden records and native row59 without division or
variable C bit loops. A single visible group takes the direct path. With
multiple groups, planning reads the region bitmap once and retains only
groups intersecting it. The first intersecting group's commands/masks stay
in unused scratch immediately after the region; later masks occupy 128
previously unused bytes of the existing 1024-byte snapshot reservation.
Atlas drawing starts only after the first cached group is moved to normal
actor scratch. Drawing preserves native group/slot priority.

Partial restoration now intersects the region with existing foreground
ownership. New positions which already contain clean background need no
template fetch or row writes. The original SPI region remains intact for
redrawing; only the temporary restoration mask is filtered. Removing those
bits from ownership gives the same result as removing the entire region.
Allocation-failure fallback still restores all remaining foreground safely.

`word-restore-mask.S` scans sparse bitmap bytes and returns runs of at most
four cells, replacing C's repeated 32-bit shifts. A full low nibble returns
four cells directly. Its second helper intersects one row with persistent
ownership without a saved-register frame. Foreground initialization clears
the 100-byte bitmap in one SPI write. No enemy limits, scheduling, gameplay
rules, raster dimensions or incomplete-frame admission policy change.

Verification passes **247 renderer cases**, including **166 full
camera-window/HUD comparisons**, six retained-dictionary LUT borrowing
checks, dense/sparse groups, all sixteen visible groups, last-group priority,
removal, camera wrap and allocation exhaustion. The component pixel/IRQ
suite passes **3,864 actor-mask checks**, **621 restore scan/intersection
checks**, the prior 29 live-LUT cases, and all existing tests. Fixture stack
guards remain 131 bytes with IRQ disabled and 98 bytes in the component suite.

Matching region-render cases improve **4.8% in aggregate**. Full restoration
is mixed: the 800-cell stress case improves about 0.35%, while ordinary
component cases range from about 0.9% slower to 0.7% faster. The main gain
comes from avoiding clean-cell restoration and repeated region reads.

The controller/BL5 smoke test passes boot, menus, play/fire, pause/resume and
post-resume movement. Its same 240-field idle workload now records **7 missed
fields and 233 admitted pictures**, versus 17 and 223 before this pass:
about **59% fewer misses**. There are 215 retained pictures, 18 region draws
and no dictionary reclamations in the sample. Remaining busy fields still
blank and count as misses; this is not continuous 60Hz or a moving/crowded/
two-player/Uzenet timing claim.

The optional patch profiler now runs inside that measured field budget,
because later idle updates can have no changing actors left. Debugger pauses
do not advance AVR cycles. The captured first changed update takes 119,405
cycles including interrupts and has three visible groups. It occurs earlier
in gameplay than the preceding pass's post-sample profile, so those two
cycle counts are not a strict paired comparison.

Current usage is **58,486 / 61,440 flash bytes** (414 bytes added), unchanged
**3,837 / 4,096 static SRAM bytes**, and unchanged **14,257,664-byte
GAUNT256.UZE**. The mask table uses already reserved SPI space; no capacity
reservation or asset data is added. GAUNT128.UZE remains unchanged. Game and
renderer reports identify cartridge SHA256
`2e294384922a10f9b8771bf175fa5e3f3822521e97e81f6c952fde1b3caf4174`.
