# Spy vs Spy for Uzebox

The active port now targets **the supplied GBC version**, using the engine at
`/home/datastream/dev/uzebox-master/demos/M14Test` as its rendering reference.
The NES performance work is suspended. The last verified NES package is kept
under `data/legacy-nes/SpyVsSpy.uze`; it is not a GBC build.

The GBC cartridge is 1 MiB across 64 banks, SHA-256
`21dff6ecc8628075838e84f13977a1cc172e94188868e13ccca5a1e6f193920f`.
The default Makefile extracts every bank, checks the original header/global
checksums, verifies a complete ROM round trip, and pins the Mode14 source files.
Generated files live under `data/gbc/`.

```sh
make -C default
make -C default reference
make -C default raster-test
make -C default compositor-test
make -C default collision-test
make -C default rooms-test
make -C default live-test
```

`reference` runs the original GBC ROM in a local host emulator, saves original
VRAM/OAM/WRAM and images, and measures 256 consecutive built-in demonstration
frames. These are source observations, not native gameplay or user TAS proof.
The AVR-only Mode14 frame fixture passes all 23,040 physical pixels, nine
clocks per pixel, 1,820 clocks per visible line and repeated 476,840-clock
fields. It leaves 213,253 clocks outside its continuous raster interval;
remaining kernel/input/audio overhead and future game logic still need budget.
The sampled source demo peaks at 34 opaque OBJ tiles against the reference
engine's 53 scratch slots. This is not a full-game or worst-case bound.

`raster-test` produces `data/gbc/mode14-raster/SpyGbcFrame.uze`: a **static
GBC picture diagnostic, not a playable port**. It is one padded 73,960-byte
UZE with its 12,008-byte data payload appended through packrom `dependency=`.
Only that UZE and 128 KiB external SPI RAM are needed for the diagnostic;
the fixture uploads its own picture without SD helper files or flash rewrites.
The native AVR sprite compositor now renders a bounded 64-picture trace of
the original GBC demonstration. It performs sprite admission, packed byte
blits, background priority, sparse background changes, RAM tile allocation
and SPI publication itself. Its inputs are source graphics commands, rather
than completed pixel frames. The source-memory renderer first checks all
1,474,560 RGB pixels against the running original ROM.

`compositor-test` checks native pixels for every trace picture, physical
scanout, consecutive-field deadlines, memory guards and unchanged flash.
It also forces the cache down to three tiles to check eviction/recovery
without dropping sprites; that separate stress is a correctness test and
permits missed deadlines. Normal rendering uses 53 cache slots and the
sampled trace peaks at 36, including background restoration.
Its slowest measured update takes 206,509 clocks (about 7.21 ms), including
interrupts. This fits the sampled single-field deadline with a tight margin;
native game logic is not included in that measurement.

The diagnostic is `data/gbc/compositor-runtime/SpyGbcSprites.uze`, one padded
103,688-byte file with its 41,736-byte dependency payload appended. It needs
128 KiB SPI RAM and no separate SD data files. It shows the consecutive trace
and holds its final picture. This is **not playable gameplay**.

The newer **live-input locomotion slice** is
`data/gbc/live-runtime/SpyGbcInput.uze`. Both controller ports now drive native
AVR translations of the original input edges, player input routing, idle/walk
direction changes, signed movement and graphics animation. Original tile
collision now blocks walls and furniture in the two initial rooms, with
the source's subpixel corner rules and actor rollback. Its walking poses,
CHR and palette colors come from the cartridge tables during the build.
Startup now reconstructs both room tile/attribute maps in native AVR assembly
from the original rectangle layers and shared door state. The renderer retains
all eight original background palette groups per tile, with shared sprite
colors; it expands build-converted two-bit BG tiles into native SPI records.
The temporary room workspace reuses the sprite cache before compositing starts.
Use the D-pad on each controller to move its spy. A/B edges are recorded;
their gameplay actions are not implemented.

Native field service and controller polling run every field, with a picture
published every second field. The sampled GBC main loop itself advances
locomotion every third VBlank (`00:0FD1`/`00:1066`); retaining that source wait
preserves game speed. It is separate from presentation scheduling. Full source
frame services and world simulation remain incomplete.

`live-test` verifies isolated routines against original-ROM execution and
compares both native actor records and original-art pictures during a live
controller sequence. The current run passes 432 fields and 216 presentations,
including wall/furniture contacts for both spies, with no missed rasters;
the slowest combined work field takes 188,944 clocks
(about 6.60 ms). These are sampled locomotion results, not a full-game bound.
The diagnostic uses one padded `.uze`, with its payload
appended through packrom `dependency=`, and requires 128 KiB SPI RAM. Deploy
only `SpyGbcInput.uze`; there are no separate SD data files or runtime flashes.
The current package is 86,296 bytes, including 38,280 resident program bytes
and a 24,344-byte appended payload. Static SRAM remains 3,842 bytes.
`rooms-test` separately checks 72 complete original room maps, 620 primitive
cases, 336 layout lookups and 42 shared-door contexts. The live test also checks
startup tile/attribute maps and all 14,400 expanded background bytes.
Doorway exit detection is translated and verified, but loading the destination
room is pending. Combat/actions, shared-room contact, AI, room progression,
sound and rollback are unfinished. This is **not a complete playable port or
full-frame TAS proof**.
`Makefile.nes` preserves the old build workflow.

## Historical NES development

The remaining notes describe the suspended NES port and its older artifacts.

The [2026-12-16 development preview](https://uzenet.us/downloads/spy-vs-spy-preview-20261216/)
is published on uzenet.us. [Download SpyVsSpy.uze](https://uzenet.us/downloads/spy-vs-spy-preview-20261216/SpyVsSpy.uze)
and copy that one file to the SD-card root with 128 KiB external SPI RAM.
That published preview is frozen. The local `SpyRam13` development build below
contains newer scheduling and live-renderer fixes; the experimental RGB routines still remain
outside the executable.

The current correctness target is **gameplay-frame equivalence to TAS captures**,
not instruction-cycle or bus-cycle reproduction. The user explicitly permits
native scheduling and different internal execution when frame-end game state
matches. The older cycle-timed candidates below remain reference diagnostics;
new work uses native game routines and frame-based service boundaries. TAS
qualification remains pending the user's input captures and expected states.

The newest candidate, **`SpyRam13`**, implements the native Mode 13 sprite
workflow in AVR assembly: restore backgrounds, copy each touched background tile
once, then blit sprites directly into internal RAM. It replaces the old
per-cell damage/admission/SPI-composite pipeline. Both original CHR banks remain
resident: bank zero uses direct packed 2bpp rows; bank one uses an exact row
dictionary and nine-bit indices. Build conversion avoids per-pair planar
decoding. Original transparency, priority, first-eight admission,
8x16 sprites, flips and palette identities remain checked against ROM pixels.

The user-approved presentation is **224x196**, cropped to original x16..239
without scaling. Both room/HUD bands retain source rows 16..111 and 120..215.
The last four lines are black padding; only the 192 artwork lines run the pixel
pipeline. There are 64 RAM tiles, a persistent Mode 13 restore table and no SPI
access during scanout. Unchanged OAM/background/palette retains the previous
complete picture. This is an experimental allocation, not a final fidelity cap.

```sh
make -C default
make -C default ram13-test
# The full test target builds, checks live play, original pixels/beam,
# original-ROM work-pass/transfer effects, profiles native game work,
# and writes a bound evidence summary.
```

The default build now selects the live game candidate and writes
**`default/SpyVsSpy.uze`**. Deploy only that file to the SD root
with 128 KiB external SPI RAM. It contains 60,772 resident program bytes in
one padded 125,392-byte package, including the appended original-ROM payload.
The Makefile extracts/verifies every asset; no Bootlib flashes or separate
runtime data files are needed.

The current scheduling target is **60 Hz game logic and consistent 30 fps
rendering**. The native scheduler services the original game frame/NMI, audio
state and both controllers on every logical tick, and requests a picture on
alternate ticks. It paces against a physical field counter at the end of the
visible raster; the intervening field repeats the previous complete picture.

Render preparation now yields across fields. Background jobs process two tile
rows per service and save their scratch/register context in SPI RAM, returning
the borrowed native game cache before the next update. Prepared pictures freeze
their OAM, admission masks and palette until publication. The blitter streams
those inputs through a 48-byte stack buffer without borrowing game RAM. A late
publication stays queued to protect the next logic deadline.

**60 Hz logic passes the current extended session; consistent 30 fps rendering
does not.** The 240-publication test observes 495 logical updates across 494
physical fields, with zero missed slots and zero catch-up ticks. Of 239 picture
intervals, 236 take two fields, two take four and one takes 14. Clock updates
no longer invoke the full builder. General world changes and heavier sprite
publication still miss deadlines. These results do not establish a full-game
worst-case bound. `make -C default ram13-cadence-test` requires both rates and
still fails on rendering. The suite also checks source-ROM pixels, both
controllers, continuous scanout, exact physical field timing and stack bounds.
Full-game playability and TAS alignment remain unqualified.

The latest blitter keeps front-sprite row destinations in registers, avoids
dead final-pair pointer work and fills uniform background tiles directly.
Measured live cadence misses fall from five to three. Lossless bank-one CHR
compression recovers flash for further renderer work: resident CHR uses 7,264
bytes instead of 8,192, with every one of its 2,048 dictionary rows checked
through the AVR decoder. Normal gameplay sprites keep direct bank-zero reads;
dictionary decoding adds work for bank-one sprites, which still need separate
worst-case timing qualification.

Clock-only updates now change six native map entries instead of rebuilding
both room backgrounds. The build reserves ten ROM tile patterns extracted from
the original clock font. This path checks numeric source writes, the previous
native cells, background enable/bank/nametable and the normal source palette.
It allocates no RAM tiles. Other changed NT/attribute writes, including bursts
crossing into the NT cache, force the full builder. Mixed changes never get
misclassified as clock-only. Frozen clock IDs survive later source updates
until the picture is published.

The local build fixes the captured movie-frame 7,877 renderer failure. The
production raster now switches one background color identity between the two
room bands, keeping its exact original color in each band. A spatial guard
rejects unsafe opposite-band usage rather than changing pixels. This is a
guarded extension, not proof that every source palette combination is supported.

Native sprite publication now swaps SPI backing pages while preserving both
original sprite-buffer views. This reduces steady game work from about 61,800
to about 47,100 clocks in the measured steady pass. Cooperative jobs prepare crowded
sprite admission in saved work memory; publication reads immutable SPI masks.
A regression checks that the previous complete picture remains untouched.
The extended checks now cover 177 rendered cases, including all ten clock
digits in ordinary and crowded views, 513 sprite-buffer sequences, 128
original-ROM work passes, 28 attribute-cache sequences and 366 clock/world
invalidation cases. The strict 60/30 cadence check remains separate.

The renderer also builds eight original HUD patterns into ROM tiles. Each cell
uses that path only after checking its original sprite records, palette,
admission, overlap and underlying background. Cells containing background art
remain RAM composites. The captured peak uses seven ROM HUD cells, 10 background
RAM tiles and 50 sprite RAM tiles, preserving all 43,904 displayed pixels.
This addresses both the palette rejection and tile exhaustion for that state.
It does not establish full-game playability or worst-case 60fps.

The HUD guard now permits sprites on the same rows when their rectangles stay
clear of the HUD and original first-eight admission remains guaranteed. This
saves seven RAM tiles in the constructed attack stress scenes: separated,
misaligned knife attacks need **51 tiles instead of 58**; the larger paired
action-24 effects need **63 instead of 70**. All four cold/warm stress pictures
match original-ROM pixels. The component suite also passes 1,682 HUD geometry
and admission checks. These arrangements are capacity probes, not a proven
whole-game maximum or a reachability claim.

The larger effect's warm publication falls from 125,287 to **119,122 CPU clocks**,
excluding raster/interrupt overhead. It nearly consumes the complete
non-visible window before allowing for that overhead and other scheduled work;
it does not qualify for the current atomic publication deadline. Fitting in
RAM resolves the demonstrated capacity failure, while sprite publication and
incremental world rendering still need substantial improvements.

The build starts a two-human-player game directly. Use one controller per spy;
the D-pad and SNES A/B map to the original D-pad and A/B, and Start maps to Start.
Title/options integration, restart after the game returns, waveform audio and
Uzenet rollback remain unfinished. The mixer is still the null mixer. There are
668 resident application flash bytes left; further code-size work is needed.

The scheduler now reads the complete 16-bit controller word. Its former high
byte read used the extension word reserved for 32-bit peripherals, discarding
SNES A. The expanded live check requires original A, B and Start to reach both
players. Background preparation also skips columns outside the approved crop,
avoiding invisible RAM-tile allocations. Restore descriptors and RAM tiles have
separate bounds checks, including a regression that fills descriptors first.
Cold room construction keeps its 64 background keys in 128 bytes of existing
scratch RAM, eliminating repeated SPI key searches. The scratch lifetime ends
before the palette/OAM reload; no extra runtime RAM is allocated.
The captured peak's current complete cold renderer component costs 398,585
CPU clocks, excluding physical scanout. Its incremental clock replacement
costs 108,757 clocks including the sprite pass. These are component
measurements, not complete gameplay-frame deadline bounds.
`make -C default checkpoint` retains the earlier title/static-room diagnostic.

Native state reads/writes now tail-dispatch from one RAM decoder, with direct
SRAM access for the unmirrored zero page. An exhaustive check covers all 65,536
source addresses, RAM aliases, writes and ignored ROM writes. The six original
collision-boundary bytes at `$DAA6` also remain resident, removing four scalar
SPI reads per measured game pass. Game work falls from 62,982 to 61,820 clocks.

The front-sprite pair table now tags one-pixel replacements in its unused byte
codes. Opaque pairs need one threshold check; partial pairs decode their side
and color before writing pixels. This preserves all 15 colors, transparency and
priority without extra tables or RAM. The captured peak blit falls from 63,779
to 63,258 clocks; the measured moving sprite stage falls from 63,178 to 62,979.
These savings do not yet change the two-field moving cadence.

The source-work check now runs 64 passes and executes the original full NMI
at explicit frame waits, including the first timer/HUD refresh. It compares
source RAM and video at work-pass ends and intermediate frame publications.
APU status input is zero for this proof; waveform/device counters and TAS
frame alignment remain unqualified.

## Earlier renderer measurements and experiments

The optimizations remove generic transport work: attribute publication compares
32-byte bursts instead of reading 64 source/PPU byte pairs separately;
metasprites prefetch up to four original ROM records per burst; staged OAM Ys clear
in bursts; and a retained picture avoids saving/reloading the 416-byte game
cache. Sprite blits cache row addresses and use direct stores for pre-encoded
opaque pairs. Tracking the affected OAM prefix reduced warm game work from
74,754 to 69,199 clocks; bounded ROM-record prefetch now reduces it to 66,735.
Writes to published OAM invalidate that shortcut. Interior front-sprite rows
also move crop/priority checks outside the pair loop and reuse tile-column
selection. The latest changes give front-sprite transparent edges a direct
one-pixel merge path and advance a register-held CHR pointer between rows.
A representative sprite blit fell from 78,455 to 74,454 clocks in that pass;
moving-frame sprite composition fell from 84,897 to 80,509.
Resident constants fill 1,008 bytes of previously unused padding below the
fixed background atlas. Game speed is still limited by remaining
state/ROM transport plus composition of changed pictures.

The latest moving renderer retains eight fixed overlay tiles when their exact
original sprite records, admission, background, palette and tile-prefix checks
allow it. Their pixels are no longer rebuilt on every movement. Changes or
uncertain cases take the complete draw path. This reduces measured moving-frame
sprite work from 80,509 to 65,706 clocks, including the eligibility check. It
does not change the two-field moving cadence yet. The cold representative blit
is 74,686 clocks; the improvement applies to qualifying changed frames.

Changed frames reuse the completed preflight instead of comparing the same
palette and OAM a second time. That reduced the measured moving renderer to
four SPI read bursts and one write burst, down from nine reads and two writes. Normal calls
still validate all inputs, and palette/mask/background changes take the general
path. This saves foreground work but does not yet shorten the two-field cadence.

The latest memory layout keeps 96 hot game bytes resident on qualifying changed
8x8 frames. Renderer scratch uses 28 palette slots that valid encoded pixels
never reference; all 15 color identities remain intact. Presentation saves and
reloads now transfer 320 bytes each way instead of 416 (384 for cold/tall
frames). Full checkpoints still synchronize all 416 bytes. Moving renderer SPI
work falls from 17,150 to 15,328 clocks, with three read bursts and one write.
Mask handling initially added a small composition cost: the moving sprite pass
became 66,087 clocks and the cold representative blit 74,812.

A write-through cache for the original room-query byte at `$057E` removes 30
physical SPI reads from the measured game pass. Every write still reaches
canonical SPI RAM; bulk writes and full reloads invalidate the cache. Warm game
work falls from 66,735 to 64,036 clocks. These transport savings preserve source
state and pixels but still leave moving output at two fields.

The latest blitter removes unused background-pointer updates for interior front
sprites, specializes their partial edge pairs, and precomputes each sprite's
tile boundary. Page-aligned pixel-conversion tables shorten decode/encode
lookups; palette construction shares their data instead of retaining a duplicate
256-byte table. Moving sprite work falls from 66,087 to **59,693 clocks**, and
the representative cold blit from 74,812 to **67,347**. All 15 colors and the
clipped/behind-background paths remain checked.

Metasprite batches also share the 28 unreachable palette slots while game logic
runs, allowing seven original records per burst instead of four. This removes
the 16-byte batch BSS allocation and reduces warm game work to **62,982 clocks**.
Physical PRG read bursts fall from 19 to 13 in the measured game pass. The
renderer resets this scratch before using it. The single-file program now has
514 bytes of application flash headroom before the following conversion change;
moving publication still takes two
fields.

The build now also generates the complete 16 KiB Mode 13 extended sprite-input
atlas (`data/ram13/chr-native4.bin`): two local-color nibbles per byte, with `$F`
transparent. Every pixel is checked against original CHR. This expanded atlas
is a build intermediate; the executable retains the 8 KiB compact atlas.
Fully expanded, palette-specific atlases do not fit the remaining resident
flash allocation.

The earlier common native palette-pair tables were preconverted during the build.
At runtime an exact three-color identity check selects a 16-byte table copy;
other palettes use the checked general conversion. This preserves arbitrary
palette changes, transparency and priority. Moving sprite work drops from
59,693 to **58,317 clocks**, and the representative cold blit from 67,347 to
**66,031**. Final transparent-edge/background blending remains runtime work.
That program had 370 bytes of application flash headroom. The current runtime
uses the complete general palette conversion to make room for band-palette and
ROM HUD support; the prebuilt codebooks remain build intermediates only.

A separate SPI feasibility audit measures 663 clocks to fetch a finished
32-byte tile. Streaming expanded sprite inputs would add transfer work; caching
finished background-plus-sprite composites could skip repeated blending. A
modeled 30 KiB cache reuses 43.6% of 2,750 changed tiles on a short retraced
movement route, with every hit byte-checked against native output. Lookup and
cache-fill costs remain unmeasured; this cache is not implemented in the game.
See `data/analysis/spi-sprite-cache/report.json` and `PORTING.md`.

The MarbleMadness/SMB1 comparison in `PORTING.md` identifies a more substantial
uncached path: packed flash backgrounds with direct RGB RAM sprite composites,
plus native state ownership that avoids redundant source PPU/OAM transport.
Marble's selected full-redraw route completes 600 tested updates without missed
deadlines; this is scoped reference evidence, not Spy's worst-case qualification.
RGB composites require a new SRAM/SPI ownership layout. The comparison and
561 verified reference source bindings are recorded in
`data/analysis/reference-renderers/report.json`; the production UZE is unchanged.

The latest RGB experiment adds `src/rgb_background.S` to the direct sprite
blitter. It converts all four background palettes independently, generates
background RGB and original opacity, converts sprite colors, and fetches/flips
sprite rows from the same compact 8 KiB CHR atlas. No second graphics atlas or
fixed visible-color aliases are needed. Persistent palette data occupies 128
background bytes plus 12 sprite bytes.

The captured 57-cell peak scene matches all 43,008 art pixels using AVR-generated
backgrounds, opacity, colors and sprite inputs. Its measured component subtotal
is **57,948 clocks**, including both palette conversions, 57 actual background
copies, 190 compact-CHR fetches/flips and sprite blits. Geometry, allocation,
map handling, state/SPI transfers, game logic and raster remain excluded.
Batches reuse scratch tiles; simultaneous live tile residency is not proven.
This is not a complete-frame speedup or 60fps result.

```sh
make -C default ram13-rgb-test
make -C default ram13-rgb-background-test
```

The first target checks the initial sprite primitives and captured tile demand;
the second also checks native palette/background/CHR conversion and combines
the native pixel stages. New checks cover 2,048 BG palettes, 2,048 sprite palettes,
5,120 tile cases, 4,096 BG rows, 8,192 sprite fetches and 23 full background scenes.
Reports are under `data/tests/rgb-background/` and
`data/tests/rgb-pixel-pipeline/`. No new deployment candidate is produced. A
lossless SRAM/SPI layout and live integration remain necessary; the fixture's
48 scratch slots are not a game limit.

A scanline palette switch remains a possible route to simpler eight-color
Mode 13 pixel merging. The original-ROM audit covers all 394 room views: 320
need five background colors, including five on one scanline, so a four-color
vertical split would lose colors. The six captured gameplay scenes use at most
seven displayed colors per room/HUD band. Eight colors per band remain
unqualified for all sprite combinations, overlays and endings; the runtime
still uses the checked 15-color encoding. Reproduce the audit with
`make -C default -f Makefile.ram13 palette-audit`.

A broader original-asset challenge combines two additional metasprites with a
captured room and needs nine distinct colors in one play area. It fits eight
colors in each of two smaller, tile-aligned vertical regions. This is a renderer
challenge, not a claim of full-game reachability. It shows why an eight-color
implementation needs finer regions or a lossless fallback; one palette per play
area cannot cover every tested input. The current renderer preserves that scene.

Renderer verification covers 151 rendered scenes/edge cases, safe tile/descriptor exhaustion
and explicit rejection of unsafe band-palette use,
including all 256 original X coordinates with and without horizontal flips,
plus 20,250 exhaustive native transparent-edge blends using all 15 color IDs,
864 PPU-transfer cases, 532 independent and 489 consecutive OAM-publication cases,
1,056 sprite-submission cases,
and 64 complete post-initialization work passes against original 6502
RAM/video effects. Retained-frame checks protect all 416 bytes of live native
state. Another 512 presentation-cache round trips, eight full checkpoints and
308 room-cache reads check residency, invalidation and register preservation.
Another 6,814 native palette-table cases cover all three-color identity
combinations, both priorities and flips through the resident general converter.
`data/tests/ram13-summary.json` binds the reports and package. Waveform
audio and Uzenet rollback remain unfinished; the current mixer is the null mixer.

The earlier experimental build, **`SpyFrame`**, runs the source-derived native
AVR game routines with a frame scheduler and incremental RAM sprite blits. It
initializes a two-human-player game directly and accepts both controllers. This
is a gameplay integration candidate; the separate default title/options/static
room checkpoint remains available and has not been replaced.

That baseline's Mode13-like 4bpp raster displays **256x192**, removing borders while
keeping both room/HUD bands and the full original width at **1:1 pixel scale**.
Source rows 16..111 and 120..215 are retained; outer borders and the central
separator are omitted. Original-ROM checks cover all 197 active rooms in both
viewports (394 views) to verify that room drawing does not change the omitted
border rows. It uses 64 RAM tiles and 192 ROM
tiles (191 original-ROM patterns plus a black guard). Scanout reads internal
SRAM/flash and remains enabled while foreground code uses SPI RAM. Warm updates
write unused RAM tiles directly first. If those fill, replaced old tile IDs can
hold deferred composites for blank-time publication. Tile allocation scans
eight bitmap bytes; it preserves every tile referenced by the current picture.
The tested 39 rendering cases no longer need the full-stage fallback, which
remains available for genuinely exhausted allocations.

```sh
make -C default frame-native
make -C default frame-native-test EMULATOR=/path/to/cuzebox
make -C default frame-native-work-test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.frame tiles-test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.frame graphics-test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.frame borders-test
make -C default -f Makefile.frame admission-test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.frame pool-test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.frame profile EMULATOR=/path/to/cuzebox
make -C default frame-native-summary
# The earlier 256x224 presentation remains selectable:
make -C default frame-native FRAME_HEIGHT=224
```

Copy **only `default/SpyFrame192.uze`**, renamed **`SpyVsSpy.uze`**, to the SD
root. This candidate needs 128 KiB SPI RAM. Its resident program and ROM-derived
asset payload fit one padded 125,392-byte UZE using packrom `dependency=`. No
Bootlib flashes, executable overlays or separate SD data files are used.

**60fps is not achieved.** Native game work has fallen from about 187,000–192,000
foreground clocks to about 96,000 in the measured sequence, after retaining hot
ROM tables in flash and batching sprite submissions. The 192-line raster frees
58,240 clocks per field relative to 224 lines: scanout occupies 350,949 clocks
(12.3 ms), leaving 125,891 clocks (4.4 ms) outside its visible-field routine.
The border trim reduced the measured large update from 284 ms to 150 ms. Replacing
repeated sprite scans/damage work and SPI flag traffic reduced that test peak
to about 100 ms with the 192-line raster unchanged. Movement updates are still
around 83 ms; this exceeds the 16.65 ms field budget. Source RAM
transport, changed-image composition and background invalidation still exceed
that budget. Continuous physical scanout is distinct from gameplay update speed.
The subsequent direct-RAM allocation change sends all 22 changed tiles in the
profiled update directly to internal RAM, with zero SPI tile-pixel staging.
That update still takes about 99 ms: composition, other SPI data and scheduling
remain too expensive. Using RAM tiles alone does not establish 60fps.

Verification compares complete native work-pass RAM/video effects against the
original ROM, 1,011 sprite-submission cases, 39 renderer cases, 1,024 interval
admission cases, live movement and
release from both controllers, original-ROM pixel output, and the physical beam.
`data/tests/frame192-summary.json` binds current reports to their inputs and build;
its timing measurements and qualification flags are authoritative. A work pass
has not yet been proven to correspond to a TAS gameplay frame. Input alignment,
blocked service/fade scheduling, complete game coverage, waveform audio and
Uzenet rollback remain unfinished. The current mixer is the null mixer.

Earlier cycle-timed `live-mode13` and narrower candidates remain diagnostic
references. New work uses the frame-equivalence contract above. See
[PORTING.md](PORTING.md) for allocations and remaining implementation work.

The executable, startup, controller polling and custom raster are AVR assembly.
All game graphics and lookup data are extracted from the original ROM during
the Makefile build. Host Python and desktop reference emulation are build/test
tools. No on-device 6502 interpreter is used.

External SPI RAM and SD asset access are approved for the finished game. Keep
one resident executable, with no Bootlib runtime flashes, executable overlays,
or chainloaded parts. Deployment must always require only a single padded UZE
with its attached asset payload. No separate runtime data files go on the SD.

## Build

Requires AVR GCC/binutils, Python 3.9+, cc65's `ca65`/`ld65`, and an Uzebox
kernel/packrom checkout. Default paths use the existing sibling checkout.

```sh
make -C default
make -C default test
# Another kernel checkout:
make -C default UZEBOX_ROOT=/path/to/uzebox
```

Deploy **only `default/SpyVsSpy.uze`**, retaining that name in the SD root,
with at least 128 KiB external SPI RAM. The Makefile invokes packrom with
`dependency=../data/SpyVsSpy.dat`: a 512-byte UZE header, program padded to
60 KiB, then the concatenated payload at file offset `$F200`. The current
125,392-byte package contains source PRG, CHR, decoded 4bpp source tiles,
the gameplay metasprite catalog and draw-command mappings.
The resident loader reads data from this same UZE. Useful checks:

```sh
make -C default smoke EMULATOR=/path/to/cuzebox
make -C default frontend-test EMULATOR=/path/to/cuzebox
make -C default runtime-test EMULATOR=/path/to/cuzebox
make -C default stream-video-test stream-background-test stream-sprite-test REFERENCE=../data/reference
make -C default storage-test EMULATOR=/path/to/cuzebox
make -C default banked-oracle EMULATOR=/path/to/cuzebox
make -C default data-oracle EMULATOR=/path/to/cuzebox
make -C default graphics-oracle EMULATOR=/path/to/cuzebox
make -C default sprite-oracle EMULATOR=/path/to/cuzebox
make -C default map-oracle EMULATOR=/path/to/cuzebox
make -C default palette-oracle EMULATOR=/path/to/cuzebox
make -C default room-oracle EMULATOR=/path/to/cuzebox
make -C default room-asset-oracle
make -C default interaction-oracle EMULATOR=/path/to/cuzebox
```

The program initializes the card itself,
finds the file on FAT16/FAT32, follows its cluster chain to the appended payload,
and verifies the entire SPI cache by CRC32 before drawing the title. The loader
is AVR assembly and performs no flash writes. Native `$D654/$D664/$D708`
producers now read the cached original PRG, submit tile/attribute/sprite work,
and publish the title's nametable and OAM. The native SPI renderer consumes
those actual outputs and original CHR; no precomputed title map or OAM dump is
loaded by the normal build. Native `$C539` reads original palette directories
and submits the source palette buffers from cached PRG.

Screen construction and fades run while scanout is blanked. Source waits use
an immediate video-only adapter with input latched per operation. Completed
pictures are published at a field boundary; idle menus retain the last image.
This is temporary presentation pacing, not original gameplay timing. The SPI
bus is owned by scanout while active and by logic/rendering while blanked.
`make -C default STORAGE=0` retains the earlier title-only diagnostic without
external storage; `STREAM=0` selects the legacy title/options bank renderer.

The supplied ROM is `resources/Spy vs Spy (USA).nes`. Tools prefer one ROM under
`assets/` when present, otherwise use `resources/`, and never modify the input.
The supported input has SHA-256
`7ca704e6f27087185b768240160c64fd56341335d154ce5104b46804330f8e0a`,
32 KiB PRG, 8 KiB CHR, mapper 0 and vertical mirroring.

## Implemented and measured

- Complete PRG disassembly output reassembles byte-for-byte and reconstructs
  the original iNES file. Reachability currently identifies 9,320 instructions
  and 19,215 code bytes. Reviewed dispatch tables occupy 180 bytes and
  verified asset/table regions another 13,307; 60 bytes remain unresolved.
  Byte-perfect reconstruction does not establish complete semantic analysis.
- `videoModeSpyStream/scanout.S` outputs all 256x240 logical pixels with
  four independent background palettes and a sixteen-color 4bpp foreground
  cache. It has 55 drawable RAM tiles and one guard tile. Native assembly builds
  backgrounds and composes published OAM from the cached original CHR, retaining
  priority, transparency, flips, clipping and the first-eight sprite rule.
- The title uses 43 source sprite records and 45 cache cells; initialized room
  views for all 24 mode/level selections use 32 cache cells. All source palette codes remain in
  canonical state; RGB is explicitly quantized to the Uzebox DAC. Reference
  RGB calibration is conversion metadata, not external game artwork.
- Native helper implementations preserve source byte wrap, comparisons and
  write ordering. Reference tests cover actual original 6502 execution and the
  same AVR helper code intended for integration. CPU-register/flag ABIs are
  not their contract; state effects and documented return values are.

The sixteen foreground colors and 55 drawable cache cells still need auditing
against every valid game scene. They are not accepted final fidelity compromises.
Incremental rendering, audio/UART traffic and real hardware timing remain work.

## Verification

The raw packed-row candidate in `videoModeSpyPacked/` removes the separate
pair-expansion pass and prepares colors one cell ahead. It retains the complete
2 KiB source image and four palette LUT pages, and runs the reused SMB3/Zelda
mixer through visible lines, blanking and vertical sync. `default/Makefile.packed`
provides `all`, `test`, `profile`, `cadence`, `receiver`, `view`, `repeat`,
`repeat-frame`, `repeat-receiver`, `repeat-view`, `repeat-field-video`,
`repeat-video`, `repeat-cadence`, `repeat-budget`, `repeat-rx-video`,
`repeat-rx-cadence`, `repeat-rx-budget`, `pipeline`, `pipeline-negative`,
`pipeline-field-video`, `pipeline-budget`, `row-queue`, `row-queue-fill`,
`row-queue-raster`, `row-queue-budget`, `queue-video`, `queue-cadence`,
`queue-receive`, `queue-receive-cadence`, `queue-video-budget` and `budget` targets.
Its raw receiver derives packet lengths from source masks; a 96-byte
scanout view reuses row storage for temporary validation. This candidate
repeats two selected rows; active field streaming, the source sound-driver
frontend and gameplay are unfinished. The normal build above remains the silent
static title/options/room checkpoint.
The native repeat-packet encoder preserves every pixel/palette identity and
keeps the legacy packet whenever compression would not help. A native version2
field publisher now stores count-prefixed packets in two bounded SPI buffers;
its sequential receiver transports them without a row-offset lookup.
`videoModeSpyRepeat/` decodes legacy and repeat packets directly into the pixel
pipeline, preserving the existing beam positions and continuous inline mixing.
Its pixel fixture installs each published row through the debugger before
HSYNC. The native version2 view loader now validates every row offset and
packet count without borrowing raw-row storage. A separate fixture prepares
metadata, palettes and two selected rows entirely through native SPI routines,
then repeats those rows. `videoModeSpyRepeatRx/` adds bounded SPI reception into
a separate 128-byte buffer during repeated-cell output. It preserves beam and
mixer timing, but received data does not feed row publication yet. Repeat slots
alone are insufficient for full-field reception. Game integration remains unfinished.
The write-first SPI transport in `src/spi_pipeline.S` copies blocks and
count-prefixed packets at 16-clock byte spacing in native emulation. Its
prepared-field fixture reads metadata/palettes/packets from SPI and checks the
resulting pixels. Physical-board timing and active row publication remain open.

`src/row_queue.S` adds native ownership and publication for three 128-byte packet
slots, with 13 bytes of caller-owned state. Partial packets stay private; a full
queue stops reception, and an empty queue retains the displayed slot. Its native
fixture exercises real SPI reads, publication, FIFO order and slot reuse outside
active scanout. `src/row_queue_fill.S` supplies bounded foreground service for
the armed slot without publishing it. Queue checks pass all 5,520 native packet
rows and 2,464 split points; the runtime filler passes 746 calls. Split raster
handoff macros take 15 clocks to peek and 17 to commit in isolated native tests.
`videoModeSpyQueue/` now places peek between last-cell pixels and commits the
next slot before HSYNC. A native preparation fixture receives and publishes
three original rows, displays them in order and retains the last on underrun.
Its 46 preparations pass 90,112 logical pixel checks. A second fixture preloads
two rows and arms a third: pixels receive and publish it before the raster
displays the completed slot. Its 327 cases pass 986,112 pixel checks, including
expected incomplete/late outcomes. Both variants retain continuous mixer/sync
cadence. The bounded prefix driver now arms subsequent rows during scanout and uses
its former busy padding to receive up to three body bytes per row, including
nonrepeating rows.
The captured level-introduction screen streams all 240 rows with exact pixels in six
bank/slot combinations (368,640 pixel checks). The other 21 supported scene
probes still miss receive deadlines; palette-band updates and continuous
original scene updates remain unfinished.
The actual queue-mode cost candidate retains
the game/audio roots and omits five obsolete version1 format interfaces, leaving
999 program bytes before missing code and 191 SRAM bytes before final services
and stack. This remains a partial allocation, with no complete game fit proven.
`queue-arm`, `queue-stream` and `queue-stream-cadence` in
`default/Makefile.packed` reproduce the new checks;
`data/tests/queue-stream-summary.json` binds the reports and resident instructions.

A newer candidate, `videoModeSpyDirect/`, reads a fixed 64-byte 2bpp background
row directly from SPI while reading composed 4bpp foreground pixels from SRAM.
It preserves the four background palette pages and updates their selectors at
every 16-row boundary. It streams five complete background-only original images
with exact logical pixels. The earlier field tests install background planes
from verified native archives. New live-input tests construct those images on
the AVR from original source RAM, nametables and ROM assets before scanout.
The earlier mixed foreground field tests repeat one prepared row. New compact
band tests draw changing original foreground rows, with checks between rows;
autonomous full-field foreground scanout and continuous production remain open.
The native row suite passes 3,656 cases and 831,232 pixel checks, covering all
5,520 original archive rows. Field tests pass 442,112 pixel checks; cadence tests
check eight complete fields and 2,096 continuous mixer samples.
`direct-line`, `direct-field`, `direct-cadence` and `direct-budget` in
`default/Makefile.packed` reproduce these checks. The partial resident link uses
57,245 program bytes and 3,923 counted SRAM bytes, leaving 4,195 and 173 bytes
before the missing cache, services and stack. This is not a complete-game fit.
`data/tests/direct-video-summary.json` binds the tested native instructions to
the resident cost link. The default executable remains the silent static setup.

`src/direct_frame.S` now constructs the direct background plane, every composed
foreground cell, row offsets/masks, palette bands and source palette natively.
All 23 original/synthetic fields pass lossless reconstruction and snapshot replay
across 46 native calls. The 25,118-byte external reservation retains all
foreground data without a fixed resident tile cap. Five live-input background
images pass 312,320 raster pixel checks, including next-field boundary probes.
`direct-frame`, `direct-live-video` and `direct-frame-budget` reproduce these
checks; `data/tests/direct-frame-summary.json` binds the evidence and resident
producer/raster instructions. Including preparation raises the partial link to
57,851 program bytes, leaving 3,589; counted SRAM remains 3,923 bytes. Full
preparation takes 3.34–6.70 million AVR clocks, so incremental production still
needs implementation. The corpus needs up to 220 distinct composed 8x8 tiles
per field; it does not establish a safe small fixed cache limit.

`src/direct_band.S` loads eight rows of packed foreground bytes into either of
two 512-byte banks, with 48 bytes of row pointers/masks per bank. It stores only
foreground cells, so the capacity follows the source's per-line sprite admission
and does not depend on distinct tile count. The matching row raster advances its
foreground pointer only for foreground cells. `direct-band` tests every original
band in both banks and checks all supported original row pixels, including room
foregrounds: 1,388 valid loads, 242 rejected inputs and 1,351,680 pixel checks
pass. Those checks pause between rows; autonomous cache refills are still missing.
`direct-oam-frame` verifies field preparation with a native SPI-loaded 256-byte
OAM window instead of a full internal source image, preserving separate hot
state, foreground banks, metadata, palettes, audio and LUT storage. These checks
do not establish a complete game memory fit or a continuous field deadline.

The newer multiplexed row kernel now decodes original backgrounds while writing
foreground refill bytes during the pixel pipeline. `mux-line` passes 3,399 cases,
831,232 pixel checks and 67,567 refill-byte checks. It preserves the inline
mixer and existing pixel holds, consuming 84 SPI bytes per row and receiving
20–35 refill bytes. These checks exercise isolated rows with externally supplied
transport vectors.
`mux-plan` checks a host reference planner: a 1,536-byte cache handles the current
23-field corpus losslessly, but a dense OAM input using original ROM art still
fails. This is an explicit rejection test, not an accepted fidelity limit or a
complete memory-fit result. `data/tests/mux-summary.json` binds both results.

`videoModeSpyMux/` now renders complete mixed background/foreground fields
continuously, fetching row headers and palette bands and refilling its cache
natively. `mux-field` passes 22 supported images and next-field rewind checks
with 1,374,208 pixel checks. `mux-cadence` verifies the reused inline mixer
through visible lines, blanking and vertical sync; `mux-header` rejects malformed
headers before publication. These fixtures still receive host-generated cache
plans. The native room capture is
`data/tests/mux-room-preview/captured-after-a.png`; the source-bound results are
in `data/tests/mux-field-summary.json`. The default program remains the silent
static title/options/room checkpoint described above.

Native plan production now has a compact foreground stage and an independent
background row stage. `mux-foreground` verifies all 23 corpus fields plus the
dense original-CHR challenge: 48 foreground calls, 5,760 background rows and
1,474,560 reconstructed pixel identities. The complete lossless foreground
snapshot needs at most 9,758 SPI bytes, leaving room for the raster plan within
the provisional 128 KiB layout. Scratch aliases the blanked raster cache; no
full source-RAM image or full background plane is needed by these producer
interfaces. This remains cold preparation, taking millions of clocks per pass.
Incremental updates, source timing, a complete game memory fit and gameplay
integration remain unfinished. `mux-interleave`
checks the native 84-byte row encoder; its refill bytes still come from host
plans in that test.

`mux-shared` adds exact complete-row reuse to the host planner. The dense
original-CHR challenge has only 960 distinct foreground bytes, and now passes
two complete native fields in the existing 1,536-byte cache. Nine changed plans
pass 18 continuous fields and 1,105,920 native pixel checks without blanking
reloads. Fields whose distinct rows do not fit retain the previous streaming
planner. This removes that measured failure without changing pixels; native
dictionary and streaming construction are now implemented in the native stages below;
exhaustive source-input admission remains open.
`data/tests/mux-producer-summary.json` binds the producer/reuse evidence.

`mux-native-plan` builds shared-cache plans entirely in AVR assembly, starting
from original CPU/PPU/ROM inputs. Native foreground composition, exact row
dictionary, cache pointers and bytes, fresh BG rows, interleaving and publication
match the host reference. This earlier shared-only entry fits seventeen inputs;
its seven capacity outcomes are now handled by `mux-complete-plan` below.
`mux-dictionary` passes 48 cases, including malformed inputs, exact
1,536-byte admission and overflow rejection. `mux-native-video` links the
producer and continuous raster into one 11,610-byte resident test program and
passes 32 fields with 1,966,080 pixel checks. No host plans or per-row inputs are
supplied. Admitted cold builds take 7.07–13.02 million clocks, not incremental
gameplay. `data/tests/mux-native-summary.json` binds the results and relocated
producer instructions. The normal deployable program remains unchanged.

`mux-complete-plan` now builds all 24 current plans natively: seventeen shared
and seven streaming. The streaming allocator keeps partial-row credits, live
row ownership and its cache simulation in SPI RAM, reusing the same 278-byte
blanked-cache workspace. `mux-stream-plan` checks 5,561 allocator rows and
114,387 refill bytes; `mux-stream-errors` checks 36 invalid cases.
`mux-complete-video` runs the producer and existing inline-mixer raster in one
14,014-byte resident test executable. All 23 supported images pass two fields:
46 fields, 2,826,240 pixel checks, 1,380 cache checkpoints and interruptible
between-field resets without late rearming. The emphasis input remains a DAC
rejection. Cold plan builds take 7.07–14.81 million clocks; incremental game
rendering and complete game fit/timing remain unfinished. These are corpus
results, not an exhaustive scene-capacity bound. Reproduce with the named
targets in `default/Makefile.packed`; bindings and instruction checks are in
`data/tests/mux-complete-summary.json`. The default game remains static rooms.

Incremental row composition now has native selected-cell, shared sprite-admission
and retained-row update routines. `sparse-cell` verifies all 184,320 cells across
the 24 source fields, including opacity, sprite ownership, background selectors
and first-eight OAM indices. Cached cell probes take 401–1,990 AVR clocks;
`sparse-cell-errors` checks 539 rejected calls. `sparse-patch` checks 225 retained
rows across fifteen scene pairs, including 112 unchanged rows. Its masks are
host reference inputs. `sparse-dirty` instead derives masks on AVR from old/new
nametables, OAM and controls, reloads a retained row and calls the native updater.
It includes the remote ninth-sprite effect when an earlier sprite changes Y.
The native-mask path passes 561 row cases and 32 invalid calls. That per-row
comparison scans OAM each time and takes up to 18,057 clocks in this suite.
`sparse-dirty-field` now implements that field-wide comparison: thirty shared
background-row comparisons and one pass over the 64 OAM records produce all
240 masks. All 7,920 masks across 33 source pairs match the native row detector,
with no missed original pixel/selector changes. Whole-field comparison takes
23,836–254,292 clocks, a 3.00–31.33× reduction against the earlier row-by-row
fixture. These costs exclude composition, publication and game logic; they do
not qualify a gameplay deadline. The bindings are in
`data/tests/sparse-dirty-field-summary.json`.
`sparse-retained` now connects field masks to a native retained-image producer.
AVR initialization builds encoded rows and previous-source history; updates
decode and recompose selected cells, rebuild fully dirty rows, and preserve
unchanged row slots. All 33 source pairs pass, covering 15,840 old/new rows,
plus pair-code coverage and 53 rejected-input cases. This experimental layout
uses SPI addresses through exclusive `$28120`, tested with 256 KiB RAM; it is
not a complete-game/rollback capacity bound. Its one padded UZE still contains
the asset payload. `data/tests/sparse-retained-summary.json` binds the evidence.
That retained-image producer does not publish raster plans on its own, and
measured update costs do not establish a gameplay deadline.
`mux-retained-plan` now adapts those encoded rows to the existing native mixed
cache planner, preserving exact foreground compaction, background data and
publication order. `mux-retained-video` links native old-room initialization,
retained-image update, complete planning and the continuous inline-mixer raster
in one executable. Preparation finishes before scanout starts; this does not
yet implement transitions during live gameplay or meet a frame deadline.
The native path passes thirty plan builds and 46 complete fields with 2,826,240
pixel checks and 1,380 cache checkpoints. The emphasis case still rejects at
the DAC stage. Retained-to-plan builds take 3.19–5.60 million AVR clocks.
Bindings are in `data/tests/mux-retained-summary.json`.
`mux-patch-retained` adds exact reuse of an existing plan. Native preflight
compares changed rows' foreground masks and complete cached pixels; matching
rows reuse all cache pointers and refills while background bodies and palette
metadata are patched. Foreground changes use the full native planner. An
unchanged plan takes 58,421 clocks and makes no SPI writes; this excludes the
preceding retained-image update. Live deadlines and incremental foreground
allocation remain unfinished. Bindings are in
`data/tests/mux-patch-retained-summary.json`.
The suite passes 144 successive plan updates across the 24 source scenes,
including cache reuse, full foreground rebuilds and twelve malformed-input
checks. Large background patches can still take millions of clocks.
`mux-append-retained` adds an experimental foreground path: immutable plans
send refills into the existing 35-byte cache guard, and changed FG rows append
to unused cache storage without overwriting shared pixels. Exhaustion uses a
complete rebuild. A new last-use-aware shared-row streaming fallback also
handles the dense original-CHR tile-bank edit that the earlier allocator
could not admit. `mux-append-video` verifies the resulting plans through native
scanout, including actual appended sprite data. That append-only allocator has
no reclamation or new-row deduplication. The experimental layout
still uses 256 KiB SPI and one UZE; bindings are in
`data/tests/mux-append-summary.json`.
The append suite passes 168 source updates, including 35 foreground allocations,
and nine admission-failure checks. Native video passes 50 fields with 3,072,000
pixel checks, including both the appended room sprite and dense lifetime case.
Captured-room plan appends take about 220,000 clocks; these exclude retained
composition. Full lifetime fallback can exceed 11 million clocks, so a gameplay
deadline remains unqualified.
`mux-reclaim-retained` adds a separate native allocator that reconstructs live
cache references, protects unchanged aliases and reuses released four-byte
spans. Changed rows share byte-identical payloads with unchanged or already
staged rows. Candidate admission preserves the published image on rejection;
commit copies staged cache spans and row records. Its occupancy bitmap adds
48 SPI bytes at `$2E200`, within the same 256 KiB configuration.
`mux-reclaim-video` feeds these plans through the existing raster and reused
SMB3/Zelda inline mixer. Preparation still occurs before scanout is armed;
live deadlines and gameplay integration remain unfinished.
The reclamation suites pass 192 updates, fourteen admission-failure checks and
50 displayed fields with 3,072,000 pixel checks. Repeated captured-room sprite
changes alternate between 640/648 live cache bytes without accumulating history.
Bindings are in `data/tests/mux-reclaim-summary.json`. Incremental planning can
still exceed two million AVR clocks, excluding composition and source game work.
`mux-indexed-retained` adds native row descriptors, a pointer/length signature
memo and group flags to reduce repeated SPI searches. Signatures only filter
candidates; sharing still requires every payload byte to match. Occupancy
updates use the existing scratch workspace locally. `mux-indexed-video` checks
the resulting plans through the same raster and inline mixer. The index adds
2,595 private SPI bytes, with no additional static SRAM reservation.
Captured-room tile/X/flip planning drops from about 1.7 million to 708,356
clocks. Rebuilding the index makes unchanged/palette-only calls slower, so
persistent reuse and a fast path remain needed. Live deadlines remain unproven.
All 192 indexed plans match the preceding native plans byte for byte. The suites
also pass fourteen admission checks, deliberately colliding signatures and
50 displayed fields with 3,072,000 pixel checks. Bindings are in
`data/tests/mux-indexed-summary.json`.
`mux-idle-retained` adds a service layer that skips indexed rebuilding when the
native dirty map is zero. Identical metadata makes no SPI writes; palette,
grayscale and non-rendering control changes update only plan metadata. Guarded,
classic-streaming and shared-lifetime plans are supported. Captured-room no-op
and palette calls fall to 44,665/47,017 clocks. `mux-idle-video` adds explicit
metadata/streaming cases to the raster checks. This still uses disposable blanked
scratch and requires restoring the AVR cache before scanout; it does not yet
qualify live gameplay timing.
The service suites pass 192 byte-identical plans, all 960 dirty-byte probes,
24 malformed admissions and 64 displayed fields with 3,932,160 pixel checks.
Bindings are in `data/tests/mux-idle-summary.json`.
`mux-warm-retained` reduces idle scratch to 216 bytes and places it in the
measured padding between the cache guard and LUT. Idle/metadata service preserves
the loaded AVR cache. `mux-warm-video` primes that cache natively and verifies
fast arming performs no second load, with the padding watched during scanout.
Source composition still uses cold scratch, and streaming keeps its mandatory
per-field resets. This does not yet eliminate the complete producer's reload or
qualify live gameplay timing.
Warm verification passes 192 identical plans, 960 dirty-byte probes,
24 malformed admissions and 64 displayed fields with 3,932,160 pixel checks.
Bindings are in `data/tests/mux-warm-summary.json`.
These targets use `make -C default -f Makefile.packed <target>`; the source,
package and instruction bindings are in `data/tests/sparse-cell-summary.json`.
Live raster publication, retained-row storage in the complete
game, source timing, audio control and the playable loop remain unfinished.
The normal single-UZE executable still displays the static initialized rooms.

The game/renderer integration now has a banked NMI backend: original `$8066`
and `$92FE` use the 416-byte hot state and a 16-byte DMA buffer instead of a
resident 2 KiB source image. It passes 3,914 original NMI scenarios plus 380
device API cases. A separate exhaustive SPI-read test checks that PPU uploads
see live hot bytes even when their external snapshot is stale.
Optional compact AVR source forms share repeated stack and address operations;
both pass all 1,075 existing gameplay orchestration cases. The shared-enter/leave
form also passes the complete 3,914-scenario banked NMI/device replay with
identical source results. The newest combined
game/audio/MUX size link is 69,064 bytes against the 61,440-byte application
limit, so it is deliberately **not packaged or playable**. The hot-page layout
and complete source timing/stack/flash fit still need integration. Reproduce
with `banked-nmi`, `banked-ppu`, `compact-mainloop`, `factored-mainloop`,
`compact-helpers`, `mux-hot-padding` and `mux-game-budget` in `Makefile.packed`.
`data/tests/banked-integration-summary.json` binds the completed checks; details
and verification limits are in `PORTING.md`.

An additional optional native AVR outlining pass now shares repeated instruction
sequences using ordinary static calls. The translated routines and ROM data
remain intact. Independent expansion checks cover all 940 sites in the combined
link. The outlined game passes the 1,075 orchestration cases, and the renderer
emits the same 192 cache plans. Its banked NMI passes all 3,914 original
scenarios and 380 device API cases with identical source results. This reduces the partial integration link to
**63,736 bytes**, still **2,296 bytes above** the application limit. Added call
stack/cycle costs, production timing and the remaining integration code are
still open; this link is not a deployment artifact. The targets are
`outlined-mainloop`, `outlined-nmi`, `outlined-mux`, `outline-budget` and
`outlined-summary` in `Makefile.packed`. The combined bindings are in
`data/tests/outlined-integration-summary.json`.

An optional fixed-source-RAM pass further reduces the partial integration link
to **62,354 bytes**, still **914 bytes above** the application limit before the
remaining runtime work. It replaces pointer calculations only where native
dataflow proves their X/flag side effects unused. The single loaded source ZP
must be the configured `spy_oam` allocation. All 1,075 game orchestration cases
and 192 renderer plans retain their prior results; all 3,914 NMI scenarios and
380 device API cases also pass unchanged. Run the `hot-mainloop`,
`hot-nmi`, `hot-mux`, `hot-budget` and `hot-summary` targets in `Makefile.packed`.
This option is not selected in the normal static-room executable.
Completed bindings are in `data/tests/hot-integration-summary.json`.

The optional cached-PRG lookup build removes 898 bytes of duplicated ROM tables
from resident flash. It reads their exact original bytes from the ROM already
cached from the single UZE payload. With helper overhead, the partial link uses
**61,624 bytes**. A further native conditional-branch pass brings that same
partial link to **61,394 of 61,440 bytes**, leaving only **46 bytes** before
the remaining production integration. This does **not** establish finished-game
fit. The physical raster objects remain unchanged, and the size link is never
packaged. `lookup-abi`, `lookup-mainloop`, `lookup-nmi`, `lookup-tables`,
`short-mainloop`, `short-nmi`, `lookup-budget`, `short-budget` and
`lookup-summary` are optional `Makefile.packed` targets. See `PORTING.md` for
the lookup addresses, verification scope and remaining timing/stack work.
Both builds pass all 1,075 original game-loop cases and 3,914 NMI scenarios
with results matching the preceding hot build. The additional 2,848 table/room
cases and 3,072 full-register lookup checks pass, including readback of every
original PRG byte. Current bindings are in
`data/tests/lookup-integration-summary.json`.

A second optional native outlining pass reduces this partial link to
**60,958 bytes**, saving another **436 bytes** and leaving **482 bytes** of
application space. It shares sequences exposed by the first outline/branch
passes, using a separate helper namespace. All code remains resident AVR
assembly. `late-mainloop`, `late-nmi`, `late-mux`, `late-budget` and
`late-summary` in `Makefile.packed` check this variant; the extra nested call
stack/cycle costs and remaining runtime integration still need qualification.
The default executable remains the static room checkpoint.
The second-pass build passes all 1,075 original game-loop cases, 3,914 NMI
scenarios and 192 renderer plans. NMI batches use one frozen executable and
retain all register, memory-guard and device API comparisons. Completed
bindings are in `data/tests/late-integration-summary.json`.

A further optional pass shares repeated native sequences as short as six bytes.
The partial game/audio/renderer link now uses **58,928 of 61,440 bytes**, saving
another **2,030 bytes** and leaving **2,512 bytes** for remaining integration.
Its expansion verifier checks 105 new helpers at 949 sites; timed raster and
mixer objects retain their preceding bytes. All 1,075 game-loop cases and 192
renderer plans match the preceding build. All 3,914 NMI scenarios, 7,828 native
calls and 380 device API cases also pass, including 379 API snapshot replays
and all 256 interrupt SREG seeds. Completed bindings are in
`data/tests/small-integration-summary.json`. Bounded tests reuse one frozen
executable per fixture and retain the original comparisons and memory guards.
Use `small-mainloop`, `small-nmi`, `small-mux`, `small-budget` and `small-summary`
in `Makefile.packed` to reproduce this variant and its combined verification.

The sharing adds stack and cycle costs: renderer operations take 152..450,685
extra AVR clocks (median 21,081) versus the preceding outlining build. The
linked helper graph needs at most eight contiguous helper return-address
bytes; source/kernel calls can add more. Whole-game stack, IRQ behavior and
live deadlines remain unqualified. This is a partial integration allocation;
the normal executable remains the silent, static room checkpoint.

Source timing now has a native instruction-work bridge in `src/source_work.S`
and a 12-byte deterministic service clock in `src/source_clock.S`. The new
`src/timed_oam.S` translates original `$9085..$90A7` with a timing callback after
every original instruction, allowing an NMI between a staging read and its
published OAM write. Publication/clearing takes 5,399 original CPU cycles;
the standalone copy takes 4,103. `default/Makefile.source-timing` extracts and
checks the original timing metadata and runs the clock and interrupted-OAM
fixtures. This is part of gameplay integration: the PPU/NMI recognition phase,
remaining routine work and live presentation still need integration. The normal
executable remains the static room checkpoint.
The current run passes all 3,403 clock cases and 1,818 OAM/NMI cases, with
83 snapshot replays. Completed source/image/feed bindings are in
`data/tests/source-timing-summary.json`.

The newer `default/Makefile.source-nmi` build computes **all NMI bus timestamps
and elapsed source time natively**, including DMA stalls, PPU updates and audio
sequencing. It generates direct AVR blocks for the original 740-instruction
NMI call graph during the build. The runtime executes resident AVR code and
reads the existing ROM-derived data cache. It receives no bus timing feed or
NMI duration from the host. All **3,914 NMI scenarios and 251,288 bus accesses**
pass, plus 64 rollover/error/reentry cases. The production event binding also
passes 51 continuous OAM/ending-wait cases through the timed NMI, with eight
snapshot replays. Current bindings are in `data/tests/source-nmi-summary.json`.
Eligible entry deadlines remain explicit test inputs: PPU/CPU NMI recognition,
other game-work paths, active presentation and live gameplay are unfinished.

`default/Makefile.source-phase` adds native NTSC PPU/CPU NMI recognition from
seeded phase state. Its 27-byte context accounts for vblank/status races,
control writes, deferred rendering changes, odd-field timing and CPU interrupt
sampling. **16,027 phase comparisons** pass against pinned unchanged primary
reference methods. Native OAM and ending-countdown work passes **101 continuous
cases**, deriving NMI entry without supplied deadlines, bus times or handler
durations. The complete original `$F11D` delay also passes: **1,374,488 foreground
instructions through 174 derived NMIs**. There are 38 snapshot replays across
these phase/work checks; bindings are in `data/tests/source-phase-summary.json`.
This seeded-phase integration does not yet qualify power-on synchronization,
nested source NMIs, all player/AI/world timing or active raster coexistence.
The normal executable still displays the static room checkpoint.

`default/Makefile.timed-players` extends that clock to the original scripted
input, human/AI pad selection, movement inhibition and player-overlap graphs.
The build generates 14 direct native AVR entry points for **241 original
instructions**, retaining source bytes, offsets and clock metadata under
`data/native/timed-players/`. Each completed source instruction advances the
same phase-driven NMI bridge. The comparison checks source instruction order,
cycles and accumulator values as well as state effects and interrupt bus times.
All **3,623 cases** pass, covering all 241 instructions and all 46 conditional
branch outcomes: **154,090 foreground instructions through 2,743 derived
NMIs**, plus 29 snapshot replays and five error/recovery checks. Current
bindings are in `data/tests/timed-players-summary.json`.
This is a selected gameplay-stage fixture; raw controller polling, action and
AI/world work, rendering deadlines and playable integration remain unfinished.

`default/Makefile.timed-services` now adds the complete source `$80A6`
controller poll, `$E663` button-edge poll and `$8F37` graphics graph. The build
generates **575 original instructions** as direct resident AVR, including all
17 graphics services and all 29 rectangle-command targets. Foreground I/O
advances the source phase at the actual bus access; its instruction callback
then avoids charging those clocks twice. Native waits and palette fades run
their complete source loops through phase-derived NMIs. The input-device
callback is explicit and receives source-timed bus accesses; its test fixture
uses logical serial pins and input-change events. Binding local/rollback input
history and qualifying physical input latency remain integration work.
All **816 cases** pass, covering every compiled instruction, all 60 branch
outcomes and all 43 unique dispatch targets. The comparison covers **645,814
foreground instructions through 856 derived NMIs**, eight snapshot replays
and ten error/recovery checks. Bindings are in
`data/tests/timed-services-summary.json`. The default UZE remains the static
room checkpoint; action/AI/world timing and live presentation remain work.

`default/Makefile.timed-actions` combines the full `$9AF8` input/action stage,
held-item cleanup/drop and map/room redraw paths with the timed input and
graphics code in **one resident AVR image**. It generates 1,949 original
instructions as static native calls/branches with 33 public entries. Shared
AVR helpers keep that fixture at **44,726 flash bytes**, including the timed
NMI and test driver. Source waits and item-search returns retain their original
interrupt boundaries. Build provenance and checks are under
`data/native/timed-actions/` and `data/tests/timed-actions-summary.json`.
All **6,713 cases** pass, comparing **21,895,759 foreground instructions through
7,189 derived NMIs**, with 55 snapshot replays and 20 error/recovery checks.
Every shared helper form is exercised; remaining source-path coverage gaps
are listed explicitly in the summary.
The default executable remains the static room checkpoint. Remaining AI/world
timing, local/rollback input binding and active presentation still need work.

`default/Makefile.timed-world` extends this into one dense resident gameplay,
AI/world and NMI graph: **8,819 source instructions / 18,102 original bytes**,
93 native helper forms and eight reviewed indirect-dispatch sites. Native
control relocations and local call trampolines avoid a source opcode runner,
source-PC dispatch, executable overlays or flash loading. Diagnostic source-PC
words are omitted in this dense form; source addresses/ROM offsets remain in
`data/native/timed-world/manifest.json`. Each original instruction boundary and
bus access still advances the source clock, including complete waits and fades.

The combined timing corpus passes **7,000 cases**: 22,995,369 foreground
instructions, 69,905,755 source CPU clocks, 7,555 derived NMIs, 412,010 bus
records, 58 snapshot replays and 30 error/recovery checks. This includes 239 AI
root/dispatch cases and 48 complete work cases across all three modes/eight
levels. The collector records 3,367 foreground PCs observed in these corpora,
507 branch outcomes and 68 dispatch targets; unobserved graph paths and eight
public ABI roots remain explicit, rather than treating compilation as proof of
complete gameplay. The separate live oracle additionally checks initialization
and continuous gameplay, including native handler execution.

The separate live prototype auto-starts level 0 with two human players and skips
the original intro using its declared source demo flag during initialization.
It selects the original frontend's BG/sprite banks, executes native setup and
then the continuous native game loop. It binds Uzebox pad snapshots to original
serial reads. Each completed source NMI commits state, saves 144 logic-context
bytes into SPI RAM, composes the original picture and displays one physical
field. Scanout is blank during subsequent logic/composition. This retains all 55
existing drawable 4bpp RAM tiles and requires only the same 128 KiB SPI RAM.
The 53,610-byte resident program is packaged into **one 125,392-byte padded UZE**.

```sh
make -C default live-world
make -C default live-world-test EMULATOR=/path/to/cuzebox
# Full source timing regression; rebuilds its prerequisite proofs:
make -C default -f Makefile.timed-world test EMULATOR=/path/to/cuzebox
# Revalidate existing bound reports without repeating emulator execution:
make -C default -f Makefile.timed-world summary EMULATOR=/path/to/cuzebox
```

For prototype deployment, copy only `default/SpyLiveWorld.uze` to the SD root
**as `SpyVsSpy.uze`**. Its appended payload is loaded from that same file; no
separate data files or Bootlib flashes are used. The default build is unchanged.

The live test compares original-ROM execution continuously from initialization
through eight publications: **841,593 foreground instructions, 28,927 handler
instructions and 86 NMIs**. RAM, video, modeled APU/device state, source phase and
virtual registers agree at every checked publication. Controller 1 moves the
white spy from x=104 to x=108; controller 2 moves the black spy from x=104 to
x=100. Both stop on release. All 491,520 composed pixels and one full
61,440-pixel uncropped beam agree with original assets/state. Every tested
scanline remains 1,820 AVR cycles; 47 stack-guard bytes remain untouched in this
bounded run. Link relaxation is disabled for calibrated raster CALL/JMP widths;
its shortened CRT vector jumps are restored at build time before packaging.

Steady publication currently costs about **12.4 million AVR cycles**, around
0.43 seconds at the configured clock, with blanking between visible fields.
Real-time scheduling, incremental composition, source reset/phase alignment,
physical input latency, broader gameplay captures, waveform audio and rollback
remain open. These observations do not qualify all reachable paths, nested NMIs,
all rooms' tile/palette bounds, or hardware behavior. Bound proof and live
reports are under `data/tests/timed-world*` and `data/tests/live-world/`.

The optimized source/retained build is `default/Makefile.live-fast`:

```sh
make -C default live-fast
make -C default live-fast-test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.timed-bulk test EMULATOR=/path/to/cuzebox
# Completed-proof validation, without repeating emulation:
make -C default -f Makefile.timed-bulk summary EMULATOR=/path/to/cuzebox
```

Deploy only `default/SpyLiveFast.uze`, renamed **`SpyVsSpy.uze`** in the SD root.
It retains the single padded UZE and appended ROM-derived payload, with one
resident AVR executable and no runtime flash loading. The source ROM and default
static-room UZE are unchanged. The current candidate still requires 128 KiB SPI
RAM; private rendering history ends at exclusive address `$1B780`.

`data/native/timed-bulk/` contains 8,819 statically compiled source sites with
register-loaded constant operands and direct hot-zero-page access. Quiet source
clocks stay in registers until an event can be reached, I/O must occur or an
entry/handler returns. Stable PPU intervals skip per-dot work; status, rendering,
odd-field, edge-latch and IRQ-ack transitions retain the original event path.
OAM copy and stride-four clear batches run only within that derived quiet
budget, leaving the terminal/wrapping iteration individual. The clear loop
returns through `$908C`'s `LDA #$F0`; its two clocks and flags are included.
No source wait, NMI deadline or original elapsed duration is shortened.

All **7,000 timing cases** pass with the same source work/bus digests and full
RAM/device/phase/register comparisons. Test-only trace expansion includes every
original operation inside a guarded batch; live execution needs no trace feed.
The phase accelerator separately passes **17,105 primary comparisons**.

The retained compositor keeps unchanged encoded 4bpp tiles. Changed OAM records
invalidate affected tile rows, including a remote ninth sprite becoming eligible.
A persisted free-slot bitmap permits reuse without accumulating abandoned slots.
Unchanged source pictures make **no SPI RAM write calls**. Changes to source
nametables, controls or palette use the complete producer; exhausted stale color
pools likewise retry a complete rebuild. It retains 55 drawable tiles and all
original source palette values; those limits remain unqualified for all scenes.
The 224 visible rows release 16 scratch bytes for allocation/redraw maps.

The independent retained suite checks **43 scene pairs and 6,651,904 pixels**,
including consecutive movements, flips/priority, first-eight admission, clipping,
NT/palette changes and alias restoration. It also retains 24 explicit capacity or
unsupported-mode outcomes; these are not accepted final fidelity compromises.
Adversarial admission cases use explicit four-color synthetic palettes as test
inputs; captured room/title artwork and palettes are unchanged.

Live initialization and eight subsequent publications still agree with the ROM:
841,593 foreground instructions, 28,927 handler instructions and 86 NMIs. Both
controllers move their spies and stop on release; the live profiler observes
both bulk paths. All 458,752 visible cache pixels and a complete 57,344-pixel
physical beam agree with source rows 8..231. Scanlines remain 1,820 cycles.

The measured movement publications now cost roughly **2.86 million AVR clocks**
(about 0.10 seconds); settled publications in this run reach 2.38 million
(about 0.083 seconds). This is meaningful progress, but still far from a faithful
real-time port. A 224-line field has only about 69,160 nominal cycles outside
visible scanout, before IRQ/service overhead. Source execution and changed-image
composition exceed that budget, and source state still aliases raster storage.
Enabling scanout during these writes would corrupt pixels and SPI transactions.
Further native block/loop lowering and an independently owned presentation
buffer with deadline-aware SPI service are required before removing blanking.
Waveform audio, rollback networking, reset-phase alignment and hardware remain
unfinished. Bound results are in `data/tests/timed-bulk-summary.json`,
`data/tests/stream-retained/` and `data/tests/live-fast/`.

The supplied TAS is `resources/sirvg-spyvsspy.fcm`. `make -C default tas-audit`
preserves it and generates verification inputs under `data/tas/`;
`make -C default tas-reference` captures original execution in isolated FCEUX.
The complete 31,643-frame capture retains all movie/lag frames and frame-end
RAM, with 25,902 game-loop entries and eight resets. All 4,522,087 observed
serial controller bits and 282,629 completed input polls match the movie at
their actual read times, including calls crossing frame boundaries. The TAS's
recorded ROM MD5 differs from the supplied ROM's PRG+CHR MD5. That mismatch is
explicit in the reports; synchronization with the author's run and native
gameplay equivalence are still unqualified.

Normal builds verify ROM round-trip, every extracted CHR pixel, manifest hashes,
payload directory/CRCs, UZE padding/CRC, and fixed flash/SRAM bounds.

With Pillow and a CUzeBox build exposing its local headless API:

```sh
make -C default smoke EMULATOR=/path/to/cuzebox
make -C default raster-test EMULATOR=/path/to/cuzebox
# Requires original reference captures generated below, or SYNTHETIC_ONLY=1:
make -C default compositor-test EMULATOR=/path/to/cuzebox
```

`smoke` compares all 61,440 native title pixels using uncropped DAC beam data.
`raster-test` checks 153,600 source atlas pixels, full-field RAM/ROM fixtures,
all ten input-selected pages, and 100,352 additional synthetic pixels across
eight flash banks, including all 15 colors and varying final ROM/RAM pixels.
Scanlines must remain 1,820 AVR cycles. A guard cell per row lets the final two
picture pixels finish before the timer interrupt. The emulator's usual image
viewport crops the beam, so screenshots alone cannot prove full-picture output.

The helper oracle checks 14,206 generated state cases, plus 1,280 direction
cases. It needs py65 (`tests/requirements.txt`), with an optional path
to an existing installation:

```sh
make -C default oracle EMULATOR=/path/to/cuzebox \
  PY65_PATH=/path/to/python/site-packages
```

The native state tests also check 385 captured calls in the current reference
run, with a 2,016-byte RAM CRC guard per case.

The countdown oracle observes the original `$8407` HUD call and compares its
request and logical RAM effects; it does not execute or claim to verify that
PPU service. All non-stack source RAM has a CRC guard, with exact comparisons
for every changed byte. Reports record the precise scope and case counts.

Original-ROM reference capture uses FCEUX and an isolated Xvfb process:

```sh
make -C default reference FCEUX=/path/to/fceux XVFB=/path/to/Xvfb
make -C default smoke REFERENCE=../data/reference
make -C default audit-reference
make -C default asset-oracle PY65_PATH=/path/to/python/site-packages
make -C default oracle-captures EMULATOR=/path/to/cuzebox \
  PY65_PATH=/path/to/python/site-packages
make -C default scheduler-reference FCEUX=/path/to/fceux XVFB=/path/to/Xvfb
make -C default audit-scheduler
make -C default ppu-oracle EMULATOR=/path/to/cuzebox \
  PY65_PATH=/path/to/python/site-packages
```

This verifies title nametable/OAM and all 57,344 pixels in FCEUX's 256x224
viewport, which omits eight NES rows at each end. Normal asset generation does
not require reference screenshots, save states or either emulator. The capture
script's fresh-reset pad sequence is generated evidence, not a substitute for
the user's forthcoming gameplay captures. A process-local, bounds-checked
realpath shim accommodates the installed older Linux FCEUX build.

The captured-state oracle also replays selected original input, motion,
animation, boundary and candidate-rejection calls. It checks those captured
RAM effects against both independent 6502 execution and the native AVR code,
excluding NMI-interleaved calls. Snapshot/emulator hashes bind the evidence to
the ROM and capture run. This verifies routine semantics in observed gameplay
states, not a native complete-game trace.

The separate scheduler capture preserves the earlier reference files. It records
NMI video-update inputs/outputs and graphics-service, controller and wait
boundaries. The current run contains 1,192 NMIs, 5,069 graphics services and
394 main-loop entries, with 81 adjacent entry pairs sharing a frame and at
most two entries in a frame.
Empty tile-flush waits return immediately; nonempty waits in this trace span
one to five frames. A fixed update per VSync would change source behavior.

`src/ppu_tick.S` translates the original `$930C..$959A` video-request effects
into SPI-backed nametable/palette inputs for native rendering. It retains the
source request priority, one request per NMI, wait-counter decrement, palette
aliases, attribute uploads, tile queue and room outlines. `ppu-oracle` checks
859 generated cases plus available original NMI captures against actual AVR
execution. The current run passes 2,051 cases, including all 1,192 captured
video updates; 83 additional boundary cases protect 126,940 bytes outside the
state/video SPI regions. The enclosing NMI, OAM DMA, audio and connection to scanout/gameplay
remain unfinished. Its video effects are now used during native cold title
construction, with an explicit startup-only wait adapter.

`graphics-oracle` compares 2,443 original/native graphics cases, including the
29 block formats, text, palette/attribute queues, sprite-count and coordinate
wrap, all 124 source metasprites, OAM publication, both HUD clocks, and the
complete title producers. It also verifies call-saved registers and protects
renderer SRAM and 126,940 bytes outside the active source/video SPI regions.
It supplies identical video-only wait ticks and controller samples to both
implementations; it does not claim original CPU-time/NMI interleaving. Graphics
service 0 now uses native palette fades and direct nametable fills, including
increment-by-32, palette mirrors and ignored CHR-ROM writes. `data-oracle`
checks every source data address, RAM mirrors, coherent working-set writeback,
read-only cached PRG and rejection of unsupported peripheral pointers.

`src/sprite_producers.S` translates the original draw-command selection,
held-object sprites, player submissions and split-screen position projection.
Its 2,368-case oracle checks the complete source RAM effects and controller
sample boundaries, including all 216 defined commands and all sprite counts.
`src/map_sprites.S` adds the original map grids, player markers and full
`$9B55` sprite submission order. Its 720-case oracle covers map-buffer bit
combination, floor selection, marker visibility, count wrap and depth order.
These producers use canonical source state and the native graphics services;
they still await the playable loop and source-time scheduler.

`src/palettes.S` implements source palette selection/copy/upload, both fade
directions, saved color caps, and the complete `$8542` scene-clear sequence.
The 2,923-case palette oracle executes original 6502 instructions and native
AVR on the same source state. It covers every candidate/cap byte pair and the original
subtraction N-bit comparisons. Fade delays carry the measured 1,793/115,329
source-cycle durations to a required callback. Tests apply an identical
video-only tick at each delay boundary; they do not establish a complete
source-time scheduler or interrupt timing within the palette routines.
After `palette-oracle`, `make -C default palette-benchmark` measures 13 native
entry points using its verified fixture. These are CLI execution costs with
explicit video-only callbacks, before raster/audio/scheduler integration.

`src/room_data.S` and `src/room_draw.S` now translate the original room index,
layout, door/lock and stair queries, map clearing, player palette selection,
object rectangles, viewport outline, exit and complete room-draw sequence.
The separate room oracle passes 5,739 data cases and 720 rendering cases. It
checks source RAM, nametable/palette effects, query
values, wait/input boundaries, call-saved registers and memory guards. Its
render suite covers all 560 cells across the eight level grids, both viewports
and every object command. These are native backend routines; the normal
executable reaches interactive options and does not yet run gameplay.
After those checks, `make -C default room-benchmark` measures the 23 native
entry points with display interrupts disabled and the explicit test callbacks.

Room extraction validates all eight level maps and their 197 active rooms,
per-room color maps, 31 rectangle records and 14 interaction-probe records.
Typed files and source offsets are recorded under `data/rooms/`; runtime reads
the same data from the PRG inside the single UZE. The source-asset oracle also
checks 30,720 probe cases against original `$96F6` execution.

`src/interactions.S` adds the native object-probe handler, both-player search,
facing updates, original spawn initialization, adjacency, boundary crossing,
arrival coordinates and stair-animation state. It also combines crossing,
palette update and room publication through original `$CC37`. The three
interaction suites pass 5,968 generated cases, including entry into all 197
active rooms. The complete action/trap system and gameplay loop remain unfinished.

`make -C default interaction-reference` records a separate fresh-reset FCEUX
run. `interaction-capture-oracle` checks 951 observed pure calls against both
independent 6502 execution and the native AVR routines. Calls interrupted by
NMI are filtered by an epoch counter. This is generated reference evidence,
not the user's forthcoming captures or a complete native-game trace.
`interaction-benchmark` records the CLI costs of 14 verified entry points.

`src/world_items.S` adds original level item placement `$843A`, hidden-item
reads/writes, trap-nibble storage/removal, inventory document bits, dirty-state
reactions, first-free-room item drops and held-object rectangle release.
The Makefile extracts all 56 per-level placements, six item-plane pointers
and inventory masks under `data/world/`, validating each placement against
the room's object flags. Runtime reads this data from the original PRG in
the single UZE. `world-asset-oracle` compares all eight decoded level seeds
and their byte-shift aliases with original execution.
`world-item-oracle`, `world-item-reference`, `world-item-capture-oracle` and
`world-item-benchmark` check native semantics, observed original setup calls
and CLI costs. The 7,023 state cases, 1,093 render/release cases and four
observed setup calls pass against original execution. Pickup orchestration,
trap triggering and the playable loop
remain unfinished.

`src/game_setup.S` now combines the complete original `$84F3` initialization:
world clear, both spawns, item placement, optional two-floor map intro, base
UI, both rooms, health bars, clocks, palettes and fades. `src/map_view.S` adds
map entry/exit, backgrounds, floor captions and item snapshots;
`src/game_ui.S` adds the original border, labels, health and document HUD.
These native routines now initialize rooms in the normal executable. The
playable loop and source timing scheduler remain unfinished.

`make -C default setup-oracle` compares map/HUD/setup effects against the ROM,
including every level, both room floors, all health bytes and controller-index
aliases. The timeout suite covers all 12,240 intro polls with no Start edge
and with Start already held, including the complete initialization path.
`setup-reference` and `setup-capture-oracle` verify observed map-cell and pad
edge calls from a fresh original run. Together these checks pass 3,920 cases.
UI/map/intro data is extracted under
`data/setup/`; its runtime copy stays in the PRG payload inside the single UZE.
The video-only wait and fade adapters used by these tests do not establish
gameplay pacing or rendering deadlines. `setup-benchmark` records CLI costs.

`src/options_menu.S` adds the complete original options screen and polling loop,
mode and level controls, cursor/level sprites, instructions, player-mode flags
and initial AI objective masks. `src/audio_control.S` implements the original
music/effect state initialization used by the menu; sequencing and waveform
output remain unfinished. All label, instruction and audio-header records are
extracted from the ROM by the Makefile under `data/menu/`.

`menu-oracle` passes 3,219 generated state/render/menu cases, including scripted
input samples for holds, releases, opposing directions, Select cycling and
Start dismissal. `menu-reference` exercises the options controls in the original
game; `menu-capture-oracle` passes 42 observed menu/audio-control calls.
These tests use explicit service-boundary input samples and video-only waits;
they do not establish a timed native-game replay.

`src/options_frame.S` exposes source `$E56E..$E5AB` construction and one
`$E5B0..$E5AB` iteration as resumable native calls. `src/stream_main.S` connects
them to both physical controllers, converting SNES buttons to NES ordering.
It holds samples across each iteration, preserves transient Select cursors,
and commits source state before native composition. `src/stream_metadata.S`
refreshes attributes without rebuilding unchanged background pixels.

Start calls exact source `$9A00..$9A13` initialization through player-mode
flags. A named presentation sequence then runs native `$89B9`, `$9BB4`,
`$9B55` and graphics services 7/2 to display the initialized spies. This is
not the complete `$9A43` gameplay frame. The checkpoint remains quiescent.
`frontend-test` checks the packaged path; `runtime-test` covers all 24
mode/level pairs, original-code state/video boundaries, complete native
pictures, uncropped beam samples, SPI ownership, stack guards and unchanged
program flash. Reports live in `data/tests/stream-runtime/`.

The current runtime check passes 544 original-code state/video boundaries,
4,485,120 decoded pixels and 245,760 actual beam pixels across all 24 setups.
It retains at least 88 untouched stack-canary bytes in those traces, with
203 bytes of configured headroom. These are setup measurements, not a full-game
stack or timing bound.

The current resident program uses 28,956 bytes; the single padded package
stays 125,392 bytes. A separate link-only audit with the implemented gameplay
stages retained measures 56,836 program bytes using test-only device I/O and work-clock
adapters. Its diagnostic ELF is not deployable. The production I/O driver and
other missing code still need their own flash/stack/timing audit. The former fixed-bank frontend remains a diagnostic
under `STREAM=0`; its separate checks cover original menu effects and bank
switching, rather than the new setup handoff.

The normal resident build now routes external graphics services through
`src/oam_publish.S`. Service 7 copies staged OAM in 32-byte SPI bursts using a
temporary stack buffer, then resets the count and hides staged Y bytes in the
original phase order. Other selectors call the existing native graphics code.
`oam-publish-oracle` passes 532 original-code comparisons; `fast-graphics-oracle`
passes 248 complete menu/setup/timeout cases with this routing enabled.
The normal title pixel/timing and memory checks also pass. Publication's
measured CLI cost falls from 87,723 to 17,823 AVR cycles; the selected complete
menu iteration falls from 94,547 to 24,657. Interrupted source-cycle timing
remains scheduler work.

The video audit measures scene colors and composed-pattern demand. Selected
gameplay checkpoints need up to 44 RAM patterns under a hypothetical bank of
128 background patterns selected separately for each checkpoint. That is not
yet a resident bank plan or a proven full-game capacity/timing bound.

`videoModeSpyStream/` is the normal renderer:
SPI-streamed backgrounds with four independent source palettes and 55 internal
4bpp RAM tiles for composed sprites. It preserves the full 256x240 picture
and the existing 1,820-cycle lines without requiring room graphics in resident
flash tile banks. Its foreground LUT now supports all 256 pairs of 16 colors;
the mixed synthetic scene preserves 28 distinct DAC values across the independent
palettes. Full-game palette/cache requirements still need verification, with
no reductions accepted as final.

`src/stream_background.S` builds this stream in native AVR directly from the
live source nametable, attributes, effective mask/control and cached original
CHR. It handles both CHR banks, vertical mirroring and left clipping. Its
conversion tables are generated by `assets` under `data/stream/`; the UZE
payload stays unchanged. Source captures supply verification fixtures only.
`src/stream_sprites.S` now composes original OAM and binds palettes entirely in
AVR assembly. It preserves transparency, flips, clipping, BG priority and the
first-eight-per-line rule. Original BG opacity and sprite ownership remain
separate from output color. It reads CHR from the same ROM payload, checks tile
and color exhaustion explicitly, and keeps source state unchanged.

All 64 NES RGB codes are measured separately from artwork; the reference
screenshots match 401,408 original pixels before Uzebox DAC quantization.
The sprite suite checks 15 cases and 675,840 native picture pixels, including
sixteen required foreground colors and explicit error paths. Beam checks also
render the seven original title/menu/room checkpoints using native background,
OAM composition and palettes, without host-precomposed sprite tiles.

The packaged runtime now uses this backend for title, options and room setup.
Incremental presentation and the playable game loop remain unfinished. Full background conversion currently
takes roughly 1.72..2.22 million AVR clocks, so incremental updates are needed.

The build also extracts all 124 gameplay metasprites and resolves 216 draw
commands through their original tables. The host asset oracle executes the
original graphics code for 7,776 draw cases and compares 1,990,656 OAM bytes,
including coordinate wrap and sprite-capacity limits. `make -C default
oam-oracle` also executes `src/oam.S` on AVR against those original outputs.
Its API covers OAM/count emission; original controller refreshes and source
service timing remain the scheduler's responsibility.

The storage tests run 45 sparse-disk cases through the actual AVR FAT parser,
covering FAT16/FAT32, superfloppy/MBR volumes, fragmentation, active FAT selection,
I/O failures, malformed volumes and cyclic chains. Nine additional tests execute
the SD/SPI code on CUzeBox's SDSCv2/FAT16 and 128 KiB RAM peripherals. They compare
all 63,440 cache bytes, check CRC rejection after SD/RAM corruption, protect the
remaining 67,632 RAM bytes, exercise response/token timeouts and confirm all
65,536 flash bytes remain unchanged after launch. SDHC protocol code exists;
SDHC cards and physical hardware have not yet been verified.

The translated gameplay helpers also execute with a 416-byte working set in
renderer scratch, loading/committing their source state through SPI RAM. The
banked oracle compares the complete canonical state against original execution
and guards the rest of renderer SRAM. This working set covers the currently
translated helpers; it is not a complete game-state inventory or integrated
simulation loop.

The legacy compositor test compares 491,520 actual AVR scanout pixels across five
original-scene fixtures and three synthetic scenes. It also checks flips,
left/right/bottom clipping, transparent sprites counting toward the per-line
limit, behind-background ownership when colors alias, repeat composition,
background restoration and explicit cache-exhaustion status. Reference captures
are test fixtures only; the normal build uses the original ROM alone.

Legacy bank-renderer full composition takes 112,314–135,132 AVR cycles for the captured
gameplay scenes and 167,389 cycles for the title. These exceed vertical blank.
The legacy title composes once before display begins; realtime gameplay needs
further work scheduling/cache optimization. The current SPI runtime reserves 203 bytes for stack; its setup path is
checked with a canary. Neither renderer has an integrated gameplay simulation.

`src/player_update.S` adds the source scripted controller sequences
`$8E38..$8EC9`, action-based movement inhibition `$A5EA`, shared-view player
collision/candidate rejection `$F13C..$F211`, and music-idle initialization
`$9BFA`. The Makefile extracts twelve original command/duration sequences,
including shared tails and sentinel padding, under `data/players/` with offsets.
The runtime copy remains in the original PRG inside the single UZE.

`src/player_actions.S` adds primary/secondary button edges, held-item selection
and cycling, map entry/exit, ordinary item discard and dirty-item cleanup. It
combines the complete original `$9AF8` input stage in its original call order.
The stage remains a backend until the remaining main-loop stages and scheduler
are ready; the normal executable still stops at room setup.

`player-update-oracle` and `player-action-oracle` compare original instruction
execution with the native AVR modules. `player-action-fast-oracle` repeats the
action cases through the production OAM publisher. Their separate `*-reference` and
`*-capture-oracle` targets check observed fresh-reset calls without an intervening
NMI. Those generated captures are verification fixtures, not user-supplied
movies or runtime assets. `player-benchmark` measures verified paths with
raster/full NMI/audio disabled; its results do not establish gameplay deadlines.
The current runs pass 14,000 script/collision cases, 2,246 action cases through
each publisher, and 1,333 observed original calls. Every case checks 3,972
source CPU/video bytes plus register and memory guards. The benchmark covers
51 CLI paths; ordinary input costs 761 AVR clocks in its entry fixture, while
the tested map exit costs 430,386 with the production OAM publisher.

`src/mechanisms.S`, `src/door_controls.S` and `src/stair_controls.S` add
original door/lock toggles, lock placement and reactions, stair controls and
both-view drawing. They preserve packed-state aliases, original byte arithmetic,
key/discard paths and the source order for the two players. The Makefile extracts
the original display/action selector tables under `data/mechanisms/`.

`mechanism-oracle` runs separate state and rendering comparisons through the
production OAM publisher. `mechanism-reference` and `mechanism-capture-oracle`
check original fresh-reset calls; `mechanism-benchmark` records verified CLI
costs. These routines remain backend work; the remaining main loop and source-time
scheduling are still unfinished.
The current suites pass 5,647 state cases, 2,022 drawing cases and 574 observed
original calls. Forty verified CLI paths are timed separately; these measurements
do not include raster/full NMI/audio or establish a gameplay deadline.

`src/poison_effects.S`, `src/room_transitions.S` and
`src/floor_transitions.S` add the original room effect's placement/timers/expiry,
room entry/exit, shared-view reconciliation, transition inventory rules and
staged floor changes. They combine complete source `$9B19` floor/room processing;
the remaining main-loop stages and source clock are still unfinished. The
Makefile extracts the effect masks, countdowns and directional actions under
`data/transitions/` from the original PRG.

`transition-oracle` checks effect and world-transition cases through the production
OAM publisher. `transition-reference` and `transition-capture-oracle` check
observed original calls, with NMI-interrupted calls excluded. These are backend
comparisons; the normal build still stops at initialized rooms and spies.
The current runs pass 5,323 effect cases, 5,569 room/floor cases and 1,435
observed original calls. Each generated case compares 3,972 source CPU/video
bytes plus saved registers and memory guards. `transition-benchmark` measures
76 CLI paths separately, including active effects during transitions;
these timings exclude raster/full NMI/audio and are not gameplay bounds.

`src/status_sprites.S` adds the original held-object HUD markers, per-player
overlays and exit indicators (`$C914/$EF23/$FA76` and their actor helpers).
The Makefile extracts the original positions, pointers and eight sprite records
under `data/status/`; `status-sprite-oracle` compares native CPU/OAM/video effects
with original execution, including viewport wrapping and near-full OAM.
The suite passes 2,699 cases covering all seven entries. These producers remain
unreferenced by the static setup checkpoint.

`src/item_interactions.S` and `src/exit_controls.S` add original object use,
item pickup/exchange, case/document HUD updates, trap placement/reactions,
disarming and exit qualification. They implement complete `$9B25` and `$9B32`
stages. The Makefile extracts the two trap-action tables under
`data/item-interactions/` from the original PRG. `item-interaction-oracle`
checks native CPU/video effects; `item-interaction-reference` and
`item-interaction-capture-oracle` check separately captured original calls.
The suites pass 10,078 generated comparisons and 507 observed original calls.
`item-interaction-benchmark` records 34 verified CLI paths separately.
Main-loop scheduling and integration remain unfinished.

`src/movement_stage.S` adds the remaining action-dependent boundary flags and
complete `$9B0C` boundary/probe/overlap stage. `movement-stage-oracle` checks
its source-state effects across 1,540 cases; original simulation-frame timing
remains unfinished.

`src/combat.S` ports original `$A606..$A864`: both-player attack phases,
wrapped hit tests, action/recoil requests, damage, knockout and transfer of the
case. The Makefile extracts the original damage bytes under `data/combat/`.
`combat-oracle` compares geometry/control/damage effects with original code;
`combat-reference` and `combat-capture-oracle` check separately observed calls.
`combat-benchmark` measures selected verified paths with raster/full NMI/audio
disabled. The suites pass 12,942 generated comparisons and 1,270 observed calls.
This is backend work pending main-loop and source-clock integration.

`src/action_inhibit.S` adds original `$F9DE..$FA46/$FA65..$FA75` input
inhibition, timeout, directional action selection and post-action clearing.
`action-inhibit-oracle` checks original/native effects across byte values and
both players across 3,861 cases. This remains backend work pending the full
main loop.

`src/timer_steps.S` and `src/respawn.S` add the individual original countdown
steps and complete `$E119..$E33A` death/respawn flow: timer penalty, saved
deadline, held-item cleanup, shared-view split, room restoration and health/HUD
updates. The Makefile extracts the two interval bytes under `data/respawn/`.
`respawn-oracle`, `respawn-reference`, `respawn-capture-oracle` and
`respawn-benchmark` check source effects and selected CLI paths. Source-time
and main-loop integration are still unfinished.
The suites pass 9,676 generated comparisons and 166 observed original calls.

`src/action_engine.S` ports `$A333..$A5D3` and `$DA5C`: both-player
script/chain selection, frame records, movement deltas, duration/repeat counters
and boundary handling. `src/direct_audio.S` ports `$D145..$D233` direct command
selection and device requests. The Makefile extracts 27 chains, 54 scripts,
152 five-byte records and sound selectors/commands under `data/actions/`,
retaining 1,856 original bytes and source/conversion metadata. These are original
game descriptors used by native routines.

`action-engine-oracle`, `action-engine-reference`,
`action-engine-capture-oracle` and `action-engine-benchmark` verify routine
effects and selected CLI costs. The audio routines require an unfinished
production I/O binding; tests supply APU status values and compare ordered
register requests. Waveforms, APU length counters and full work/NMI timing are
outside this contract. These backends remain unreferenced by the normal static
room checkpoint. AI integration, ending/pause integration, gameplay/time integration,
audio and Uzenet rollback remain work.
The action suites pass 15,048 generated cases, 478 observed idle calls and
43 selected CLI benchmark paths; the benchmark includes the test I/O adapter.

`src/time_expiry.S` adds original `$EFE6..$F13B` expiry, removal, captions
and end gates. Its native nested delay preserves all scratch writes and emits
instruction-boundary source-cycle requests to an unfinished production work
clock. `src/gameplay_stage.S` retains the complete `$9B39..$9B54` call order.
The Makefile extracts the eighteen original caption bytes under
`data/time-expiry/`. `time-expiry-oracle`, `time-expiry-reference`,
`time-expiry-capture-oracle` and `time-expiry-benchmark` check routine effects,
complete original-derived expiry timelines and selected CLI costs. Test work
observers do not implement NMI/audio timing. The normal runtime remains static
pending full source-clock/main-loop/rendering integration.
The suites pass 6,045 generated comparisons and 632 captured idle calls,
including three complete expiry-to-finish stage timelines without NMI, plus
19 selected CLI benchmark paths with test observers.

`src/ai_player.S` adds the original `$F212..$F9DD` computer-player engine,
including navigation, cached room targets, object/item decisions, separate/shared
states, pursuit, avoidance and attack waits. Native dispatch retains all 24
original table entries. The Makefile extracts 122 bytes of original lookup
records under `data/ai/`. `ai-oracle`, `ai-reference`, `ai-capture-oracle` and
`ai-benchmark` check routine semantics and selected CLI paths. The normal room
checkpoint still awaits enclosing-loop/source-time/rendering/audio integration;
these checks do not establish complete native gameplay or NMI timing.
The AI suites pass 16,267 generated cases, 365 observed original calls and
53 selected CLI benchmark paths across all 47 native entries.

`src/ending.S` translates the original ending sequence, airport scene,
score/elapsed-time text, 22 animation phases and direct ending-noise requests.
`src/gameplay_control.S` translates the enclosing work-loop pause/end/quit
control tail at `$9A9A..$9AF7`. Its return distinguishes the source continuation
at `$9A52` from the source loop return; neither is a frame boundary. The build
extracts 646 original table, background, attribute and label bytes under
`data/ending/`. `ending-oracle` and `ending-benchmark` compare original/native
state, presentation and ordered device requests using test adapters. The suites
pass 6,551 generated comparisons across all 37 entries, including complete
endings for either spy and four complete control paths with delayed final
button input. The 33 selected CLI benchmark paths also pass. Results and
source/executable bindings are under `data/tests/ending-summary.json`.
Full NMI/audio timing, waveforms and production gameplay integration remain open.

`src/gameplay_loop.S` now retains the complete original `$9A43` work-loop
orchestration, including AI/input/world/action/status order, conditional clock
HUD rendering and pause/end continuation. It offers initialization, one work
pass and the natural repeating loop. A work pass is not a frame. The fresh
`mainloop-reference`/`mainloop-capture-oracle` run passes all 81 retained whole
iterations against independently captured CPU/nametable/palette effects.
The generated work-loop suites also pass 1,075 cases, including all 24 setups,
clock/input boundaries, work histories, expiry and winning paths, plus 30
selected CLI benchmarks. `data/tests/mainloop-summary.json` records bindings.
The production
source clock, NMI/audio and incremental renderer still need integration before
the normal runtime can enter gameplay.

`src/audio_tick.S` adds the original NMI audio sequencer: five channel lists,
note/duration progression, pitch and ordered register requests. The build
extracts its period/list/pattern data under `data/audio/`. `audio-oracle`,
`audio-reference` and `audio-capture-oracle` check original state and requests.
The suites pass 10,186 generated comparisons and 1,191 observed NMI audio
calls with their actual status reads and 1,944 ordered requests. Forty
selected CLI benchmark paths also pass; bindings are recorded in
`data/tests/audio-summary.json`.
Waveform synthesis, hardware mixing, source timing and production integration
of the counter core remain unfinished; the normal build is silent.

`src/apu_model.S` adds a deterministic 48-byte status/length/frame-counter
core. It retains delayed length reload/halt changes, NTSC four/five-step
counter timing, delayed `$4017` reset, IRQ read-clear behavior and CPU parity.
`apu-model-oracle` compares 57,980 device operations with pinned original
Mesen counter code and replays 906 state snapshots; nineteen CLI benchmark
paths also pass. The runtime uses AVR assembly; the C++ reference runs on the
host. The production counter allocation, source clock and I/O binding remain
unfinished, alongside waveform synthesis and game/rollback integration.
`data/tests/apu-model-summary.json` binds the counter reports, reference,
native executable and current build audit.

`src/apu_bus.S` adds source-timestamped counter reads/writes over a 52-byte
snapshot. `apu-bus-oracle` passes 9,108 operations and 286 batch replays,
including clock wrap and atomic rejection of invalid times/accesses. Twenty
selected `apu-bus-benchmark` paths pass. `audio-bus-oracle` connects the
translated audio routines to computed native status in a test fixture whose
timestamps come from original 6502 execution. All 2,337 calls, 8,007 device
events and 2,337 call snapshot replays pass; bindings are in
`data/tests/audio-bus-summary.json`. Production clock accounting,
device callback binding, waveform synthesis and playable-loop integration
remain open.
The counter-reference tests require host `g++`; their first run fetches the
checksum-pinned reference headers if they are absent from `data/`.

An alternative full-resident source-RAM backend now passes every source data
address, all 131,072 physical SPI read-routing addresses, and 1,156 complete-loop
comparisons including 81 captured passes. It includes native SRAM OAM publication
and direct PPU source-buffer reads. Thirty measured paths are compared with the
banked backend; selected ordinary passes use about 38% fewer AVR clocks.
Bindings and scope are in `data/tests/resident-state-summary.json`.
Use `resident-data-oracle`, `resident-ppu-oracle`, `resident-mainloop-oracle`
and `resident-mainloop-benchmark` through `make -C default`.
This allocation needs a replacement raster; it is not selected by the normal
static-room build. Source timing, audio and networking remain unfinished.

`src/nmi.S` translates original `$8066..$80A5` and `$92FE..$930B`, joining
OAM DMA, one video request, scroll/mask restoration, `$0C` and native audio
in source order. Its callable interrupt entry preserves every AVR register
and SREG. `src/source_devices.S` supplies the NMI's PPU side effects and
source-timestamped native APU counters with a 60-byte device context and a
256-byte external OAM publication. `make -C default nmi-oracle` compares
the enclosing original interrupt with AVR execution and snapshot replay.
All 3,914 original NMIs, 7,828 native calls and 43,617 ordered device boundaries
pass, alongside 380 device API cases and 18 injected error calls. Current
report and executable bindings are in `data/tests/nmi-summary.json`.
The fixture supplies source timestamps; native source-time accounting,
interrupt placement, waveform output and a compatible active raster remain
unfinished. This backend is not selected by the normal static-room build.

The requested SMB3/Zelda inline output stage is adapted in `src/apu_inline.S`:
two pulses, triangle and noise, with 24 bytes of caller-owned state and no SPI
traffic. All 82,688 comparisons with the original AVR mixer pass, including
2,584 replay batches. A sample step takes 130 clocks, or 136 with the previous
sample written to PWM. Native envelope control is in `src/apu_envelope.S`.
Its 283,140 original-Mesen comparisons and 2,213 replay batches pass; current
proof bindings are in `data/tests/inline-audio-summary.json`.
`src/apu_sweep.S`, `src/apu_triangle.S` and `src/apu_tone_bus.S` now bind
envelopes, pulse sweep and triangle linear control to the native frame counter
using source CPU timestamps. All 561,674 isolated control cases and 13,896
combined bus operations pass against the pinned original Mesen classes.
The extended NMI passes 3,914 original calls, 7,828 native calls and 43,617
device requests, plus 52 error calls across 26 active-music boundaries.
Its device state is 81 bytes, including a 73-byte counter/control context.
`src/apu_tone_controls.S` exports effective periods, duties, volumes and
triangle advancement without changing state; 13,896 queries and replay pass.
Current bindings are in `data/tests/tone-audio-summary.json`, generated by
`python3 tools/summarize_tone_audio.py`.
`src/apu_wave.S` adds source-clock timer/sequencer operations with retained
triangle phase/DAC and multiple noise shifts per interval. It uses 25 bytes
for all four voices. Its endpoint oracle and selected cycle observations are
under `data/tests/apu-wave/`; register/frame binding, filtered sample production
and scheduled raster output remain unfinished.
Native source-work timing and the active raster still need integration. The normal build remains
silent and the initialized rooms remain a static setup checkpoint.

The replacement renderer's native data path is now implemented separately in
`src/sparse_line.S`, `sparse_encode.S`, `sparse_palette.S` and `sparse_frame.S`.
It retains all background/sprite palette identities per cell, with no global
55-cell allocation limit, while leaving the full 2 KiB source image intact.
Two bounded SPI fields contain source palettes, palette maps, line offsets and
losslessly packed 2bpp/4bpp cells. The normal Makefile generates the encoding
tables under `data/sparse/` from deterministic conversion code alongside the
ROM-derived assets. Packing now replaces the composed pixel prefix in place,
reducing the line workspace from 378 to 278 bytes without changing field data.
These native producers still need an active scanout and
incremental rendering before game integration; full rebuilding is too slow
for gameplay cadence. Reports and native field archives are bound by
`python3 tools/summarize_sparse.py` in `data/tests/sparse-summary.json`.
The producer checks can be rerun with
`make -C default -f Makefile.sparse-producers test` after creating the reference
captures and current audio sizing baseline described in `PORTING.md`.

`videoModeSpySparse/` now has a separate pixel-kernel qualification fixture:
`make -C default -f Makefile.sparse-pixels test` checks packed SRAM rows against
uncropped DAC beam data with the full source-RAM image preserved. It repeats
one row per fixture; SPI field streaming, audio/UART and game integration are
unfinished. This target does not replace the normal executable.

`videoModeSpyPrefetch/` adds real SPI receives to the sync and porch slots of
that same pixel kernel. `make -C default -f Makefile.sparse-prefetch test`
checks seventeen received bytes per visible line while retaining the pixel
output and sync timing. The bytes currently go to a shadow buffer; a complete
packed game row requires 68–100 bytes. This remains a partial transfer test,
with full-field streaming, audio and game scheduling still unfinished.
`receiver`, `timing-probe` and `budget` targets check bounded block receives,
the failing 17-clock SPI spacing and the partial resident allocation. Source,
cartridge and report bindings are in `data/tests/sparse-prefetch-summary.json`.

`videoModeSpyPairs/` now qualifies the next data path: native SPI reads expand
packed BG/composite cells into two 128-byte pair-index rows, then the common
pixel kernel alternates those rows over 240 lines. The rows and metadata share
the producer's 278-byte workspace under exclusive phase ownership. All four
composite palette tables remain. `make -C default -f Makefile.pairs test`
checks the actual SPI-to-pixel path; `receiver` and `budget` check transfer
boundaries and partial resident sizing. These two rows are loaded before
scanout, so active field streaming and gameplay are still unfinished. Current
bindings are in `data/tests/pair-summary.json`.

Published fields now have a native 246-byte scanout cache containing compressed
row lengths, BG maps, source palette codes and control bytes. Validation rejects
bad metadata before changing the cache. The cached-color path builds its LUT
from that field's palette, preserving the picture when live PPU colors differ.
`make -C default -f Makefile.field-cache metadata test budget` checks metadata,
the native field-to-pixel path and partial sizing. The pixel fixture still
repeats two prepared rows; active streaming and gameplay remain unfinished.
Bindings are in `data/tests/field-cache-summary.json`.

## Generated outputs

Generated assets, analysis and reports live under `data/`; AVR intermediates
and distributables live under `default/`.

| Output | Purpose |
| --- | --- |
| `data/manifest.json` | ROM identity, source records and generated asset hashes |
| `data/source/` | Original header, PRG and CHR extraction |
| `data/analysis/prg.asm` | Complete reassemblable PRG, unresolved bytes retained |
| `data/analysis/coverage.json` | Reachability, tables, edges and I/O references |
| `data/title/` | ROM-decoded title records, NES pixels and native assets |
| `data/title/emulator/full-frame.png` | Actual AVR beam reconstructed into logical pixels |
| `data/metasprites/` | Original sprite records, command mappings and asset-oracle report |
| `data/SpyVsSpy.dat` | Intermediate payload concatenated inside the single UZE |
| `data/SpyVsSpy-build-report.json` | Package, flash, SRAM and extraction checks |
| `data/title/report.json` | Native title and optional original-NES comparison |
| `data/tests/compositor/` | Native composition, scanout, overflow and cycle-cost reports |
| `data/tests/fat/`, `data/tests/storage/` | Resident FAT/SD/SPI loading and integrity reports |
| `data/tests/ppu/` | Original CPU/PPU effects versus native video-update execution |
| `data/tests/graphics/`, `data/tests/source-data/` | Native graphics producers and coherent RAM/ROM data access |
| `data/tests/sprite-producers/`, `data/tests/map-sprites/` | Original/native player, item, map and submission-order checks |
| `data/tests/palettes/` | Original/native palette checks and `benchmark.json` execution costs |
| `data/tests/room-data/`, `data/tests/room-render/` | Native room state, palette, query and complete construction comparisons |
| `data/tests/interactions-*/`, `data/tests/interaction-captures/` | Native probes, initialization, transitions and captured-call comparisons |
| `data/world/`, `data/tests/world-items-*/`, `data/tests/world-item-captures/` | ROM item placement data, native state/render comparisons and observed setup calls |
| `data/setup/`, `data/tests/setup-*/` | ROM UI/map/intro records and native setup, HUD, map, timeout and captured-call comparisons |
| `data/menu/`, `data/tests/menu-*/` | ROM options/help/audio headers, native menu/control/flow checks and observed calls |
| `data/menu-screen/`, `data/tests/frontend/` | ROM-derived options pattern bank, conversion metadata and shipped front-end verification |
| `data/stream/`, `data/tests/stream-video/`, `data/tests/stream-background/`, `data/tests/stream-sprites/` | SPI raster tables, native background/OAM/palette production and complete beam checks |
| `data/reference-color/` | Independent 64-code RGB calibration, source palette readbacks and flat screenshots |
| `data/tests/oam-publish/`, `data/tests/fast-graphics/` | Buffered publication, wrapped menu/setup checks and cycle comparisons |
| `data/rooms/` | ROM-derived room metadata, records and original interaction-consumer checks |
| `data/raster256/` | Raster/bank test evidence and geometry reports |
| `data/transitions/`, `data/tests/transitions-*/` | ROM room-effect tables and native effect/room/floor comparisons |
| `data/status/`, `data/tests/status-sprites/` | Original HUD/overlay/exit records and native sprite-producer comparisons |
| `data/item-interactions/`, `data/tests/item-interactions-*/` | Original trap-action tables and native item/object/exit comparisons |
| `data/combat/`, `data/tests/combat-*/` | Original damage table and native combat comparisons/captured calls |
| `data/respawn/`, `data/tests/respawn-*/` | Original intervals and native individual-clock/death/respawn comparisons |
| `data/actions/`, `data/tests/action-engine-*/` | Original chains, scripts, records and native action/device-request comparisons |
| `data/time-expiry/`, `data/tests/time-expiry-*/` | Original captions, native expiry/stage effects and source-delay instruction observations |
| `data/ai/`, `data/tests/ai-*/` | Original computer-player tables, native decisions/navigation/movement comparisons and observed calls |
| `data/tests/` | 6502/AVR helper oracle vectors and reports |
| `data/reference/` | Isolated original-NES verification captures and trace |
| `data/reference-scheduler/` | Separate original NMI/service/wait captures and timing audit |
| `data/reference-interactions/` | Separate observed original probe/init/transition calls, without NMI interleaving |
| `data/reference-world-items/` | Separate observed original item setup calls, without NMI interleaving |
| `data/reference-setup/` | Separate observed map-cell/controller-edge calls with original X/Y and NMI filtering |
| `data/reference-menu/` | Options-control input pulses and observed menu/audio-control calls |

`make -C default raster256` builds `default/Spy256.uze`, an optional CHR atlas.
Left/right or Start selects one of ten RAM pages; the upper atlas shows the
first 128 ROM tiles. It uses a diagnostic grayscale palette. `title256` builds
the earlier title diagnostic under the separate name `SpyTitle.uze`.
Each diagnostic UZE also carries its payload and deploys as one file.

See `PORTING.md` for source boundaries, storage and rollback requirements.
`UZENET=1` currently fails explicitly because gameplay and networking are not
implemented. The finished game must offer local play and optional Uzenet.
