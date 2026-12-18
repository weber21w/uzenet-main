# Native port implementation notes

## Active GBC port

The user replaced the NES objective with replication of the supplied GBC game.
`resources/Spy vs Spy (USA).gbc` is a checked 1 MiB, 64-bank MBC5 image with no
cartridge RAM. Its SHA-256 is
`21dff6ecc8628075838e84f13977a1cc172e94188868e13ccca5a1e6f193920f`.
`tools/gbc_port.py` builds source-bank metadata and host reference captures;
`default/Makefile.gbc` owns this new pipeline. The active default Makefile
selects it. There is a native live-input locomotion slice; full gameplay
remains incomplete.

`make -C default raster-test` boots the original source, generates exact
Mode14 frame fixtures, builds an AVR-only picture diagnostic and checks the
physical beam. The current `data/gbc/mode14-raster/SpyGbcFrame.uze` uses 16,430
resident program bytes and is padded to 73,960 bytes including its 12,008-byte
dependency payload. Its own startup uploads the picture to SPI; no host memory
injection, SD sidecar or runtime flashing is required to display the picture.
It remains a static frame, with no native GBC game logic.

`make -C default compositor-test` adds a native moving-picture diagnostic.
`tools/gbc_scene.py` samples 64 consecutive original-ROM pictures, captures
their VRAM/OAM/palette inputs before the corresponding source display, and
independently reconstructs all 1,474,560 RGB pixels. Capturing memory after
the displayed frame instead would mix video epochs: source VBlank can have
already installed the following frame's OAM. The compiler checks the aligned
source epochs before producing native commands or expected pixel packets.

The compiler emits flipped native 4bpp sprite rows plus separate opacity
masks, stable native palette identities, canonical background records and
sparse background patches. Native color zero can be opaque, so the blitter
must not infer transparency from the converted color index. The sampled
color-identity conflict graph fits 16 stable slots without changing original
RGB identities. Other rooms are not established to fit this allocation.
Sprite provenance currently identifies source-executed VRAM bank/tile and
palette; compressed cartridge asset offsets remain unclassified.

`src/gbc_compositor.S` implements original first-ten OAM admission per line,
reverse OAM compositing, original BG/OBJ priority and byte-pair packed blits
for both even and odd destination positions. Canonical SPI tile records
carry 32 pixel bytes and eight original BG-nonzero masks. Its 53-slot RAM
cache publishes evicted tiles and reloads earlier composed pixels when
needed. It does not discard sprites at capacity. The publisher borrows
M14Test's calibrated `FlushRows`, changing its cache stride from 32 to 40;
upstream files remain untouched and are hash-bound with the generated copy.
Publication groups consecutive cached cells, and finalization visits only
resident slots. Source LCD-off/window/fine-scroll paths remain unimplemented
in this diagnostic and the compiler rejects unsupported source inputs.

The normal native test checks all 64 packed pictures, all 23,040 physical
beam pixels of its first picture, 63 consecutive moving updates at one per
476,840-clock field, zero missed rasters, SRAM stack guards and unchanged
flash. A separate three-slot cache build checks 65 updates, including the
artificial last-to-first trace teleport, with forced evictions. Its speed
is deliberately unqualified. The ordinary UZE holds the final source
picture rather than treating that teleport as consecutive original gameplay.
Reports live under `data/gbc/compositor-runtime/` and
`data/gbc/compositor-stress3/`; neither is native gameplay/TAS evidence.
The qualified trace peaks at 206,509 update clocks including interrupts,
36 occupied cache slots and zero deadline misses. Its executable uses
48,948 program bytes, including embedded diagnostic assets. Static internal
RAM is 3,697 bytes; stack guards retain 348 bytes of measured headroom.
The 213,253 clocks outside the continuous raster interval leave only a tight
margin after this renderer. These figures do not qualify future game logic.

The normal diagnostic embeds its small scene data for self-contained SPI
startup and appends it through packrom `dependency=`. Deploy only
`data/gbc/compositor-runtime/SpyGbcSprites.uze` with 128 KiB external SPI RAM.
Scene assets/canonical backgrounds occupy SPI addresses 0..41,375 and the
packed framebuffer occupies 73,728..85,247. These are diagnostic allocations,
not the final world/rollback memory requirement. Full-game assets will need
the permitted SD/payload streaming route while AVR code remains resident.
Further native SM83-to-AVR game routines and full source frame-state comparisons, broader
palette/room support, audio and Uzenet rollback remain open.

`make -C default live-test` builds and checks the live locomotion slice in
`data/gbc/live-runtime/SpyGbcInput.uze`. All runtime orchestration remains AVR
assembly. `src/gbc_game_logic.S` translates input edges (`00:07D5`), local
actor input routing (`00:3EBF`), idle/walk dispatcher tails (`01:4116`,
`01:4197`), animation setup/movement (`00:25D1`, `00:2760`, `00:27B0`,
`00:2977`) and graphics-animation progression (`00:20E5`, `00:2137`).
Source ROM bank/address cursors remain in the compact 64-byte actor records.
The native code interprets original animation records, not SM83 instructions.
Unsupported animation opcodes set an explicit fault flag.

`tools/gbc_logic_assets.py` executes the original routine bodies in the host
GBC emulator with isolated caller contexts. It checks all 256 held-input
combinations against four prior states, including the software-reset chord,
and produces actor vectors for both spies, opposing directions, facing flags,
signed coordinate wrap, movement and graphics countdowns. These qualify the
specified routine slices, not the missing dispatcher prefix or full WRAM.
`data/gbc/logic/source-report.json` and `data/gbc/logic-runtime/report.json`
bind source bytes, extracted tables, vectors and native verification.
The current native test passes 1,024 source input-edge vectors, 1,024 SNES
mapping vectors and 392 complete 64-byte actor-state comparisons. Mapping
vectors include ignored SNES X/Y/shoulder combinations.

`tools/gbc_live_assets.py` extracts the two starting-equipment metasprite sets
directly from cartridge tables: source graphics kinds 5 and 21, images 0..19.
It retains each metasprite, CHR and upload-map ROM offset. The white-spy upload
uses `00:2276`; the black-spy upload uses `00:21F4`, including its `$10` tile
offset before multiplication by 16. Both converted color identities and
original transparency survive packing. The current equipment uses eight shared
OBJ colors and 235 native patterns. Native BG indices 0..3 retain the source
two-bit pixel value; indices 4..11 hold the same OBJ colors in every palette
group. All eight original BG palettes remain available per cell, including
the distinct palettes for the two room views. Source CHR and HUD/item data
come from the checked original-ROM capture. Other equipment remains open.

`src/gbc_live_input.S` polls both controller states every native field and
adapts the original link-input slot to controller two for local play. SNES
A/B map to GBC A/B; D-pad, Start and Select keep their source meanings. Action
edges are exposed in `gbc_pending_actions`, and the reset chord is exposed as
`gbc_reset`; their frontend/gameplay handlers are pending. X/Y/shoulders are
ignored. The source demo actors' AI control types are replaced explicitly by
the two local input endpoints in the diagnostic seed.

The native field service runs at 60 Hz and publishes pictures on alternate
fields. The original sampled game resets `C0B0` at `00:0FD1` and waits at
`00:1066` until three VBlanks have elapsed; its VBlank routine increments
that counter. The native slice retains this source three-field actor-step
cadence. This is original game scheduling, not an additional performance
decimation. Remaining original per-field/world services are not implemented.

The live verifier compares both 64-byte actors with original routine execution
at each field boundary, checks 30 Hz publication, both physical controller
ports, source-art pixels for each presentation, the initial 144-line beam,
stack guards, unchanged flash and a single padded dependency-bearing UZE.
CUzeBox filters opposing physical D-pad inputs to Up/Left; the live test
accounts for that controller model, while isolated input/routine vectors
separately cover the original simultaneous-opposite combinations.
The current live run passes 432 fields and 216 presentations, with a maximum
188,944 combined work clocks and zero missed rasters. Both spies hit source
walls/furniture during the extended held-direction sequence. The native live
UZE has 38,280 resident program bytes, 3,842 statically allocated SRAM bytes,
203 bytes of measured stack headroom, and a 24,344-byte appended payload.
Its padded single-file size is 86,296 bytes. This measures the current
locomotion scene, not worst-case rooms, four visible spies or combat.

`src/gbc_rooms.S` translates room rectangle planes (`00:3419`/`343D`/`3457`),
table selection (`00:3511`/`3536`), layout indexing (`00:385C`/`3880`),
shared door nibbles (`00:38AF`/`38E1`) and room layers (`01:42BD`/`4342`).
The layer order is base property 0, room-record bytes 1..4, then down/up/left/
right door properties. Record byte 0 is metadata; item spawns and ambient audio
are separate work. The original special-property cycle (`00:3617`) and the
bottom view's attribute OR 4 are retained. Adjacent rooms share door nibbles
instead of maintaining independent copies of the same doorway.

`tools/gbc_rooms.py` extracts 123 properties with both alternates, deduplicated
to 134 rectangles (3,688 bytes), the original level-1 layout and the checked
scenario's six room records. `make -C default rooms-test` compares 72 complete
576-byte tile/attribute planes, 620 primitive CRC cases, 336 layout lookups and
42 door save/load contexts against actual original-ROM routine execution.
Reports are under `data/gbc/rooms/` and `data/gbc/rooms-runtime/`. Scenario records
are seeded from source execution; native new-game/random initialization is
not implemented.

`src/gbc_room_video.S` uses this backend to build both starting play areas.
Its cold workspace overlays the compositor cache, retaining captured HUD
columns while replacing both room maps with native results. Build conversion
keeps 512 BG tile entries at 16 bytes each; AVR expansion applies source bank,
flips and nonzero masks to make the canonical 40-byte SPI records. The live
test compares the entire startup map, all 14,400 canonical bytes, attributes,
and physical beam colors. No raster timing changes are needed for per-cell
palettes. The workspace is released before the sprite cache is initialized.
This startup path does not yet perform live destination-room publication.

The live SPI allocation is canonical backgrounds at 0..14,399, the glyph
dictionary at 14,400..23,807, source world/record state at 24,576..25,007, and
the packed framebuffer at 73,728..85,247. World/record storage is initialized
for future room jobs; it is not yet a live transition or rollback service.
Both the program and appended dependency contain their required startup data;
the only deployment file is the padded `SpyGbcInput.uze`.

`src/gbc_collision.S` now implements the original initial-room collision path:
tile-property lookup (`00:3924`, `01:46EB`), three foot probes (`01:455C`),
subpixel shapes (`01:4611`/`01:4680`) and rollback/idle animation
(`01:463B`/`01:469E`). Its predecoded flash cells preserve the source shape
nibble and horizontal mirror flag; the shapes include both mirrored slopes
and the source narrow ledges/corners. Walking collisions restore the original
16-bit previous coordinates, switch to the original idle animation and set
source facing bit 5. Source state 9 retains its different rollback behavior.

`make -C default collision-test` extracts the checked initial tile/attribute
maps and ROM bank 62 collision properties, recording every property ROM
offset. It verifies 288 source cell queries, all 640 subpixel/mirror cases for
the five shapes, 360 complete 64-byte source actor outcomes and 240 doorway
exit contracts. The report is `data/gbc/collision-runtime/report.json`.
The isolated original routine harness explicitly restores gameplay WRAM bank
1: the saved VBlank epoch may have the audio ISR's bank 7 selected. This
caller setup matters for the tile/attribute maps; it is not a new game rule.

The doorway predicate translates `01:4DA3` and the four boundary handlers.
Its tests stop original execution at the room-loader call, after the original
entrance coordinates and signed room-grid deltas have been assigned. The
native helper returns that contract without committing a scene change. A live
open-door exit sets `gbc_pending_exit` and an unsupported-transition fault
until the room loader is implemented. The two current rooms retain their
original closed-door flags; the live collision test checks that they produce
no transition requests.

Dynamic floor-object collision, shared-room contact, room loading, the
remaining dispatcher prefix, actions/combat, AI, timers/HUD updates, audio and
Uzenet rollback remain unfinished. The initial-room collision results do not
qualify full gameplay-frame equivalence. Do not present the live slice as a
completed playable game.

The frame report verifies 23,040 pixels at nine clocks each, all 144 visible
scanlines at 1,820 clocks, repeated 476,840-clock fields and unchanged executable
flash. Continuous raster entry-to-end takes 263,587 clocks, leaving 213,253
outside it before remaining kernel/input/audio/gameplay overhead. The selected
null-mixer profile uses a 141-clock return budget. A generated local copy of
the upstream Mode14 core changes its timer resume phase from 100 to 303 to
remove a measured 203-clock field drift. Both upstream and generated sources
are hash-bound in the report. The source engine checkout is unchanged.

All seven saved source pictures round-trip through packed 4bpp and local
palette selection to their original RGB identities. Their native raster
fixture uses the ordinary Uzebox DAC quantization. The 256 moving demo frames
contain 59 different displayed pictures, peak at 34 opaque OBJ tiles and have
up to 144 changed RGB cells between adjacent observations. RGB changes include
palette changes; they are not a required tile-upload count. Every sampled
saved picture constructively fits one 16-color local palette. Other rooms,
inputs, palette combinations and native compositor cost remain unqualified.

The engine reference is `/home/datastream/dev/uzebox-master/demos/M14Test`.
`data/gbc/mode14-engine.json` binds its exact scanout, span and SPI flush sources.
Its SPI path has a 160-pixel viewport, packed 4bpp framebuffer, per-cell palette
selection and reusable scratch tiles. The required C orchestration still needs
native AVR assembly translation. Existing LADX chainloading is excluded from
this port; all executable code must remain resident after launch.

The reference route boots the original ROM without injected state, waits through
the intro/title into its built-in demonstration, then observes 256 consecutive
frames. Capture files include both VRAM banks, OAM, all WRAM banks, source RGB
and emulator snapshots. Palette packing is a static representation feasibility
check, not native rendering or timing qualification. Opaque OBJ footprints use
original per-line admission, flips and tile transparency while conservatively
ignoring background occlusion. Neither these observations nor the NES timing
results establish a full-game GBC bound. Source code/data and compressed-asset
classification, native game logic and pixel/state comparisons remain open.

The incomplete NES background-patch prototype was saved under
`data/development/incremental-background/suspended-nes-prototype/` before the
active source was restored. `data/legacy-nes/SpyVsSpy.uze` retains the last
verified NES image. The following sections are historical NES implementation
notes, not current GBC status.

## Published development preview

The user-authorized 2026-12-16 preview is available at
<https://uzenet.us/downloads/spy-vs-spy-preview-20261216/>. It publishes the
existing `SpyRam13` as `SpyVsSpy.uze`, with current source, saved verification,
release notes and checksums. Download cards were added to both `/roms.html`
and `/downloads/`, preserving their existing entries and saving remote backups.
The official updater catalog and services were not changed.

The single UZE is 125,392 bytes: a 512-byte header, 61,440-byte padded resident
program area and 63,440-byte appended data payload. SHA-256:
`fc2f3378b4adcaec7a180831054bfed3ece80a61e29d7aed3d8d7807379c94b1`.
CRC, padding and payload equality were rechecked; affected live, source-work
and profiling reports were refreshed before collecting the release evidence.
All six public release assets were downloaded over HTTPS and checksum-verified;
both public cards were verified. Deployment and verification receipts are under
`data/publication/spy-vs-spy-preview-20261216/`.

This is an unfinished movement preview: two-field moving cadence, unsupported
source palette states, incomplete full-game/TAS qualification, no qualified
waveform audio, rollback networking or physical hardware. The newer RGB pixel
pipeline is in the source snapshot but is not linked into this executable.
The source archive excludes the original ROM/movie, SDK and generated asset
binaries. Runtime installation requires only `SpyVsSpy.uze`, not the archive
or any companion data file.

## Local development after the published preview

The local package is `default/SpyVsSpy.uze`, SHA-256
`74ea04c7d26c94461a1759c226dfed483987020aadcef005924f1a3d86cc5938`.
It uses 60,772 resident application bytes, leaving 668 bytes. The padded package
remains 125,392 bytes and requires only that UZE plus 128 KiB external SPI RAM.
The published uzenet.us preview remains unchanged.

Front-sprite rows now hold their left/right destination pointers in X/Y.
Only a missing cell invokes the allocator; transparent cells stay unallocated.
The general cropped/behind-background path retains its priority checks. The
last general-row pair no longer advances dead pointers. RAM background copies
use eight-byte groups, and the exact uniform ROM-tile prefix uses repeated
stores of its original byte. The generator derives that prefix from ROM tiles
and emits `data/ram13/solid-prefix.inc`; it currently covers IDs 64..68.

The normal sprite bank remains a direct 4,096-byte packed-2bpp atlas. Bank one
uses 2,048 low index bytes, 256 packed high-bit bytes and 432 exact two-byte row
patterns. Total resident CHR falls from 8,192 to 7,264 bytes without SPI reads or
additional RAM. The AVR decoder's output is checked against all 2,048 original
bank-one rows, including indices above 255. Sprite setup reuses T for the CHR
bank after admission; each next OAM record restores T to the original height
before loading short/tall masks. Vertical/horizontal flips and 8x16 sprites
remain subject to the original-pixel suite. Net program headroom rises by 604
bytes after the new renderer code.

`data/tests/ram13-summary.json` binds the package and verification. The extended
session observes 495 logical updates across 494 fields, with zero missed logic
slots and zero catch-up intervals. All 240 published pictures match original-ROM
pixels for their captured source epoch. Scanout stays enabled, publication
never overlaps the beam, and the stack guard is 93 bytes. Steady native game
work is 47,072..47,078 exclusive clocks. Source-state regression covers128 work
passes including eight original internal-NMI yields. User TAS captures and
full-game qualification remain pending.

Consistent 30 fps rendering is still unqualified. The239 publication intervals
are:236 two-field, two four-field and one14-field interval. There are16
incremental clock jobs and two full background jobs (including startup). The
strict `ram13-cadence-test` requires both deadlines and fails on rendering.
The same scripted input's first120 publications now have three cadence misses,
down from five before the row-pointer/copy changes (and14 before the earlier
clock/scheduling work). General world changes still visit
every visible cell; some heavier sprite publications must defer. Incremental
world updates and lower warm preparation/publication costs remain necessary.
A broader publication window was tested and rejected after one late/catch-up
logic pair. The final window restored zero missed slots in the extended run.
Do not infer a worst-case or full-game bound from this session.

The background trace in `data/development/render-jobs/job-nt.log` identified
later clock updates as two changed visible cells (source rows 3/16, column 28).
Clock-only writes now take the bounded path described below. The larger change
at source frame 144 also replaces six door cells; it still invokes the full
builder. A generic incremental path must reclaim unused RAM patterns rather
than retaining old slots indefinitely and eventually reporting false capacity
failures.

The renderer now runs as a cooperative job:

- Phase 0 starts preparation on an even logical tick. Background construction
  services two cropped source tile rows at a time. Its 384-byte work area is
  saved at SPI `$19000`, with r2..r17 at `$19180`, before phase 1 yields. The game
  cache is restored before returning to native logic. Dirty NT/control/mask
  changes cancel the partial build and restart it against the new scene.
- At the completed-background boundary, palette and OAM are captured together.
  OAM stays at `$18500`; exact first-eight admission masks stay at `$19100`.
  Phase 2 waits for an eligible publication field. Phase 3 represents an exactly
  retained picture. Phase 4 records publication before the current NMI, allowing
  the public presentation marker to remain after the logic boundary.
- The public blitter uses a 48-byte stack buffer for eight frozen OAM records
  and their masks. It never borrows the live game cache. The background map is
  an exact 29x24 cropped native prefix with a guard per row, copied in one SPI
  burst. Native palette conversion is reused only when source colors, grayscale,
  used identities and the guarded room-band alias remain compatible.
- Destructive publication starts before NMI work, only on the first two
  post-visible HSYNC pulses (27/26 for this fixed 196-line configuration).
  A warm job with no background/palette copy may also use pulses25/24 when
  the pending NMI is bounded: no PPU request, or cached increment1 attributes
  selected by the original request priority. Lower-priority queued work stays
  pending; palette/enable/disable requests and increment32 keep the fresh
  window. Missing the applicable window leaves the picture queued. The game
  update still runs; rendering does not force a late/catch-up logic pair.

`spy_frame_logic_done` counts every original frame/NMI service, and
`spy_frame_published` counts completed pictures. Both controllers are sampled
on each logical tick. The raster field counter runs after restarting its timer,
so it adds no sync/pixel displacement. The live test injects input by logical
tick, independently of how long a picture job takes. Pixel comparison uses
`spy_r13_job_snapshot`'s immutable source epoch rather than newer game state.

The production graph shares renderer entry/leave code and keeps the native
source zero-page context in r15:r14 across SCALLs. These transformations retain
original source address references and are checked by the source-state oracle.
The NMI also remembers a verified `$0120..$015F` attribute publication. Scalar
and burst writes to either side invalidate it, including SDK bank aliases and
17-bit wrap. A valid repeat still advances the original PPU cursor to `$2400`.
Twenty-two original-ROM sequences check both retained and invalidated paths.

Clock-only NT changes use dirty value2. Scalar writes qualify only when old
and new values are original numeric glyphs `$30..$39`, and their destinations
are `$2079/$207B/$207C` or `$2219/$221B/$221C`. All other changed NT writes use
value1, which dominates later clock writes. SDK bank aliases and bursts crossing
into the NT cache are covered. A partial full-build job still restarts on any
new dirty write; it cannot consume a clock patch over a partly rebuilt scene.

The generator places all ten exact bank1 glyphs (CHR304..313, ROM file offsets
37648..37792) at contiguous native ROM IDs237..246. Three existing digit slots
receive the most frequent displaced patterns; seven rare patterns retain the
lossless RAM fallback. Runtime preparation additionally checks the current
native map cells, BG enable, bank1, first NT and the usual palette constraints.
The glyphs use only source colors0/2, so numeric replacement preserves the used
background identity set and the band-alias guard. Failed guards use the full
builder. Six immutable native IDs use `$19180` after the full-build register
context's lifetime ends. Publication patches the six restored native map cells
before making new sprite restore descriptors. It allocates no RAM patterns.
The SPI full background map remains the last full-build snapshot; incremental
jobs do not read it, and a later full builder replaces every row.

The component suite now checks177 rendered cases, including ten ordinary and
ten crowded clock replacements, two defensive fallback cases, unchanged RAM
prefixes, the original captured peak and exact196-line output. NT invalidation
has366 cases. The28 attribute sequences include original priority with lower
requests pending, increment32 scalar publication and increment1 revalidation.
The previously captured peak now needs10 background plus50 sprite RAM tiles,
with seven ROM HUD cells, leaving four RAM slots free in that case.

The HUD eligibility check now counts other records intersecting each HUD band
instead of rejecting every sprite on those rows. Four unique original HUD
records plus at most four competitors guarantee original first-eight admission
regardless of OAM ordering. Every competitor must stay outside the HUD rectangle
(x24..55); exact HUD-Y nonfixed records remain conservatively rejected. Counts
include offscreen and transparent records because they still consume source
admission slots. The 1,682 direct geometry checks cover every X/Y boundary,
competitor counts, OAM ordering and duplicate HUD records. Accepted cases also
have their source admission and nonoverlap proved independently on the host.

`data/analysis/attack-tile-demand/report.json` sweeps all 64 tile phases for
original weapon/action poses and replays four constructed cold/warm pictures
through the AVR renderer. Separated misaligned knife attacks now allocate 51
RAM tiles (formerly 58); paired action-24 effects allocate 63 (formerly 70 and
rejected). Both retain seven exact ROM HUD cells. All four pictures match all
43,904 original-ROM display pixels. This is a capacity stress test, not a
whole-game maximum or proof that both poses naturally occur together.

The warm knife publication falls from 86,932 to 82,882 CPU clocks; the larger
effect falls from 125,287 to 119,122. Captured-peak publication falls from 99,339
to 93,641 (5.7%); its clock-patch component falls from 114,455 to 108,757.
These component measurements exclude raster/interrupt overhead and
do not qualify frame deadlines. The effect nearly consumes the entire 125,891
clock non-visible interval before that overhead or other scheduled work, so
its atomic publication remains a timing blocker even though it now fits RAM.
The synthetic bank-one component rises by 2,565 publication clocks because of
row decoding. It passes exact pixels, but its worst-case deadline remains
unqualified. Full bank-zero gameplay and general world timing still need more
work; these changes do not establish consistent 30 fps rendering.

Native fixed-ZP calls whose arithmetic flags are dead become two LDIs. A
preceding AVR skip or an internal target prevents that substitution. X retains
its exact address. The shared source entries also omit saves of the fixed
r15:r14 pair; the builder audits the complete native game graph for context
writes, allowing only the interrupt's original full-register restore. The
source-ROM regression now covers128 work passes and eight internal NMI yields.
These transformations preserve the general explicit-context ABI in other builds.

Background identity masks use a lossless191-byte index and21 two-byte values,
233 resident bytes instead of382. The complete expanded mask file remains a
build intermediate. Original pixels, palette identities and tile capacity are
unchanged by this compression. The measured steady game pass is about47,100
exclusive clocks, down from50,897 before this development pass.

Source sprite publication now alternates physical SPI pages 2/3. Logical source
$0200 remains the complete published page. Logical $0300 retains the newly
written record prefix and the published attributes with $F0 Y values in its
unwritten tail. Known complete record writes extend that prefix. Shrinking
lists repair only the exposed tail; scalar/unknown overlapping writes first
materialize the complete staging view. Arbitrary bursts retain SDK register
semantics, bank aliases and 17-bit wrap behavior. The renderer, retention check
and nonstandard DMA path map the current published backing page. Neither OAM
page is excluded from the original-ROM state comparison: the host reconstructs
the logical views from physical storage and the three runtime metadata bytes.
The isolated test also reads all 512 logical OAM bytes through AVR scalar reads
on every publication, independently checking that reconstruction.

The action-frame regression from logical frame 183 checks crowded exact
first-eight admission. The cooperative build uses its saved WORK for count
scratch before queuing immutable masks, so no displayed RAM tile or restore
record is borrowed. Component tests cover the streamed blitter in 153 rendered
cases, including all clipping positions, flips, both sprite heights, admission,
palette rejection, capacity bounds, the captured peak and the 196-line beam.
The earlier non-job scratch variants remain available as component references.

The new backend removes the steady copy/hide transport: a constant-size native
sprite list publishes by metadata exchange. `src/frame_oam.S` keeps source
$9085 semantics; all source sprite scratch/count effects remain in the native
producers. Eight-byte ROM copy groups and a counted RAM copy loop in the blitter trade a small loop cost
for resident code space. SPI RAM remains 128 KiB and no executable overlay or
program-flash write is introduced. The package remains one padded UZE.


The local build adds a production scanline palette switch and guarded ROM HUD
overlays. It is newer than the frozen preview linked above. At source movie
frame 7,877 the former renderer rejected the palette; the unrestricted RAM
allocation also needed 71 tiles. This state now renders with status zero and
exact source pixels: 10 background RAM tiles, 50 sprite RAM tiles and seven ROM
HUD descriptors. This remains an experimental allocation, not an accepted final
64-tile fidelity cap.

`spy_r13_check_bg_key` records visible uses of background palette 0/1 color three
in the opposite room band. Differing source values are accepted only without
that conflict. Native identity 3 is then reserved against sprite allocation.
The renderer stages both DAC values; blank-time publication makes them live.
The raster writes the 15 identity-3 lookup entries at field entry and after
visible row 95, using compensated waits. CALL-inclusive setters take 42 and 40
clocks. The pixel period remains six clocks and line cadence remains 1,820.
Equal source values use the final native identity mapping, including possible
sprite reuse of an unused background identity. Opposite-band synthetic cases
exercise the rejection guard. Arbitrary background palette combinations still
need lossless support; this does not integrate the experimental RGB renderer.

The Makefile generator replaces ROM atlas IDs 247..254 with the original eight
HUD patterns from CHR and source records `$EF01/$EF12`. Removed background
catalog patterns use the normal exact RAM expansion fallback. The generator
records source file offsets, all output hashes and eligibility rules in
`data/ram13/manifest.json`. Runtime validation checks short sprites, bank zero,
the eight unique records, bounded competitors outside HUD pixels, exact available
font/white colors, and a uniform source-zero backdrop per cell. Rejected cells
remain ordinary RAM composites. Original admission runs before ROM descriptors
are emitted; unrelated crowded rows do not disable this path.

Three-byte restore records are now typed. RAM records retain `[address, BG ID]`;
ROM records tag the address high byte with bit 7 and the original HUD slot in
bits 4..6, and carry the ROM ID. Eight bytes retain their original BG IDs.
`spy_r13_install` remains exactly 1,230 clocks including CALL/RET for all record
types and counts. Restore-table length includes both types; RAM allocation and
BG lookup offsets exclude ROM descriptors. The common prebuilt palette-pair
copy path was removed to fit resident flash; the exhaustive general converter
remains. `tools/ram13_pixels.py` independently decodes typed records and band
colors for the component and live source-pixel checks.

Allocation checks both the 64-entry restore table and the 64-tile pool before
writing a descriptor. A dedicated overflow case reaches 64 descriptors while
only 56 RAM tiles are allocated, proving the new ROM records cannot overrun
the table. Background preparation visits/publishes only source columns 2..29,
matching the accepted crop and avoiding an invisible blank RAM allocation.

Cold background construction also keeps all 64 two-byte source keys in
`WORK+104..231`. Source tile rows use `WORK+64..95`, attributes `+96..103`,
conversion/dedup buffers `+256..319`, and map output `+322..349`; the key table
does not overlap them. This memory is already borrowed during cold preparation
and is overwritten only by the later palette/OAM reload. Linear key comparisons
now use internal loads; SPI key reads/writes are removed. Pattern deduplication
and pixel generation remain unchanged. A 64-pattern original-CHR fixture fills
the entire table, repeats its keys, and checks every resulting source pixel.
For the original movie-frame 7,877 snapshot, cropping invisible preparation
reduces the cold renderer from 626,150 to 578,572 clocks; the internal key table
reduces it further to 429,738. Publication is 105,017 clocks, including 63,779
sprite-blit clocks. These component measurements exclude physical raster and
game logic; they do not qualify a 60fps gameplay deadline.

The frame scheduler's controller sample now reads `joypad*_status_lo+1` for the
second SNES byte. The SDK's `joypad*_status_hi` is a separate extension word,
so the former reads lost SNES A. The live check records both source pad bytes
and requires A, B and Start to reach both players during its input sequence.

The native data-access core now shares RAM address decoding with tail dispatch
to loads/stores, avoiding the former pointer-return/status-dispatch sequence.
The low source-address byte is unchanged by the SDK and locally preserved ROM
miss path; only the mirrored high byte needs an outer stack save. Unmirrored
zero-page reads/writes use the existing native base directly. The new
`data-test` target checks the actual `frame_state.S` implementation at all
65,536 source addresses, including mirrors, I/O rejection and ignored ROM
writes, with canonical writeback and immutable asset comparisons.

The RAM13 lookup generator keeps the original six-byte collision boundary
table (`$DAA6`, file offset `$5AB6`) and its original native LPM instructions
resident. Animation/timer windows retain their existing SPI representation.
This removes four scalar PRG SPI reads from the measured game pass; its native
CPU cost falls from 62,982 to 61,820 clocks, excluding raster/platform work.
The generator still checks every retained byte against the original ROM.

Front sprite palette tables now use unused byte codes as side/color tags:
226..240 replace the left pixel, 241..255 replace the right. Opaque entries
remain final raster codes 0..224. This makes their draw-path test one threshold
comparison. Tags are decoded before blending and never enter RAM tiles.
Behind-background entries retain their canonical pair format. Exhaustive
20,250 merge and 6,814 palette-table cases check all 15 native colors, including
opaque native color zero. Measured moving sprite CPU cost falls from 63,178 to
62,979; peak blit cost falls from 63,779 to 63,258. The peak complete cold
renderer is now 429,217 clocks with 104,496-clock publication. These are modest
CPU savings; sustained one-field moving output is not achieved.

The work oracle previously rejected the first HUD timer refresh because its
wait adapter applied only `$930C`. `tools/frame_work_oracle.py` now executes
the complete original `$8066` NMI at explicit frame waits, preserving the outer
source call stack. The 64-pass test checks both work-pass ends and each nested
frame publication against independent original-ROM CPU/video effects. It
supplies zero APU-status input, without claiming device-counter/waveform or
original interrupt-phase equivalence. TAS frame alignment remains separate.

The live test target now exercises 120 publications with both controllers rather
than the former twelve-publication movement smoke test. This is not TAS replay
qualification. Motion still generally takes two physical fields, and some
changed/background frames take longer. The game starts in two-human mode;
title/options, restart on natural return, waveform audio, rollback networking
and physical hardware qualification remain open. The following measurements
describe earlier iterations unless explicitly refreshed in the bound summary.

## Native Mode 13 sprite pipeline (latest candidate)

`make -C default ram13` builds `SpyRam13.uze`; `make -C default ram13-test`
checks the build, strict live deadlines and beam, original-ROM component pixels,
original-ROM work-pass semantics, and the bound `data/tests/ram13-summary.json`.
Deployment requires only this UZE renamed `SpyVsSpy.uze`, with 128 KiB SPI RAM.
The top-level default now selects this build and copies it to `SpyVsSpy.uze`;
`make -C default checkpoint` keeps the earlier title/static-room diagnostic
and its verification. Legacy frontend/oracle targets explicitly use that
checkpoint. The program is 61,306 bytes, leaving 134 application flash bytes. The padded UZE
is 125,392 bytes with the original concatenated payload at `$F200`. Further
resident-code savings are required for the remaining audio/network features.

The latest user authorization permits 240x196 or 224x196 with no scaling. This
candidate uses 224x196: original x16..239, y16..111 then y120..215, followed by four
black lines. `FIRST_RENDER_LINE=32` and 192 active pixel-pipeline lines preserve
six-clock pixels and 1820-clock lines. Black padding uses normal kernel sync
instead of spending four additional lines inside the pixel pipeline. The
physical field remains 476,840 clocks.

`src/ram13_sprites.S` implements the Mode 13 restore/copy/blit workflow directly
in AVR assembly. `videoModeSpyRam13/scanout.S` uses the calibrated mixed ROM/RAM
pixel pipeline with constant-time restore installation and background restoration
at field end. It never owns SPI. The stock C sprite engine is not linked.
The former per-cell renderer, SPI coverage flags, row-blit staging, damage lists,
retired-tile allocator and SPI CHR-row fetcher are absent from this candidate.

| Internal SRAM | Use |
| --- | --- |
| `$0100..$08FF` | 64 RAM tiles, 32 encoded color-pair bytes each |
| `$0900..$09E1` | DAC pair lookup entries 0..225 |
| `$09E2..$09FD` | 28 renderer scratch bytes / game metasprite batch, unreachable by valid encoded pixels |
| `$09FE..$09FF` | Black guard DAC pair |
| `$0A00..$0CD4` | 29x25 tile map, including guard columns and black padding row |
| `$0CD8..$0D97` | 64 persistent three-byte Mode 13 restore records |
| `$0D98..$0D99` | Saved sprite control and page-4 presentation transfer length |
| `$0D9C..$0EDB` | 320 source hot bytes borrowed for OAM and short-sprite masks |
| `$0EDC..$0F1B` | 64 source hot bytes, borrowed only for cold preparation/tall masks |
| `$0F1C..$0F3B` | 32 source page-7 bytes, always resident during rendering |
| `$0F3C..$0F77` | 60-byte source device context, never borrowed |
| `$0F7C..$0FE9` | Native BSS, including sprite palette, restore count, OAM extents, overlay retention, preflight result and room-index cache |

The renderer saves only the source hot bytes it borrows for a changed picture.
OAM occupies the first 256 bytes. Low sprite-row admission masks occupy the next
64; only tall sprites use the following 64 for high masks. Direct blit scratch
and palette-pair conversion use the 28 unreachable LUT entries instead of source
page 7. Valid tile bytes are 0..224 or the black guard 254, checked during asset
generation and after native rendering. Their two DAC lookups cannot touch those
scratch slots. Restore records stay
outside this cache, so source reload cannot destroy the displayed picture.
Both CHR banks (8 KiB total) are extracted into resident flash after lossless
bit interleaving: four 2bpp pixels per byte, two bytes per row, 16 bytes per
tile. The build checks reconstruction of every original pixel. The raster
output remains 4bpp. Palette pairs are cached per consecutive sprite palette, tile pointers across rows of a
sprite, and CHR base addresses once per sprite. Fully opaque front pairs
are encoded once per palette/priority combination and stored directly; only
partial pairs and behind-BG sprites use the general merge path. Front sprites
also skip the unused original-background pointer calculation.
Interior front-sprite rows test crop/priority once, then use a specialized pair
writer. Other rows retain the clipping/behind-background path. The destination
cache distinguishes first-column lookup, ready pointer and second-column lookup,
avoiding repeated column arithmetic on cache hits. Wrapped left-edge coordinates
still select the correct visible column.
Front partial pairs now branch on their original 2bpp pair code: `$01..$03`
replace only the left pixel, and `$04/$08/$0C` only the right. Opaque pairs have
already taken the direct-store path. This avoids the general mask-table lookup
and behind-background branches while retaining all 15 color identities.
The general priority path remains for behind-background sprites. A separate
native fixture checks all 225 old encoded pairs, all 15 replacement colors,
and all six one-pixel source codes, totaling 20,250 independent pixel-merging
comparisons. It is part of `make -C default ram13-test` as `alpha-test`.

After admission, the control/mask registers become a rolling source CHR pointer.
The original control byte stays in spare restore-table padding `$0D98` for
the next sprite setup. Vertical flip starts at row 7 or 15 and decrements the
pointer; other sprites increment it. Masked rows still advance the pointer,
including top clipping and the removed separator. Packed 8x16 halves remain
adjacent, so no per-row bank/tile address reconstruction is needed. Nine extra
cases cover tall sprites at source Y 7/107/207 with vertical and combined flips.
The pair writer has separate aligned/unaligned paths, preserves source transparency, behind-BG
priority, flips, bank selection and 8x16 layout, and rejects tile exhaustion
explicitly before an invalid destination write.

A conservative eight-line-band admission prepass executes while the old picture
repeats. It counts the 24 bands retained by presentation. If each has at most
eight intersecting OAM records, all retained original scanlines are unrestricted;
geometry lookup tables select retained rows.
Crowded bands use exact per-original-scanline first-eight counting during blank.
X coordinates and transparent pixels never alter source admission. Sprites draw
in reverse OAM order so earlier records retain priority. Source canonical CPU
OAM and all gameplay coordinates remain unchanged by presentation cropping.

Background/asset preparation runs before a fresh end-of-visible-field wait;
then destructive RAM blits execute during blank. The prior records reattach RAM
composites on every repeated field and restore BG IDs afterward, following Mode
13's producer/raster contract. Unchanged OAM/background/palette skips destructive
composition and retains the picture. `src/ram13_retain.S` compares source
OAM/palette with two stack buffers before borrowing game memory, so successful retention needs
no 416-byte cache commit/load. The resident working set remains authoritative
and snapshots must merge it with cold SPI state, as the work-pass oracle does.
Background map rows are written in batches to SPI during preparation; SPI is not used for sprite pixels.

When preflight finds changed OAM after verifying the exact background/control/
mask/palette, it sets a one-use result for `spy_r13_render_preflight`. The
scheduler calls that entry immediately after committing native RAM, with no
source execution or PPU writes between the two operations. It reads new OAM,
updates the previous-OAM snapshot and composes sprites using the existing
palette conversion. This removes five duplicate SPI reads and one duplicate
write in the measured moving renderer (nine/two bursts become four/one).
SPI primitive work within that update falls from 20,813 to 17,150 clocks;
the released time currently becomes waiting for the same fresh blank, so the
moving publication interval is unchanged. The ordinary `spy_m13_render` entry
always clears the result and performs its own validation. Invalid geometry,
background changes and palette changes also take the normal path. Eight new
component cases check moving reuse, palette/mask changes, subsequent reuse,
and an intervening palette write followed by an ordinary call that must discard
the stale result. All compare independently computed original-ROM pixels.

The current strict 12-publication live sequence has **zero publication/scanout
overlaps**, both-player movement/release, exact original-ROM pixels, continuous
physical fields and a 97-byte minimum stack guard. Component checks cover 149
scenes/edge cases plus safe exhaustion, including both pattern banks, 8x16,
first-eight/ninth-sprite exposure, flips, clipping, priority and grayscale. Twelve
post-initialization native work passes compare original RAM/video/continuations.

**Sustained 60fps during movement remains open.** The measured sequence now
updates steady unchanged pictures every physical field (about 16.65 ms) and
moving pictures every two fields (about 33 ms), compared with about 33/50 ms
previously. Publication timestamps can vary slightly inside a field; the live
report records physical fields consumed as well as elapsed clocks. One-field
cadence on retained pictures is not full-game or TAS qualification.

Profiling found roughly 60% of the prior normal game pass in generic source
state/ROM access plus SPI primitives. Warm game work fell from about 95,000 to
74,754, then 69,199 and 66,735 foreground clocks. `frame_state.S` retains original `$9780..$987F` in
flash in addition to `$C080..$C13F` and `$DBE0..$DBFF` (480 bytes total).
`generate_frame_graphics.py` prefetches up to four original four-byte ROM
metasprite records in one SPI burst and reorders them into staging. The read
length is clamped to the remaining source OAM capacity, including one-, two-
and three-record tails. Reading unused ROM bytes after an early terminator has
no source-state effects: the source pointer/count advance only for emitted
records. Initial pointer < `$FF00` and at most `64-count` records bound the
entire read to PRG, even at `$FEFF`. RAM/self-aliasing pointers
and source counts outside 0..63 retain the general path. ROM-end cases verify
the burst boundary, and source addresses/scratch effects are unchanged.

The `$9085` frame path copies at most eight staged OAM records per burst,
then clears their Y fields in RAM and writes staging back as one burst.
Three native bytes track the staging write extent, the previous last non-`$F0`
published Y record, and validity. After a complete publication, the pages have
identical non-Y bytes and staging Ys are all `$F0`. The next copy only needs the
prefix through the maximum of the two extents; the equal suffix is unchanged
by the original full copy. All source-page `$03` byte/burst writes update the
extent. Writes touching published page `$02`, including bulk restores starting
below it, invalidate the invariant and force a full 64-record copy. Initial
state is invalid. Scanning actual staged Ys gives the next erase extent, so
shrinking and empty lists preserve every source byte without retaining 64 as
a permanent high-water mark. These three bytes are cache metadata, not source
game state; any future state restore must use the tracked write path or
explicitly invalidate them.
The scheduler has no asynchronous source consumer inside this publication;
frame-end `$0200/$0300` bytes and `$7B` effects match the original routine.
The non-frame reference implementation retains its original publication order.
`$9416` attribute requests with increment=1 use two 32-byte source/PPU comparisons
and write only changed blocks. Increment=32 keeps the general mirrored path.
Source request priority, effective mask, cursor, and all other effects remain
checked against original `$930C` execution.

The transfer changes pass 864 PPU cases, 532 independent OAM-publication cases,
489 consecutive publications and 1,026 sprite-submission cases. Consecutive
tests drive actual production write wrappers, then compare canonical source
RAM outside the original CPU stack and the callee-saved ABI against `$9085`.
They cover grow/shrink/empty lists, every byte of a partial sprite record,
cross-page bursts, external published-page writes and randomized sequences.
Host-injected independent oracle cases explicitly invalidate native metadata.

The representative `captured-after-a` sprite blit is 74,454 clocks, down from
78,455 before the partial-pair and rolling-pointer changes. The live moving
update at index 5 spends 80,509 clocks in sprite composition, down from 84,897;
`profile_frame_update.py --ram13 --index 5` reproduces this measurement. The
Makefile profile target runs both native game and moving-update profiles, and
the evidence summary binds them. These savings do not yet change moving-frame
cadence: full sprite recomposition and state/ROM transport still exceed the
available foreground time for sustained one-field updates.

The 480-byte source-ROM tables and 528-byte admission/reverse/pair-mask tables
now occupy 1,008 bytes of previously padded flash below the fixed `$0900`
background atlas. Tile addresses and raster timing are unchanged. This recovers
space for the native optimizations while keeping all executable code resident.
Before/after packages and timing reports for this pass are retained under
`data/tests/ram13-oam-optimization/`.

`make -C default -f Makefile.ram13 palette-audit` evaluates original room draws
in both viewports (394 views), plus displayed colors in six original gameplay
captures. The bound report is `data/analysis/band-palettes.json`. Of the room
views, 320 require five background colors, including five on a single scanline;
these remain five distinct Uzebox DAC values. Four colors with vertical-only
palette changes cannot preserve those views. Captured gameplay uses at most
seven displayed colors per band, including admitted sprites. The conservative
union with all four source sprite palettes reaches nine colors; this does not
prove those colors coexist in legal gameplay, and eight colors per band are
not yet full-game qualified.

The stock Mode 13 default eight-color pixel format permits simple bit masks
for partial-pixel merging. Its extended 15-color encoding requires decoding
and re-encoding partial pairs, as the current candidate does. A palette switch
between play areas could allow the cheaper format without changing colors in
the captured scenes. The background catalog and sprite encoding would need to
use the same per-band identities, and uncommon scenes still need lossless
handling. No split-palette runtime or color reduction has been introduced.
Preflight optimization packages and profiles are retained separately under
`data/tests/ram13-preflight-optimization/`.

The palette audit now adds a challenge using original metasprite records 60
(`$BBE9`) and 83 (`$BD88`) over the original `captured-after-a` scene. Original
admission, transparency and priority produce nine colors in the upper viewport,
with at most six on an individual scanline. All nine remain distinct DAC colors.
This challenges the renderer's input contract; full-game reachability of the
constructed placements is not established. The same input is checked by the
native pixel oracle as `nine-colors-one-viewport`, so it cannot silently lose
colors during future eight-color work. The source CPU/PPU probe bytes are under
`data/analysis/`; the supplied captures are unchanged.

The audit's greedy tile-aligned plan uses source Y 16..55 and 56..111 as two
eight-color regions for that viewport. This establishes that finer palette
regions can represent this challenge, not that the native split raster or
palette-update scheduling has been implemented. A general eight-color path
still needs region-aware tile/sprite identities and lossless handling of
other color combinations. Current production remains on the 15-color raster.
This pass's before/after packages and profiles are under
`data/tests/ram13-alpha-optimization/`.

The current incremental step retains the fixed overlays from original `$EF01`
and `$EF12`, emitted by `$EF23` at x24 and source y16/y120. Their tile/attribute
fingerprints are extracted during the Makefile build into
`data/ram13/hud-match.bin`; the manifest records original CPU/file offsets.
The 16-byte table fills previously unused low flash padding. No artwork is
substituted or baked from captures.

`spy_r13_hud_prepare` scans the current OAM without extra SPI reads. It requires
all eight exact overlay records and rejects any nonmatching sprite touching
their eight-line row bands, all tall sprites and crowded admission. It also
requires the preceding image to have passed those source checks, unchanged
background/palette/control/mask, and the first eight restore descriptors to
address the exact overlay cells in their expected allocation order. Only then
does the sprite producer keep those descriptors/RAM tiles and skip the matching
overlay sprites. Other sprites allocate after the retained prefix normally.
The fixed overlays do not overlap each other; unrestricted admission and the
row exclusion ensure source priority cannot change their pixels. Raster install
and restoration code and timing are unchanged.

Component sequences verify repeated movement with the overlay bytes preserved,
changed overlay tiles, missing/restored records, overlapping row bands, crowded
off-screen admission, palette changes and a reordered OAM layout whose restore
prefix must be rejected. The live moving profile retains eight tiles and drops
sprite work from 80,509 to 65,706 clocks, including eligibility preparation.
Cold `captured-after-a` drawing costs 74,686 clocks (74,454 before the extra
checks); the saving is in qualifying warm changed frames. Steady moving output
still needs two physical fields. Original game work is unchanged by retention;
the separate ROM prefetch optimization reduces its warm cost to 66,735 clocks.

`NULL_MIXER_COMPACT_WAIT=1` uses the SDK's cycle-equivalent loop waits to recover
flash space. The first delay remains 63 clocks (previous MOV plus 62 NOPs), the
second 62, and sync edges/field timing remain checked. Audio is still the null
mixer. Current before/after packages and reports are under
`data/tests/ram13-hud-retention/`.

Presentation cache save/resume now has a separate API from full checkpoints.
An immediately completed warm preflight with 8x8 sprites lends only 320 bytes;
cold background preparation or tall sprites lend 384. Page 7 remains resident
in all cases. The page-4 upper half remains authoritative in native RAM on warm
short-sprite frames and must not be reloaded from its older SPI snapshot.
Full `spy_state_commit`/`spy_state_load` still synchronize all 416 hot bytes.
The 8x8 path never writes high admission masks; T retains sprite height through
the foreground blit and the raster ISR preserves SREG. A fixture checks all
256 control values with and without warm preflight (512 round trips), every
canonical CPU byte after each save, resident sentinels, the device context and
callee-saved registers, plus eight full checkpoint round trips. Renderer cases
also guard page 7 and the qualifying page-4 region against writes.

The original room-query index `$057E` now has a two-byte internal cache (value
and validity). Byte writes, including SDK bank aliases, update it and still
write canonical SPI. All bulk writes and full loads invalidate it, including
bursts that cross a physical bank boundary or wrap RAM. Cached reads obey the
SDK register ABI. A separate fixture checks 308 reads across byte/burst writes,
aliases and state-valid transitions. A run of 32 reads after a write incurs no
physical SPI reads. The measured normal game pass likewise removes all 30
physical reads of `$057E`, reducing warm game work from 66,735 to 64,036 clocks.

Moving renderer SPI work falls from 17,150 to 15,328 clocks (three read bursts
and one write). Admission-mask repacking adds a small compositor cost: moving
sprite work is now 66,087 clocks rather than 65,706; cold representative drawing
is 74,812 rather than 74,686. Physical publication still takes two fields during
movement. These are transport savings, not a completed 60fps result. Reports,
the preceding package and profiles are under `data/tests/ram13-resident-cache/`.

The current front-sprite blitter precomputes the first tile-boundary pair
coordinate once per sprite. An eight-pixel row can cross at most one boundary,
so a register comparison replaces repeated per-pair masking. The horizontal
coordinate uses a high AVR register for immediate stepping, including wrapped
left-crop coordinates. Allocation keeps these two registers intact. Interior
front rows omit the unused original-background pointer increments, and their
final pair omits all unused destination/coordinate increments. Odd rows have
known partial leading/trailing pairs and skip opaque-pair classification there.
General clipped and behind-background rows retain their complete handling.

Encode and packed decode tables occupy consecutive aligned 256-byte flash
pages. Native pixel bytes select their low address byte directly. The palette
builder now takes its vertex identity from the low nibble of that same packed
decode table; generation verifies all 256 entries against the original vertex
table before omitting the duplicate. No pixel identities or DAC colors change.
The component oracle adds 64 screens spanning all 256 original X bytes, with
and without horizontal flip, on independent rows. It checks page alignment,
original pixels, untouched resident source state and the physical beam. The
20,250-case native partial-merge fixture also checks alignment and all colors.

During game execution, the unused palette slots hold a seven-record (28-byte)
metasprite batch instead of a separate four-record (16-byte) BSS buffer. Game
execution and renderer preparation are sequential; scanout cannot reference
these slots, and renderer preparation/pair setup initializes its own scratch.
The existing four-record allocation remains for the older non-RAM13 candidate.
Speculative reads remain clamped to source OAM capacity and within PRG, with
RAM/aliasing pointers and unusual counts using the general path. The dedicated
`--frame-batch --ram13-batch` oracle checks 1,056 original-ROM CPU/video cases,
including seven-record tails, ROM boundaries, ABI and sentinels covering the
real DAC entries and black guard. This frees 16 BSS bytes and reduces measured
PRG read bursts from 19 to 13 and staging write bursts from 15 to 13.

Moving sprite work is now 59,693 clocks, down from 66,087; the representative
cold blit is 67,347, down from 74,812. Warm native game work is 62,982 clocks,
down from 64,036. The twelve source work passes and live publications still
match their original-ROM oracles, with no scanout/publication overlap. Moving
output remains two fields, so 60fps is still open. Current packages/profiles
and the preceding candidate are under `data/tests/ram13-front-blit/`.

Build-time native sprite conversion now emits `data/ram13/chr-native4.bin` as
a complete Mode 13 extended input atlas: 512 original 8x8 tiles, 32 bytes each,
two local-color nibbles per byte, source transparent color 0 mapped to `$F`.
All 32,768 pixels are independently reconstructed from the original planar CHR
in the palette-table checker. This is an intermediate, not the runtime tile
source: its 16 KiB per palette variant would replace the compact atlas's 8 KiB
and exceed current resident flash. No extra runtime SD file is introduced.

`native-pair-maps.bin` stores build-converted codebooks for identity triples
`(2,0,5)` and `(0,0,5)`. Each has a three-byte fingerprint, sixteen front pairs
and sixteen behind-background pairs, totaling 70 resident bytes. Opaque front
pairs are final native raster bytes; partial/behind pairs retain canonical
color nibbles required for blending. The triples are optimization-policy keys,
not asserted source palette invariants. `.Lmake_pairs` copies a codebook only
when the current three identities match exactly and selects the original
priority variant. Every other mapping uses the complete existing conversion.
Source color-zero transparency remains independent of a visible color using
native identity zero. Palette changes cannot silently select a stale codebook.

The new native fixture checks 6,750 combinations covering all `15^3` identity
triples with both priorities, plus 64 explicit common-key/palette/flip cases.
All sixteen output bytes are compared each time; profiling confirms 68 actual
build-converted table copies. It is part of `alpha-test`. The 149-scene original
pixel oracle, exhaustive partial blending, source-work and live-input checks
remain required. Measured moving sprite work falls from 59,693 to 58,317 clocks,
and the cold representative blit from 67,347 to 66,031. Full native tile baking
does not remove the destination-dependent blend. Movement remains two fields.
Before/after evidence is under `data/tests/ram13-build-native/`.

`tools/audit_spi_sprite_cache.py` evaluates SPI capacity versus speed without
changing the production executable. The SDK transport fixture measures a
32-byte read into internal RAM at 659 callee clocks, or 663 including a normal
CALL. Twenty uncached expanded 8x8 sprite inputs would therefore cost 13,260
clocks in reads alone, before blitting. The current compact input comes from
resident flash, so moving those inputs to SPI is a capacity option, not an
established speed improvement.

An exact composite-cache feasibility model follows 104 native publications on
a short route retraced by both actors. Of these, 96 invoke changed-picture
composition and allocate 2,750 non-retained sprite tiles. Full input keys encode
the background tile, ordered intersecting sprite records, tile-relative
coordinates, flips, priority, transparency and original per-line first-eight
admission. Background/control/palette changes start a new generation. Every
modeled cache hit compares all 32 saved bytes with the unmodified native output;
hash collisions are not accepted as equality. The size models include full keys,
32 pixel bytes and eight metadata bytes per entry.

A modeled 16 KiB cache hits 804/2,750 tiles (29.2%); 24 KiB hits 1,088 (39.6%);
30 KiB hits 1,200 (43.6%). The 4/8 KiB models have no hits on this trace. This
indicates some opportunity to copy finished composites rather than repeat
blending, but lookup/key-generation time, fragmentation, cache-fill work and
publication deadlines are unqualified. Cold misses still need exact original
composition. The cache is not implemented in the runtime and this is not 60fps
or TAS evidence. The bound report is `data/analysis/spi-sprite-cache/report.json`.

### MarbleMadness and SMB1 renderer comparison

The useful MarbleMadness reference is `experiments/packed_live_v5`, documented
in that checkout's `PACKED_COURSE_RENDERER.md`. Its stored native, game, blit and
final-audit reports still match all 561 recorded source bindings. These are
existing reference runs, not new executions of either game. Reproduce the
read-only comparison with:

```sh
python3 tools/audit_reference_renderers.py \
  --reference-root /home/datastream/dev/uzebox-master/demos \
  --output data/analysis/reference-renderers/report.json
```

Marble keeps packed backgrounds in flash, expanding each touched tile to a
64-byte RGB332 RAM tile before sprite composition. Its 36 distinct adjacent
background pairs need only a 72-byte SRAM lookup. Sprite rows are deduplicated
at build time; clipping and width dispatch happen outside unrolled pixel
stores. Transparent sprite pixels skip a store, while opaque pixels write the
RGB byte directly. There is no destination-pair decode/re-encode. Flash and
RAM tile formats differ, with exact six-cycle mixed-format raster transitions.
The selected route redraws every tick and does not rely on SPI composite-cache
hits. It uses no foreground SPI pixel fetches while drawing.

The slowest of 600 tested native frames reports 104,419 clocks, with approximately
47.5k for the game tick, 6.2k for scene preparation and 50.7k for drawing.
Component call measurements include four synthetic CALL clocks each; the
combined measurement excludes those twelve clocks. The actual live
test reports zero missed deadlines and a maximum interval of 123,732 clocks
including interrupts. Its workload reaches all 37 RGB RAM tiles. Full campaign,
upper-course actors, active music, online play and physical hardware are not
qualified by that report. These scoped results establish a useful uncached
architecture, not a worst-case bound for Spy or the entire Marble game.

SMB1 supplies a different useful example: named native game state, frame-ordered
logic and incremental terrain updates. Its `SmbFrame` explicitly excludes
NES-only PPU/OAM transfer work. Its external SPI allocation stages level and
audio streams; background pixel data remains in flash. The current player and
enemy draw functions place tiles at `screen_x >> 3` / `screen_y >> 3`, and
unmapped sprite/temp IDs remain blank pending RAM-tile sprite rendering. This
checkout therefore does not provide a comparable complete subpixel sprite
workload or a full-game worst-case 60fps proof.

Spy currently pays both generic source-state/ROM transport overhead and the
cost of merging into its encoded 32-byte composite tiles. Native game work is
62,982 clocks on the measured warm pass; moving sprite composition is 58,317.
The relative complexity of the original games does not justify these costs.
RGB composites address destination blending, while native state ownership and
removing redundant source OAM/PPU transport address a separate cost. Neither
change is implemented by this comparison.

The next renderer experiment should keep compact original art in flash and
write RGB RAM composites, as Marble and Zelda3 do. Zelda3's `game/blit.S`
also demonstrates that original 2bpp planes can select RGB bytes directly;
a fully expanded resident sprite atlas is not a prerequisite. Preserve source
opacity/admission/priority independently of RGB values: visible black is not
evidence of transparent background. Do not copy a zero-pixel priority test.

RGB tiles double pixel storage: retaining all 64 current slots would consume
the entire 4 KiB internal SRAM before state, map or stack. An SPI tile map and
phase-shared state are candidates for reclaiming space, with Zelda3's SPI-map
raster as a reference. That requires bounded SPI ownership because scanout
could no longer leave foreground transactions selected. Measure legal-scene
tile demand and the complete cold/moving frame, including state transfers and
background expansion, before choosing an allocation or claiming a gain. Do
not impose Marble's 37-tile limit or a reduced palette on Spy. No executable
overlays or runtime flash loading are permitted.

Worst-case changed frames and room changes remain the acceptance target;
retained pictures and warm composite-cache hits do not establish it. The
64-tile experimental allocation is not an accepted final fidelity limit. TAS
frame alignment, waveform audio, complete gameplay and Uzenet rollback remain
open. This comparison does not alter the production UZE.

### Initial RGB sprite experiment and measured tile demand

`src/rgb_blit.S` now provides native direct RGB row stores and packed-flash
background expansion. It is an isolated experiment, not linked into
`SpyRam13`. The internal assembly ABI accepts original 2bpp planes, three RGB
palette bytes, an admitted/clipped mask and pointers to the two crossed RAM
tiles. It preserves callee-save registers and requires no expanded sprite
atlas. Horizontal flipping is performed by the fixture before the row call;
vertical flipping and 8x16 source-row selection are caller responsibilities.
The existing production source uses interleaved 2bpp instead; integration must
choose a shared input format or account for conversion rather than assuming
two resident atlases fit.

Behind-background sprites use original BG opacity and eight original BG RGB
bytes. An opaque higher-priority sprite owns its position even when hidden by
BG: the native routine restores the original BG byte over any lower-priority
sprite already drawn. Merely suppressing the sprite store is incorrect. RGB
zero is a valid visible color, not an opacity sentinel. The front path needs
no destination load or color-pair decode/re-encode.

`make -C default ram13-rgb-test` runs all new checks. The primitive report in
`data/tests/rgb-blit/report.json` covers 20,480 independent rows: every original
CHR tile/row, both horizontal orientations, both priorities, all tile split
positions and exhaustive BG opacity masks. Complete destination tiles,
untouched palette/input memory and a stack guard are checked. Another 320
pixel-checked calls test timing and ABI; sampled maxima including CALL/RET are
144 front clocks and 200 behind clocks. All 192 background catalog entries
are reconstructed from their original CHR/palette keys and expanded exactly
at 371 clocks each including CALL/RET. RGB expansion does not require a
larger background atlas in flash.

The scene probe derives row inputs on the host and executes the RGB primitives
on AVR. Its source oracle selects pixels in forward OAM order, while the
probe paints reverse OAM order; all 22 scenes match 946,176 output pixels.
Each row input must also match previously replayed native output at overlaps.
Source first-eight admission, original coordinates, flips, bank/height,
clipping, grayscale, transparency and priority are retained. Geometry and
original-BG row preparation are host operations in this probe; this is not an
on-device scene builder. Batches use at most 48 scratch tiles, recycling them
between independent row probes. This imposes no limit on scene tile demand
and proves no live scanout allocation.

`tools/audit_rgb_tile_demand.py` examines all 31,643 frame-end RAM records in
the existing original-ROM TAS capture, retaining movie/lag frames. It measures
19,468 distinct OAM configurations and independently agrees with the scene
probe's footprints. The peak occurs at capture index 7,876 / movie frame 7,877:
57 touched sprite cells, or 3,648 RGB bytes before any palette/state/stack.
Three hundred trace frames exceed 48 cells. These are CPU `$0200` records,
not independently captured hardware-DMA OAM; dynamic background fallback
tiles are additional, and the trace is not a complete-game upper bound.
Identical tile-content sharing has not been assumed.

`tools/capture_rgb_peak.py` replays the original movie read-only to that peak,
captures PPU memory and verifies all 2 KiB CPU RAM against the full trace.
It initializes its own private display, verifies input hashes, and closes or
kills its own FCEUX child after the completed capture. The original movie ROM
checksum mismatch and unqualified author-run/native synchronization remain
explicit. The bound capture is `data/rgb/peak/report.json`.

`tools/check_rgb_peak.py` then executes all peak-scene row probes and runs the
existing encoded compositor on the identical source state. The RGB result
matches all 43,008 art pixels over host-decoded original backgrounds. Its 190
row calls cost 22,558 clocks. Modeling 57 packed background expansions at the
separately measured 371-clock unit cost adds 21,147, totaling 43,705. No
composite-cache hits or retained HUD
tiles are used. That subtotal excludes geometry, CHR reads/flips, original-BG
row preparation, allocation, map/restore handling, state/SPI transport, game
logic and raster. It cannot be compared directly with a complete renderer
interval or advertised as a frame-level speedup. The background part is modeled,
not 57 executions against a new peak-compatible resident atlas: production
background format/palette integration remains open.

The existing encoded compositor returns status 3 before sprite drawing on this
same peak state. BG palette color 3 is `$26` in palette 0 and `$19` in palette
1; its fixed alias requires equality. The RGB probes retain both colors in
host-decoded background pixels and never use that alias in sprite stores.
This is a newly demonstrated real-source compatibility
gap, not evidence that all 15-color representations are inadequate. No palette
values, source states or reference captures are patched to make it pass.

A simple 37/48-slot all-RGB replacement is therefore not a sufficient runtime
design. Even moving the map to SPI would leave only 192 bytes after 57 RGB
tiles plus the 256-byte packed-BG DAC lookup. One next candidate is mixed RGB
and encoded RAM composites with tagged physical pointers in an SPI map. For
example, 40 RGB plus 24 encoded slots consume 3,328 pixel bytes; with the current
256-byte LUT, 60-byte device state, 110-byte BSS and 278-byte reserved stack,
that leaves 64 bytes. This arithmetic assumes the 416-byte hot game cache is
phase-shared with pixel storage and restore/map metadata lives in SPI. It does
not implement or qualify that layout, establish its stack/SPI timing, handle
the peak palette automatically, or approve a final 64-slot fidelity cap.

The next integration must resolve the full source palette, actual total tile
demand including background fallbacks, mixed-format raster timing and bounded
SPI ownership, then measure complete uncached frames with native game work.
The production program, source ROM and single padded UZE remain unchanged.

### Alias-free native RGB pixel pipeline (latest experiment)

`src/rgb_background.S` removes the fixed background-color sharing assumption
from the experimental pixel path. It constructs 128 bytes of RGB pairs from
the four independent original BG palettes. Only source color zero takes the
NES universal backdrop; nonzero colors remain independent even when their RGB
values happen to match. PPUMASK grayscale is converted natively. Emphasis is
not qualified by these tests. The original peak's `$26` versus `$19` palette
entries are retained without a special-case palette patch.

Background expansion reads the existing interleaved 2bpp CHR directly: one
original 8x8 tile remains 16 flash bytes. A fast tile copy produces 64 RGB bytes
in 470 clocks including CALL/RET. A row copy produces eight RGB bytes and an
original-source opacity mask in 89 clocks. The mask depends only on source
nonzero colors, so visible RGB black remains opaque. An optional whole-tile
wrapper produces all eight masks in 869 clocks; callers requiring no masks
use the faster tile entry.

The same module converts twelve nontransparent sprite palette colors into
12 RGB bytes in 150 clocks. It leaves the background table intact. The BG table
constructor costs 390 clocks. Both constructors consume original NES palette
bytes and apply the existing 64-code NES-to-Uzebox DAC conversion, with no
visible-color alias assumptions.

`spy_rgb_fetch_sprite_row` fetches two bytes from that same compact CHR atlas
and returns the two planes expected by `src/rgb_blit.S`. Fetch costs 38 clocks
without horizontal flip and 46 with flip. The internal assembly ABI explicitly
returns planes in r16/r14 while preserving other callee-save registers. Vertical
flip, height/bank and source-address selection remain caller responsibilities.
There is no second resident CHR atlas. Policy tables occupy 832 flash bytes:
64 DAC values plus 256-byte opacity, deinterleave and bit-reversal tables.
`tools/generate_rgb_background.py` regenerates them, verifies every source CHR
pixel and records the original CHR file offset and source hashes under
`data/rgb-background/`.

Run the integrated experimental checks with:

```sh
make -C default ram13-rgb-background-test
```

The target builds/extracts the normal source assets, checks the initial RGB
sprite primitives, audits the existing original-ROM frame-end trace and
verifies or captures its peak. It then runs `tools/check_rgb_background.py`
and `tools/check_rgb_pixel_pipeline.py`. No new gameplay executable is deployed.

The background fixture exercises physical 4 KiB SRAM, not enlarged emulated
memory. All writes, untouched input/neighbor pixels, palette boundaries,
callee-save registers and a stack guard are checked. Batched requests reuse
48 scratch tiles. Native tests cover 2,048 BG palette inputs and 2,048 sprite
palette inputs, exercising all 64 NES color codes in every source slot under
normal/grayscale conversion. They also cover 5,120 tile cases, every original
CHR row (4,096 BG row cases), and all 8,192 source-row/H-flip combinations.
Twenty-three complete backgrounds and their opacity maps match the independent
source-pixel oracle, including disabled BG, both CHR banks and the captured
peak. These are component tests with host-supplied geometry, not a new raster.

For the peak, `data/tests/rgb-background/report.json` binds native-generated
background RGB/opacity, sprite RGB colors and fetched/flipped sprite planes.
Request metadata retains the source CHR tile/row, original attributes and OAM
index. The combined probe verifies those inputs against the original capture,
replaces the earlier host-generated pixel data, and replays the same verified
native sprite blitter. All 43,008 art pixels match the original source oracle.

| Peak-scene component | Measured clocks including calls |
| --- | ---: |
| BG palette construction | 390 |
| Sprite palette conversion | 150 |
| 57 actual compact-CHR background copies | 26,790 |
| 190 compact sprite-row fetches / H flips | 8,060 |
| Sprite RGB row stores | 22,558 |
| Component subtotal | 57,948 |

These background copies are actually executed and profiled on the peak's
source CHR/palette requests. They supersede the earlier 21,147-clock modeled
expansion subtotal. The higher measured total also includes sprite fetch/flip
and palette work omitted from the original sprite-only estimate. The peak
has no behind-BG sprite rows, so no per-sprite original-BG preparation is
omitted for that particular subtotal; other priority paths remain separately
checked. Full-background reconstruction in the validation fixture is not
charged as a per-frame runtime redraw: untouched backgrounds are intended
to remain tile references.

The combined report is `data/tests/rgb-pixel-pipeline/report.json`. It excludes
geometry, source-address selection, first-eight admission, tile allocation,
map/restore work, state/SPI transfers, game logic and physical scanout. The
fixtures exchange data through the host and recycle scratch tiles. This does
not establish a single linked renderer, simultaneous 57-tile residency,
resident program fit, a hardware deadline or 60fps.

Palette storage is now 140 bytes (128 BG pairs and 12 sprite colors), instead
of assuming the older 256-byte pair LUT. Fifty-seven RGB cells plus these
tables occupy 3,788 bytes, leaving 308 of 4,096 for other state and stack. Keeping
the current 60-byte device context, 110-byte BSS and 278-byte stack reservation
unchanged would exceed capacity by 140 bytes, even assuming the 416-byte hot
game cache is phase-shared and map/restore metadata is external. This is an
explicit conservative accounting model, not the size of a completed new
renderer; its BSS and ownership have not yet been redesigned. The earlier
40-RGB/24-encoded allocation also needs recalculation if it retains an extra
encoded-pixel LUT. No RAM-tile cap or palette reduction is accepted here.

Next work is the actual SRAM/SPI ownership and raster integration, together
with reducing native source-state transport so complete uncached frames fit
the available foreground budget. The old production compositor still rejects
the peak palette; the new native pixel routines are not linked into it yet.
The supplied ROM and production padded single UZE remain byte-identical.

The following sections retain the earlier `SpyFrame` baseline and historical
experiments; their allocations/timings do not describe `SpyRam13`.

## Current frame-equivalence contract

The user clarified that matching individual 6502 instruction/bus cycles is not
required. Preserve original rules, AI, RNG, input order, animation and gameplay
state at TAS frame boundaries. Internal scheduling, data movement and rendering
may differ for performance. The new `SpyFrame` work uses existing native game
routines and whole-frame service boundaries; it contains no source CPU clock or
PPU interrupt-phase machinery. One work pass per field is currently a pacing
hypothesis, not a TAS-verified correspondence. Captures/expected states will
establish that correspondence and remain pending.

`src/frame_main.S` retains original NMI request priority and counters through the
native NMI producer, latches controllers per gameplay frame and advances blocked
video/fade operations by frames. Its native working set is 416 bytes at
`$0D9C..$0F3C`; device state occupies `$0F3C..$0F78`. This replaces the old clock/
phase context. `tools/build_frame_native.py` compacts established native game
objects while protecting raster, SPI, storage and renderer objects. The runtime
and extracted art still reside in one padded UZE, with no Bootlib flashes.

The earlier baseline build is `make -C default frame-native`, producing only
`default/SpyFrame192.uze` for deployment (rename to `SpyVsSpy.uze`). All assets are
extracted/verified from the original ROM by this Makefile build. The appended
payload begins at UZE offset `$F200`; packrom pads the executable to 60KiB. The
whole package is 125,392 bytes. Original executable code is translated into
resident AVR routines, with no executable SD overlays or program-flash writes.

### Border-only 192-line presentation

The user selected border removal while retaining artwork proportions. The
earlier baseline default is 256x192: source rows 16..111 and 120..215 (two 96-line bands)
retain every pixel at 1:1 scale, including both room views and both HUDs.
Only source tile rows 1,14,27,28 are removed from the previous 256x224 view.
`tools/check_frame_borders.py` executes original `$CA89` room drawing for all
197 active rooms on 8 levels in both viewports: none changes those border rows.
This is a room-art boundary check; full overlay/ending-screen coverage remains
open. `FRAME_HEIGHT=224` retains the earlier presentation for comparisons.

The producer's SPI maps keep all 28 source rows and original source coordinates.
Publication compacts source rows 2..13 and 15..26 into 24 resident tile rows.
Sprite composition skips the removed rows and reads old resident cells through
the same coordinate mapping. The physical raster remains unchanged within each
line: 256 pixels at 6 clocks/pixel and 1820 clocks/line. Its 192-line field routine
takes 350,949 clocks versus 409,189 for 224 lines; the complete field stays 476,840
clocks. This frees 58,240 clocks and leaves 125,891 clocks outside the visible
field routine, about 4.4 ms instead of 2.4 ms. Visible output is centered with
`FIRST_RENDER_LINE=34`.

Native source RAM, the 416-byte working set and device addresses remain fixed.
The allocation still reserves 33x28 bytes at `$0A00`, but only its first 33x24
bytes feed scanout and live-tile allocation checks. The freed 132 bytes now hold
native renderer scratch: 112 damage-mask bytes at `$0D18..$0D87`, 4 current-row
coverage bytes at `$0D88..$0D8B`, and 16 canonical sprite-color entries at
`$0D8C..$0D9B`. Game zero page starts at `$0D9C`; none of these overlap it.

`src/frame_admission.S` appends ascending OAM records to their intersecting
scanlines once per tile row, retaining first-eight ordering and 8/16-pixel
height. Old admission lists come from the previous published cache. Sorted
lists are merged to find membership differences, rather than doing repeated
pairwise searches. An 8-byte bitset at WORK328 prevents repeated whole-box
damage for sprites already covered by the initial old/new OAM comparison or
another scanline. Empty previous rows and removal of the last sprite have
explicit original-pixel checks.

`src/frame_flags.S` keeps cell damage in native RAM bitmaps and computes one
current-row coverage mask. It avoids the old per-cell SPI flag plane. Sprite
palette mapping is fetched once per producer call into the freed map tail,
instead of fetching 16 bytes for every composite tile. This preserves the
original pixel/priority results; it does not remove the source sprite limit.

The new package is 60,090 bytes of executable in a single 125,392-byte padded
UZE. Reports live in `data/tests/frame192-*` and `data/tests/frame-tiles-192`;
the summary is `data/tests/frame192-summary.json`. Twelve work-pass comparisons
verify original-ROM RAM/video effects, twelve live publications check both
controllers and all 49,152 visible pixels, and 39 component cases cover tile
ownership, original sprite ordering, priority, flips and clipping. Shortening
the display approximately halves the observed large-update latency but does
not establish 60fps or TAS frame alignment. The further bookkeeping rewrite
reduces that test peak from 150 ms to about 100 ms with the 192-line raster held
fixed; ordinary movement remains around 83 ms. Native game work itself is about
95,000 clocks (3.3 ms), including its source-state/ROM transport. Generic tile
composition, remaining SPI transfers and publication scheduling still need
substantial optimization. `admission-test` checks 1,024 Y/height/crowding cases.

Native sprite submission batches up to four original `$916A` records per SPI
write while retaining canonical source `$0200/$0300` OAM and zero-page scratch
effects. Out-of-range counts and RAM/self-aliasing pointers retain the general
implementation. Two hot immutable ROM table ranges, `$C080..$C13F` and
`$DBE0..$DBFF` (224 bytes total), are extracted to resident flash. Other ROM
reads use an 8-byte cache. Original decoded sprite CHR bank 0 is resident; other
bank/8x16 cases use the lossless SPI payload path.

Warm rendering tracks changed OAM boxes and compares exact first-eight sprite
admission membership when Y changes, including newly exposed remote sprites.
Admission lists are retained per tile row. New composite tiles can be written
straight into RAM slots unreferenced by the displayed map. Each non-background
composite has one owning map cell. The 192-line producer now tries unused RAM
first for every changed composite, instead of automatically staging changed
private tiles through SPI. The free allocator scans 8 bitmap bytes, rather than
recomputing bit pointers for up to 64 candidates on every allocation.

An old private tile whose map cell is replaced becomes a candidate for deferred
reuse. The bitmap at WORK320..327 is initialized after damage/admission work
finishes using that scratch. A later cell can consume a retired ID exactly once
for SPI-deferred publication; it is never treated as safe for direct writing
while the old picture still references it. A changed cell can also retain its
own private ID if free RAM is exhausted. Background prefix IDs remain reserved.
This avoids discarding completed composites and rebuilding the whole scene
when temporary allocation pressure can be resolved by retiring old references.

All 39 component cases preserve old displayed tile bytes and reproduce original
pixels; none now takes the full-stage fallback. The allocator has 65 set-model
cases covering reserved backgrounds, displayed references, empty/full pools
and single-use retirement. In the profiled live update, 22 changed tiles now
use direct RAM copies and 0 use SPI pixel staging. The roughly 99 ms elapsed
update remains over budget: tile composition, non-pixel SPI data and publication
timing still need optimization. Scanout remains enabled and uses no SPI.

SPI arenas additionally retain per-line admission lists at
`$19000..$197DF`. Runtime uses the approved 128 KiB SPI RAM; rollback history and
final minimum-capacity accounting remain open. The new working set is 416 bytes:
ZP `$0D9C..$0E9B`, source `$0400..$047F` at `$0E9C..$0F1B`, and source
`$07A0..$07BF` at `$0F1C..$0F3B`. Device state is `$0F3C..$0F77`; remaining
native BSS starts at `$0F7C`. Renderer workspace borrows the committed 416 bytes,
then the native game state is restored. The fixed raster SRAM layout remains
64 tiles at `$0100`, palette at `$0900`, and 33x28 map at `$0A00`.

The older 224-line native-frame reports are under `data/tests/frame-*` and
`data/tests/graphics-frame-batch`. Run `make -C default frame-native-summary`
after the linked-build checks, renderer cases and graphics oracle; it verifies
all recorded source/incbin/toolchain hashes, UZE padding/CRC and payload bytes.
It rejects stale reports. Native work-pass comparisons exclude source stack
scratch `$0160..$01FF`, whose 6502 call frames have no AVR counterpart. They
compare all other 2 KiB source RAM and video effects. These tests establish
routine equivalence for the observed passes, not TAS frame correspondence.
The physical field remains 476,840 AVR clocks, with 1820 clocks per scanline.
Full-speed gameplay, TAS alignment, audio waveform, rollback and physical-board
qualification are explicitly false in the evidence summary.

The cycle-timing sections below describe earlier diagnostics, not a requirement
for the finished port. Their source/logic and pixel oracles remain useful.

## Earlier cycle-timed Mode13 candidate

`make -C default live-mode13` builds `default/SpyLive13.uze`. This supersedes the
rejected 160-column presentation: source x0..255 and y8..231 are visible at
256x224, with six AVR clocks per pixel. Original source timing remains 256x240.
This is a seeded live-game integration candidate, not the finished port. The
separate default title/options/static-room checkpoint remains available.

The reference inspected for this change is
`/home/datastream/dev/uzebox-master/demos/Zelda3` (there is no `../Zelda3` in this
workspace). Its production renderer is Mode3-derived, 256x176, with 40 RAM tiles;
its game logic is implemented as native game routines. The resident raster and
kernel Mode13 ROM/RAM tile selection informed this mode. Zelda3's executable
Bootlib overlays are deliberately not adopted: this build keeps all executable
code resident and performs no runtime program-flash writes.

### Memory and raster

The internal allocation uses end-exclusive ranges:

| Range | Use |
| --- | --- |
| `$0100..$0900` | 64 RAM tiles, 32 encoded bytes each |
| `$0900..$0A00` | 256-byte pixel-pair DAC lookup |
| `$0A00..$0D9C` | 33x28 tile map: 32 visible columns plus one guard |
| `$0D9C..$0E9C` | Source zero page, 256 bytes |
| `$0E9C..$0EDC` | Hot source `$0400..$043F`, 64 bytes |
| `$0EDC..$0EEC` | Hot source `$07A0..$07AF`, 16 bytes |
| `$0EEC..$0F7C` | Source/device/clock context, 144 bytes |
| `$0F7C..` | Native kernel/producer state and stack |

Source RAM outside the 336-byte hot windows is canonical in SPI RAM. Before
rendering, native code commits and lends the hot windows as 336 bytes of producer
workspace; it restores them before source execution resumes. Scanout never
reads that workspace, the source context or SPI. The live sequence leaves 137
untouched stack-guard bytes. The SD loader borrows RAM tiles before display is
enabled.

Physical tile IDs 0..63 address internal SRAM and 64..254 address 191 original-ROM
patterns; ID 255 is the black ROM guard. Both memory spaces use `id*32+$0100`.
All ROM-to-RAM/RAM-to-ROM paths take the same 48 clocks per tile. A preserved
classification flag survives multiply flag changes. The beam displays 256 pixels
at x235..1770, returns to black at 1771 and takes 1,820 clocks on every visible
line. The complete field repeats at 476,840 clocks. First enable waits for VSync;
subsequent source work and drawing leave scanout enabled.

SPI allocations, also defined in `src/mode13_config.h`, are:

| Range | Use |
| --- | --- |
| `$00000..$0F7D0` | Immutable original-ROM asset payload |
| `$10000..$10800` | Canonical source RAM/cache backing |
| `$15000..$15924` | Source nametables, palette, mask and published OAM |
| `$16000..$16C9C` | Staged 64 RAM tiles, palette lookup and tile map |
| `$18000..$1839C` | Retained background tile map |
| `$18400..$18480` | Background RAM-tile keys |
| `$18500..$18600` | Previous published OAM |
| `$18600..$18620` | Previous source palette |
| `$18620..$18630` | Sprite palette identity map |
| `$18700..$18A80` | Old/new per-cell sprite coverage flags |

This layout fits 128 KiB. It is not a minimum allocation with rollback history.
Foreground SPI transfers may remain selected across a field: the raster preserves
chip selection and never touches SPI. The live check observes 39 such fields.
Completed tile pixels, palette and changed map rows publish only in a complete
blank window; an active-commit flag is checked at every observed raster entry.
Cold publication copies only used RAM tiles; subsequent publications copy sprite
tiles, changed palette data and dirty map rows. Unchanged frames skip publication.

### Original assets and native production

`tools/generate_mode13.py` ranks background patterns using 205 original-ROM room
views from eight source game initializations and active room draws. The build
extracts CHR patterns and records ROM offsets and palette identity mappings.
Equal encoded patterns share catalog slots. No captured room maps or OAM dumps
are runtime assets; native source code produces the actual scene state.
Build caching verifies the source-ROM/tool hashes and every generated output.

The four gameplay background palettes share several original entries. The native
palette producer validates those equalities before using nine canonical
background identities, then assigns sprite colors to available identities without
changing their source color. Captured gameplay uses 12 actual source colors.
Unsupported palette layouts, emphasis, or RAM-tile exhaustion return explicit
errors rather than publishing approximated art. The title palette is not yet
supported by this candidate. The 64-tile pool is a current implementation bound,
not an accepted final all-scene fidelity compromise.

The native sprite producer implements original first-eight-per-line admission
before horizontal clipping, flips, priority, source left clipping, 8x8 and 8x16
sprites. Transparent/hidden cells share the retained background instead of wasting
RAM tiles. Admission is cached once per affected tile row in unused RAM tiles
when possible; otherwise the full 64-tile case uses a slower equivalent path.
The previous live map never references borrowed unused tiles.

### Source execution, verification and speed

`tools/dense_mode13_codegen.py` translates 8,819 original source instructions into
resident AVR sites with native calls/branches and 90 public entries. It does not
fetch 6502 opcodes or dispatch a source PC at runtime. Shared constant operands,
midpoint call islands and low-flash constant packing keep the complete executable
at 61,166 bytes, below the 60 KiB padded application limit. Original source address
and byte mappings are retained and checked independently.

Guarded batches preserve the `$909C/$908E` OAM loops and the `$8FF2` request-bit
and `$910A` counter waits. They batch complete iterations only inside a proven
quiet source-clock span, with scalar fallbacks at event boundaries. Test builds
expand individual original work records and timestamps. Ordinary-line phase and
APU counter fast paths retain exact event handling; waveform audio is not mixed.

The suite compares 7,000 cases covering 22,995,369 foreground instructions,
69,905,755 source clocks, 7,555 derived NMIs and 412,010 bus records, including
snapshot replay and error recovery. Source branch/dispatch coverage gaps remain
explicit in `data/tests/timed-mode13-summary.json`. It also binds the 26,809 phase
comparisons and 57,980 APU counter operations used by this core.

The renderer component checks 25 original-capture/OAM cases plus unchanged replay,
2,867,200 decoded pixels and a 57,344-pixel physical beam with all four ROM/RAM
transition classes. The production executable separately compares eight live
publications (458,752 pixels) with original source RAM, registers, device state,
source clock, phase and PPU output. Both controllers move and release correctly.
It observes 188 continuous fields and verifies the actual final 57,344-pixel beam,
source-context preservation, blank-only commits, immutable assets/flash and the
stack guard. These are emulator observations, not physical-board qualification.

**Full-width continuous display passes; 60 fps gameplay does not.** The seven
publication intervals are 517, 416, 483, 466, 466, 466 and 316 ms. Changing-image source
work costs about 1.0–1.3 million foreground AVR clocks and production 0.65–0.80
million, after subtracting measured raster execution. Unchanged production costs
about 33,000 foreground clocks in the live sequence; its component replay costs
14,206 clocks. A 224-line raster leaves only 69,160 nominal clocks per field before
kernel overhead. Reducing width did not address the dominant source-work cost.

Exclusive instruction profiles attribute 0.21–0.30 million clocks to translated
source sites/helpers, 0.16–0.19 million to phase advancement, 0.21–0.24 million to
source-side SPI primitives, and 0.09–0.12 million to per-instruction work callbacks.
On the rendering side, sprite composition consumes 0.34–0.42 million and SPI
primitives 0.18–0.22 million. Kernel/raster time is counted separately. The profiles
are in `data/tests/live-mode13-profile/report.json`; they are not inclusive
routine timings or worst-case bounds.

The next performance work must replace per-original-instruction overhead with
verified native routines/blocks and a direct RAM sprite compositor. Merely using
Mode13 or shortening the display cannot recover a roughly 20-fold foreground
budget overrun. Existing hand-translated native game routines are useful but
still need production source-clock/NMI integration before replacing this core.
Earlier native-loop benchmarks exclude that timing, raster, waveform audio and
networking; they cannot be presented as a demonstrated 60 fps game.

Validation and packaging:

```sh
make -C default live-mode13
make -C default live-mode13-test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.timed-mode13 test EMULATOR=/path/to/cuzebox
make -C default -f Makefile.timed-mode13 summary
```

Deploy only `default/SpyLive13.uze`, renamed `SpyVsSpy.uze`, to the SD root.
Packrom appends the generated 63,440-byte asset payload at UZE offset `$F200`,
after the header and program padded to 60 KiB. The whole file is 125,392 bytes.
No separate runtime data file, executable overlay or Bootlib flash is required.
Complete gameplay, waveform audio, Uzenet/rollback, power-on alignment and
hardware validation remain open.

## Earlier 160-column SPI framebuffer candidate

`default/Makefile.live-owned` builds the earlier `SpyLiveOwned.uze` experimental
candidate. The user subsequently rejected its 160-column width. It was built
under the earlier permission to preserve pixel proportions and crop the sides. It displays source x48..207, y8..231 at 160x224, centered horizontally.
Pixel pitches remain 6,6,5,6,6,6,5,6 AVR clocks; the scene is not horizontally
resampled. Cropping removes side content, including HUD edges. Original source
simulation still uses its complete 256x240 coordinate/timing model.

The raster now has independent storage. Source RAM occupies internal
`$0100..$08FF`; the four-page palette lookup occupies `$0900..$0D00`.
Native game/device context, 32-byte PRG cache, 256-byte compositor workspace,
dirty/stale maps and raster buffers occupy `$0D01..$0FBB`. There are 146 untouched
stack guard bytes in the integrated sequence. The raster never borrows source
state or the compositor workspace. `ram_tiles` aliases source RAM only as the
cold SD loader's buffer before game initialization; scanout consumes no RAM
tiles. No executable overlays or runtime program-flash writes are used.

The SPI layout, also checked in `src/owned_config.h`, uses end-exclusive ranges:

| Range | Use |
| --- | --- |
| `$00000..$0F7D0` | Original-ROM asset/data payload, immutable |
| `$10000..$10800` | Explicit source RAM snapshot; live RAM is internal |
| `$10800..$133C0` | 224 cached background rows, 50 bytes each |
| `$133C0..$14FC0` | First-eight admitted OAM records, 32 bytes per row |
| `$15000..$15924` | Canonical nametables, palette, mask and published OAM |
| `$15940..$15A40` | Previous published OAM |
| `$15A40..$15E41` | Staged 1,025-byte palette lookup |
| `$15E41..$15F21` | 224 admission counts |
| `$16000..$1AEC0` | Immutable front/back field 0 |
| `$1AEC0..$1FD80` | Immutable front/back field 1 |
| `$1FD80..$1FD92` | Final scanout prefetch allowance |

This fits 128 KiB external SPI RAM. The old unused rollback reservation has
been reassigned to presentation; it does not constitute implemented networking
or a final memory bound with rollback history.

Each field row contains ten background palette selectors and eighty encoded
pixel pairs. The lookup distinguishes the selected background's four colors
and all twelve sprite colors. Thus four source background palettes and all
source sprite palettes remain available without a global 16-color reduction
or a 55-tile cache cap. Grayscale is supported; uncalibrated NES emphasis remains
an explicit unsupported result. First-eight sprite admission, priority, flips,
8x8/8x16 modes and transparent pixels are derived from the original OAM/CHR.

`src/owned_spi.S` finishes foreground transfers in chunks of at most 32 bytes,
with a two-HSYNC safety margin before active scanout. The physical raster owns
SPI throughout the visible field, then releases it. Game instructions run
between fields; they do not run inside the visible-field ISR. A completed back
buffer, palette lookup and first-row prefix publish during a safe blank window.
The first display enable waits for a fresh VSync; enabling it halfway through
the kernel's active interval would wrap its pulse counter. Subsequent updates
retain the enabled raster. Corrected initial raster alignment keeps fields at
476,840 clocks rather than losing a scanline per field.

Original nametable/palette writes compare actual bytes before invalidating
presentation. Changed tiles/attributes mark only their covered background rows.
The dirty tracker uses the last published nametable selection so temporary
PPUCTRL changes during source work cannot hide a relevant write. OAM differences
mark old/new sprite rows, including possible remote ninth-sprite admission
changes. Background rows are retained independently from sprites. Native sprite
composition edits encoded pairs directly, and stale rows are copied between
buffers as needed. An unchanged picture takes 16,318 component clocks and
performs no SPI writes. Moving rows still cost too much.

`tools/dense_tail_codegen.py` keeps 8,819 original source addresses and emits
resident AVR with direct absolute/indexed RAM accesses, RAM-mirror normalization,
constant-ROM reads and native control relocations. Indexed page-cross timing is
computed before mirror normalization; read-modify-write instructions use their
fixed read timing. Instruction completion tail-jumps into the work callback,
avoiding redundant argument setup, a call/return pair and a separate status test.
The error path unwinds through `spy_owned_source_abort`. `src/source_tail_work.S`
can accumulate 224 quiet source clocks on ordinary lines. The phase implementation
advances those stable line spans analytically, retaining exact event fallbacks.
The APU wrapper skips unchanged frame-counter intervals but preserves original
event processing. It is a counter optimization; audio waveform mixing is absent.

All 7,000 source-equivalence cases pass on this core: 22,995,369 foreground
instructions, 69,905,755 foreground source clocks, 7,555 phase-derived NMIs and
412,010 bus records. They retain snapshot replay, error recovery, register/state
comparison and explicit branch/dispatch coverage gaps.
The component evidence includes 26,809 original phase comparisons, 57,980 APU
counter operations with replay, and 49 successful retained-renderer update pairs
covering 4,766,720 pixels. The renderer uses native dirty tracking and admission,
with no host masks. The separate raster checks all 35,840 pixels, x575 beam
placement and 1,820 clocks on every visible line. The integrated production
executable checks eight publications against original source RAM, PPU/device
state, source clock/phase and virtual registers, then its actual 35,840-pixel
beam. Both controllers move and release correctly in that sequence. It observes
221 uninterrupted fields, immutable source/assets/flash and the stated stack
guard. Full source-suite and coverage bindings are collected under
`data/tests/timed-tail-summary.json`; unobserved original paths remain explicit.

**Continuous display is achieved in emulation; the speed requirement is not.**
The seven measured publication intervals are approximately 666,583,599,566,566,
400 and300 ms. During moving updates, source work uses roughly 0.97–1.25 million
foreground clocks and composition roughly 1.17–1.46 million, after subtracting
observed raster execution. These are upper bounds including other foreground
wait/interrupt costs. The 224-line raster leaves only 69,160 nominal clocks per
physical field before kernel overhead. Even a stationary picture still waits
for costly source execution. Remaining work needs substantial native routine/
block optimization and narrower sprite-damage composition; merely reducing
horizontal pixels does not recover the CPU time spent in the visible ISR.
The exclusive instruction profile attributes 0.21–0.29 million clocks per source
interval to translated instructions/helpers, 0.16–0.19 million to phase handling,
and 0.13–0.18 million to SPI primitives. On the rendering side SPI primitives
consume 0.47–0.50 million, versus 0.21–0.29 million in sprite-pair composition.
These are separate instruction costs, not inclusive routine totals; raster/kernel
work is reported separately in `data/tests/live-owned-profile/report.json`.
Zelda's native game routines and tile renderer avoid this per-original-instruction
bookkeeping cost. This port has not yet demonstrated a full-speed architecture.

Next optimization targets are the original `$8FF2` request-bit wait
(`LDA $07 / AND #$08 / BNE`) and `$910A` counter wait (`LDA $81 / BNE`),
with exact interrupt-point handling and expanded work records in verification;
fused RAM/arithmetic blocks admitted only inside a proven quiet interval; and
horizontal sprite damage instead of rebuilding/copying complete affected rows.
Whole-image cache copies and SPI wrapper costs must remain visible in the
budget. Any such lowering needs the source work/bus/state suite and enabled
production raster rerun before it can replace this measured candidate.

The default static checkpoint and earlier live candidates remain intact.
Deployment still uses one padded UZE with its appended payload, renamed
`SpyVsSpy.uze` on SD. All runtime code is AVR assembly. Complete gameplay,
waveform audio, Uzenet/rollback, source power-on alignment and hardware timing
remain open; the current seeded sequence is not qualification of those features.

## Optimized source clocks and retained 224-line rendering

The new `default/Makefile.live-fast` / `default/SpyLiveFast.uze` is a separate
experimental candidate. The user now permits shortening the screen. Its raster
shows source rows 8..231 at 256x224, centered with first-render line 18, retaining
the full original 240-line source simulation. No rows are rescaled or redrawn.
The earlier full 240-line live prototype and default static program are intact.

`tools/dense_fast_codegen.py` removes operand-return-stack decoding from native
data operations: source constants are loaded in AVR argument registers. Zero
page accesses use the loaded internal page directly. `src/source_fast_work.S`
keeps pending source clocks in r13 and a conservative quiet budget in r16.
I/O flushes preceding clocks before its actual original bus phase; a post-I/O
callback then polls eligibility. Public entries and NMI completion flush pending
clocks before exposing state. Budgets stop before any possible PPU edge, delayed
rendering change or IRQ latch/ack transition. There is no synthetic frame tick.

`src/source_phase_fast.S` and the production refinement
`src/source_phase_span.S` skip stable dot spans. The latter splits an interval
that crosses a boundary, instead of sending the whole batched interval through
the original per-dot path. Both pass 17,105 primary comparisons, including status
races, odd prerender, source-clock wrap, all four alignments and deltas through
65,535 CPU clocks. Original event processing remains the fallback.

`src/source_bulk_oam.S` additionally batches source `$909C..$90A5` copy iterations
and the `$908E` clear body. A copy iteration costs 16 source clocks. A clear batch
includes the taken branch through `$908C: LDA #$F0`, so each complete nonterminal
iteration costs 20 clocks and ends with that load's N/Z. The helper guards the
original F0 accumulator and aligned X, preserves the other record bytes during
stride-four clearing, and leaves the terminal wrapping iteration to ordinary
compiled instructions. No NMI can become recognizable inside an admitted batch.
The native clock and original memory/register results remain unchanged.

`tools/dense_bulk_codegen.py` adds only these two guarded hooks to the static
8819-site compiler. `tests/timed_bulk_fixture.S` expands batch work records for
verification, with original read bytes from native DMA scratch. No elapsed-time
or interrupt feed enters the runtime. All 7000 controller/graphics/player/action/
AI/world/alias cases pass, including 22,995,369 original foreground operations,
69,905,755 source CPU clocks, 7,555 derived NMIs and 412,010 bus records. The static
verifier checks each original site, constant/native target and both source loop
backedges. Tests retain replays, error recovery and complete source-state checks.

`tools/generate_stream_incremental.py` derives a retained compositor from the
original verified stream producer. Original CHR/OAM/palette/NT data remain its
inputs. Source rows 8..231 need 224 admission bytes instead of 240, freeing 16 bytes
at $0A10..$0A1F for free/redraw slot maps. There are still 55 drawable RAM tiles.
Changed sprite Y marks both old/new scanline regions across all columns, so the
first-eight rule can change a distant ninth sprite. X/tile/attribute changes
conservatively invalidate the touched rows as well. Unchanged tiles keep their
encoded bytes, while new tiles get original BG then source sprite composition.
Palette/control/NT changes take the cold path. Color exhaustion retries a cold
pool before returning an explicit unsupported/capacity result.

Private SPI history is $1B000..$1B77F: header/source palette/free-slot map,
selected 1,024-byte nametable, published 256-byte OAM, source foreground codes and
560 bytes of presentation aliases. The free map persists across updates so
unused holes below the cache high-water mark can be reclaimed. A compare before
workspace reuse detects unchanged pictures, primes the raster and performs no
SPI RAM writes. Canonical CPU/PPU state and read-only asset payload are separate.
This highest allocation still fits the existing 128 KiB SPI requirement; it is
not a final rollback/allocation bound.

The retained suite checks 43 successful old/new/repeat pairs and 6,651,904 cropped
pixels. It exercises consecutive X changes without cold rebuilding, remote
ninth-sprite admission, flips/priority, clipping, NT/palette changes, source
vertical mirroring and source/presentation alias restoration. Synthetic four-color
palettes isolate admission tests from the unresolved global color bound. The
original failing inputs remain explicit: 24 capacity/mode outcomes. No palette
reduction or small fixed cache cap has been accepted for the final port.

The final live check still matches original initialization, then eight source
NMI publications with both controllers, over 841,593 foreground and 28,927 handler
instructions/86 NMIs. Its full physical 224-line beam is checked at 1,820 cycles per
line, alongside 458,752 composed pixels and guarded-batch profiler hits. The sole
deployment file remains the padded `SpyLiveFast.uze`, renamed `SpyVsSpy.uze` on
SD; all 63,440 payload bytes are appended through packrom dependency support.

The observed moving publication interval falls from about 12.4 million to
2.86 million AVR cycles; settled cases reach 2.38 million. It still blanks between
pictures and is **not** full-speed gameplay. Only about 69,160 nominal AVR clocks
remain outside 224 visible lines, before IRQ overhead. Current source work and
changed-image composition exceed that budget. Simply enabling display while
logic runs would overwrite the RAM-tile/metadata aliases and collide on SPI.
An independent presentation layout/ownership scheme, source block/loop lowering
and bounded incremental publication are the remaining work for continuous
full-speed output. Shortening the raster alone cannot close the measured gap.
The candidate remains silent with no rollback or real-board timing qualification.

Reproduce with `make -C default live-fast`, `live-fast-test` and
`make -C default -f Makefile.timed-bulk test`; `summary` validates completed bound
reports without repeating emulation. Reports and provenance are under
`data/native/timed-bulk/`, `data/native/stream-incremental/`,
`data/tests/timed-bulk-summary.json`, `data/tests/stream-retained/` and
`data/tests/live-fast/`. Keep the earlier 7000-case/240-line evidence separate.

The host primary-reference executable was rebuilt for these suites and has a
different hash from the executable recorded by the historical world summary.
The new collector records both hashes, revalidates all other historical inputs,
and binds the rebuilt executable to the fresh 17,105 phase and 7,000 runtime
comparisons. It does not revalidate the historical executable's identity.

## Live AI/world integration checkpoint

The normal `default/SpyVsSpy.uze` remains the static title/options/rooms build.
`default/Makefile.live-world` now builds a separate experimental single-UZE
runtime with continuous native gameplay, physical pad binding and source-timed
NMI-driven presentation. It auto-starts level 0/two local humans; initialization
uses E2=1 to skip the intro, then restores E2=0. Its source PPUCTRL starts at $90,
matching original `$DA1D..$DA23` before options/game initialization. Starting at
$88 instead selects the wrong background/sprite CHR banks even though a decoder
can consistently reproduce that incorrect setup; inspect rendered images too.

`tools/generate_timed_world.py` traverses all reviewed calls/branches and eight
indirect-dispatch tables. `tools/dense_world_codegen.py` emits 8,819 native source
sites (18,102 original bytes), with 93 fixed operation helpers and 847 local call
trampolines. Every control operand is a relocated native AVR target. Inline data
operands are original constants/data addresses; no source opcode is fetched.
Source-PC diagnostic words are omitted to fit resident flash, with source
addresses/ROM offsets retained in the generated manifest and comments.

NMI `$8066` shares these statically selected helpers and saves the live virtual
A/X/Y/C/NZ registers. Original source calls, branches, page crossings, six
nonlocal item-search returns, I/O bus phases and $4014 stalls retain their clock
boundaries. Foreground callbacks recognize phase-derived NMIs; NMI instructions
advance the same phase without recursively polling another handler. Nested NMI
behavior and power/reset phase alignment remain unqualified.

All 7,000 combined timing cases pass: 22,995,369 foreground instructions,
69,905,755 source CPU clocks, 7,555 derived NMIs, 412,010 ordered bus records,
2,809,315 source wait polls, 58 snapshot replays and 30 error/recovery checks.
The AI subset covers all 47 public roots and both reviewed dispatch tables;
the raw shared-dispatch entry uses a valid shared-table pointer. World inputs
cover $9A43 and $9A52 in every mode/level, with the original 9C flag selecting a
natural return through the source control tail. No wait is shortened and no
NMI deadline/duration is supplied. Across the combined graph, the corpora
observe 3,367 foreground PCs, 507 branch outcomes, 68 dispatch targets and 82/90
public ABI entries. NMI/init/live-only PCs are not counted as foreground-corpus
coverage; unobserved paths remain listed by the collector. Full ending/death
histories and broad AI navigation histories still need continuous qualification.

The fixture occupies 49,562 flash bytes; the live renderer/loader/game image
occupies 53,610, below the 60 KiB application limit with no code overlays. Both
are packaged with the existing appended 63,440-byte payload. The only deployed
file for the prototype is `default/SpyLiveWorld.uze`, renamed `SpyVsSpy.uze` in
the SD root. All assets still come from the immutable original ROM during make.

The live logic context aliases RAM-tile bytes $0100..$018F while scanout is blank:

| Native address | Logic-only contents |
| --- | --- |
| $0100..$013B | Device/APU counter state (60 bytes) |
| $013C..$0147 | Source clock (12 bytes) |
| $0148..$014D | NMI context and PPU high-address latch (6 bytes) |
| $014E..$016A | Source phase and pending bus operation (29 bytes) |
| $016B..$016D | Foreground context (3 bytes) |
| $016E..$017D | Banked DMA scratch (16 bytes) |
| $017E..$018F | Pad shifts/strobe and spare context bytes |

After each source NMI, the integration commits the 416-byte hot state and saves
this 144-byte context to SPI $15924..$159B3, immediately after published OAM and
before the background cache at $16000. Composition may then reuse all 55 RAM
tiles. After one visible physical field, scanout is blanked and both source hot
state and context are restored before the suspended native foreground resumes.
No source timing is synthesized from the duration of composition or VSync.
This is not an approved final pacing/fidelity compromise: the prototype blanks
between pictures and is far too slow, at about 12.4 million AVR cycles per
steady publication (about 0.43 seconds). Profile source phase/work overhead and
wait-loop execution, then build incremental composition and exclusive SPI
scheduling before claiming a real-time port.

The independent live oracle executes the original ROM continuously through
initialization, controller movement and release: 841,593 foreground instructions,
28,927 NMI instructions, 86 NMIs. Both controllers move their spies in opposite directions and stop on release.
Each of eight publications matches source
RAM, PPU/OAM, modeled APU/device state, phase, clock and virtual registers.
491,520 composed pixels and a complete 61,440-pixel uncropped beam match original
CHR/state; scanlines remain 1,820 cycles. The bounded test leaves 47 untouched
stack-guard bytes. This is not a whole-game stack/capacity proof. Results and
images are in `data/tests/live-world/`; the timing collector writes
`data/tests/timed-world-summary.json` with explicit source coverage gaps.

AVR `--relax` changes calibrated video CALL/JMP durations and can replace a
four-byte CRT JMP vector with RJMP/NOP, reducing IRQ entry by one cycle.
`src/live_world_video.S` retains the original full-width CALL/JMP encodings with
native target relocations. `tools/fix_live_vectors.py` restores shortened CRT
vectors in the host-linked ELF before objcopy/packrom, retaining all addresses
and nonvector bytes; its source-bound report is generated under
`data/native/live-world/`. No shared kernel file or runtime flash is modified.
The beam test caught and corrected both raster-call and vector-cycle changes.

Waveform audio still uses the null mixer, input latch latency is unqualified,
and this prototype has no rollback transport. Broader original captures,
ending/death/transition histories, all valid scene capacities, physical hardware
and a retained picture during simulation still need verification/integration.

## Source and reuse audit

The current conservative map contains 19,215 code bytes, 180 dispatch-table
bytes and 13,307 reviewed asset/lookup bytes, leaving 60 unresolved PRG bytes.
`analysis/data_regions.json` records the reviewed ranges, evidence and byte
hashes. Analysis rejects code/data overlaps or changed region bytes and still
reassembles the complete original PRG without changing a byte. Reviewed ranges
currently cover countdown, direction/walk tables, room layouts/maps/colors,
room graphics and interaction records, the NMI outline and full metasprite
catalog. `tools/audit_reviewed_title_data.py` additionally checks all 447 title
record/payload bytes through the existing ROM extractor, 48 bytes of original
intro text through exact pointer/terminator checks, and the six bounded room
boundary offsets. Its source-bound report is
`data/analysis/reviewed-title-data.json`. The directly verified $856F wrapper described below adds 15 recovered code
bytes. Unreferenced bytes at $C95B..$C964 and $FFC8..$FFF9 remain unresolved; they are not guessed as padding
or treated as executable without evidence. This classification does not implement
the original intro pacing or finish native gameplay integration.

Reset is `$8000`, NMI `$8066`, IRQ `$FFC7`. Reset eventually jumps to `$99E3`.
The orchestration routine at `$9A43` calls many player/world helpers; its exact
frame semantics need captures. `$80A6` refreshes both pads into `$09/$0A`.
`$8990` maps the low nibble of `$1B` through the table at `$8904`; `$899B`
steps one coordinate using that result. Both now have native helpers in
`src/direction.S`, checked through original 6502 execution and native AVR
execution over 1,280 cases. They are not yet integrated into the game loop.
`$92FE` starts OAM/PPU updates.
The NMI increments `$0C` and calls `$CD06`; interrupt-driven state updates must
be inventoried before defining a deterministic simulation tick.

The requested neighboring projects were found at:

| Project | What to evaluate |
| --- | --- |
| `/home/datastream/dev/uzebox-master/demos/smb3` | Asset analysis and Mode 748 SPI tilemap setup; its executable switching/flash-loading architecture is excluded |
| `/home/datastream/dev/uzebox-master/demos/Gauntlet` | Native assembly helpers, asset packing, palette composition, timing and networking fixtures |
| `/home/datastream/dev/uzebox-master/demos/Zelda3` | Original-ROM reference comparisons, SPI asset loading and assembly migration practices |
| `../MortalKombat` | Existing Uzenet snapshot/replay/state-CRC fixtures, confirmation-gated audio |

The default runtime links common Uzebox video-core and null-mixer assembly,
with project-owned assembly startup and raster code. Mode 13 sync framing and
stock controller protocol carry their original attribution. No sibling project
or shared kernel file was modified. The earlier Mode 74 diagnostic is obsolete.

## Current executable integration

The default `STREAM=1` resident build uses `src/stream_main.S`,
`src/stream_runtime.S` and `videoModeSpyStream/`. It boots the native title,
accepts both controllers in options, and initializes the selected game through
exact source `$9A00..$9A13`. The initial room picture adds an explicit native
`$89B9` animation, `$9BB4` projection, `$9B55` sprite and services 7/2 sequence.
This is a static setup checkpoint, not the complete `$9A43` gameplay frame.

| AVR data addresses | Default stream allocation |
| --- | --- |
| `$0100..$07DF` | 55 drawable packed 4bpp cache tiles |
| `$07E0..$07FF` | Guard tile / composition scratch |
| `$0800..$0BFF` | Four BG LUT pages / composition scratch |
| `$0C00..$0CFF` | Sixteen-color foreground pair LUT |
| `$0D00` | Foreground LUT closing vertex |
| `$0D01..$0FD0` | 960 packed six-bit cells (720 bytes) |
| `$0FD1..$1012` | Two 33-byte decoded raster rows |
| `$1013..$1029` | Stream enable and kernel globals |
| `$102A..$1034` | Composition, storage and runtime state |
| `$1035..$10FF` | Stack headroom, 203 bytes |

The 416-byte source working set aliases metadata at `$0D1C..$0E1B` and
`$0E34..$0ED3`. Logic loads it only after scanout is blanked and commits it
before rendering. Every presentation rebuilds metadata and composes OAM before
arming a complete image at a fresh field boundary. Active scanout owns SPI;
blanked logic/rendering owns SPI. No concurrent SD/game SPI traffic is allowed.
Idle menus retain their image; changed input runs an iteration plus a cleanup
iteration so transient Select cursors follow source state. Metadata-only
updates read source attributes; unchanged background pixel bytes stay in SPI.

Screen setup/fades use immediate video-only wait ticks and latched input.
Source CPU work time, NMI `$0C`/audio, title/demo pacing and visible fade/intro
scheduling remain unfinished. Blank updates are a temporary integration aid;
they are not evidence that gameplay/replay fits a field deadline. Current
resident code is 28,956 bytes and the sole package remains 125,392 bytes.

A link-only audit forces the currently implemented gameplay-stage roots into
that same resident renderer/loader build. It measures 56,836 program bytes,
leaving 4,604 below the 60 KiB application limit before missing code. Action
I/O and instruction work use test observers solely to resolve the required
callbacks; the audit derives its work observer from `tests/time_expiry_fixture.S`
without that fixture's main. There is no production audio/work binding yet.
This diagnostic ELF must not be deployed. The ELF, exact compile/link commands, roots, object/source hashes and
explicit missing scope are under `data/tests/resident-budget/`. Reproduce with
`python3 tools/check_resident_budget.py --link-log data/tests/apu-bus-build.log --test-action-io --test-work-instructions`.
This is a partial flash measurement, not gameplay integration, a runtime
stack/timing test, or proof that the full game fits.

`runtime-test` compares all mode/level setup paths against original execution
and checks decoded pictures, selected full beam frames, metadata quadrants,
register ABI, flash invariance, SPI ownership and stack guards.
The current run passes all 24 selections, 520 original/native routine calls
plus 24 queue-flush boundaries, 4,485,120 decoded pixels and 245,760 beam
pixels. It exercises 16 metadata probes covering every attribute byte under
all four logical NT selectors. Setup uses 32 cache tiles and leaves at least
88 untouched stack-canary bytes. These are measured paths, not a complete-game
capacity/stack bound. `current-binding.json` verifies the matrix-tested UZE,
smoke-tested UZE and current ELF program bytes agree; debug ELF hashes can
change across rebuilds because GCC records random assembler temporary names.

## Legacy bank raster and SRAM (`STREAM=0`)

The native raster displays the complete 256x240 logical picture using 32x30
8x8 destination cells. Each encoded 4bpp byte indexes an adjacent color pair
in a 256-byte lookup table. An Euler walk supplies all 225 ordered pairs of
15 colors, so two LD operations emit the colors without nibble shifts. Tile
intervals repeat 6,6,5,6,6,6,5,6 cycles, totaling 46 per eight pixels.

| AVR data addresses | Allocation |
| --- | --- |
| `$0100..$07DF` | 55 drawable packed RAM tiles |
| `$07E0..$07FF` | One black guard tile, encoded byte `$FE` |
| `$0800..$08FF` | Pair palette; entries `$FE/$FF` forced black |
| `$0900..$0CDD` | 30 rows of 32 visible tile IDs plus one guard ID |
| `$0CDE..$0CFF` | Reserved alignment gap |
| `$0D00..$0D1B` | Kernel, atlas/title/storage status globals |
| `$0D1C..$0E1B` | 64 working OAM records (256 bytes) |
| `$0E1C..$0E33` | Sprite colors, pointers, flags and cache count |
| `$0E34..$0F23` | Per-line sprite admission (240 bytes) |
| `$0F24..$0F91` | Dynamic cache cell addresses (110 bytes) |
| `$0F92..$0FC8` | Original background tile IDs (55 bytes) |
| `$0FC9..$0FDF` | Row/palette/cell scratch and 16-entry sprite pair LUT |
| `$0FE0..$0FE5` | Front-end phase/status, iteration count and latched pads |
| `$0FE6..$10FF` | Legacy frontend stack headroom, 282 bytes |

Tile IDs 8..63 address SRAM directly; 128..255 address 128 flash tiles.
A field-latched bank XOR selects an aligned resident 4 KiB ROM bank without
changing pixel cadence. Change bank, palette, map and cache together in vertical
blank. The initial fixed bank is at `$1000`, with other data/code after `$2000`.
The linker fixes `.bss` above video buffers even when `.data` is empty, and
explicitly pulls the assembly CRT BSS-clear routine into the executable.

Every VRAM row ends in guard tile 63. Its first pixel turns the DAC black only
after all 256 logical pixels have been emitted. The subsequent timer interrupt
normalizes instruction-completion jitter and unwinds the render call. This
avoids truncating the last pair while the ISR aligns its cutoff. The guard
uses encoded `$FE`, not `$FF`: LD X+ on offset `$FF` would change the palette
pointer's high byte. HSync is 1,820 clocks; active pixels occupy cycles
299..1770, with black from cycle 1771. Synthetic varying-color edge tests are
required because repeated-color margins conceal missing final pixels.

The title is decoded directly from `$D664/$D68F` background records and
`$D708/$D758` sprite records. Its original nametable, 43 sprite records and
reference viewport match NES execution. The legacy build supplies 118
background ROM patterns and composes the 43 original sprites at runtime into
45 RAM cells. It has seven original NES color codes.
The capture audit finds up to 44 RAM patterns in selected gameplay checkpoints
assuming a different ideal 128-pattern background bank for each checkpoint.
This is not a resident-bank allocation or a worst-case bound.
The build extracts 124 gameplay metasprite records spanning `$A95D..$BE14`
and expands 216 draw commands (`$00..$D7`) through `$8A19`'s tables. The
asset oracle executes original `$8A19/$8F37/$916A` for 7,776 origin/count
cases, including OAM wrap and the source's equality-to-64 capacity gate.
The native OAM builder in `src/oam.S` now matches all those cases on AVR.
Its emitted OAM/count contract excludes original graphics-service pad refresh
and wait timing, which must be represented by the source-equivalent scheduler.
Per-scene bank selection, runtime background construction, palette changes
and all room artwork still need integration with game logic. The 15-color scene limit must be
audited; no palette loss, cropping or scaling is accepted as a final compromise.

### SPI background raster (default)

`videoModeSpyStream/scanout.S` removes the resident background-bank requirement
for the default backend. It streams an original four-color background
at two bits per pixel while retaining 55 internal packed 4bpp tiles for cells
modified by sprites. Both paths emit eight pixels in 46 clocks, with the same
6,6,5,6,6,6,5,6 intervals, 256x240 picture, 1,820-cycle lines and black cutoff
at cycle 1771. Instructions stay in resident flash; external bytes are pixels.

Four BG palette pages repeat a closed four-color Euler walk every 16 bytes.
A streamed byte holds two pair tokens, covering four pixels. LD/LDD read the
two output colors without masking or changing the palette pointer; SWAP
selects the other token. At `$xxFF`, the second color comes from the next
page's first entry, which must share the universal background color. BG pages
occupy `$0800..$0BFF`; the foreground's sixteen-color table occupies
`$0C00..$0CFF`. All 256 ordered pairs are available. A closing vertex at
`$0D00` equals its first color, making LDD valid even for pair `$FF` without
advancing the pointer. That first color shares the BG universal color. The
guard uses the encoded black/black pair, which may differ from `$FF`: the
title's universal color is nonblack. The mixed test preserves 28 distinct DAC
values across independent BG and foreground palettes. Full-game cache and
palette occupancy remain to be audited, with no reductions accepted as final.

Cell metadata uses four 6-bit symbols per three bytes, 720 bytes total.
Symbols 0..54 select RAM tiles 8..62; 55 denotes guard tile63; 56..59 select
the four BG palettes. Two decoded rows use 66 bytes including guards. Each
scanline decodes four cells of the next tile row during the front porch;
startup primes row0 and the first four row1 cells. Row29 prepares row0 for
the next field. Decoder paths are cycle balanced across palette/RAM symbols,
even/odd rows and the metadata wrap. Metadata starts at `$0D01`, after the LUT
wrap byte. The standalone test fixture leaves 208 bytes for stack; the
integrated runtime leaves 203 bytes.

`src/stream_config.h` reserves SPI `$16000..$19CEF`: 240 scanlines of 65
bytes each. Each line has 64 picture bytes and one padding byte. This absorbs
the guard tile's prefetch while preserving a continuous SPI transaction across
the active field. The field closes RAM CS before returning to main. The caller
must own the bus exclusively during active scanout; foreground SPI operations
cannot simply be interrupted and resumed across this transaction. The setup
runtime blanks scanout before taking ownership; realtime gameplay still needs
bounded scheduling.

`src/stream_background.S` is the native producer for this format. Given source
PPUCTRL and effective PPUMASK, it reads the live source nametable/attributes
and cached original CHR, selecting either CHR bank and applying vertical NT
mirroring, BG disable and left-column clipping. It generates all 15,600 stream
bytes and 720 metadata bytes. The build creates its pair-conversion tables
under `data/stream/`, recording the CHR section's payload offset; no captured
screen is linked into production assets and the payload/package sizes do not
change. The producer preserves source SPI state/assets and the AVR saved-register
ABI. While blanked, it uses BG palette pages as a 1 KiB NT scratch buffer and
the first 48 RAM-tile bytes as conversion scratch. Native composition and
palette binding follow it through `src/stream_sprites.S`.

That compositor reads original published OAM, source palettes, NT cells and
decoded CHR directly from canonical SPI storage. It processes OAM in ascending
order, counts transparent/clipped sprites toward the per-line eight-sprite
limit and tracks opaque pixel ownership independently of original BG opacity.
Behind-BG ownership prevents a later front sprite from leaking through an
earlier opaque sprite. Horizontal/vertical flips, right/bottom clipping, Y=$FF
hiding, left clipping and BG/sprite disable retain NES semantics. Cache cells
are allocated only when needed; fresh BG metadata is required on entry.

During composition, `$0800..$08FF` holds OAM, `$0900..$091F` source palette
codes, `$0920..$092F` the sixteen foreground codes, `$0930..$0A1F` line admission
counts and `$0A20..$0BD7` ownership bits. `$0BD8..$0BFF` holds a BG tile and its
opacity. The guard tile is temporary sprite CHR scratch and is restored on
return. Original BG opacity for 55 cells occupies SPI `$1A000..$1A1B7`.
The native binder then replaces all five LUT pages with DAC values. The RGB
conversion table is calibration, not substituted game art. All CHR and game
palette codes still come from the ROM/runtime producers.

`color-reference` uploads each of the 64 palette codes through the original
PPU update routines in isolated FCEUX, records PPU palette readback and checks
flat screenshots. It never modifies the ROM. `tools/nes_colors.py` retains the
measured conversion constants; the existing seven title codes agree. Original
reference screenshots independently match all 401,408 visible RGB pixels.
The Makefile emits the full conversion metadata under `data/stream/`.

`stream-sprite-test` passes 15 cases and 675,840 decoded native picture pixels.
They include seven retained checkpoints, synthetic priority/flip/clipping and
sprite-admission cases, sixteen required cache colors, and explicit tile/color
exhaustion, unsupported-mode and stale-map rejection. Status 1 denotes cache
exhaustion, 2 color exhaustion, 3 unsupported 8x16/grayscale/emphasis, and 4
invalid initial metadata. None is a request to omit pixels or reduce colors.
Source CPU/PPU data, the BG stream and external guards/assets stay unchanged;
saved registers, row buffers and stack margins are checked. The measured trace
retains 130 untouched stack bytes above static storage and takes up to 795,883
AVR clocks per composition, so incremental work remains necessary.

`stream-background-test` passes 39 cases: both complete CHR banks, four NT
selectors, four masking/clipping configurations and seven retained original
checkpoints. Each compares 18,404 stream/metadata/source-video bytes, saved
registers, untouched internal scratch boundaries and external guards/assets.
Full conversion takes 1,721,546..2,217,896 AVR clocks with display interrupts
disabled, so gameplay needs incremental updates rather than rebuilding every
background each frame. `stream-video-test REFERENCE=../data/reference` passes
24 scenes and 1,781,760 actual beam pixels, including each scene's first active
field and five repeated-field checks. Seven backgrounds and seven complete
original pictures are built by the native renderer before scanout; seven other
full pictures retain host reference composition as raster-only test inputs.
All 256 foreground pair tokens and a 28-color mixed scene are exercised. This
validates native rendering and color conversion, not gameplay timing, shared
bus scheduling, physical hardware or complete gameplay.
The default binary uses this renderer through title, options and the static
room setup checkpoint described above.

`src/compositor.S` restores previously modified map cells, evaluates the
first eight OAM records intersecting each scanline, then draws in reverse OAM
order. An opaque lower-index sprite behind opaque BG restores the original BG
pixel over any later sprite, retaining ownership semantics. Background assets
are keyed by both color pixels and original 2bpp opacity. Equal output colors
must not erase the distinction between transparent and opaque background.

The inner loop composes aligned pixel pairs, including odd-X edge pairs. Fully
opaque pairs bypass destination decode/re-encode; partial pairs preserve the
other component. A 16-entry palette-pair cache and a current-cell cache reduce
lookup work. A cell receives its own RAM tile; composition currently does not
deduplicate identical resulting tiles. Exhaustion returns status 1 explicitly.
A caller must not present the partial frame and must revise the cache/mode or
work scheduling rather than silently omit sprites.

Compositor fixtures verify 491,520 actual raster pixels across title/gameplay
captures and synthetic priority/flip/clipping cases, repeat composition and
full map restoration. A separate fixture forces cache exhaustion and checks
the guard remains intact. Original captures are verification inputs only;
normal title assets come directly from ROM records. Source 8x16 sprites,
PPU emphasis/grayscale and realtime background updates are not implemented by
this compositor; audit whether the full game uses those features.

Measured full composition costs 112,314–135,132 clocks in the sampled gameplay
scenes and 167,389 for the title. This is too slow for a vertical blank. The
normal title composes with interrupts disabled before starting display. It is
not evidence of a realtime gameplay frame budget. Further dirty-cell caching,
worker scheduling during horizontal blank or another measured video strategy
is necessary before integrating game/audio/network work at source cadence.

The internal SRAM budget cannot also hold a complete 2 KiB source RAM image.
The flat helper oracle uses such an image in a separate raster-free executable;
this is an oracle convenience, not a production memory layout. A second oracle
now executes the same helpers with the SPI-backed working set described below. External SPI
RAM is approved for assets, world state and rollback history. Establish its
minimum capacity from actual allocations and measured accesses. Keep
raster-critical scratch internal. SD reads must use the appended payload in
the same UZE. No separate runtime files, Bootlib runtime flash loads, program
flash writes, overlays, or executable switching are allowed. Initialize resident
SD/filesystem access without depending on bootloader handoff mailboxes.

Account for shared SPI bus ownership, transfer latency and replay work in the
frame budget. Asset reads cannot become authoritative clocks. The currently
measured raster has null audio and no UART/storage traffic; hardware and the
finished audio/network load still require timing checks.

## Resident storage

`src/storage_spi.S`, `storage_fat.S` and `storage_load.S` implement a resident,
read-only SD loader in AVR assembly. The normal `make -C default` enables it
before title initialization. Its root short name is `SPYVSSPYUZE`, so deployment
uses only `SpyVsSpy.uze` in the SD root. `STORAGE=0` selects the earlier
storage-independent title diagnostic while game integration remains incomplete.

SD initialization starts at F_CPU/128, supplies CMD0/CMD8, polls ACMD41 (or
legacy CMD1 on rejection), examines OCR/CCS and sets 512-byte blocks for SDSC.
Transfer and response/token waits are bounded. SD is deselected and clocked
before RAM transactions on the shared bus. RAM is put in sequential mode and
the common kernel's assembly size probe must find at least 128 KiB. No Bootlib
mailbox or handoff state is consumed, and no executable code is fetched or
written after launch.

The FAT parser accepts 512-byte FAT16/FAT32 BPBs, either directly at sector 0
or in supported MBR partition entries. It validates geometry and FAT capacity,
honors the selected active FAT, searches root 8.3 entries, and follows directory
and file chains. Reserved/bad/free/out-of-range clusters are rejected; a volume
hop bound and Brent cycle detection prevent cyclic traversal. FAT12, exFAT,
GPT, long-name lookup and subdirectories are outside this loader's contract.

The cache path checks the UZE signature, program bound, appended dependency
length and file size, follows 121 file sectors to `$F200`, and copies 63,440
payload bytes into SPI `$00000..$0F7CF`. It then reads every cached byte back,
computes reflected IEEE CRC32 and compares the build-generated constant.
Only a successful readback marks the cache valid. `data/storage.inc` comes
from the same ROM asset build as the payload; it adds no runtime file.

The 512-byte SD sector buffer aliases the first RAM tiles. The 96-byte context
aliases the start of per-line compositor scratch. Both are cold-load workspace:
video interrupts stay disabled while loading, then title setup reconstructs
the tiles and scratch before scanout. The default stream runtime leaves 203 bytes of stack headroom and uses
28,956 program bytes; `STORAGE=0` selects the legacy title-only diagnostic.
Native title/room producers read cached PRG and CHR, then the native renderer
builds the SPI background and internal foreground cache.

Provisional 128 KiB external allocation, not yet an implemented state format:

| SPI addresses | Purpose |
| --- | --- |
| `$00000..$0FFFF` | Read-only asset cache reservation (current payload 63,440 bytes) |
| `$10000..$107FF` | Active source-state baseline, 2 KiB |
| `$10800..$14FFF` | Eight provisional `$900`-byte history slots |
| `$15000..$1FFFF` | Work/cache region, 44 KiB; now includes native video inputs below |

`make -C default storage-test` executes 45 actual-AVR FAT cases using a sparse
block-device mailbox, then nine actual-peripheral SD/SPI tests. The latter
start after normal UZE installation, explicitly reset the card before the
resident init, compare the full cache, preserve every byte outside it, inject
SD/RAM corruption and response/token failures, and compare all flash bytes
before/after resident execution. The emulator card is SDSCv2/FAT16; FAT32 is
covered by the block-device fixture, while SDHC and hardware remain unverified.
Successful whole-cache load/readback takes 13,877,267, 26,768,323 and 41,166,856
AVR clocks under the emulator's FAST/NORMAL/SLOW card presets. Those are cold
load costs, not a realtime gameplay streaming budget.

## Native state working set

`src/state_cache.S` transfers a 416-byte subset between the canonical source RAM
image at SPI `$10000` and phase-shared internal scratch:

| Source offsets | Internal working storage |
| --- | --- |
| `$0000..$00FF` | `spy_oam`, 256 bytes |
| `$0400..$047F` | First 128 bytes of `spy_line_admission` |
| `$07A0..$07BF` | Next 32 bytes of `spy_line_admission` |

These ranges cover hot accesses of the earlier gameplay helpers. Graphics and
room routines use `src/source_data.S` for coherent access to other source RAM
and cached PRG data, without expanding the working set. `src/state_access.h`
maps constant source offsets to the native working addresses in
`SPY_BANKED_STATE=1` builds. Other constant working-set addresses fail assembly
until their access is implemented. Flat oracle builds retain the
original 2 KiB pointer-relative interface; neither build interprets 6502 code.

Load the working set before logic, commit it before OAM construction/composition,
and keep the shared SPI bus under caller control. In the legacy bank layout, RAM tiles, VRAM, palette and the 80 unused
line-admission bytes are untouched. In the default stream layout this working
set aliases raster metadata: blank scanout and rebuild metadata/composition
after committing, as specified above. The
source NMI clocks are not yet integrated; these helpers do not establish a
complete source-equivalent simulation boundary.

`make -C default banked-oracle` runs the original generated cases and any
available captured helper calls against the SPI-backed AVR implementation.
It compares canonical-state CRCs and every changed byte, protects other renderer
SRAM with sentinels, and checks the load/commit call-saved register ABI. The
current ranges take 7,774 clocks to load and 7,765 to commit without raster
interrupts. Their total 15,539 clocks is a CPU cost; wall time with scanout,
full gameplay, audio and network replay still requires measurement. The normal
title invokes the working-set transfers for cold graphics production, but it
still has no native game loop.

## Source routines and scheduler evidence

`src/room_data.S` and `src/room_draw.S` now translate the complete original
room-draw path `$CA96/$CA89` with its data dependencies. Native routines compute
room/edge indices, read layouts through `$BC/$BD`, test object flags, decode
packed door/lock/stair state, clear world arrays, select player/status palettes,
prepare rectangle commands, construct the viewport outline and add the level
exit. All table/graphics data comes from the cached original PRG. The modules
use the source-state ABI in `src/source_abi.h`; query values use `r22` and
status uses `r24`. Index/color queries return their logical RAM result, rather
than reproducing the original A/X/Y register ABI.

Direction `$FF` in `$C9CB` is a noteworthy source case: its doubled `$FE`
index reads the bytes at `$CAF1/$CAF2`, which point to `$CB16`. The native
routine preserves that parameter-loading alias, dispatch scratch and result,
including all eight input nibbles selecting it. It does not treat those masks
as one of the intended movement directions or execute source opcodes.

`make -C default room-oracle` runs separate data and rendering fixtures; `-j2`
can execute them independently. The rendering suite covers every one of the
560 level-grid cells, all original object commands, both viewports and exit
publication. It compares the complete non-stack source RAM and video state,
query values, explicit pad/wait boundaries, call-saved registers and 126,940
SPI guard bytes including the read-only asset cache. Room-wide waits call
`spy_gfx_wait` with kind 3; `$829A`'s three-tick countdown uses kind 4. Test
adapters apply the same video-only tick at the source wait instructions. They
exclude work time, full NMI/audio and interruption inside copies. The routines
are not yet connected to the normal title build as a playable game.

The current room suites pass 5,739 data cases and 720 render cases, checking
48,815 pad samples / 4,970 video callbacks across data and rendering fixtures.
`make -C default room-benchmark` measures 23 entry points from the verified
fixture, rechecking their source/video effects. Representative CLI costs are
148,423 AVR cycles for the viewport outline with six video-only callbacks,
44,786 for an object rectangle with one callback, and 290,455 for room draw
plus attribute publication with nine callbacks. These measurements exclude
the active raster, full NMI/audio and original interrupt phase; they do not
establish an integrated realtime game budget. Binary/oracle hashes bind the
report under `data/tests/room-render/benchmark.json`.

`tools/room_assets.py` extracts and validates the eight level maps, their 197
active rooms and room-color maps, 121 layout flag records, 33 object-directory
entries/31 unique rectangle records, and 15 interaction pointers/14 unique
coordinate-pair records. Active cells must remain inside the matching color
region; graphics/probe records must tile their source spans without gaps or
overlap. Provenance and typed files live under `data/rooms/`, while runtime
deployment remains the one UZE. `room-asset-oracle` checks all probe records
against original `$96F6` execution over 30,720 cases, including both players,
return flags, object-bit results and conditional Y snapping. This is source
asset validation, separate from native gameplay integration.

`src/interactions.S` implements the complete `$96B3/$96BE/$96F6/$975A`
probe path. Candidate pixels are adjusted with original direction tables and
byte wrapping before shifts. Source ordinals are tested from 15 down to 1;
the first matching enabled record wins. Mask writes to `$32/$33` and conditional
candidate/saved Y snapping are preserved. The native `$FF` hit / `$80` miss
value is explicit: the original miss returns with Z set by `CMP #$80`, despite
A being nonzero. It must not become a generic truth test.

The module also translates facing `$98F5`, argument copy `$9933`, player clear,
spawn and initialization `$9990/$99A5/$9974`, adjacency `$8D6E`, room crossing
and arrival `$CC84/$CCC9`, stair animation `$CCE4`, and combined entry `$CC37`.
Spawn directories/records and arrival positions are extracted by the Makefile;
both spawn cells must belong to active rooms. Adjacency and crossing implement
the four defined direction branches. Their `$FF` dispatches target I/O or the
middle of an instruction; those unsupported native API cases return 2, rather
than executing arbitrary source bytes. Projection and facing retain their full
byte-input behavior, including the original ROM window for direction `$FF`.

`interaction-oracle` passes 2,778 probe, 2,992 state and 198 complete entry
cases. Entry fixtures cover all 197 active rooms across all levels, with both
viewports, palette update, original rectangles and stair-state restoration.
`tests/source_call_fixture.S` supplies a host-selected linked AVR function
pointer, actor argument, state transfers and explicit video callbacks. This
test-only driver contains no original opcode fetch or dispatch. Each case
compares 3,972 source CPU/video bytes and query results, preserves call-saved
registers/renderer SRAM, and guards 126,940 SPI bytes outside active work.

`interaction-reference` uses a new isolated directory and leaves previous
helper/scheduler captures intact. Hooks pair actual call entries/returns using
the source stack and count NMI epochs; 23 sampled calls with intervening NMI
are excluded. All 951 written calls match standalone original execution,
including source return A, then pass on native AVR. The observed set covers
all 13 captured probe/init/geometry entry points, with 72 both-player searches
and 531 record scans. Its capture/report/hook hashes are recorded. This is a
routine-state check on generated gameplay, not a completed native simulation.

`interaction-benchmark` measures 14 current native entries from the verified
fixture. Representative CLI costs are 17,822 AVR cycles for one-player object
detection, 36,373 for both players, 8,315 for initialization, and 233,304 for
combined entry with nine explicit video-only callbacks. These include current
SPI/state traffic and exclude active raster, full NMI/audio and source phase.
They are not a realtime deadline proof; both-player detection already needs
substantial optimization before sharing the field budget with game/render work.

`src/world_items.S` translates level seeding `$843A`, store `$DDD5` and its
double-store entry `$DDD2`, trap nibble insertion `$DDB2`, clear `$DDFF`,
untrap `$DE14`, dirty flag `$DEB7`, inventory union `$DECA`, item reads
`$DEF3/$DEED`, dirty reactions `$DF72/$DF67`, room search `$85EA` and held-object
erase/release `$DFA0/$DFB9/$DFB2`. The APIs use the same source-state/actor/status
ABI as interactions; item read returns original A explicitly in r22.

The six item tables retain original addresses and 72-byte strides. Store guards
preserve `CMP #$06`'s subtraction N bit, including high input-byte aliases;
unsupported peripheral pointer accesses return status 1 through the native
data adapter. `$DDD2` executes two writes, because a first write can alias
the room selector used by the second. Exact object masks select read slots;
multi-bit `$32+X` values fall through to the original `$33+X` test. These
routines do not implement arbitrary original instruction dispatch.

`$85EA` visits rooms in source order and wraps at 70. Within each active room,
slot priority is 4,1,3,2,0,5; occupied low nibbles are skipped and a successful
write retains the high trap nibble. The original helpers discard their own
6502 return address on success. Native code instead returns normally at the
same semantic point and preserves source `$8C`. Like the source, the search
requires a free eligible slot and otherwise does not terminate. It is not a
bounded renderer operation or a proven realtime workload.

The build extracts the eight seven-record placement lists, item IDs, six table
pointers and inventory masks. Every placement is checked against the matching
active room and object flag. `world-asset-oracle` compares 16 original seed
calls, including ASL aliases, against independently decoded plane contents:
112 placement checks and 6,912 plane bytes. Deployment still requires only the
UZE; typed binaries and metadata under `data/world/` are build intermediates.

The separate world-item reference hook records original entry/return stacks
and NMI epochs. Its current scripted run observes setup, with four sampled
calls spanning `$843A` and `$DDD5`; it does not exercise pickups or traps in
live play. Native state/render fixtures supply the broader rule coverage.
Graphics waits continue to use video-only test callbacks; whole-game timing,
audio effects and integration into the main update loop remain unfinished.

`world-item-oracle` passes 7,023 state cases and 1,093 render/release cases;
the latter match 165 video callbacks and 903 pad-sampling boundaries. All 16
native entry-point ABIs, source state/video bytes and memory guards pass.
Cases include all 432 physical item-plane bytes, absolute-index page crossings,
high-byte pointer aliases (including a first store that changes the second
store's room selector), all item-mask bytes, both floors, all eligible drop
slots across all levels, room wrap and every held-object rectangle command.
Source/code/fixture hashes bind the reports to the tested implementations.

The verified CLI benchmark records 8,722 AVR cycles for a level seed, 886 for
the representative item read, and 6,295 for its selected drop search. Erase
and release fixtures take 9,196 and 9,285 cycles with no video wait in those
particular states. The drop measurement is not a worst-case bound, and these
costs exclude raster/full NMI/audio timing and outer state load/commit.

`src/map_view.S` implements the viewport-clear requests `$826D/$8274`, countdown
`$829A`, map view `$DAD1`, background/caption/cell producers `$DB28/$DB62/$DB92`,
and complete map entry/exit `$87D9/$87EF`. It preserves both clears on map
entry, the per-row flush order, optional floor caption, three-tick waits,
six-plane item snapshots at `$0513`, and palette restoration. The caption
retains the subtraction N-bit condition for every source Y byte. Raw map
producers take source actor X in r22 and source Y in r20.

`src/game_ui.S` translates border/base UI `$818A/$8229`, the four labels,
both empty HUD panels, health-bar generation/text/init `$882B/$886B/$8890`,
and document icons `$88B7/$88BC`. All rectangles, glyphs, coordinates and
pointer directories come from the original PRG. Health inputs retain their
full byte behavior, including writes beyond the ordinary six-character bar.
The Makefile extracts 260 additional reviewed bytes under `data/setup/` and
validates seven border lines, six border rectangles, three empty bars, four
document records, the map rectangle, directories and mask bytes.

`src/game_setup.S` combines original `$84F3` in native AVR: scene clear,
world/player/item initialization, level-pointer selection, optional map intro
`$FB1B`, full UI, health bars, both room views `$8560`, palettes, clock/HUD
initialization and final fade. The original `$82E7` helper's HUD request is
fulfilled explicitly. The intro retains source text and glyph bytes, level
conditions, suppressed floor captions while `$EA` is set, and Start-edge or
48-by-255-poll dismissal. `$E663` uses the controller callback and original
indexed held/edge flags. Raw `$FBAB/$E663` take source Y in r20. These APIs
preserve r2-r17/Y and return status in r24; `$E663` also returns the edge in r22.

`tests/setup_call_fixture.S` and `tools/setup_oracle.py` add original X/Y
arguments and checked fade-delay counters to the state/video oracle. They
compare 3,972 bytes per case, source query values, all callback boundaries,
call-saved registers and memory guards. As in earlier palette tests, every
busy-loop delay gets one video-only tick; this is an explicit fixture model,
not a source NMI phase or physical fade timing claim. Each original busy loop
still executes in the desktop reference; native callbacks receive its measured
1,793/115,329-cycle duration.

The map suite passes 1,847 cases and 2,893 video / 6,565 pad boundaries; HUD
passes 1,294 and 1,115 video / 1,891 pad boundaries; setup passes 681 and 4,404
video / 15,307 pad boundaries. Full initialization covers all eight levels,
intro shown/skipped and both countdown initialization branches. The additional
six timeout cases pass 330 video / 74,446 pad boundaries, covering wait, intro
and full initialization with no press or held Start. This found and fixed
an AVR counter-store flag-clobber bug that immediate-dismissal cases missed.

The separate reference capture retains original X/Y, uses stack-matched
returns and NMI epochs, and samples all 70 map cells from the intro plus
22 controller-edge calls. All 92 match independent 6502 execution and native
AVR, including 28 observed controller-refresh boundaries. Calls interrupted
by NMI are excluded; complete initialization is verified with generated
controlled waits rather than claiming a full timed capture replay.

`setup-benchmark` binds 28 measurements to these five current oracle reports.
Representative costs are 4,433 AVR cycles for an active map cell, 18,184 for
a valid health string, 1,694,670 for complete UI construction with 40 video
callbacks, and 6,016,694 for game initialization with 134 callbacks. These
are CLI-body costs with the explicit test adapters. They exclude physical
raster/full NMI/audio execution and outer state load/commit, and do not
establish the real source startup duration or gameplay deadlines.

`src/options_menu.S` translates complete options `$E56E`, its `$E5AB` polling
loop, labels `$E5FB`, instructions `$FD3F`, mode/level controls `$E6A4..$E74A`,
player flags `$9A29` and AI objectives `$FAE8`. It preserves the original
poll order, held-button suppression, Select/Start interactions, subtraction
N-bit tests, wrapped sprite positions, effect-before-level-mutation order,
and the ten-byte AI clear including `$07C2`. Controller samples remain
individual service boundaries, rather than one assumed sample per video frame.

`src/audio_control.S` translates `$CD33/$CD3D`. Music copies 19 consumed bytes
from each 20-byte header, clears the original cursor fields, initializes the
timers and enables the low four `$D3` bits. Effects copy five bytes, clear
their cursors and enable `$D3` bit `$10`. Directory indices retain ASL/INY byte
wrap and RAM/ROM pointer aliases; peripheral pointers return the data adapter's
unsupported status. The extracted directories contain two music and fifteen
effect entries, including two effect entries sharing one record.
These routines initialize audio state; the NMI sequencer, APU behavior and
Uzebox waveform/mixer output still need implementation.

Makefile extraction adds 312 reviewed bytes: ten label/instruction records,
cursor/player/AI tables and the audio directories/headers. Native runtime
reads these records from the PRG payload in the single UZE. The menu state
suite passes 2,008 cases, render passes 1,029 and complete flows pass 182.
The latter cover every ordinary mode/level combination and service-sampled
input streams for direction holds/releases, opposing inputs, Select cycling
and eventual Start. Render matches 18 video / 33,677 pad boundaries; complete
flows match 1,428 video / 14,245 pad boundaries. All fifteen native entry ABIs
and source CPU/video/guard checks pass.

`menu-reference` uses a separate fresh original run, adding Right, Down,
Select, Left and Up pulses on the options screen before starting play. Hooks
retain command A for audio calls, match return stacks and exclude NMI epochs.
All 42 captured calls match independent original execution and AVR, including
music/effect initialization, selector changes, cursor/level sprites, player
flags and AI initialization. Four interrupted calls are excluded. The 30
controller-sampling boundaries in the retained calls match too. This is
observed routine evidence, rather than a full timed native-game replay.

`src/oam_publish.S` supplies buffered `$9085` and a native `$8F37` service
wrapper. Both source OAM pages are outside the hot working set. Eight 32-byte
SPI reads/writes copy `$0300` to `$0200` using stack space, then `$7B` is cleared
and all 64 staging Y bytes become `$F0`. No extra persistent SRAM or live tile
scratch is used. The wrapper also preserves `$7A/$60/$5E/$5F` dispatch scratch
and the final controller refresh. Selectors other than 7 tail-call the verified
native service. Production uses linker `--wrap` for external service calls;
the original graphics module remains available unchanged as a baseline.

The publication oracle passes 532 original-code cases, including all 256 count
bytes, arbitrary staged/published OAM, unchanged pending video flags and every
defined wrapper selector. Another 248 cases run complete menus, game setup,
room/HUD paths and full intro timeouts with production-style routing enabled.
They preserve call-saved registers, working-set boundaries and the asset cache.
The title-only integration at this stage used 28,152 program bytes and a
288-byte reserved stack; native title pixels and 1,820-cycle lines passed. This validates
current routine effects and stack use, not interrupt placement within the
publication loop or the unfinished realtime scheduler.

`oam-publish-benchmark` binds the production-style and baseline fixtures to
their current oracle reports. Service 7 falls from 87,723 to 17,823 AVR cycles;
the selected complete menu iteration falls from 94,547 to 24,657, and full
screen setup from 2,402,105 to 2,123,450 with identical source effects and
callback boundaries. These are CLI body costs; raster, full NMI/audio and
outer state transfers are excluded. Source work accounting must still model
the original byte-copy phases rather than treating the shorter native work
duration as the original game's timing.

The legacy `STREAM=0` startup reaches interactive options through
`src/frontend.S`; the default stream runtime is described above.
`src/options_frame.S` translates the exact `$E56E..$E5AB` construction prefix
and `$E5B0..$E5AB` loop body as resumable native calls, leaving the source
`$0795` exit check to the caller. The direction/Select controls and Start use
the verified original routines. Native input explicitly converts raw SNES
bits to NES ordering and latches both pads across each iteration.

`tools/menu_screen_assets.py` builds the fixed options screen cache directly
from the original border/text/palette/CHR records. The ROM-derived nametable
is an analysis product, never a runtime map input. The live native nametable
is mapped by source tile/palette identity into a second resident 4 KiB bank
at `$2000`. This screen uses 33 background patterns and two sprite composites;
all three original visible color codes survive DAC conversion. Original
`$DA1D` changes the source BG CHR bank to 1 and sprite CHR bank to 0.

All menu sprites occupy aligned 8x8 cells. Eleven exact four-byte OAM
templates cover the three cursor positions and eight level stars. Each
presentation restores those cells and checks all 64 native published OAM
records, rejecting any unexpected live sprite. Select can publish two cursor
positions in the same iteration, for up to ten live records; this behavior
is preserved. No live RAM tile composition is required on this fixed screen.
Its OAM buffer uses otherwise idle RAM tiles, preserving the loaded source
working set. The black guard tile remains intact.

The front end blanks scanout while building the screen and services video-only
waits/fades immediately. `VideoModeVsync` keeps the frame flag alive while
blanked; normal raster timing is unchanged. Completed iterations commit their
state and wait for vertical blank before updating the map. Title entry waits
for button release. These are temporary presentation/scheduling adapters,
not original fade, demo, audio or NMI timing. Start sets source `$0795` and
leaves the confirmed menu visible; native game initialization is not handed
off yet. `frontend-test` checks the shipped binary at original 6502 boundaries,
all mode/level pairs, held inputs, both controllers and complete menu pictures,
including full beam output at the initial, maximum-level and Select-edge states.
Program flash is checked unchanged across the transition and controls.
The current shipped-binary run passes 143 original/native calls (3,972 state
and video bytes each) and 8,724,480 decoded native pixels. Three complete
beam frames add 184,320 actual AVR pixels with 1,820-cycle lines and correct
black cutoff. Projection takes 7,028..9,871 elapsed AVR cycles across this
trace, including sync interrupts. The stack canary retains 164 untouched
bytes above static storage during the tested startup/menu paths; this is
observed trace coverage, not a full-game stack bound.

Full-game pattern banks, composition scheduling, source work/NMI timing,
remaining rules, audio and rollback still need implementation and verification.

`src/graphics.S` ports source graphics services 0..16, including attribute and
palette buffers, tile submission and queue flush, text, 29 rectangle formats,
raw metasprites, single sprites, staged/published OAM and both HUD clocks.
It preserves source scratch fields and byte wrapping, including the signed
N-bit gate for a single sprite versus the equality-to-64 gate for metasprites.
Service 0 now uses `src/palettes.S` for the full fade/nametable clear path.
The public ABI takes a source-zero-page pointer and logical service selector;
it is not an emulated 6502 register/flag ABI.

`src/source_data.S` supplies typed data-pointer access to the cached original
PRG and source RAM, including all RAM mirrors. It accesses the loaded working
set coherently and accesses other RAM through SPI, so a later working-set commit
cannot overwrite a queue update with stale bytes. Program-ROM writes are ignored
as on NROM; peripheral pointers require their explicit native service. Tests
execute every source address, all mirrors and writeback on AVR, then compare
the full cached asset payload to prove it remains unchanged.

Graphics wait and sample callbacks are mandatory interfaces. Each nonempty
queue wait or outstanding-attribute wait must advance the source scheduler;
every original graphics-service return requests its own logical pad sample.
`graphics-oracle` applies identical video-only `$930C` ticks at those explicit
wait and fade-delay boundaries in both original 6502 and native AVR executions.
Its 2,443 cases compare CPU/video bytes and 801 video / 1,225 pad boundaries. They
include RAM countdown text, every rectangle format, every sprite count, wrapped
coordinates, palette/attribute writes, OAM publication, and `$8341` with its HUD
service, including all 124 source metasprite records. Call-saved registers,
renderer SRAM outside the working set, and 126,940 bytes outside active
source/video SPI regions are checked. They exclude source work time, audio
and interrupts inside publication.

`src/sprite_producers.S` translates `$8A19/$8AC7`, `$8B98`, `$9B82/$9B9B`
and `$9BB4`. The command decoder retains the original branches and reads the
original record pointers through the PRG cache. Unlike the older presentation
API in `src/oam.S`, it updates source scratch fields and staged OAM in source
RAM and calls the full graphics service, including controller refreshes.
The 2,368 sprite cases cover all 216 defined commands, every sprite count,
held objects and direction nibbles, both players' active flags and every view
mode byte. Commands outside the ROM catalog return an explicit error.

`src/map_sprites.S` translates `$DBEB..$DCD2` and the complete `$9B55` sprite
submission order. It reads the six original map buffers, preserves low-nibble
versus high-bit icon priority, handles both floors and player markers, and
retains the special reverse player order in the shared view. The 720 map cases
compare complete source/video state and 4,461 input boundaries. These routines
are built and tested as native assembly; they await game-loop integration.

`src/palettes.S` implements `$C539..$C5AD`, `$FE44..$FF6E`, `$8F87..$8FF1`
and the complete `$8542` scene-clear sequence. Palette selection follows the
original PRG directories; raw source CPU palette bytes retain all eight bits.
The fade operations retain the source CMP/BMI subtraction N tests, wrapping
increments and store-before-cap ordering. Save/restore uses the original
`$07C2/$07D2` buffers. Direct PPU fills share the video tick's nametable/palette
mirror and ignored-CHR-write implementation through `spy_ppu_fill_2007`.
Clear honors the source's increment-by-32 mode too, rather than assuming a
contiguous nametable memset.

The required `spy_palette_delay` callback receives a 24-bit source-cycle count
in `r22:r25:r24` and loop kind in `r20`. Independent execution of the original
busy loops measures 1,793 cycles for `$FE56..$FE5C` and 115,329 cycles for
`$FEDC..$FEEB`. The 2,923 palette cases compare state and callbacks, including
all 65,536 candidate/cap byte pairs. It applies the same explicit video-only
tick at each delay boundary on both CPUs. This does not account for enclosing
work time, NMI phase, audio or interrupts inside palette copies. Native game
scheduling must advance the complete original work clock, not just these loops.

`make -C default palette-benchmark` requires the current passing palette oracle
and measures that fixture without rebuilding it. Its 13 representative calls
include 20,932 AVR cycles for selection/upload, 7,769 for clamp, 28,651 for one
brighten/upload step, 717,338 for fade-out with 16 video-only callbacks, and
1,164,103 for full scene clear with those callbacks. These are CLI body costs;
the report separates original body instruction cycles from injected video
instruction cycles and records binary/oracle hashes. Raster time, complete NMI,
audio and source interrupt phase are excluded. In particular, these numbers
are not proof that visible gameplay fits a field budget. Palette/source data
traffic and active-render scheduling still need optimization and measurement.

The original title routines `$D654/$D664/$D708/$D758` now have native producers.
`src/cold_title.S` initializes source rendering state, executes those producers
using the verified PRG cache, finishes the display queue, maps the actual
nametable through a ROM-derived tile/palette identity table, and loads published
OAM for composition. The default build omits the precomputed native map and
OAM dump. It now also initializes source palettes with native `$C539`, replacing
the former cold palette-buffer copy. The source palettes and upload buffers,
all 1,024 source nametable bytes, 256 published OAM bytes and 61,440
native raster pixels are checked. Resident tile patterns, sprite CHR and color
conversion data still come from ROM extraction during the build.

Cold title callbacks service video waits immediately and supply idle pads with
display interrupts disabled. During options construction the same video-only
wait adapter runs with scanout blanked and latched controller samples. It
does not implement source-time scheduling or original title/demo behavior.
Source OAM publication is implemented, but source DMA timing and interrupted
publication snapshots still need the scheduler. The game remains unplayable.

`src/ppu_tick.S` now translates the complete video-request dispatcher and its
handlers at `$930C..$959A`. It decrements `$84` on every call and consumes at
most one pending request, in the original `$40,$80,$02,$04,$08,$10,$20,$01`
priority. It preserves the mask-shadow changes, palette-buffer cursors,
attribute upload, 8-bit tile-queue index and consecutive-address optimization,
queue clearing, room-outline cursors and `$87` visibility flag. The build
extracts all 12 original outline row pointers and 256 tile bytes from
`$959B..$96B2`; no reference capture supplies runtime assets.

The native module writes raw nametable/palette inputs into external work RAM:

| SPI addresses | Native video input |
| --- | --- |
| `$15000..$157FF` | Two physical nametables, source vertical mirroring |
| `$15800..$1581F` | 32 logical palette reads, universal-color aliases kept equal |
| `$15820..$15823` | Effective mask, two-byte data cursor, last consumed request |

The caller provides loaded source zero page and commits non-zero-page buffers
to canonical SPI state before calling. Other source pages are read-only during
this routine. It preserves the native call-saved registers, uses no additional
persistent internal SRAM, ignores writes to source CHR ROM and handles 1/32-byte
data-address increments and palette/nametable mirrors. Its output is now
connected to cold title and options construction. The separate full-resident
NMI service described below joins DMA, `$0C`, final PPUMASK restore and audio.
This video producer alone does not provide an NMI or source scheduler.

`make -C default scheduler-reference` generates a separate fresh-reset original
run in `data/reference-scheduler/`, preserving the earlier helper evidence.
`video.bin` records each original `$930C` call's CPU RAM, both physical
nametables, logical palette and effective mask before/after. The reference bus
used by `ppu-oracle` must first match those real FCEUX outputs before serving
as the native AVR oracle. The generated cases also test every request byte,
all mask selectors, simultaneous requests, palette aliases, increment-by-32,
8/14/16-bit address wraps, ignored CHR writes and queue-index wrap.
The current execution passes 859 generated cases plus all 1,192 original
captures: 8,146,572 CPU/video bytes compared and 33,785 source PPUDATA writes
represented. A further 83 boundary cases preserve 126,940 SPI bytes outside
the active source-state/video regions. Reports are in `data/tests/ppu/`.

`make -C default audit-scheduler` validates the paired trace. This run contains
1,192 video ticks, 5,069 graphics-service calls, 30,150 pad reads and 394 main
loop entries. Every graphics-service return has its own completed controller
sample and restores its source A/X/Y stack level. There are 502 tile flush
waits: 406 enter with an empty queue and return after 13 hook cycles; the 96
nonempty waits span one to five original frames. The actual observed durations
include interrupts and original work. FCEUX exec hooks see precharged opcode
cycles, so exact cycle accounting must correct endpoint instruction costs.

The main loop's work time is behaviorally significant. A fixed one-update-per-
VSync loop would change cadence: 81 adjacent `$9A52` entry pairs fall within the same frame
in this trace (at most two entries per frame). Graphics service `$07`, which copies/publishes and clears OAM
staging, takes 5,924 hook cycles without an intervening NMI. Native optimized
copies must preserve the corresponding original virtual work time and the
copy/DMA ordering when an NMI falls inside publication. Preserve explicit
pad samples, PPU waits and pending request priority along with logic order.
The final scheduler therefore needs a source work clock and resumable service
phases; this audit does not establish a completed deterministic step boundary.

`src/gameplay.S` contains source-addressed input selection `$E050`, candidate
motion `$8950`, animation `$89B9`, clock `$8341`, clock initialization `$82E7`,
room boundary test `$DA55` and candidate rejection `$DAAC`.
`src/direction.S` contains `$8990/$899B`. These preserve state effects and
explicit return contracts; their AVR interface does not emulate 6502 registers
or CPU flags. The timer comparison follows the subtraction N bit, including
the original `$80` initialization behavior. HUD service `$8407` is observed at
its call boundary in the timer oracle and remains a renderer responsibility.

`tools/capture_reference.py` reaches gameplay from a fresh NES reset using
scripted inputs. Its initial trace observed 394 entries at `$9A52` over the
script's gameplay interval. Consecutive entries can share an emulator frame,
and room/presentation work can delay later iterations. Therefore a main-loop
iteration is not yet a proven simulation-frame boundary. Captured iteration
intervals range from 19,221 to 428,294 original CPU cycles, with median 24,455
(only this scripted trace). Preserve source timing and wait semantics; pacing
one native iteration per VSync would change movement and other update rates.
Source `$8F37`
refreshes both pads after each graphics service, while NMI increments `$0C`,
decrements `$84` through `$930C`, processes queued PPU work and calls `$CD06`.
The separate NMI/service trace above constrains the unfinished native scheduler.
The generated trace is not a supplied gameplay capture and does not establish
all modes, input timing, RNG initialization or network replay equivalence.

## Input and player update stages

`src/player_update.S` translates `$8E38/$8E3F/$8E68/$8EAC` scripted input,
`$A5EA/$A5F1` motion inhibition and the complete `$F13C..$F211` player-overlap
rules. Script requests are gated by actor flags `& $8F == $81`; the consumer
preserves initialization, command emission, duration decrement, index wrap and
next-record terminator order. It does not clamp byte indices to catalog limits.
Data reads use cached original PRG or coherent source RAM; unsupported peripheral
pointers return status 2 at the attempted read. All twelve source scripts, their
shared tails and repeated sentinel bytes are extracted during the Makefile
build under `data/players/`; `$8ECA..$8F36` is now reviewed data.

Overlap processing keeps first/second-player order, current positions and
candidate positions separate. Its four comparisons test bit7 of the wrapped
subtraction, including overflow cases; AVR signed comparisons would differ.
Rejection restores previous coordinates, clears motion bit5 and sets `$E8`.
`$9BFA` now calls the original native music initializer for command0 when the
low nibble of `$D3` is clear. This adds state initialization, not audio playback.

`src/player_actions.S` implements `$86DA..$87D8`, `$8594..$85E9` and `$DD71`:
primary/secondary press/hold/release flags, shared/split-view selection, held
item cycling, map entry/exit, ordinary item discard, dirty-item cleanup and
held-item HUD clearing. Source `$85A1` clears the entire `$26` byte after its
bit0 gate; the native code retains that ordering. Raw `$86E9/$8744/$85C0` entries
take original A in `r20`, with actor X in `r22` and loaded ZP in `r25:r24`.

The complete `$9AF8..$9B07` stage calls native scripts, input selection, primary
buttons, secondary buttons and motion inhibition in source order. Its callback
samples and video waits retain the existing explicit service contract. `$DD7E`
adds a video-only wait boundary to its oracle. This does not define a simulation
frame or replace the unfinished `$9A52` main loop/source-work clock. Production
compiles these modules but garbage-collects their unused entry points until
integration; the room checkpoint and deployed executable remain unchanged.

Verification targets are `player-update-oracle`, `player-action-oracle`,
`player-action-fast-oracle`, their
separate `*-reference`/`*-capture-oracle` targets and `player-benchmark`. Reference
hooks capture actual JSR boundaries, checking source return PC and stack depth;
fallthrough is covered by enclosing pair calls. An independent NMI epoch filters
interrupted calls. Original source A returns are checked against independent
6502 execution as well as native source-state effects. These are generated
reference runs, not user-supplied gameplay captures or complete-game evidence.

The current suites pass 14,000 generated player-update cases, 2,246 generated
action cases under each of the baseline and production OAM publishers, plus
690 observed update calls and 643 observed action calls. Each compares 3,972
CPU/video bytes, preserves the call-saved ABI and checks internal renderer and
external asset/history guards. Reference captures and reports are separate
under `data/reference-player-updates/`, `data/reference-player-actions/` and
`data/tests/player*/`.

The 51-path CLI benchmark measures 761 AVR clocks for the ordinary `$9AF8`
entry fixture, 906 for the chosen script request and 747 for the chosen
both-player collision/rejection path. The tested map entry costs 338,813 and
map exit 430,386 through the production OAM publisher; baseline exit is
499,841. Source body work, injected video work and callback counts are recorded
separately in `data/tests/players-benchmark.json`. These figures exclude raster,
full NMI/audio and source-work scheduling and are not a worst-case bound.

## Door, lock and stair mechanisms

`src/mechanisms.S` implements `$8CFF/$8D1D` packed door/lock mutations,
`$BF87/$BFD2` stair-state toggles/queries, `$BF6C` opposite-floor adjacency and
`$FA47/$E33B/$E359` action requests. Door indices retain wraparound, including
writes that alias `$059F`. Stair indexing retains the original CMP/BMI floor
fold and repeated SBC/BPL division. The ROL loop's intervening CPY clears carry
on each continuing iteration; out-of-range remainders produce a zero mask,
not a wrapped one-bit mask. `$BF87` returns a written byte in native `r22`;
this is a logical API result, not original A, which restores the caller's X.
`$BFD2` takes original A in `r20` and returns its logical boolean in `r22`.

`src/door_controls.S` ports the complete `$8BE2..$8D3C`, `$E0C8..$E116`
and `$EF66..$EFD3` interaction paths: dirty/active flags, original facing,
opening/closing, viewport selection, opposite-side drawing, map exit for the
other player, key use, held-item discard and lock placement. Raw `$8C90` takes
source Y in `r20` and returns the table byte in `r22`. It preserves all byte
indices rather than restricting them to the three intended view states.

`src/stair_controls.S` ports `$BE1B..$BF86`: both-player gates, current-floor
and opposite-floor drawing, state toggles and map-view suppression. This is
stair use/drawing; staged floor movement is now implemented separately below.
The complete `$9B25` stage is implemented below with exit interactions.
All public actor entries take `$00/$20` in `r22`, loaded
source ZP in `r25:r24`, return status in `r24` and preserve native call-saved
registers. Calls require caller-owned SPI and the existing blanked logic phase.

The Makefile extracts twenty additional original selector bytes at
`$8BD8..$8BE1`, `$BE15..$BE1A` and `$E0C4..$E0C7`, with metadata under
`data/mechanisms/`. Runtime reads the original PRG already in the single UZE;
no payload section, program overlay or separate SD file is added. The modules
compile in the normal build but remain unreferenced by its static checkpoint.

`mechanism-state-oracle` and `mechanism-render-oracle` compare original 6502
CPU/video effects, explicit callbacks, logical query values, memory guards and
the saved-register ABI. Test inputs include dirty-bit-set actor gates, packed
byte/index aliases, every active room/direction, both players, map suppression
and shared views. `mechanism-reference` records fresh-reset JSR boundaries with
source A/Y arguments; `mechanism-capture-oracle` first checks those effects
against independent 6502 execution, then against AVR. NMI-interrupted calls are
excluded. This does not establish full gameplay/NMI/audio timing.

Current verification passes 5,647 state cases and 2,022 drawing cases through
the production OAM publisher, covering all 35 native entry points. Each case
compares 3,972 source CPU/video bytes, plus register and internal/external memory
guards. The fresh-reset capture replay passes 574 observed calls across fourteen
entry points; it includes actual door operations, while activated stairs are
covered by generated original-code comparisons in this run. Reports remain
under `data/tests/mechanisms-*` and `data/reference-mechanisms/`.

The forty-path CLI benchmark measures 12,099 AVR clocks for the selected door
interaction, 20,526 for selected stair use, 62,724 for the both-player stair
case, and 80,928 for the selected locked-door discard/reaction path. Source
body work, injected video work and callback counts are recorded separately
in `data/tests/mechanisms-benchmark.json`. These are path measurements, not
worst-case gameplay, raster or rollback bounds. The default UZE remains byte
identical to the matrix-tested setup checkpoint; current source/smoke and
resident-program checks are recorded in `current-binding.json`.

## Room effects and staged transitions

`src/poison_effects.S` ports `$ED6D..$EF00` using the existing `$EDDE` actor
argument helper: room-effect placement, bit masks, signed-subtraction room
indexing, entry/exit, palette caps, timer reloads, expiry and inventory/motion
reactions. Set/test/clear operations preserve aliased RAM accesses and original
scratch writes. Music/effect services initialize source state; waveform output
and NMI sequencing are still unfinished.

`src/room_transitions.S` ports `$857E/$858D`, `$CC46..$CC83` and
`$9877..$98F4`. It preserves the case1 inventory exception, both-player order,
map exits, room-entry coordinates, shared-view ownership and reconciliation.
The source resets shared view after its separate-room transition, including
effect leave/enter; the native code retains that order.

`src/floor_transitions.S` ports `$E377..$E56D`. It keeps action request and
completion separate, retains four subtraction-N rectangle tests, and performs
view publication, palette updates, effect removal/reapplication and dirty-flag
writes in source order. Raw `$E505` takes original A in `r20`; public actor
entries use `$00/$20` in `r22`, loaded source ZP in `r25:r24`, and return status
in `r24`. The complete native `$9B19..$9B24` stage processes floors first and
runs room crossings only when source `$0559` is clear. This stage is not a full
main loop or a source-equivalent simulation-frame boundary.

The Makefile extracts 37 source bytes at `$ED48..$ED6C`: set/clear masks,
seventeen countdown reloads and four motion action values. Metadata and bytes
are under `data/transitions/`; runtime reads original PRG in the same UZE. No
new deployment file or executable overlay is added. The default executable
continues to stop at the static setup checkpoint; these entry points compile
but are discarded until main-loop integration.

`transition-effect-oracle` and `transition-world-oracle` compare source CPU/video
state, callback boundaries, memory guards and saved registers with original
6502 execution. `transition-reference` records a separate fresh-reset run;
`transition-capture-oracle` checks its pure-call effects against independent
6502 execution and AVR. Interrupted calls are filtered using an independent
NMI epoch. These generated inputs do not replace the user's gameplay captures
or verify original interrupt/work timing.

Current generated comparisons pass 5,323 effect cases and 5,569 room/floor
cases across all 43 entries, through the production OAM publisher. Each case
checks 3,972 CPU/video bytes plus saved registers and memory guards. Its second-player expiry cases
verify that `$EEAF` stores zero after the source's `LDA #0` / `STA $2A,X`;
first-player expiry stores one. Independent capture replay passes 1,435 observed
calls across seventeen entry points. It includes room crossing, while activated
floor movement and effect expiry are exercised by generated original-code
comparisons. Twelve NMI-interrupted calls were excluded from this capture.

The 76-path CLI benchmark also checks 24 combined active-effect paths against
original CPU/video effects. Selected measurements are 15,972 AVR clocks for
room crossing, 80,701 for effect expiry with item discard, and 340,534 for
floor-one descent with view publication. The selected descent with an active
effect costs 351,526. Source body cycles, injected video cycles and callback
counts are separate in `data/tests/transitions-benchmark.json`; these are not
worst-case frame, raster, audio or rollback bounds.

## Status sprite producers

`src/status_sprites.S` ports `$C914..$C95A`, `$EF23..$EF65` and
`$FA76..$FAC6`: held-object HUD markers, both-player overlays and conditional
exit indicators. Source active flags, signed subtraction tests, original
record order, byte-wrapped lower viewport offsets, exit-room tests and
`$07B1/$07B2` mutations are preserved. The raw `$C951` helper takes original A
in `r20` and returns its adjusted value in `r22`; actor inputs are `$00/$20`
in `r22`. Entries return status in `r24`, preserve native saved registers and
use the existing production OAM producer and explicit controller callbacks.

Makefile extraction validates 124 bytes of positions, pointers and eight
terminated sprite records at `$C965..$C9AD`, `$EF01..$EF22` and
`$FAC7..$FAD7`. Bytes and source/conversion metadata are under `data/status/`.
They are read from the cached original PRG in the same appended UZE payload.
No redrawn graphics, deployment files or resident-code overlays are introduced.

`status-sprite-oracle` compares original and native CPU/OAM/video effects,
callback counts, memory guards, query values and saved registers. It exercises
all byte values for flags, item selection, viewport Y and shared-view gates,
all eight exit-room selectors, both players and near-full OAM. This does not
verify full source-work/NMI timing or a complete gameplay replay. The normal
executable still stops at the static room checkpoint; these producers are
linked only when referenced, pending main-loop integration.

The current suite passes 2,699 cases covering all seven entries, with 3,972
CPU/video bytes compared per case plus saved-register and memory guards.
`data/tests/status-sprites/report.json` binds the native ELF and source hashes.
The near-full OAM inputs now vary original `$7B`, the staged count. An earlier
vector error varied action scratch `$9D`; the corrected 2,699-case suite has
been rerun successfully. The native producer is unchanged.

## Item, object and exit interactions

`src/item_interactions.S` ports `$DCD3..$DDB1` using the existing `$DD71`
HUD-clear helper, `$DE2B..$DEB6` using existing hidden-item storage/dirty
helpers, and `$DFF4..$E04F`. It preserves case pickup/health restoration,
document mask display, case/item exchanges, trap placement, matching disarming
tools, dropped held items and object-dependent reaction actions. Scratch bytes,
view ownership, erase/draw operations and both-player order follow the source.
The trap-action request reads the post-call `$0D/$0E`, including the source's
subtraction-N action bound and busy-action gate. The lowest-set-bit scan has
an explicit eight-step zero-input result, matching `$E041`.

`src/exit_controls.S` ports `$E74B..$E7F0`: the exit rectangle, separate-view
and room gates, action consumption, exit drawing, denied-exit reaction,
case/document requirements and completion flag. The byte-shifted rectangle
comparisons have operands below 32, where source N tests agree with unsigned
bounds. Mode zero accepts a nonzero document mask; other modes require exactly
`$0F`. Existing action requests are retained on denial.

The complete native `$9B25..$9B31` stage calls exits, lock placement, doors and
stairs in original order. `$9B32..$9B38` calls both-player object use followed
by object release. These are source stages, not simulation-frame boundaries.
Their public ABI uses loaded ZP in `r25:r24`, actor `$00/$20` in `r22`, status
in `r24` and preserved native saved registers. Raw original-A entries accept
`r20`; `$E041` and the exit rectangle return their result in `r22`.

Makefile extraction validates the twelve original trap-action bytes at
`$DEBE..$DEC9`, retaining source offsets and metadata in
`data/item-interactions/`. Runtime reads them from the cached PRG in the same
single padded UZE. The normal build continues to stop at initialized rooms;
these routines compile but remain unreferenced pending main-loop integration.

`item-use-oracle`, `object-use-oracle` and `exit-use-oracle` compare original
6502 and native CPU/video effects, explicit wait/pad callbacks, saved registers
and memory guards. Inputs include hidden-item/trap byte combinations, both
players, packed object masks, action-byte wrapping, busy reactions, exit-room
selectors and all document masks. `item-interaction-reference` captures a
separate fresh-reset original run, filters NMI-interrupted calls, and
`item-interaction-capture-oracle` compares pure-call effects with independent
6502 execution and AVR. This excludes full source-work/NMI/audio timing and
does not replace user-supplied gameplay recordings.

The item, object and exit suites pass 5,938, 1,560 and 2,580 generated cases
respectively. All 24 entries are covered through the production OAM publisher,
with 3,972 source CPU/video bytes compared per case plus register and memory
guards.
Independent capture replay passes 507 observed original calls across eight
entry points; four NMI-interrupted calls were excluded. These captures include
both complete stages and the exit rectangle/bit scan; activated item/trap use
is covered by generated original-code comparisons in this run.

The 34-path CLI benchmark records 23,709 AVR clocks for selected case pickup,
1,864 for matching tool disarming, 121,999 for object use/release with document
pickup, and 16,970 for a selected denied-exit mechanism stage. Its report at
`data/tests/item-interactions-benchmark.json` separates source body cycles,
injected video cycles and callback counts. These are selected paths with
raster/full NMI/audio disabled, not worst-case gameplay or rollback bounds.

## Movement/probe stage

`src/movement_stage.S` ports `$A564/$A5D4/$A5FC` and complete
`$9B0C..$9B18`. The source `$9D/$9E` values 3, 4 or `$19` clear bit `$10`
in `$1D/$3D` respectively. The stage retains boundary testing, both-player
object probing, those flag adjustments and shared-view overlap/rejection in
source order. It uses existing native `$DA55/$96B3/$F13C` helpers. The public
ABI takes loaded source ZP in `r25:r24`, returns status in `r24` and preserves
native saved registers. No lookup bytes or deployment files are added.

`movement-stage-oracle` checks original/native CPU/video state and memory/ABI
guards across all flag-selector byte values and wrapped candidate coordinates
in separate and shared views. It does not establish original work/NMI timing
or a full simulation-frame boundary. Normal executable integration remains at
the static room checkpoint.

The suite passes 1,540 cases across all four entries, including 769 complete
`$9B0C` calls. It compares 3,972 source CPU/video bytes per case plus register
and memory guards. Current source and ELF bindings are recorded under
`data/tests/movement-stage/`.

## Combat and damage

`src/combat.S` ports complete `$A606..$A864`. It preserves first/second-player
order, `$0422+X` inhibit flags, attack setup for three weapon classes, action
requests, frame-phase flags, hit tests, recoil, damage, knockout and case/HUD
transfer. Public actor entries take `$00/$20` in `r22`, loaded source ZP in
`r25:r24`, return status in `r24` and preserve native saved registers. Geometry
entries `$A6EB/$A709/$A730` operate on global source coordinates/scratch bytes.
The source `$A606` backend is ready for its eventual call in `$9B39`; the rest
of that main-loop stage and source-time integration remain unfinished.

Side, vertical/horizontal hit and health tests retain wrapped subtraction-N
behavior. Vertical and horizontal lower limits are strict; upper limits are
inclusive. The reach selector accepts exact masks 4/8/16 with radii 16/32/24.
Damage is selected from the *other* actor's weapon: zero uses 2, `$0E` uses 4,
other nonzero values use 6. Knockout transfers a held case when bit zero of the
OR of both held-item bytes is set, preserving the original byte test and
resulting inventory/HUD write order. Hurt processing preserves a busy action; phase
cleanup, strike readiness and rearming run in original order.

Makefile extraction validates the three original damage bytes at
`$A603..$A605`, retaining source offsets and metadata under `data/combat/`.
They are read from cached original PRG in the same appended UZE payload. The
normal build still stops at its static setup checkpoint; these routines are
compiled but discarded until referenced by main-loop integration.

`combat-geometry-oracle`, `combat-control-oracle` and `combat-damage-oracle`
compare original 6502 and AVR CPU/video effects, explicit callbacks, memory
guards and saved registers. Inputs cover wrapped coordinates, reach masks,
attack phases, inhibit/shared-view flags, busy actions, every health byte,
weapon selection and case-transfer byte combinations. `combat-reference`
records a separate fresh-reset run; `combat-capture-oracle` compares its pure
call effects with independent 6502 execution and AVR. NMI-interrupted calls
are filtered. These checks exclude full source-work/NMI/audio timing and do
not replace the user's gameplay captures or establish a simulation boundary.

The geometry, control and damage suites pass 7,323, 2,911 and 2,708 generated
cases, covering all 22 entries through the production OAM publisher. Each case
compares 3,972 CPU/video bytes plus saved registers and memory guards. Independent
capture replay passes 1,270 observed original calls across nine entries;
three NMI-interrupted calls were excluded. This fresh-reset script remained
outside active combat. Attacks, damage, knockout and case transfer are covered
by generated original-code comparisons, rather than activated captured hits.

The 31-path CLI benchmark records 195 AVR clocks for a selected hit test,
19,514 for a selected hurt/health-bar update, and 103,100 for a selected
both-player combat pass with damage and inventory effects. Source body cycles,
injected video cycles and explicit callbacks are recorded separately in
`data/tests/combat-benchmark.json`. These paths exclude raster/full NMI/audio
and do not establish worst-case gameplay, real-time or rollback bounds.

## Directional input inhibition

`src/action_inhibit.S` ports `$F9DE..$FA46` and `$FA65..$FA75`: active-player
and pending-action gates, the `$0422+X` timeout, directional actions `$1A/$1B`,
and post-action clearing. The timeout keeps the original eight-bit increment
and `CMP #$30` N test, including high-byte and wraparound behavior. The paired
entry processes request/clear for player zero before request/clear for player
one. Raw helpers retain their source side effects even when called outside
the paired gates. The public ABI takes loaded ZP in `r25:r24`, actor `$00/$20`
in `r22`, returns status in `r24` and preserves native saved registers.

`action-inhibit-oracle` compares original/native CPU/video state, saved
registers and memory guards over every timeout/direction/active/busy byte,
both players, latched-bit clearing and paired requests. It does not implement
source-work/NMI timing. This backend uses the existing direction table and
resident original PRG; it adds no lookup or deployment files. The normal
runtime remains at the static room checkpoint pending full integration.

The inhibition suite passes 3,861 original/native cases across all seven
entries, comparing 3,972 CPU/video bytes per case plus register and memory
guards. Reports and current source/ELF bindings are under
`data/tests/action-inhibit/`.

## Death, timer penalties and respawn

`src/timer_steps.S` ports the individual `$835F/$83B3` countdown steps.
These leave `$0C` and HUD submission to their caller. They preserve the source
expired flag gate, digit borrow/wrapping, subtraction-N comparisons, untouched
separator and source digit-write order. `src/respawn.S` ports complete
`$E119..$E33A`, including both-player order, death flags, absent-room coordinates,
palette updates, item/HUD cleanup, respawn timing and view reconciliation.
The backend is intended for its original call from `$9B39`; time-expiry flow,
production device/work bindings and simulation timing remain unfinished.

The penalty decrements the selected source clock thirty times, requests the
other player's action one, and, if time remains, splits the shared view and
builds a ten-step deadline. Deadline construction saves all five timer bytes
(including the separator), computes/stores the future value at `$0787/$078C`,
clears the temporary expiry flag and restores the live clock. The later check
compares all five bytes. Expiry and the boundary near zero retain original
behavior rather than replacing this with a new numeric timer.

Respawn restores saved room coordinates, checks the source two-coordinate
same-room predicate, chooses the alternate saved room when needed, restores
candidate/previous positions and floor, updates palette caps, redraws the
correct viewport and initializes health. The same-room predicate deliberately
ignores floor. Shared-view splitting retains raw `$BB` ownership and redraws
only the surviving view required by the source `$8B` state before clearing
`$8B/$BE`.

Public actor entries take `$00/$20` in `r22`, loaded source ZP in `r25:r24`,
return status in `r24` and preserve native saved registers. Individual clock
and global view/room predicates use the same loaded-ZP/status ABI. Makefile
extraction validates original `$E117/$E118` values 30 and 10, with source
metadata under `data/respawn/`. Runtime still reads the original PRG in the
same single padded UZE; no extra deployment files or flash overlays are added.
These routines compile but remain unreferenced by the normal static checkpoint.

`respawn-clock-oracle` and `respawn-flow-oracle` compare original/native
CPU/video effects, explicit callbacks, saved registers and memory guards.
Inputs include every clock digit/flag byte, deadline construction and exact
comparison, penalty boundaries, held-item cleanup, shared view/ownership and
saved-room fallback across levels. `respawn-reference` captures a separate
fresh-reset run, and `respawn-capture-oracle` verifies pure-call effects against
independent 6502 execution and AVR. NMI-interrupted calls are filtered. This
excludes full source-work/NMI/audio timing and user-supplied gameplay replay.

The clock and flow suites pass 5,649 and 4,027 cases through the production
OAM publisher, covering all twelve entries. Each case compares 3,972
CPU/video bytes plus saved-register and memory guards.
Independent capture replay passes 166 observed calls across `$835F/$83B3`
and `$E119/$E120`; none were NMI-interrupted in this run. The script stayed
outside active death/respawn, whose activated paths are covered by generated
original-code comparisons. Reports bind the native ELF and source hashes.

The 20-path CLI benchmark measures 133 AVR clocks for a selected full-borrow
clock step, 391,697 for selected saved-room fallback/respawn, and 586,032 for
a selected death/penalty/shared-view path. Original body cycles, injected video
cycles and callback counts are recorded separately in
`data/tests/respawn-benchmark.json`. These paths exclude raster/full NMI/audio
and are not worst-case gameplay or rollback bounds.

All helpers called within `$9B39` now have native state-effect translations,
and `src/gameplay_stage.S` retains their complete source order. Production
device/work bindings and enclosing source-time integration remain unfinished.
AI integration, ending/pause integration, audio playback and rollback are also unfinished.

## Action engine and direct device requests

`src/action_engine.S` ports complete `$A333..$A5D3` and single-actor `$DA5C`.
The paired entry retains upper run, lower run, upper advance, lower advance
order. Fixed upper/lower entries preserve their source addressing rather than
using incoming X. Pending zero, `$FF` and `$FE`, root/chain indices, script
termination, action `$19` completion, saved frame parameters and five-byte
record copies retain original effects. Table index arithmetic wraps separately
for low/high pointer fetches, including index `$FF`. Record reads use coherent
source memory, including tested aliases into source ZP.

Advance retains the duration decrement/display path, repeated record duration
reload, movement byte wrapping, previous-position writes and source N-based
boundary gates. Completed original action chains run to termination for every
one of the 27 actions on both actors in the generated comparisons; each next
input comes from the original routine's preceding result. These are action
iterations without NMI, not full gameplay frames or captured active play.

`src/direct_audio.S` ports `$D145..$D233`, preserving inhibit/command writes,
source scratch/index behavior and ordered PPU/APU requests. `$D196` dispatches
only to translated known native handlers. It never executes ROM opcodes.
The original dispatch overwrites live `$5F` (also used for mask shifting), and
handlers advance the live command-table index; both effects are preserved.
Action sound selection retains `$CD3D` effect requests and the extra direct
command for selector seven in source order.

The production device contract is intentionally unresolved:
`spy_action_io_read` receives source address `r23:r22` and returns byte `r24`
and status `r25`; `spy_action_io_write` receives address `r23:r22`, byte `r20`
and returns status `r25`. Both preserve saved registers, Y/Z, `r20`, `r22:r23`
and zero `r1`. The eventual source-time/audio driver must implement these.
Only test fixtures currently bind them, with supplied APUSTATUS reads and
ordered request logging. This verifies request semantics, not waveforms,
APU length-counter behavior, full NMI effects or original elapsed time.

All 34 public native entries use loaded ZP in `r25:r24`, return status in
`r24` and preserve native saved registers. Fixed actor entries do not consume
`r22`; `$DA5C` takes actor `$00/$20` there. Direct-command `$D145` takes raw
source A in `r20`; `$D21C` takes raw X and returns its byte in `r22`.

Build extraction validates 1,856 original bytes: `$9C07..$A332` contains the
27 action chains, 54 upper/lower scripts, sound selectors, pointer tables and
152 five-byte records; `$D234..$D247` contains direct commands. Source offsets,
record fields, termination and conversion checks are under `data/actions/`.
Runtime reads the same original PRG already cached from the single padded UZE.
The normal executable still displays its static initialized-room checkpoint;
these modules are discarded until main-loop/audio integration references them.

`action-sequence-oracle`, `action-motion-oracle`, `action-io-oracle` and
`action-pair-oracle` compare
original/native CPU/video effects, saved registers, memory guards, and exact
ordered I/O requests with supplied APU status values. `action-engine-reference`
captures a separate fresh-reset original run. Its capture checker excludes
NMI-interrupted and device-I/O spans; it does not read extra hardware registers
or modify source RAM to activate paths. This run exercises idle action updates,
not activated sound/action chains. Active chains and direct commands are
covered by generated original-code comparisons. User gameplay replay remains
pending.

The sequence, motion and device suites pass 8,531, 2,059 and 3,000 cases
respectively. Together with simultaneous starts, 15,048 generated cases cover
all 34 native public entries, 5,404 original-derived timeline steps and 3,972
CPU/video bytes compared per case, plus ABI, ordered-I/O and memory guards.

The simultaneous-start suite passes all 1,458 cases (27 by 27 legal action
pairs with two supplied APU status values), including 11,232 ordered device
requests. Independent original-capture replay passes 478 idle calls across
six entry points; two NMI-interrupted spans were excluded and no device-I/O
spans were captured in this run. Reports bind current sources and native ELFs.

The 43-path CLI benchmark covers all 34 entries and measures 4,193 AVR clocks
for selected action 25 startup, 10,940 for selected action 16 startup with
device requests, and 21,780 for simultaneous action 16/20 startup. These include
the test-only I/O adapter's four-byte SPI event logging, rather than a production
audio driver. Original body cycles and I/O counts are recorded separately in
`data/tests/action-engine-benchmark.json`. Raster, full NMI/audio progression
and source-work scheduling are disabled; these are not worst-case gameplay or
rollback bounds.

The original `$F11D` body takes 5,033,815 source cycles and 1,374,488
instructions with NMI disabled. The independent audit remains under
`data/analysis/time-expiry-delay.json`; native translation and its work
callback are described below. Full NMI/audio progression remains unfinished.

## Time expiry and complete gameplay stage

`src/time_expiry.S` ports `$EFE6..$F13B`: both-player marking, item/motion
cleanup, removal after a pending action finishes, view splitting, HUD clearing,
time-over captions, the byte countdown, mode/player gates, end captions and
`$9C` completion. It preserves upper-player mark/remove/tick before the lower
player, busy-action gates, the source `$BB` viewport choice and the live
post-call countdown/completion writes. `$F0E3` tests the OR of both `$39/$59`
completion bits and retains the original two scratch increments before delay.

The `$F11D` implementation is a native AVR nested loop. It performs every
original `$8C/$8D/$8E` write and calls required `spy_work_instruction` after
each original instruction, including taken/not-taken branch costs and RTS.
That callback receives loaded ZP in `r15:r14`, original instruction PC in
`r23:r22`, source cycles in `r20` and source A in `r24`. It returns status in
`r24`, preserves `r2..r17`, Y/Z and zero `r1`, and may apply the future native
source-time/NMI effects between instructions. The loop retains source A across
callbacks and reads live scratch bytes again at the corresponding source load.
There is no production work-clock binding yet. Other routines also still need
source-work accounting. This delay translation alone does not establish the
full game scheduler, interrupt interleavings or real elapsed-time fidelity.

`src/gameplay_stage.S` ports complete `$9B39..$9B54`: animation, combat,
inhibition, poison, action engine, death, time expiry, candidate rejection and
projection in original order. This is an original work stage, not a frame
boundary. The normal title/options/initialized-room executable remains static
until the enclosing main loop, source clock/audio and incremental renderer are
integrated. Native public entries use loaded ZP in `r25:r24`, actor `$00/$20`
in `r22` where applicable, status in `r24` and preserved native saved registers.

Makefile extraction retains both original caption strings at `$EFD4..$EFE5`,
including special glyph/space codes and terminators. Eighteen bytes and source
file/CPU offsets are under `data/time-expiry/`. They remain part of the original
PRG already appended in the single padded UZE; no runtime files or executable
overlays are added.

`time-expiry-flow-oracle`, `time-expiry-work-oracle` and
`gameplay-stage-oracle` compare original/native CPU/video state, explicit pad
and video callbacks, ordered direct-command I/O, saved registers and memory
guards. Native delays run in full. The desktop reference caches literal
original-loop traces for repeated no-NMI scratch inputs, comparing total
cycles, per-instruction-PC counts and a rolling digest of original A and all
three live loop counters after every instruction. This observer is test-only;
it performs no production NMI/audio progression. Other graphics control writes
are checked through CPU/video state, rather than the direct-command I/O log.
The stage inputs include source-derived complete expiry timelines for either
spy and both spies through the original final completion flag. These are work
iterations without full NMI timing, not native full-game replay.

`time-expiry-reference` captures an independent fresh-reset original run;
`time-expiry-capture-oracle` filters NMI and direct-device spans and replays pure
calls. This run observes idle expiry and stage calls. Activated expiry, captions
and delays are covered by generated original-code comparisons, not captured
active play or the user's pending gameplay movies.

The flow, work and complete-stage suites pass 2,124, 2,317 and 1,604 cases
respectively: 6,045 generated comparisons across all twelve public entries.
Each compares 3,972 CPU/video bytes plus ABI and memory guards. Across these
cases, the full native loops match 21,991,808 original instruction-boundary
observations, including exact per-PC counts, cycle totals and rolling digests.

The complete-stage suite passes 1,604 cases, including 1,179 original-derived
iterations across upper-only, lower-only and both-player expiry timelines.
Independent capture replay passes 632 idle calls across five entry points,
including 76 complete `$9B39` calls. Five NMI-interrupted spans were excluded;
no direct-device spans were captured in this original run. Reports bind sources,
ELFs, capture binary, hook and generated Lua script hashes.

The 19-path CLI benchmark covers all twelve entries. Selected complete-stage
costs are 1,970 AVR cycles while idle, 23,318 for simultaneous action 16/20
startup, and 5,716 for a selected mid-expiry iteration. The standalone full
delay takes 226,317,455 AVR cycles with the deliberately expensive test observer
counting instructions/PCs and hashing live state; this is not production pacing.
Source body cycles, injected video cycles, direct I/O and work counts are
separate fields under `data/tests/time-expiry-benchmark.json`. Raster and full
NMI/audio/source-time integration are disabled. These are not final gameplay,
physical delay-time, stack or rollback bounds.

## Computer-player engine

`src/ai_player.S` ports `$F212..$F9DD`: both-player order, pending-command and
busy-action gates, separate/shared dispatch, room and object search, cached room-target
slots, floor/exit routing, item decisions, movement axes, doors/stairs, document
and patience state, pursuit, avoidance and attack waiting. All 24 source table
entries dispatch to the corresponding native routines through a typed source
pointer table. Known duplicate/no-op targets are retained. Unsupported pointers
return a status rather than executing original instructions.

The translation preserves source eight-bit arithmetic, live room queries,
subtraction-N comparisons and exact state/command write order. `$F368` compares
returned query A with four after incrementing `$90`; `$F493` likewise compares
A with ten while advancing `$10`. These unusual original loops are retained,
including their behavior beyond intended table indices. The tests use returning
source states, without inventing a cap for a source search that may not return
on malformed room input. Source bytes outside the typed tables remain available
as data in the cached original PRG, preserving indexed-read aliases.

`$F41F` normalizes the room index with the source N test and chooses one of two
35-byte room-target planes. Original `$DAF9` builds these from the OR of six
world-item planes; they are not simple visited flags. `$F416` then clears the chosen byte and returns logical
A zero. The source-index helper `$F442` returns zero for floor zero and the
stored index otherwise; the reused native `$C9AE` API itself returns the stored
index, so this source A difference is explicitly restored. Lower-player slot
addition wraps as a byte. Movement preserves the original exact/one-pixel
target tests, axis toggling and asymmetric shared-room completion checks.

Public actor entries take loaded ZP in `r25:r24`, actor `$00/$20` in `r22`,
return status in `r24` and preserve `r2..r17`, Y and zero `r1`. Query helpers
return logical A in `r22`; `$F804` returns logical Y (the other actor) there.
Raw `$F86C` takes source Y in `r22` and source A in `r20`, with its byte result
in `r22`. CPU register/flag emulation is not the native calling convention.
The module uses the existing banked source working set and adds no runtime BSS.
AI fields at `$0413..$042A` (plus actor `$20`), `$E9/$84` phase state and
`$0513..$0558` room targets remain in canonical source state. Consumed room
targets affect later decisions and belong in rollback snapshots; rebuilding
this plane from current items would lose its consumption history.

Makefile extraction records all 122 original lookup bytes under `data/ai/`:
rotation/reversal, exit ordering/targets, object targets/requests, patience and
avoidance directions/targets. Source CPU/file offsets, record fields and 24
original dispatch targets are retained as metadata. The same original PRG is
already in the single padded UZE; typed files are intermediate build products.
The reachability map now has 13,307 reviewed data bytes and 60 unresolved
bytes, in addition to 19,215 code, 180 dispatch and six vector bytes.

`ai-navigation-oracle`, `ai-control-oracle`, `ai-movement-oracle` and
`ai-target-oracle` compare
original/native CPU/video effects, documented query values, saved registers and
memory guards. Inputs cover byte wrapping, commands/states, every legal
dispatch entry, source indexed-read aliases, shared-room geometry, every
active original room and all byte values for cached room-target queries,
consumption and choice. `ai-reference` captures an independent fresh-reset run,
retaining raw original X/A/Y and excluding NMI-interrupted spans.
`ai-capture-oracle` checks captured effects and A/Y results with original code,
checks the native input contract against those same captured effects, then
replays the calls in AVR. This run reaches active separate-room navigation and
movement; shared-room pursuit/avoidance is covered by generated comparisons.
Full source-work/NMI/audio timing and user-provided gameplay movies remain
outside these routine checks.

The navigation, control, movement and room-target suites pass 4,271, 4,582,
5,878 and 1,536 cases respectively: 16,267 generated comparisons across all
47 native entries, with 3,972 CPU/video bytes compared per case plus query,
ABI and memory guards. The visited-slot clear regression is exercised with
nonzero cached target bytes and indexed-read aliases. Independent
original-capture replay passes 365 calls across fourteen entry points, including
80 both-player calls, 59 active dispatch calls and 43 movement-axis calls. No
NMI-interrupted spans occurred in this capture sample. It does not exercise
shared-room pursuit/avoidance in the captured original run.

The 53-path CLI benchmark covers all 47 entries and measures 3,416 AVR cycles
for a selected route query, 574 for selected separate-view command setup,
764 for selected shared-view pursuit setup, and 607 for a selected shared
arrival/retarget path. Original body cycles and callback counts are separate
fields in `data/tests/ai-benchmark.json`. Raster, full NMI/audio and source-work
scheduling are disabled; these are selected paths, not worst-case gameplay,
stack or rollback bounds.

The normal executable remains at its static initialized-room checkpoint.
`$F212` is called by the native work loop at its original `$9A52` position.
Its command consumer and enclosing call order are translated; production timing,
renderer and audio integration remain unfinished. These backends remain
discarded by the normal runtime until referenced.

## Ending and pause/control backend

`src/ending.S` translates `$E7F1..$EA88`, `$EB4F..$EBC5`,
`$FBEB..$FD3E`, `$FDC0..$FE1C` and `$FF6F..$FFC6` into native AVR.
Its 33 entries retain winner selection, airport background/attributes, original
result labels, level and elapsed-time conversion, alternate-spy frames, paired
sprites, fixed-point movement, phase-specific graphics/effects and noise
register requests. The elapsed-time routine retains source byte wrapping,
zero-count loops and N-based subtraction comparisons, including raw indexed
aliases. The airport pointer increment retains low-byte carry into the next
row. Noise state and ordered writes are translated; APU synthesis and physical
playback remain unfinished.

`src/gameplay_control.S` adds four entries for `$9A9A..$9AF7`, preserving
winner precedence, Start-edge pause/resume, demo termination, ending display
and final button polling. Native `r22=0` denotes the original `$9A52`
continuation and `r22=1` denotes the original loop return. This describes a
control-flow boundary, not a complete main-loop iteration or a video frame.

The ending wait `$EA82` emits required `spy_work_instruction` callbacks for
its source STA/LDA/BNE/RTS instructions, carrying source PC, cycle count and A.
The test adapter logs every instruction, a rolling state digest and per-PC
counts; it supplies video-only wait effects before the next source poll.
It does not implement source NMI/audio/elapsed time. The production callback
is still unbound. The resident size audit uses the older F11D-only observer
solely to link the shared symbol; it never executes EA82 and is not deployable.

Makefile extraction records 646 bytes: nine 22-byte phase tables, thirteen
28-glyph airport rows with their terminators, attributes, result labels and
mode/button strings. Original PRG in the appended UZE payload supplies these
bytes at runtime; typed extraction files are intermediate build products.
`analysis/data_regions.json` retains source addresses, file offsets and byte
hashes. The current map has 13,307 reviewed asset/table bytes and 60
unresolved bytes after all extraction modules. The full PRG still reconstructs byte-for-byte.

The animation, score, device and control oracle suites compare 3,972 canonical
CPU/video bytes per case, documented returns, saved registers, memory guards,
ordered device requests and work-instruction observations. The four core suites
pass 2,366 animation, 2,633 score, 1,032 device and 516 control cases: 6,547
generated original/native comparisons across all 37 entries. Complete ending
paths are generated original/native comparisons, not captured active endings.
The ending-only device log holds 768 events at SPI `$1A400..$1AFFF`, with a
16-bit count and an untouched-tail check. This test storage is outside the
canonical game state and all deployment allocations. An additional
`ending-control-flow-oracle` passes four complete paths: upper/lower/both
winners and direct ending entry. Each original baseline takes 9,875 controller
samples. A test-only compact schedule holds input for two extra final polls,
then accepts controller 2, bringing the total to 6,551 comparisons. Across all
five suites, 75,146 native work-instruction observations match original PC,
cycles and rolling state digests. The suites bind current sources and ELFs;
`data/tests/ending-summary.json` records their hashes and scope.
The 33-path CLI benchmark includes bounded helpers and pause/resume/quit
paths, with ordered-I/O and instruction-work observers included in the costs.
It excludes full-ending repetitions, raster and full NMI/audio scheduling;
these are selected measurements, not worst-case frame or rollback bounds.
Production runtime remains at the static initialized-room checkpoint.

## Complete work-loop orchestration

`src/gameplay_loop.S` adds original `$9A43..$9A99` orchestration and the
existing native `$9A9A..$9AF7` tail. It preserves the initial `$D3` high nibble,
objective initialization and `$0C` reset, then calls AI before clearing bit 1
in `$26/$46`. Input, candidate movement, room/player movement, transitions,
mechanisms, objects, complete action/combat/death/expiry, sprites, item cleanup,
held/exit/overlay HUD, services 2/7, clock/HUD, music and service 10 follow in
source order. The native `$8341` helper returns a HUD request rather than status;
the enclosing loop explicitly calls `$8407` when requested.

Three native entries expose initialization through the first `$9A52`, one
complete work pass through the control tail, and the natural unbounded original
loop. The one-pass interface returns `r22=0` for the original `$9A52`
continuation and `r22=1` for the original return. The natural loop repeats on
that continuation, with no artificial iteration cap. A pass is not a video
frame; none of these entries supplies a production source-time clock.

Generated inputs start from original `$9A00..$9A13` setup for all 24 mode/level
pairs. Source-derived work histories exercise both players' changing input,
AI and action state. Further cases cover every initialization music flag and
clock byte, human button combinations, movement flags, demo pause/quit,
repeated natural loops, activated expiry and winning control paths. The test
observer combines the original F11D and EA82 instruction streams, retaining
twenty per-PC counters, exact cycle totals and a rolling source-state digest.
Only EA82 polls receive video-only service injection. This is test machinery,
not the production work/NMI/audio driver.

`mainloop-reference` independently runs the unchanged NES ROM from reset.
It captures CPU, physical nametable/palette state and every controller sample
around complete `$9A52` work passes. NMI/video-tick and direct-device spans
are excluded. The fresh run retained 81 passes and excluded 311 interrupted
spans, with no device-only exclusions. All 81 captured CPU and NT/palette
effects agree with independent 6502 execution and native AVR. Captured input
periods include right/down/left movement. Four video-register metadata bytes
are compared only between the oracle and native fixture, not independently
captured. This excludes interrupt placement and is not full game replay.

The four generated suites pass 280 initialization, 472 iteration, 288 history
steps and 35 control cases: 1,075 comparisons across all three native entries.
Each checks 3,972 CPU/video bytes, continuation results, ABI, ordered device
requests, work observations and memory guards. Activated expiry exercises the
F11D observer through the complete loop; a local winning pass exercises the
complete ending through the same orchestration. The suites match 2,751,508
instruction-work observations. Each repeated natural-loop input executes four
original work passes before demo quit and matches the native final state.

The 30 selected CLI benchmark paths include all three public entries and
retain test device/work observers. Selected ordinary work passes measure
124,922 AVR clocks in modes 0/1 and 121,965 in mode 2; a selected clock/HUD
pass measures 215,994. Raster, full NMI/audio and source-work pacing are
excluded. Long expiry/ending paths are measured in full. These are selected
costs, not gameplay deadlines, worst-case stack bounds or rollback timing.
`data/tests/mainloop-summary.json` binds reports, sources, executables, captured
iterations, repeated-loop audit and benchmarks.

The normal title/options/initialized-room runtime remains static. Before
integrating the natural loop, replace its diagnostic initial sprite preparation
with the original call sequence: appending gameplay after
`spy_runtime_initial_sprites` would add an extra `$89B9` animation advance.
Source work accounting throughout the translated helpers, full NMI/audio,
incremental presentation, actual field deadlines and rollback remain open.

## Original NMI audio sequencer

`src/audio_tick.S` translates `$CD06`, `$CD4B` and `$CE5A..$D12A`:
the NMI audio gate, source APUSTATUS/DF handling, all six countdown bytes,
five pointer-list loaders, note/duration progression, four pitch converters
and ordered music/effect register requests. Eighteen source entries share
native channel helpers without fetching or dispatching original opcodes.
The full tick retains loader order before note order, and the ending-noise
callback between counter decrement and sequencer dispatch.

Source details retained include list termination by the pointer high byte,
eight-bit INY wrap before each indirect read, zero-duration countdown wrap,
pattern-end cursor reset and next-list progression, per-channel masks and
raw indexed reads. Triangle and noise both test `$D3 & $40`; effect overrides
pulse 1 through `$10`. Music register writes are suppressed by `$DF & $08`.
Pitch uses the wrapped octave sum and DEY before each shift; an initial sum
of zero performs 255 shifts. The native code retains the swapped source
addresses for pulse 2/triangle high-byte masks. Raw note indices 13..15
read six following source code bytes as data, exactly as the original indexed
lookup does; valid extracted notes use indices 0..12.

Makefile extraction adds 918 original bytes under `data/audio/`: the 26-byte
period table and 892-byte list/pattern pool. It validates 22 pointer lists,
35 reachable patterns and 324 note/duration records. Nine adjacent bytes
unreferenced by these directories are retained with explicit offsets and
values, not discarded or substituted. Original PRG already inside the single
padded UZE supplies all runtime bytes; typed files are intermediates.
Reviewed asset/table data is now 13,307 bytes with 60 unresolved PRG bytes.

The four suites pass 5,190 list/note, 3,076 pitch, 1,796 device and 124
explicit-tick timeline cases: 10,186 generated comparisons across all eighteen
source entries plus the batch fixture. They supply APUSTATUS and compare every
ordered register request, canonical state, saved registers and memory guards. Separate complete music/effect timelines execute explicit original
ticks until each list terminates, using sixteen-tick fixture batches while
retaining all requests. Raw indexed emitter aliases compare logical requests;
they do not establish production support for expansion-device addresses.
The fresh `audio-reference` run records complete original `$CD06` calls,
actual `$4015` values and ordered APU writes. It retains 1,191 calls and
1,944 read/write requests. `audio-capture-oracle` independently executes the
original body before replaying those states and samples in AVR. All 1,191
captured calls and their 1,944 requests pass, including actual status values
`$00/$40/$47/$4F`. These samples retain original hardware feedback without
claiming that the native port already implements that hardware model.
The complete timeline batches execute 1,969 explicit audio ticks. Across the
five suites, 19,877 ordered register requests match. The forty-path CLI
benchmark covers all eighteen source entries plus the batch fixture, cursor
wraps, octave wraps, ending noise and raw emit addresses. A selected complete
tick measures 31,492 AVR clocks; counter handling measures 606. These include
the test-only four-byte SPI request logger and exclude waveform generation,
raster and source-work/NMI scheduling. They are selected costs, not deadline
or worst-case bounds. `data/tests/audio-summary.json` binds the current
sources, native executables, independent capture and all test reports.

The APUSTATUS model feeds authoritative simulation: `$CD4B` changes `$DF`
from the pulse-2 status bit before music requests, and direct-command guards
also read pulse/noise status. Length/frame counters and related APU phases
must advance deterministically and be included in rollback snapshots. Releasing
confirmed waveform output is a separate operation from this state progression.

This is a sequencer port. The counter and clocked-control cores below implement
length/frame, envelope, sweep and triangle linear state separately. Native
waveform endpoints are also described below; their register/frame binding,
source work/NMI timing, filtered mixing and confirmed-frame audio release
remain unfinished. The device callbacks remain unbound in production. The normal runtime remains static and
silent; the sizing audit uses a test device adapter only.

### Deterministic APU status/counter core

`src/apu_model.S` implements four native APIs over a caller-owned 48-byte
version-1 state block defined by `src/apu_model.h`. Reset preserves the pending
three-clock frame reset of the selected reference power state. Register writes
retain the four channels' raw registers, channel enable/length behavior and
pending halt/reload changes. Status returns length flags, frame IRQ and caller
supplied open-bus bit 5. Advancing a 16-bit count of source CPU clocks processes
all elapsed events and returns quarter/half-clock counts for later waveform
integration. It reads no wall clock and allocates no global internal SRAM.

The NTSC counter handles both four/five-step modes and three terminal IRQ
cycles, delayed `$4017` writes selected by CPU parity, IRQ inhibition and delayed
read-clear behavior. Length reload runs after the same-clock half event and
succeeds only when its prior length remains unchanged. Halt updates also apply
after that event. The model retains register bytes `$4000..$4013` and accepts
the game's reset write to `$4010`; enabling DMC returns an explicit unsupported
status. The supplied game resets DMC and uses the four other channels.

The primary host reference is pinned Mesen2 commit
`b9fa69ddc6d0a331fb103fdb5eef6904305703c2`:
[original frame counter](https://github.com/SourMesen/Mesen2/blob/b9fa69ddc6d0a331fb103fdb5eef6904305703c2/Core/NES/APU/ApuFrameCounter.h)
and [original length counter](https://github.com/SourMesen/Mesen2/blob/b9fa69ddc6d0a331fb103fdb5eef6904305703c2/Core/NES/APU/ApuLengthCounter.h).
`tools/prepare_apu_reference.py` fetches checksum-pinned headers for host tests.
Normal builds use local AVR source and require no network or C++ runtime.
The host harness compiles those unchanged headers; stubs provide CPU/console
plumbing, serialization exclusions and the original quarter/half callback's
length clocks. They do not replace the tested counter algorithms. The deferred
IRQ-clear deadline is normalized for byte-state comparison while retaining the
reference object's original read behavior. CPU IRQ-line delivery and waveform
units are outside this reference harness.

| State offsets | Contents |
| --- | --- |
| 0..19 | `$4000..$4013` register shadow |
| 20..21 | Enable mask and frame IRQ flag |
| 22..33 | Four active lengths, four pending reloads and four prior lengths |
| 34..35 | Active halt bits and pending halt changes |
| 36..39 | Little-endian sequence phase, next event and IRQ-clear delay |
| 40..44 | Active mode, IRQ inhibition, pending frame value/delay and blocked tick |
| 45..47 | CPU parity and two reserved zero bytes |

`apu-model-oracle` passes 57,980 operations, including all register bytes,
length/enable mappings, counter-edge reads, reload/halt races, `$4017` parity,
mode changes and mixed histories. Of these, 136 verify explicit unsupported
operation policy. Each operation compares all 48 state bytes and returned
status/tick counts against the compiled primary reference. Four native APIs
preserve their saved-register ABI. All 906 native batches also restore only
the model snapshot and repeat at a later physical AVR clock; all 115,960 total
native operations agree, including output/state guards. This proves replay for
this counter block; it does not implement full-game or network rollback.
`data/tests/apu-model-summary.json` binds both reports, tested executables,
pinned reference metadata and the current resident-build audit.

The nineteen selected CLI benchmark paths cover all four APIs and boundary
operations. They exclude the raster, waveform synthesis and source scheduler.
The model's 48-byte production allocation and bridge to source-timed I/O are
still open. Boot CPU/APU alignment and complete NMI placement must be verified
when source clock integration is implemented. The default runtime still reaches
the static initialized-room checkpoint and remains silent.

### Source-timestamped APU bus and closed-loop audio

`src/apu_bus.S` wraps the counter core with reset, synchronization, read and
write APIs. Its caller-owned version-1 state is 52 bytes: the 48-byte counter
snapshot followed by a little-endian 32-bit last source CPU timestamp. A
successful access advances counters to its supplied bus-access cycle before
reading or writing. Time subtraction handles 32-bit wrap. The caller must
service the bus within 65,535 source clocks; backward or larger gaps return
status 3 without changing any state. Unsupported addresses and DMC enable
return status 2 atomically. Reads support `$4015`; writes support the existing
`$4000..$4013`, `$4015` and `$4017` counter contract.

`make -C default apu-bus-oracle` passes 9,108 operations, checking every
52-byte state and result against the compiled primary counter reference.
The cases include 143 unsupported accesses, six rejected timestamps, high-word
carry, clock wrap and recovery after errors. All 286 batches restore only the
bus snapshot and repeat at a later physical AVR clock. Four APIs preserve
their saved-register ABI. `apu-bus-benchmark` checks twenty selected paths
using the same verified fixture and archived reference states. These costs
exclude scanout, synthesis and source-clock accounting.
A selected zero-elapsed status read costs 248 AVR clocks; a selected
65,535-source-clock advance costs 4,843. These are measured examples, not
worst-case deadlines.

`audio-bus-oracle` links this bus to the unchanged translated audio routines
through a test timestamp provider. The host runs actual original 6502
instructions and the unchanged pinned Mesen counter headers together. Source
`AD` status reads and `8D`/`9D` writes perform their device access on the final
instruction cycle; the harness asserts those opcodes at every device event.
Native reads obtain their values from the native counter model. The fixture
supplies timestamps, access identities and write bytes for validation, with no
status-value seed. It compares source RAM and the 52-byte bus snapshot after
each call, plus every returned status value and bus state at each device
boundary. PPUCTRL writes are observed and advance counter time in this fixture;
they do not constitute a production video-register binding.

The suite passes 2,337 calls and 8,007 device events across ten native entries.
All 2,337 restored calls repeat identically at a later AVR clock. Sixteen
computed status values occur, including `$00/$0F/$40/$4F`. Source RAM outside
`$0160..$01FF`, every event's state/result, final bus state, saved-register ABI
and 125,056 external guard bytes pass. `data/tests/audio-bus-summary.json`
binds both bus suites, their native executables, the primary reference and
the current build audit.

The generated call schedule exercises complete source music/effect sequences,
direct command and pulse/noise guards, demo gating and ending-noise requests.
Explicit audio ticks alternate 29,780/29,781 source clocks. That schedule tests
counter feedback through the source routines; it does not establish actual
NMI entry placement or interruption inside game logic. Call snapshots include
source RAM and the complete bus state and are replayed at a later AVR clock.
Production timestamp accounting, the 52-byte allocation, callback binding,
waveform synthesis and full-game rollback remain unfinished. The normal
executable still displays static initialized rooms and is silent.

### Native NMI service

`src/nmi.S` directly translates original `$8066..$80A5` and `$92FE..$930B`.
It disables source NMI enable, clears `$87`, publishes page-2 OAM, consumes
one PPU request, resets the scroll latch and scroll, restores PPUMASK unless
the outline request set `$87`, increments `$0C`, runs `$CD06`, then restores
source NMI enable. Both PPUSTATUS values are overwritten without being used
by the source; their write-latch reset effect remains required. PPU `$930C`
returns a selected request bit, which the NMI correctly treats as a result
rather than an error status.

`spy_nmi_apply_8066` and `spy_nmi_dma_92fe` use the native source-state ABI.
`spy_nmi_interrupt_8066` is a callable full-context wrapper, preserving all
32 AVR GPRs and SREG, including the caller's nonzero r1. It clears r1 while
running native helpers and records the result in caller-owned
`SPY_NMI_STATUS`. It uses CALL/RET and does not install an AVR interrupt
vector. A future scheduler must invoke it at the appropriate original
instruction boundary while it owns SPI. An error stops at the failing device
boundary with preceding effects retained; it is not a transaction rollback.

`src/source_devices.S` binds the existing source I/O ABI for this alternative
full-resident backend. Its caller-owned 60-byte context consists of PPUCTRL,
OAMADDR, two scroll bytes, a write latch, three reserved bytes, and the
52-byte native APU counter bus. Raw published OAM occupies external
`$15824..$15923`, immediately following existing PPU metadata. DMA supports
the original game's page `$02`, reads the live internal image, and retains
OAMADDR wrapping. It never reads a stale external source snapshot.

This adapter deliberately covers the source NMI's PPU side effects. `$2002`
returns zero because both enclosing values are discarded; it resets the
write latch. It does not implement general PPUSTATUS bits, the NMI line,
active rendering or waveform generation. Unsupported accesses/DMC enable
are rejected before requesting a timestamp or changing device state.
Invalid bus times retain the counter bus's atomic rejection behavior.

The required `spy_source_io_time` callback returns a 32-bit original CPU
bus timestamp and CPU open bus. There is no production default or AVR wall
clock substitute. The test provider consumes only timestamps and expected
request identities/write bytes from actual original instruction execution;
read status is computed by the native counters. Source DMA halt/alignment
time is accounted for in the host source clock using the archived pinned
Mesen CPU source. The parity rule is analytically derived in that source's
CycleCount convention, without DMC DMA, and is not an independent hardware
timing capture. First-use reference files and license are archived under
`data/reference-nmi/` with hashes and upstream provenance.

`make -C default nmi-oracle` compares the full original interrupt's RAM,
nametable/palette/data cursor/mask, raw OAM and complete device context with
both native entries. It checks ordered enclosing/audio device requests,
saved registers and SREG, then restores snapshots and repeats at a later
physical AVR clock. Source buffers deliberately differ from external RAM
so stale-source DMA or video reads cannot pass. Generated request/queue
boundaries, captured PPU-entry inputs and complete music/effect sequences
exercise the combined service. Captured PPU inputs are re-enclosed in a
fresh reference NMI; they are not independently captured whole-NMI outputs.
Separate API cases check DMA wrapping, scroll latches, APU results and atomic
device/time rejection. Source `$0160..$01FF` is excluded for the original
6502 call stack; palette buffers `$0100..$015F` are compared.

The full run passes 3,914 original NMIs, 7,828 native calls and 43,617 ordered
device boundaries. This includes all 859 generated video inputs, 1,192 captured
PPU-entry inputs, both complete music tracks and all fifteen effects.
All 256 SREG values and all 32 native registers are checked at the interrupt
entry; 380 device API cases include all 256 OAM destinations and 379 replays.
`tools/check_nmi_faults.py` uses the same built fixture and passes eighteen
native error calls, stopping original execution at each of nine rejected
device boundaries to compare preceding effects and register unwinding.
`python3 tools/summarize_nmi.py` verifies current source/executable hashes and
binds these results, partial sizing and current normal-build checks in
`data/tests/nmi-summary.json`. The measured NMI bodies take 13,700..82,426
AVR clocks on these inputs, excluding raster and production source-clock
accounting; these are selected test observations, not deadline bounds.

The source clock, NMI phase and interruption inside translated game routines
remain unbound. The current raster overlaps the new backend's source RAM;
normal builds continue to show the static setup checkpoint and remain
silent. This service is neither playable-loop integration nor full-game
rollback or proof of a field deadline.

The user requested reuse of the SMB3 discussion's inline mixer. The selected
output-stage base is `SpiRamTiles/audio/2a03_inline.s`, derived from Zelda3:
two pulse DDS channels, triangle and 15-bit noise, with its existing
217-cycle normal-HSYNC contract. `data/reference-inline-mixer/` archives the
source and hashes, sample/SPI notes, and KungFu's later vertical-sync/edge
fixes. Spy vs Spy's translated live sound driver remains the control source.
The SMB3 exported song player and Bootlib loader are not dependencies.
Integration must qualify the 256x240 raster, SPI ownership and source audio
behavior. The base documents an approximate triangle and omits the analog
NES mixing curve; selecting it for reuse does not establish final waveform
fidelity. The normal build still links the null mixer, with no audible output.

`src/apu_inline.S` now implements the reused four-voice stage with a
caller-owned 24-byte context. It retains the original oscillator operations,
uses Y-relative state instead of fixed globals, and omits PCM interleave.
`spy_inline_sample` advances synthesis without I/O; `spy_inline_output`
writes the previous sample to OCR2A, then computes the next. Neither touches
SPI, GPIO sync, SD or program flash. The source-driver register frontend and
sample cadence are explicit remaining work.

`python3 tools/check_apu_inline.py --emulator /path/to/cuzebox --packrom
/path/to/packrom` compares both entries with the unchanged archived SMB3 AVR
mixer, with its PCM voice disabled and independent state storage. All 82,688
inputs and 2,584 replay batches pass, including every 15-bit noise state under
both taps, all byte divider values, pulse duty/phase carries and triangle
gates. The native sample and PWM-plus-sample entries take exactly 130 and
136 clocks on every case; the upstream HSYNC reference takes 217. These
entry costs exclude a new raster's sync wrapper and sample scheduling.
GPIO/SPI preservation probes use debugger data-space addresses and first
finish the boot environment's pending SPI status-read sequence.

`tools/audit_audio_registers.py` records 15,184 original APU writes across
3,914 full NMIs and 2,337 audio/direct calls in
`data/analysis/audio-register-corpus.json`. The corpus includes hardware
envelope controls, enabled pulse-2 sweep controls `$D2/$D3/$EE`, and noise
periods 1 and 4 whose clocks exceed the scanline sample rate. No DMC enable
or short-noise mode appears in this corpus; that observation alone is not
an exhaustive reachability proof. The reused sample stage is a base for
integration; the old frontend's clamped noise rates and frame-count gates
are not accepted final hardware semantics.

`src/apu_envelope.S` supplies separate native envelope state for pulse/noise
voices. Each context has only start, divider and decay bytes. Raw control,
current length and the applied length-counter halt are inputs from the
existing APU model. This preserves delayed-halt ordering and avoids a second
register/length mirror. Restart is separate from register control and takes
effect at a quarter clock, including while the channel is inaudible.
`tools/check_apu_envelope.py` compares reset, restart, quarter-clock and volume
operations with the unchanged pinned Mesen `ApuEnvelope.h`. The combined
control bus described below supplies source-clock callbacks and sweep/linear
control; accurate waveform progression remains open before qualifying audio.
All 283,140 cases and 2,213 replay batches pass, covering signed-divider
transitions, restart behavior, all control bytes, applied-halt differences
and length-gated constant/envelope output. Four native APIs preserve their
documented registers. Current source/executable/report bindings, the register
corpus and the normal-build checks are collected in
`data/tests/inline-audio-summary.json`; reproduce the binding with
`python3 tools/summarize_inline_audio.py` after running both audio oracles.

The SREG verifier was corrected after discovering that debugger IO addresses
include the AVR register file: SREG is data address `$5F`, not IO instruction
offset `$3F`. It now asserts each requested value was actually entered before
checking restoration. Historical all-256 input coverage from the old probe
is superseded by the corrected rerun, while the native NMI body is unchanged.
The corrected full run passes all 3,914 original NMIs, 7,828 native calls,
380 device API cases and eighteen error calls. The report records the 256
actually entered SREG values, with per-entry assertions, rather than deriving
coverage from the number of requested inputs.

`python3 tools/audit_resident_nmi_budget.py --kernel /path/to/kernel
--packrom /path/to/packrom` links all currently audited gameplay roots with
the full-resident backend, NMI, native device adapter, reused output stage and
envelope APIs. It measures 49,314 program bytes, leaving 12,126 below 60 KiB
before missing code. Fixture BSS is 208 bytes plus the separately reserved
2 KiB source image, 24-byte output context and nine bytes for three envelopes.
This link has test source-time/work observers, no active raster or scheduled output;
its smaller size is not directly comparable with the old 56,836-byte audit
that includes the current resident renderer. Exact roots, inputs, flags and
hashes are under `data/tests/resident-nmi-budget/`. Its packaged fixture is
not a deployable game. Whole-game flash, SRAM, stack and deadline accounting
must include the missing implementations before claiming a final fit.

### Source-clocked envelopes, sweep and triangle control

`src/apu_sweep.S` keeps five bytes per pulse: the mutable hardware timer,
divider, reload flag and decoded sweep period. It preserves the pulse-1
extra subtraction, zero-shift behavior, positive-target overflow muting and
timer minimum. Hardware sweeps change that timer without changing the CPU
register mirrors. Later CPU timer writes retain the other swept timer byte.
The decoded period is zero until the first sweep-control write, matching
power-on state in the pinned primary implementation.

`src/apu_triangle.S` keeps the linear counter and reload flag in two bytes.
Its gate reports whether the sequencer advances, based on length and linear
counter. Closing this gate must retain phase and the last DAC level. It is
not an instruction to force the waveform output to zero.
`tools/check_apu_control.py` runs the unchanged Mesen `SquareChannel.h` and
`TriangleChannel.h` methods with configuration/transport stubs. All 561,674
cases, 4,389 snapshot replay batches and ten saved-register APIs pass. The
primary sources, license, checksums and commit are archived under
`data/reference-apu-control/`. This isolates control semantics from waveform
timer progression and analog output.

`src/apu_tone_bus.S` extends the earlier 52-byte timestamped bus to 73 bytes:
three envelopes use nine bytes, two sweeps ten bytes, and triangle linear
state two bytes. The original counter state and timestamp offsets stay fixed.
The 73-byte version requires full snapshots; a 52-byte counter snapshot omits
authoritative control state. The old module remains available for its separate
counter-only tests. The native device adapter's generated extended fixtures
allocate eight PPU bytes plus all 73 audio bytes, totaling 81 bytes. They alias
the four bus API names to the extended implementation. The default executable
does not select either NMI fixture or this extended allocation.

Time advances are split at quarter/half frame-counter events, delayed `$4017`
reset and deferred halt changes. Quarter clocks update all three envelopes
and triangle linear state; half clocks also update both sweeps. An envelope
tick uses the halt value applied before that source clock, including a raw
control write immediately before the edge. Register writes retain original
restart/reload behavior. The bus preserves the original unsupported-address,
DMC rejection and 65,535-clock service-gap contracts, with atomic failures.
`tools/check_apu_tone_bus.py` passes 13,896 operations and 436 replay batches,
including edge races, swept timer writes, clock wrapping and error state.

`tools/check_tone_nmi.py` runs the complete original interrupt against native
NMI/device/video/audio code with the extended controls and the same source
timestamp feed. All 3,914 original calls, 7,828 native calls and 43,617 requests
pass. Both music tracks and all fifteen effects are included, as are the 859
generated video inputs and 1,192 captured PPU-entry inputs. The latter are
reenclosed inputs, not independent whole-NMI captures. Full 81-byte device
state and source/video/OAM effects match. All 256 SREG values are asserted at
entry and restored with all 32 registers. Snapshot replay reproduces state;
the ordered requests and timestamps remain identical to the counter-only
baseline. Selected native bodies measure 14,867..86,344 clocks, excluding
raster and production source-work accounting; these are not deadline bounds.
`tools/check_tone_nmi_faults.py` passes 52 native error calls across all 26
requests in an active-music NMI, checking the preceding effects and complete
context at each rejected boundary.

`src/apu_tone_controls.S` provides a read-only fourteen-byte output descriptor:
two pulse period/duty/volume records, triangle period and advancement gate,
and the raw noise period index, mode and envelope volume. Pulse periods are
the swept hardware periods. Pulse volumes include hardware mute conditions;
triangle advancement remains distinct from DAC output. No rate clamp, DDS
conversion, waveform phase update, PWM write or SPI access occurs here.
`tools/check_tone_controls.py` passes 13,896 queries and 436 replay batches
against the primary channel objects, with full source-state comparisons,
saved-register checks and memory guards.

`tools/audit_tone_resident_budget.py` links the audited gameplay roots, full
source-RAM backend, extended NMI/controls, output descriptor and reused mixer.
It measures 51,004 program bytes, leaving 10,436 below 60 KiB before missing
code. Fixture BSS is 229 bytes, including the 81-byte device context. The
caller-owned 2,048-byte source image, 24-byte reused mixer state, 25-byte
source-clock waveform state and fourteen-byte output descriptor are additional.
Both waveform implementations are retained as roots in this conservative
partial link; they are not connected output stages. Envelopes/sweeps/linear state are already
inside the 81 bytes. There is no active raster or scheduled output in this
fixture, and its UZE is not a deployable game. The earlier 49,314-byte audit
retains its counter-only scope and separate reports.

The normal build and nine host tests pass; a fresh title-beam smoke test
retains all 61,440 pixels and the unchanged deployed UZE. Use
`python3 tools/bind_current_build.py` only after a fresh smoke run with an
identical package to refresh the historical setup matrix binding. It rejects
changed deployed bytes, which require rerunning the matrix.
`python3 tools/summarize_tone_audio.py` checks current hashes across the
control, bus, descriptor, NMI/error, sizing, reused mixer and normal-build
reports and writes `data/tests/tone-audio-summary.json`. Native source-work
time, interruption placement, accurate triangle/noise waveform progression,
nonlinear output, sample cadence, compatible raster and confirmation-gated
playback remain unfinished. The normal runtime remains silent and static.

### Source-clock waveform endpoints

`src/apu_wave.S` advances native timer/sequencer state directly in source CPU
clocks. Each pulse and triangle record has a remaining timer, reload period,
sequencer position and retained DAC value (six bytes). Noise has timer,
period, 15-bit shift register and retained DAC (seven bytes). Two pulses,
triangle and noise total 25 caller-owned bytes. Period is a timer reload;
the expiry interval is period plus one, including the 65,536-clock interval
for reload `$FFFF`. A period change retains the current timer until expiry.

Pulse phase decrements through the selected eight-position hardware sequence.
Its output changes on timer events; the separate refresh entry handles the
immediate DAC update associated with a pulse register write. Effective volume
and hardware mute come from the control bridge. Triangle uses all sixteen
levels across its 32-step hardware sequence. Closing its advancement gate
retains both position and DAC while its timer continues. Noise advances for
every expiry, without clamping its frequency to one step per sample.

The noise implementation computes eight exact LFSR steps together:
`new = (old >> 8) | (((old ^ (old >> tap)) & 255) << 7)`, with tap 1 or 6.
For those eight shifts, each feedback bit still depends on original bits
`j` and `j+tap`. Remaining shifts run individually. The shortcut yields the
same final LFSR as eight individual shifts. The current API returns only the
endpoint and does not provide transition timestamps or
a filtered audio buffer. Hardware sequence constants are chip behavior,
separate from the ROM-extracted music/effect data.

`tools/check_apu_wave.py` compares unchanged pinned Mesen `ApuTimer`, square,
triangle and noise methods. The noise header/license/provenance are archived
under `data/reference-apu-wave/`. Host configuration and mixer transport are
stubs; channel methods and timer operations execute unchanged. Controls are
constant during each tested interval, with independently seeded timers,
sequencers and DAC values. The corpus covers every 16-bit timer reload,
all 15-bit noise states under both taps for one/eight shifts, chunk/tail
boundaries, long advances, all triangle positions/gates, pulse duties and
write-like timer changes. Snapshot replay, saved-register APIs, internal
guards and unchanged GPIO/SPI/PWM are checked. All 216,138 cases, 1,689 replay
batches and six saved-register APIs pass after the timer optimization. The
primary endpoints are identical to the completed pre-optimization run.

`tools/benchmark_apu_wave.py` uses the built ELF/reference without rebuilding
them. It checks ninety selected endpoints and records full debugger cycle
counts, including long advances that wrap the fixture's 16-bit timer. The
timer has fast paths for small expiry counts and power-of-two intervals,
falling back to bounded division for larger counts. Selected 114-clock
intervals cost 189 AVR clocks for a pulse at source period 8, 134 for an
advancing triangle at period 0, 274 for long-mode noise at period index 1
(8 CPU clocks), and 148 for noise at index 4 (64 CPU clocks). These include
standalone API overhead and exclude control binding, filtering, mixing,
active raster and scheduling. They are not worst-case or field bounds.
`tools/compare_wave_optimization.py` compares the retained completed baseline
and current primary evidence, recording the unchanged input/endpoints and
selected cycle changes. The older source and ELF are archived under
`data/tests/apu-wave-before-optimization/` as historical evidence only.

Run the waveform oracle before the benchmark and comparison; the combined
`tools/summarize_tone_audio.py` binds these reports with the previous clocked
controls/NMI and normal build. Wave timers still need native binding to
register writes, sweep/frame events and source-time scheduling. DAC samples
need appropriate filtering/mixing and confirmed output. These endpoint APIs
are not audible game integration or a claim of qualified final waveform
fidelity. The normal executable remains silent.

### Full source RAM backend

`src/resident_state.S` provides an alternative to the 416-byte working set:
the complete original 2 KiB RAM image lives contiguously in internal SRAM.
Its data API retains RAM mirrors, ignored NROM writes, unsupported peripheral
address rejection, original source addresses and the existing byte/status ABI.
Original PRG remains read-only table data in the same single-UZE SPI cache.
A four-byte aligned PRG cache uses seven derivable SRAM bytes and is invalidated
by an explicit state load. It does not become authoritative game state.
`spy_state_load` and `spy_state_commit` transfer full 2 KiB snapshots; individual
logic reads/writes use active internal RAM.

`src/resident_state_abi.h` selects fixed source pointers at `$0100` and inline
constant RAM access below source `$0700`. Constant access retains `r23:r22`
source-address outputs. The top source page retains compact helper calls so
shared option/control short branches stay in range. These are native assembly
addressing/code-size choices, with identical logical byte effects.
`src/resident_oam.S` implements original `$9085/$909A` publication in SRAM:
copy all staged `$0300` bytes to `$0200`, clear `$7B`, then hide staged Y bytes.
It retains graphics-service-7 scratch writes and controller sample ordering.

`src/resident_ppu.S` routes physical SPI reads at `$10000..$107FF` to active
source RAM. All other SPI addresses retain real device reads. This lets the
unchanged native `$930C..$959A` producer read current source buffers without
first copying the entire RAM image to SPI. The adapter preserves every
non-output register, including X, matching the kernel read ABI. Bulk snapshot
operations continue to access external storage explicitly. Neither adapter
implements original work/NMI timing, waveform generation or raster scheduling.

`resident-data-oracle` passes every 16-bit source address: 8,192 mirror reads,
8,192 mirror writes/readbacks, 32,768 PRG reads/ignored writes and 24,576
unsupported peripheral reads/writes. Full SRAM/SPI snapshots, saved-register
ABI and memory guards pass. `resident-ppu-oracle` passes all 131,072 physical
SPI addresses with deliberately different live/snapshot images: exactly 2,048
source addresses return active SRAM bytes, and all remaining reads return the
actual SPI data. Both internal/external register ABIs and memory guards pass.

`resident-mainloop-oracle` uses the same independent original execution and
work/device/video observations as the banked loop suites. Generated fixtures
relocate the source base and callback globals into disjoint memory and omit
the obsolete per-video-tick snapshot. `resident-mainloop-benchmark` compares
measured per-entry costs with the verified banked baseline, retaining callback
counts, work digests, input boundaries and source semantics. Outer snapshot
load/commit is excluded from these entry costs. Video/work/device callbacks
remain test drivers, with no production source-clock or active raster claim.

The combined suite passes 1,156 comparisons: all 1,075 generated cases and 81
independently captured complete work passes. It retains 2,751,508 instruction
work observations and verifies all three native loop entries. All thirty
baseline comparisons pass. Selected ordinary passes measure 77,633 AVR clocks
in modes 0/1 and 74,951 in mode 2, versus 124,922/121,965 with the banked
backend. A selected clock/HUD path drops from 215,994 to 111,171; a selected
redraw path drops from 494,589 to 226,875. These include the test adapters and
are selected measurements, not worst-case gameplay, replay or field bounds.

The selected independent-capture profile accounts for exactly 72,342 retired
instruction clocks, matching its measured native entry cost. Exact PCs and
nearest text-label ranges are retained; shared helper sections prevent treating
those ranges as per-function inclusive/source-file attribution. The profile
identifies data/SPI access as a next optimization area without establishing a
production deadline. `data/tests/resident-state-summary.json` binds the data,
PPU, complete-loop, benchmark, profile and repeated-loop audit evidence.

The fixture leaves `$0100..$08FF` for source RAM and starts fixture globals at
`$0900`; startup SD scratch temporarily overlays the not-yet-loaded source
image. This allocation conflicts with the current default raster's RAM tiles.
The new backend is not selected by the normal executable. A compatible raster,
actual kernel/audio/UART/stack allocation and source scheduler are still needed
before integrating gameplay. The normal runtime remains static initialized
rooms, and deployment remains one padded UZE with no runtime flash loading.
The 45,562-byte test executable has 126 BSS bytes plus the caller-owned 2 KiB
source region. It omits a compatible raster and production timing/audio/network
drivers, so this is not a full-game flash/SRAM fit measurement.

### Lossless sparse scanout candidate

An uncompressed 256x240 4bpp canvas requires 128 SPI bytes per scanline.
The configured `SPI2X=1, SPR1:0=0` rate is `fosc/2` in the
[Microchip SPI clock table](https://onlinedocs.microchip.com/oxy/GUID-80B1922D-872B-40C8-A8A5-0CBE009FD908-en-US-3/GUID-C6974F86-9EF8-4215-A97F-0A3924201AB3.html).
The transfer alone needs at least 2,048 AVR clocks, exceeding the current
1,820-clock line before sync, commands or lookups. That direct-stream proposal
is rejected; its old RAM accounting did not establish a viable raster.

A possible replacement uses the original first-eight sprite admission rule.
Each eight-pixel-wide sprite intersects at most two destination cells, so at
most sixteen 8-pixel cells need composited 4bpp data on a scanline. Other cells
can retain 2bpp background data. A four-byte cell mask plus 32 cells needs
`4 + 32*2 + 16*2 = 100` bytes at the bound, or 24,000 bytes per stored field.
This is a source-geometry bound, not a 55-cell limit on the whole image.
Clipping, transparency and background priority can only reduce the demand.

Each cell's four selected BG colors and twelve nontransparent sprite-palette
entries fit sixteen identities. Four full pair LUT pages retain every palette;
there is no single global sixteen-color restriction. An Euler walk can begin
with all sixteen ordered BG pairs and continue through the other 240 ordered
pairs, supporting 2bpp BG pair codes and full 4bpp composite pair codes.
`data/analysis/sparse-pair-vertices.bin` verifies all 256 ordered pairs.

`data/analysis/sparse-stream-budget.json` records all 256 single-sprite X
positions, 65,536 two-sprite combinations and an eight-sprite witness attaining
sixteen cells. Its provisional SRAM sketch totals 3,564 bytes for source RAM,
the seven-byte PRG cache, 52-byte APU bus, 1,025-byte pair LUT, 60-byte packed
16x15 BG palette map, 16-byte palette row, two expanded 128-byte pair rows and
a 100-byte compressed line. The palette map uses the unscrolled 16x16 palette
geometry of the current source decoder. Kernel globals, mixer, UART and stack
must fit the remaining 532 bytes or cause a measured redesign.

The bandwidth and storage bounds do not prove decode/prefetch/output timing.
The native producers below implement composition and packing. Replacement
scanout, incremental updates, scheduled SPI ownership and measured field
deadlines remain open. Resolution, palettes, cadence and cache capacity remain
fidelity requirements, not accepted compromises.

### Native sparse line and field producers

`src/sparse_line.S` reads the native nametables and the original decoded CHR
cache, together with live OAM at source `$0200` in the full 2 KiB SRAM image.
It composes one unscrolled 256-pixel line into a caller-owned 278-byte
workspace. No source RAM is used as renderer scratch. Low pixel nibbles hold
the sixteen local identities; separate bits retain original BG opacity and
first opaque sprite ownership, including ownership by sprites hidden behind
opaque BG. The line retains first-eight admission before transparency and
clipping, both CHR banks, vertical nametable mirroring, both sprite sizes,
priority, flips and left/right/bottom clipping.
The 8x16 bank selection and flipped subtile order follow the
[NESdev PPU reference](https://www.nesdev.org/wiki/PPU_programmer_reference#OAM_(Sprite)_Data).
Its sprites remain eight pixels wide, preserving the sixteen-cell line bound.
The caller must supply a stable source NT/palette/OAM snapshot and own SPI.

`src/sparse_encode.S` emits a four-byte little-endian cell mask followed by
two bytes per BG cell or four bytes per composite cell, for 68..100 bytes per
line. It checks capacity before changing output; arbitrary input with more
than sixteen composite cells returns an error without touching the workspace.
Successful encoding replaces the pixel prefix in place. It consumes all eight
pixels of each cell before storing that cell's output, and writes the mask only
after consuming the complete line. Bytes from the encoded length through
pixel 255 retain their composed values; the sixteen palette bytes at offset
256, CHR scratch at 272 and length/admission at 276/277 remain disjoint.
The `spy_sparse_line_composed` observation label lets verification inspect all
original identity/opacity/ownership bytes before destructive encoding.
This per-line geometry rule imposes no global field-cell quota. The Makefile's
existing asset extraction invokes `tools/sparse_format.py` through `assets.py`
to generate the full 256-pair encode table, 257 Euler vertices, palette-index
mapping and metadata under `data/sparse/`. These are deterministic conversion
tables; original game artwork/music continue to come only from the source ROM.
The deployment payload and resident default program remain byte-identical.

`src/sparse_palette.S` builds four full LUT pages and their shared closing
vertex (1,025 bytes) from the 32 source palette entries. Each page retains the
selected BG colors and all twelve nontransparent sprite-palette entries.
The builder uses 32 stack bytes, supports grayscale and applies the existing
explicit NES-to-Uzebox DAC calibration. Emphasis currently returns an error
before changing the LUT; it still needs calibration, with no reduced-color
fallback. Identity composition and field storage retain the complete source
palette codes and PPUMASK, including those unimplemented output settings.

`src/sparse_frame.S` constructs one complete unpublished field in SPI RAM.
Its 64-byte header records `SPRS`, version 1, PPUCTRL/PPUMASK, height, payload
length, table locations and all 32 source palette entries. The header is
followed by 241 relative line offsets and a sixty-byte packed BG palette map;
the pixel payload begins at byte 606. The producer invalidates old magic
before composition, writes the completed header/data, then writes magic last.
The caller publishes a buffer only after success. Verification observes the
invalid header before the first line and the complete field before magic.

With stable 64-entry OAM, even 8x16 sprites contribute at most
`64 * 16 * 2 = 2048` composite cell-rows. The payload bound is therefore
`240 * 68 + 2048 * 2 = 20416` bytes. Each reserved field is 21,022 bytes.
The two buffers occupy `$15924..$1FD5F`, preserving assets, source snapshot,
the provisional history reservation, native PPU storage and raw OAM cache.
This leaves 672 bytes at the end of the current 128 KiB device. These are
measured producer allocations, not a final full-game/network/audio capacity
claim. The producer rejects a payload overflow before crossing its buffer.
Invalid buffer indexes leave both buffers unchanged.

`tools/check_sparse.py` passes 5,520 line calls across 23 generated/captured
frames, comparing 1,413,120 pixels, flags, palette metadata, packed bytes and
native LUT/DAC output where supported. It includes 520 independent encoder
cases and full snapshot replay, saved-register and SRAM/SPI guards. The fixture
actually reserves the full source RAM and the disjoint LUT before line scratch;
deliberately stale external OAM proves the producer uses live source OAM.
The additional 256 cases exercise every ordered pair throughout the first
cell, where writing the header or output too early could overwrite unread
pixels. Invalid-capacity errors still preserve the complete workspace.
Both 8x16 scenes cover 220 composite cells across a field. Test fixtures were
corrected to supply mirrored nametables before the final full comparison.
`make -C default -f Makefile.sparse-producers test` reruns the line, capacity,
complete-field and partial-budget checks with normal ROM extraction. The
reference captures and verified tone-resident sizing baseline are prerequisites;
`REFERENCE=` selects only the generated scenes for focused checks.

`tools/check_sparse_capacity.py` attains 100-byte lines with an opaque row
from original CHR tile 1 and covers 128 distinct field cells in eight bands.
`tools/check_sparse_frame.py --all-frames` passes all 23 complete fields with
replay, validates publication ordering, exact headers/offsets/maps/payloads,
the other buffer, source memory and external guards. Its actual native outputs
are archived under `data/tests/sparse-frame/fields/` as verification artifacts,
never SD deployment inputs. Payload hashes match the
independently tested line producer. The verifier records the caller return PC
at entry when inspecting an internal publication label; debugger `STEP_OUT`
cannot infer that address after the routine has pushed saved registers.

`tools/audit_sparse_resident_budget.py` extends the verified gameplay/audio
link with all four sparse producer roots. It measures 53,400 program bytes,
leaving 8,040 before the missing raster, scheduler and network code. Diagnostic
BSS plus the separately counted full source image, LUT, line workspace and
both audio paths totals 3,643 bytes. The remaining 453 bytes do not establish
room for the final kernel, UART or stack. Actual runtime allocation and further
optimization are required; the sizing fixture is not a deployable game.

`python3 tools/summarize_sparse.py` verifies current source/executable/report
hashes, field archives, cross-producer payload identity, capacity and normal
build bindings. The native full rebuild costs millions of AVR clocks and
cannot be used as an every-field gameplay renderer. An active sparse raster,
incremental composition/publication, original source cadence and SPI scheduling
remain required. The normal executable continues to show silent static rooms.

### Timed sparse SRAM pixel kernel

`videoModeSpySparse/scanout.S` and `tools/generate_sparse_scanline.py` now
implement a bounded 32-cell AVR output kernel. It accepts one packed SRAM
line from the verified sparse producer, the sixteen decoded palette pages,
and the 1,025-byte LUT. It emits all 256 pixels, then explicitly outputs black
and returns. It uses separate source RAM at `$0100..$08FF` and the palette LUT
at `$0900..$0D00`; pixel scratch and kernel globals start at `$0D01`.
The unrolled BG/4bpp paths retain their per-line source identities and use
read-ahead within an allocated guard byte. No 55-cell field quota is added.

The generator writes AVR code under `data/sparse/scanline.inc`; this is code
generation, separate from ROM asset extraction. The qualification Makefile
under `default/Makefile.sparse-pixels` invokes the normal ROM extraction and
builds the isolated padded UZE with the appended dependency payload. Its
host-supplied row fixtures are verification inputs, never deployment assets.
No executable overlays or program-flash writes occur.

`make -C default -f Makefile.sparse-pixels test` passes fifteen fixtures and
1,843,200 uncropped DAC beam samples, covering all 256 foreground pair codes
in either horizontal half, all BG packed-pair bytes, four palette pages and
rows from the native capacity, title and 8x16 field archives. Every fixture
checks its first complete 240-line field and a later repeated field, all 256
pixels per line, explicit black cutoff and 1,820-clock line spacing. The full
2 KiB source image remains unchanged. Native palette conversion runs before
scanout; the row is then repeated by this fixture, not streamed from SPI.

The measured draw function takes exactly 1,510 clocks on these selected
inputs, including its setup/return. The active span is 1,472 clocks. This
first schedule uses pixel intervals `6,6,5,7,6,5,5,6` across each eight pixels,
preserving the old active span while moving instruction slots between pixels.
This pitch is provisional; physical NES geometry/cadence and hardware output
are unqualified and remain requirements, not accepted fidelity compromises.
The fixture uses 6,714 program bytes and 3,222 SRAM bytes, leaving 874 bytes
before additional runtime services and their stack needs. These are fixture
figures, not a whole-game fit measurement.

`python3 tools/summarize_sparse_pixels.py` binds source/compiler dependencies,
the generated code, tested cartridge copies, program/payload bytes, native
input archives and current normal-build evidence. Current results are in
`data/tests/sparse-pixel-summary.json`. The mode uses the null mixer and UART
is disabled. SPI prefetch, varying field rows, incremental rendering and the
native source scheduler remain to be connected; this component is not an
active full-field game renderer. The normal static-room build is unchanged.

### SPI receive slots and bounded block receiver

`src/sparse_prefetch.S` implements a native sequential SPI read start and a
bounded 1–100-byte receiver. It retains one pending transfer between calls,
preserves the AVR saved registers and rejects invalid lengths before touching
SPI or the destination. `tools/check_sparse_receiver.py` checks 1,130 calls,
including every valid length at five addresses, bank/chip wrap, invalid-length
continuations and three uninterrupted chain replays. Source RAM, palette LUT,
guards and all external bytes are preserved. A valid receive takes exactly
`18*count+8` function clocks, excluding the read command; 100 bytes take 1,808.
This blocking entry alone cannot fit beside a complete active scanline.

`videoModeSpyPrefetch/scanout.S` reuses the SRAM pixel kernel and puts receives
in its existing wait slots: nine during the sync function, six in the front
porch and two in the tail. The 159-clock sync function retains its low edge
at clock 2 and high edge at 144; the ninth receive is after the rising edge,
at 146. The remaining slots retain the original 1,820-clock line spacing and
all pixel timings. Eighteen clocks between pipelined receives work in the
emulator; the explicit 17-clock negative probe duplicates data. Clock 1810
is the SRAM observation point, after both tail receives. Sampling at 1800
would inspect the second receive before its destination write completes.

`default/Makefile.sparse-prefetch` builds the isolated padded UZE using normal
ROM extraction and the appended dependency payload. `test` checks fifteen
pixel fixtures, two complete fields each, 122,400 received bytes and 1,843,200
beam pixels. The existing `Makefile.sparse-pixels test` baseline must be current.
The separate `receiver`, `timing-probe` and `budget` targets expose the other
checks. `tools/summarize_sparse_prefetch.py` binds their reports, current source
and compiler dependencies, tested cartridges and the normal-build evidence.

The partial gameplay/audio/producer/video link uses 59,755 program bytes and
3,811 bytes of diagnostic plus caller SRAM. The remaining 285 SRAM bytes are
before final runtime services and stack, so this is not a whole-game fit proof.
This audit now places BSS after initialized data and checks all SRAM sections
for overlap; fixing a one-byte alignment overlap also adds BSS alignment.

The received bytes still go to an independent 17-byte shadow buffer. Pixel
output repeats its supplied SRAM row. A complete packed game row needs 68–100
bytes, so the current slots cannot stream a field. UART and audible output
remain disabled; pixel pitch, incremental rendering, final allocation and
source scheduling remain unqualified. The normal game build is unchanged.

### Common pair-index pixel path

`src/sparse_pairs.S` expands a sequential packed SPI row into exactly 128 pair
indexes. A BG cell expands its two packed bytes into four nibble indexes;
a composite cell supplies four full indexes. Every SPDR read, including mask
and cell transitions, is eighteen clocks after the preceding read. The compact
parser prepares the next carry bit during an earlier byte's wait and preserves
it across ANDI, SWAP, INC and DEC until selection. The ABI preserves saved
registers and X/Y, keeps `r1` zero and leaves one transfer pending for the next
call. It performs no external-memory or program-flash writes.

`tools/check_pair_receiver.py` passes 1,014 calls across 169 mask/data cases,
with three uninterrupted chain replays, bank/chip wrap, randomized saved
registers, exact read timing, full source/LUT/guard preservation and unchanged
external memory. This bounded decoder accepts all 32-bit masks (68–132 input
bytes), while native field construction still enforces the sixteen-composite
cell bound. All masks always expand to 128 output bytes. The function takes
`18*raw_bytes+31` clocks; a native maximum 100-byte row takes 1,831 clocks.
This is a blocking baseline, not a call that fits alongside active pixel work.

`videoModeSpyPairs/` consumes the expanded indexes through one pixel path.
The source remains at `$0100..$08FF` and the 1,025-byte LUT at `$0900..$0D00`.
Its 278-byte workspace contains two 128-byte pair rows, sixteen palette-page
bytes and the producer's remaining six metadata/scratch bytes. It is counted
once for the raster and native producer; composition and raster use require
exclusive phase ownership. All four composite LUT pages remain necessary:
a composite cell contains BG pixels from its selected palette, so one shared
FG page cannot replace them without changing colors.

The generated `data/sparse/pair-scanline.inc` retains the measured 256-pixel,
1,472-clock span and provisional `6,6,5,7,6,5,5,6` pixel pitch. It loads the
next palette page after retaining the previous page's final color, preserves
SREG and Z, and does not branch on cell type. Its 1,510-clock function contains
440 NOP clocks, leaving 1,070 clocks of other work. These separate pixel and
decoder timings do not qualify an overlapped schedule or final NES geometry.

The video fixture receives two different rows through the actual native SPI
decoder before arming scanout, then alternates them over 240 lines. Sixteen
cases and later repeated fields pass 1,966,080 uncropped beam pixels, all
256 pair codes, BG packed bytes, four palettes, grayscale and native field
archive rows. Both expanded buffers, the source image and external stream are
preserved. It uses 4,920 program and 3,381 SRAM bytes as an isolated fixture.
This is two-row repetition, not streaming a complete field during scanout.

The new partial gameplay/audio/producer/pair-raster link measures 57,163 program
bytes and 3,667 counted SRAM bytes, leaving 4,277 program bytes and 429 SRAM
bytes before missing code, final services and stack. The sizing includes both
audio alternatives and diagnostic callbacks; it is not a final whole-game fit.
`default/Makefile.pairs` provides `all`, `test`, `receiver` and `budget` targets,
using normal ROM extraction and single padded UZE dependency packaging.
`tools/summarize_pairs.py` binds the current sources, dependencies, native
reports, tested cartridges and normal-build evidence in
`data/tests/pair-summary.json`. Active SPI/pixel overlap, source cadence,
incremental rendering, audio/UART and gameplay integration remain required.

### Published-field metadata and colors

`src/sparse_schedule.S` consumes a stable published `SPRS` field and validates
its version, canonical header, 241 monotonic offsets, 68–100-byte even row
lengths, total payload and field bounds. It validates before writing the cache;
bad metadata and invalid field arguments leave the destination unchanged.
The field must remain immutable through validation and copy. This validates
metadata, not the payload masks; the native field producer supplies those.

The 246-byte cache contains 150 bytes of five-bit composite-cell counts,
60 bytes of packed BG maps, 32 original palette bytes, PPUCTRL/PPUMASK and
the two-byte payload length. A row length is `68+2*count`. All source palette
bits are retained. The native lookup handles every bit alignment and rejects
bad cached counts or invalid Y values. Two-pass metadata loading takes
24,579–24,582 clocks in the selected cases and uses 64 stack bytes for its
header; the source image and external field remain unchanged.

`src/sparse_palette_cache.S` builds the same 1,025-byte four-page LUT directly
from cached colors. It first converts the 32 source colors to DAC values,
then uses a sixteen-color identity table per page while walking the Euler
vertices. Its 48-byte stack scratch is separate from the cache. It takes
15,276 clocks, compared with 45,193 for the initial per-vertex conversion.
Grayscale is supported; emphasis still rejects before changing the LUT.
No SPI, canonical PPU or source-state writes occur in this conversion.
The caller owns publication and keeps writes away from an active LUT.

`tools/check_sparse_schedule.py` passes 96 loads across all 23 native field
archives plus a generated all-count/alignment layout, 23,040 native row
lookups, 280 malformed/invalid loads and 258 direct lookup cases. It checks
atomic errors, saved registers, both field buffers, source/LUT/stack guards
and unchanged external memory. `tools/check_cached_field_video.py` checks
136 cached-palette inputs and the native field -> cache -> LUT/row decoder
-> actual pixel path while deliberately supplying stale live PPU colors.
Twenty-two supported native fields plus grayscale pass 2,826,240 uncropped
beam pixels with repeated fields. One emphasis field is explicitly rejected;
it does not count as displayed output. The fixture selects two source rows
and alternates them; it is not a complete field streamer.

The selected metadata and LUT function costs sum to 39,855–39,858 clocks.
This excludes sync interrupts, controllers, audio, publication, row preparation
and native game work, so it is not a publication-deadline proof. Active SPI
scheduling, incremental generation and source cadence remain required.
`default/Makefile.field-cache` provides build, metadata, pixel and budget
targets with normal ROM extraction and one padded dependency UZE.
`tools/summarize_field_cache.py` binds source/dependency hashes, native field
archives, tested cartridges, allocation and current normal-build evidence.
The partial resident link is 59,117 program bytes and 3,913 counted SRAM
bytes, leaving 2,323 program bytes and 183 SRAM bytes before missing runtime
services and stack. It retains diagnostic callbacks and both audio alternatives;
this remains an unqualified whole-game allocation.

### Raw packed-row lookahead candidate

`videoModeSpyPacked/` consumes the original 68–100-byte packets directly from
two 128-byte SRAM row buffers. Its generated raster outputs one bank of eight
colors while preparing the following cell in that same register bank.
The front porch prepares the first eight colors. The final cells use that
same pipeline, removing the earlier sixteen-byte tail and its conversion work.
The complete source image stays at `$0100..$08FF`, with all four composite LUT
pages and their closing byte at `$0900..$0D00`. No graphics or palettes are reduced.

The field video core owns the working registers and saves them around the
field call. These internal helpers are not general C-callable APIs.
`tools/profile_packed_raster.py` checks 41 masks, including every individual
mask bit, grouped/alternating sixteen-composite masks and combined edge flags.
The sync, prefix and draw helpers take 159, 51 and 1,506 clocks. Sync edges
occur at clocks 2 and 144 inside the sync helper. The draw helper preserves the
mask, zero, line-counter and Z registers. Source RAM, LUT and raw row remain
unchanged. Idle-clock counts are measured from executed AVR instructions,
including two-clock relative jumps used in place of adjacent NOPs. The new
single-bank path leaves `r16..r23` intact during pixel output and preserves Z
through all three helpers. Qualification seeds these with nonzero values.
Removing Y-relative mixer setup and the saved row pointer frees 16–18 useful
instruction clocks in the measured paths, plus two SRAM bytes. The shorter
prefix moves 33 clocks into the porch wait without moving any pixel.

The generator copies the verified `SPY_TONAL` and `SPY_NOISE` AVR macros
literally from `src/apu_inline.S`. The visible-line sync helper writes the
previous sample to PWM at clock 16 and computes the next sample using a
separate, physically reserved 24-byte context. Active mixing now uses absolute
addresses and r24/r25 instead of Z, while X retains the row pointer for the
prefix. Forty-one seeded states check
both noise taps, divider expiry, pulse phase and triangle gating against the
independently called `spy_inline_output` API, already covered by the archived
SMB3 oracle. Both sync edges and all three helper durations remain unchanged.
`src/packed_mixer.S` supplies the kernel's blanking and equalization hook using
the same verified operations. Its generated macros replace Y-relative LDD/STD
with cycle-equivalent absolute LDS/STS into that same 24-byte context. It saves
the video-phase register and preserves `r1..r29` and X/Y. The kernel owns r0/Z
and interrupt flags. Normal HSYNC takes 141 clocks with SBI at clock 135;
pre/post equalization takes 192 with SBI at 62; serration takes 140 with no SBI,
leaving the rising edge to the kernel's compare-B interrupt. PWM is at clock
7 for normal/serration and 8 for pre/post equalization, aligning every sample
fourteen clocks after the actual falling sync edge. The first-stage output
and source audio control remain separate; the normal game executable is silent.

The full resident link required replacing a relative call to the sync helper
with an absolute CALL. Removing one clock from the interline wait retains the
same 1,820-clock line and first/last pixel times. A full-field trace then caught
the prototype's short startup wait: it emitted intervals of 527 and 1,293 clocks
at the renderer boundaries, producing a 261-line physical field despite 262
sample writes. The 1,335-clock startup wait now aligns the first renderer sync
with the kernel timer and yields exactly 476,840 clocks per 262-line field.
The first/last logical pixels and 240-row picture remain intact. Wait compaction
uses two-clock relative jumps for adjacent NOPs. Logical pixel pitch and physical
NES geometry remain provisional, as in the earlier pair raster.

`tools/check_packed_field_video.py` uses the native published-field cache and
palette fixture with a raw receiver adapter. It covers 24 native/grayscale
inputs plus 50 synthetic cases: all ordered pair codes, packed BG bytes, every
mask bit and alternating masks. Native inputs check two complete repeated
fields; synthetic inputs check the first two lines and later repeated lines.
The supported cases check 2,877,440 uncropped logical beam pixels. One native
emphasis input explicitly rejects before LUT mutation. This is preparation
followed by two-row repetition, not reception of a whole field during scanout.

`tools/audit_packed_resident_budget.py` includes the previous resident native
game/audio/producer roots, kernel, raster, raw receiver, metadata/cache code
and a physically reserved 96-byte view. The size link also includes the repeat
encoder, version2 field publisher and count-prefixed transport alongside the
legacy format. It measures 60,419 program bytes and 3,763 counted SRAM bytes,
leaving 1,021 program bytes and 333 SRAM bytes before
missing code, final services and stack. Both audio alternatives and diagnostic
callbacks remain in this partial link. The 278-byte producer workspace aliases
the complete 278-byte raster workspace under exclusive phase ownership;
it is counted once. The reused mixer context is allocated once,
outside that workspace. No complete-game fit or deadline is established.

`tools/build_packed_budget.py` enables linker relaxation for the size link while
assembling the raster/core, mixer, platform, SPI, packet and repeat objects with
`-mno-link-relax`. A local CRT copy clears only its relaxation-prepared ELF flag,
preserving interrupt-vector and startup instruction forms. Original toolchain
files stay intact. Object/source hashes and ELF flags are recorded. The tested
position-independent repeat encoder bytes match the resident link exactly.
This is a size audit: relaxed gameplay execution, SPI caller timing and the
complete runtime remain unqualified. The normal and pixel-test builds continue
to use their tested, unrelaxed configuration.

`src/sparse_packet.S` receives each original raw packet without a supplied row
length. Four fixed-cycle SWAR popcounts sum the mask bits. A supported packet
contains `68+2*count` bytes; masks with more than sixteen composite cells reject
after copying only the four header bytes, and require stream restart. The API
preserves `r1..r17` and Y, changes no external memory and leaves one transfer
pending. Header reads occur at entry clocks 17/37/57/77; the first body read is
at 104 and subsequent body reads are eighteen clocks apart. Success takes
`18*raw_bytes+26` clocks. A maximum native packet therefore takes 1,826 clocks;
this blocking function cannot be inserted beside pixels/audio in a scanline.
It establishes parsing/continuation semantics for the future interleaved path.

`tools/check_packet_receiver.py` checks 372 packet inputs through six bank/chip
boundary chain replays, plus 32 malformed masks: 2,264 timed calls. The inputs
cover every mask bit and every byte value in every header position. It also
receives all 5,520 rows of the 23 native fields as actual sequential SPI streams,
checking raw bytes, returned lengths, unused-buffer guards, source/LUT memory
and unchanged external memory. No cached row lengths or row offset lookups are
used between those sequential packet calls. This is not active pixel overlap.

`src/sparse_view.S` retains sixty BG-map bytes, thirty-two original colors,
PPUCTRL/PPUMASK and payload length in a 96-byte view. Its loader keeps the full
existing header/241-offset validation, using the raw row workspace temporarily
for the 246-byte schedule result, then copies its last 96 bytes. Validation
errors leave both destinations unchanged. The palette adapter biases only the
converter's logical base: every actual read stays within view colors60..91 or
mask93. The 150-byte row-length array is never needed during active rendering.
Native packet masks supply lengths instead. No source colors are discarded.

`tools/check_sparse_view.py` checks all 23 native fields in both banks, every
offset fault, header faults and invalid field arguments: 46 valid and 254 atomic
error cases. Selected loads take 25,285–25,288 clocks. The pixel qualification
checks the compact view and original raw packets, including untouched row tails
left by phase-owned validation scratch. The permanent allocation drops by 150
bytes; active source/LUT/pixel storage is unchanged. The loader must run while
those raw rows are not being displayed. Full active streaming still needs a
receiver/pixel/audio schedule and FIFO ownership; it is not implemented here.

`src/sparse_repeat.S` adds a native lossless repeat encoder for producer-owned
workspace. It normalizes each cell to four pair indexes and repeats only when
those indexes and the selected BG palette equal the previous cell. Cell0 is
always explicit. A repeat packet contains an impossible native legacy mask
(`$FFFFFFFF`), the original foreground mask, a repeat mask and the explicit
cells. Its twelve-byte header costs eight extra bytes; the encoder keeps the
original packet unless omitted data strictly exceeds that cost. Output therefore
never grows beyond the original 100-byte bound. Scratch128..227 stays inside
the phase-owned producer workspace; source RAM and external memory are untouched.
Bad masks/lengths reject before any workspace write.

`tools/check_sparse_repeat.py` passes 6,555 native calls: 6,268 valid rows and
287 atomic errors. All 5,520 native field rows are included. An independent
host decoder reconstructs the original raw packet byte-for-byte, preserving
mask and pixel identities. Guard bytes, palette metadata and the saved-register
ABI are checked. Captured title data shrinks from 16,946 to 8,892 payload bytes;
the captured initialized room shrinks from 16,346 to 6,912. Some synthetic fields
do not compress and retain their legacy packets. The encoder is now connected
in the separate version2 publisher described below. The original packed display
fixture still uses ordinary raw packets. The repeat-mode fixture described below
adds direct decoding; active reception beside pixels remains unfinished.
Packet repeats are a planned source of CPU/SPI
headroom, not completed full-field streaming.

`src/sparse_repeat_frame.S` constructs SPRS version2 directly from the live source
RAM, original CHR and native per-row compositor. Each row begins with a one-byte
count of its following packet (an even length from 14 through 100). The original
header, 241 offset entries, sixty BG-map bytes and all source colors are retained. The encoder
strictly preserves source foreground masks, pair identities and palette choices.
The worst-case payload bound is 20,656 bytes: the legacy 20,416 plus 240 prefixes.
Two 21,262-byte reservations begin at `$15924`, end at `$1FF40` and leave 192 bytes
in the existing 128 KiB allocation. These replace the old field regions under
exclusive ownership; they are not additional buffers. The publisher invalidates
the old magic before composition and writes the new magic only after complete
data, offsets, palettes and metadata. Failed construction cannot publish a
partially updated field.

`tools/check_sparse_repeat_frame.py` compares 46 native calls (23 complete fields,
with replay) against independent original-ROM pixel composition and host packet
encoding. It checks every field byte, source/lookup/guard preservation, the other
buffer and unused target tails, invalid-buffer rejection and publication order.
Host expansion reconstructs each original legacy field byte-for-byte. Including
prefixes, captured title payload falls from 16,946 to 9,132 bytes; initialized room
payload falls from 16,346 to 7,152. The caller-owned workspace stays 278 bytes.
Composition remains a whole-field operation taking roughly 3.46–6.66 million
clocks in these cases; this does not meet a 476,840-clock field deadline.

`src/repeat_packet.S` receives one version2 count-prefixed packet from a pending
sequential SPI read. It validates all 256 possible count bytes: even counts from
14 through 100 copy exactly that many bytes; invalid counts reject before any
destination write. Prefix reception is at entry clock 17, followed by packet reads at `35+18*k`;
success costs `18*N+29` clocks. Every return leaves one transfer pending. This is
opaque packet transport: it does not validate masks, expand repeats or feed the
raster. A maximum packet still takes 1,829 clocks, so this blocking baseline
cannot run beside a complete line of pixels and audio.

`tools/check_repeat_receiver.py` checks 44 valid and 212 invalid prefixes with 476
timed calls, including two chain replays at each of three bank/chip boundaries.
It also receives all 5,520 rows from the 23 native version2 fields as sequential
streams without consulting the field offsets between rows. Destination guards,
register preservation, the complete source image and LUT, and unchanged external
RAM are checked. The size link includes both new modules, protecting the
transport object from relaxation; its exact tested function bytes match that
link. Relaxed game/producer execution remains unqualified.

`tools/check_packed_cadence.py` compares 64 seeded mixer states under all three
kernel phases, including noise taps/dividers/reloads and triangle gates: 192
state, ABI, PWM, sync and no-SPI cases. It then compares 2,096 consecutive PWM
values and final mixer states against the independently called standalone
stage over eight complete kernel fields, four displayed and four with rendering
disabled. Every sample interval is 1,820 clocks; each field has 262 samples.
Complete sync pulses have widths 68, 142 and 774 clocks. Raw cycle-correlated
sync/PWM captures are retained under `data/tests/packed-cadence/`. This verifies
Uzebox kernel cadence, not original APU source-clock timing or analog fidelity.

`default/Makefile.packed` builds the isolated cartridge and runs pixel, profile,
cadence, packet-receiver, compact-view, repeat-encoder, version2 publisher/transport
and budget checks with ROM extraction and padded dependency packaging. It also
provides `repeat-video`, `repeat-cadence` and `repeat-budget` for the following
direct decoder candidate.
`tools/summarize_packed.py` binds those reports to native field archives and the
current normal build. The next renderer work is actual active SPI scheduling
with variable row lengths and source sound/cadence integration.

### Direct repeat-packet raster candidate

`videoModeSpyRepeat/` consumes both legacy and repeat packets directly from the
same 128-byte row slots. The prefix distinguishes the reserved `$FFFFFFFF`
marker, loads the original foreground and repeat masks, and prepares cell0.
Every displayed cell dispatches after its first pixel: an explicit cell prepares
the next colors through the original palette LUT; a repeated cell retains them.
The final two explicit colors are loaded after pixel7. Palette selectors stay
unchanged on repeats, as required by the producer's lossless comparison.

The 75-clock prefix replaces the packed candidate's 51-clock prefix; shortening
the porch wait from 54 to 30 clocks retains the first logical pixel at 299 and
black at 1771. The draw helper stays 1,506 clocks, with the existing 256x240 picture
and provisional pixel pitch. HSYNC stays 159 clocks with edges 2/144 and PWM at 16.
Both masks are preserved during drawing. Four helper registers (`r20..r23`) and
Z remain available for later reception. No source RAM, LUT or packet expansion
buffer is sacrificed. These are helper invariants; the enclosing diagnostic
loop still assigns row parameters and does not preserve a receive queue.

The five middle outputs of a repeated cell share a short AVR subroutine. RCALL
and RET consume previously idle clocks without moving any pixel and require two
extra stack bytes. This reduces generated code by 1,144 bytes compared with the
first repeat implementation. The current prefix/draw code occupies 146/4,092
bytes, versus 94/3,872 for the original raw-only candidate. One RGB bank and the
278-byte phase-owned workspace are retained.

`tools/check_repeat_video.py` checks 84 instruction-profile cases: the original
41 foreground masks, every valid individual repeat bit, grouped/alternating repeats,
and repeated foreground colors. It checks the complete per-clock DAC beam,
257 executed output writes, helper costs, consumed packet length, masks,
receive-register preservation and mixer state against the independent stage.
The native field checks install each of 240 distinct published rows before its
HSYNC and compare all logical pixels. There are 5,520 displayed rows and 1,413,120
logical pixels across 22 supported native fields plus a grayscale variant. One
native emphasis case rejects during palette preparation; emphasis and physical
NES geometry remain unqualified. Rows are debugger-fed while paused, so this
does not establish active SPI streaming.

`tools/check_repeat_cadence.py` checks 192 kernel phase/state/ABI cases and 2,096
consecutive PWM samples over eight complete fields. Displayed fields alternate
a maximum 100-byte legacy packet and a 14-byte repeat packet; the remaining four
fields are blanked. Every sample interval is 1,820 clocks and every complete
field is 476,840 clocks, with unchanged sync widths and independent mixer values.
This qualifies the output cadence for this candidate, not original APU controls
or source work scheduling.

`tools/audit_repeat_resident_budget.py` retains all existing native game/audio,
producer, old/new packet transport and metadata roots while selecting the repeat
raster and the version2 view loader. It measures 61,231 program bytes and 3,763
counted SRAM bytes: 209 program bytes and 333 SRAM bytes remain before missing
code, final services and stack.
The added shared call's two bytes are stack demand, not another permanent
allocation. Timed objects retain their instruction forms; relaxed gameplay and
producer execution remain unqualified. This is still a partial link.

`tools/summarize_repeat_video.py` binds these reports, cartridge padding/payload,
native published fields, the earlier packed evidence and current normal build.
It compares native-tested and resident helper instructions, permitting only
verified SRAM-address relocations. The 70 LDS/STS address words must point to
the corresponding actual allocation; relative branches and shared RCALLs match
exactly. The new metadata loader and prepared-field integration are described
below. No active receive schedule, incremental field producer, audible source
frontend, playable loop or rollback is supplied by this
candidate. The normal game remains the silent title/options/static-room build.

### Native version2 field preparation

`src/repeat_view.S` validates a published version2 field and loads its 96-byte
view. The caller supplies only the view address and field 0/1; no raw-row scratch
is required. A 64-byte stack header retains all source colors and controls until
validation finishes. Checks cover the magic/version, canonical header positions,
reserved bytes, payload range 3,600..20,656, initial zero offset, all 240 odd row
spans 15..101, monotonic offsets inside the payload, the final payload boundary,
and each actual packet count matching its offset span minus one. Packet masks
and cell data remain outside this metadata API's contract.

The loader deselects any prior pending SPI read before beginning. Prefix checks
use the raw SPI word reader and ignore its second byte, which is guaranteed to
exist by the validated minimum row span. This bypasses the resident adapter that
redirects source-RAM byte reads. Valid loads
read the palette map only after complete validation, then copy the preserved
colors/controls and length. Validation errors leave the entire destination
unchanged. Raw-row storage, canonical source RAM, the LUT and external memory
remain unchanged on success and error. The source field must stay immutable,
and the caller must own SPI with scanout inactive. The successful 96-byte copy
is not an interrupt-atomic publication. Selected loads take 72,148–72,151 clocks;
this exceeds one vertical-blank work window and does not establish a per-field
production deadline.

`tools/check_repeat_view.py` passes 832 native calls: 52 valid loads and 780 errors.
Every one of the 23 native fields is loaded in both buffers. Three generated
layouts check all 44 allowed packet lengths, the minimum payload and the global
maximum. Faults cover all 241 offsets, every row's count prefix, all 255 wrong
first-row prefix values, header/reserved/payload/span faults and invalid field
arguments. Each call begins after a real pending sequential read. Tests check
saved registers, complete source/LUT/row/guard preservation, exact view bytes,
returned payload and unchanged external memory.

`tests/repeat_field_video_fixture.S` connects this loader to the existing native
palette converter and count-prefixed receiver. It reads one selected offset,
receives two adjacent packets sequentially, primes their original BG palette
map and enables the repeat raster. Metadata and packet bytes are read from SPI
RAM; the debugger supplies only the published field and selection arguments.
`tools/check_repeat_field_video.py` checks 46 preparations across both buffers of
all 23 native fields and 67,584 logical beam pixels at early, middle and late
display rows. Two emphasis preparations reject without changing the LUT/rows.
The live PPU palette is deliberately stale. The displayed 240-row field repeats
the two prepared rows; it is a diagnostic integration, not full-field reception
or gameplay.

`repeat-view` and `repeat-field-video` are available in `default/Makefile.packed`.
The repeat summary now binds both suites and the loader's 494-byte body in the
resident link. All five CALL relocations must resolve to the correct SPI
routines without instruction relaxation; every other instruction matches the
native-tested loader. The existing raster helper relocation checks still pass.
The complete-game allocation, active SPI schedule, incremental production and
source/game/audio/network timing remain unfinished.

### Bounded SPI reception during repeated cells

`videoModeSpyRepeatRx/` adds a bounded block receiver to the direct repeat raster.
It owns a separate 128-byte destination and three bytes of pointer/remaining
state. Repeated cells can receive two bytes; explicit cells receive none in this
candidate. `r20` holds a byte and `r21` the remaining capacity. Each shared repeat
sequence tests capacity before reading; reaching zero suppresses every later
SPDR read and destination write. The display rows and source image are untouched.

The first receive/store fits between the early pixel writes. The second receive
occurs before pixel6; carry records whether its store is needed after pixel7.
RET and OUT preserve that carry until the local conditional store. For displayed
cell c, receive instructions occur at draw clocks `43+46*c` and `61+46*c`, only when
the following cell repeats. The IO trace reports SPDR writes two clocks after
each receive because it samples IN before and OUT after execution. Read spacing
is at least 18 clocks, with exactly 16 clocks from the corresponding OUT event
to the next receive at the closest pair. Packet masks and colors are preserved;
the helper costs remain 159/75/1,506 clocks and the active beam stays 299..1770.

Field entry loads the saved receiver state in six clocks taken from the startup
wait (1,329 instead of 1,335). Field exit saves it in six clocks taken from the
final wait (30 instead of 36). The kernel can therefore use Z during blanking
without losing the pending destination. Reception keeps one byte pending and
continues the selected sequential READ. The caller owns SPI until it explicitly
abandons or completes that stream. The qualification caller rejects capacities
above 128 before arming; this internal mode expects a valid bounded destination.

`tools/check_repeat_rx_video.py` checks 465 helper profiles: 84 pixel/mask inputs
at capacities 0/1/2/128, plus every capacity 0..128 on a long repeat run. It checks
exact receive/write clocks, copied bytes through a physical chip-address wrap,
remaining capacity, destination guards, original row consumption, masks, beam
pixels and visible mixer state. Invalid capacities 129/255 reject before arming.
The native field checks cover 5,520 displayed rows and 1,413,120 logical pixels
with capacity varied per row, while real SPI bytes enter the separate buffer.
One emphasis input rejects before scanout, as in the earlier pixel candidate.

`tools/check_repeat_rx_cadence.py` checks 192 mixer phase/state/ABI cases and eight
complete fields with 2,096 matching PWM samples. Two displayed cases capture 127
and 128 bytes respectively; the blanked cases preserve their pending capacities
and buffers. Every sample interval remains 1,820 clocks and every field 476,840.
This tests persistence across field/kernel boundaries and saturation to zero;
it does not qualify original sound controls, game work or active row handoff.

The partial size link includes all preceding native game/audio/producer and
metadata roots. It measures 61,419 program bytes and 3,895 counted SRAM bytes,
leaving 21 program bytes and 201 SRAM bytes before missing code, final services
and stack. The extra permanent storage is 131 bytes; section alignment adds one
counted byte. A complete game fit remains unproven. Timed objects and their
relocations are checked against the actual tested instructions, as before.

`tools/analyze_repeat_rx_capacity.py` computes an optimistic reception bound for
all 23 native fields: an unlimited queue, no parsing/handoff cost and two rows
preloaded. Even under those assumptions, repeat-only slots miss row deadlines
in 19 fields. Some captured fields also need more total bytes than these slots
can deliver. Additional slots or another schedule are required. Passing this
bound would still not prove a complete receive queue or streaming deadline.

The Makefile provides `repeat-rx-video`, `repeat-rx-cadence` and `repeat-rx-budget`.
`tools/summarize_repeat_rx.py` binds the native tests, normal executable,
single-UZE padding/payload, resident allocations, helper instructions and
capacity analysis. Received bytes remain separate from the debugger-installed
display rows. No packet assembly, row-buffer ownership transfer or complete
field streaming is implemented by this candidate; gameplay/source scheduling,
audio controls and rollback remain unfinished.

### Write-first SPI transport

The [ATmega644 datasheet, sections 16.2 and 16.5](https://ww1.microchip.com/downloads/en/DeviceDoc/doc2593.pdf)
describes a receive buffer separate from the transmitter. Once a byte finishes,
software can start another transfer and then read the previous receive latch,
provided it reads before the following transfer finishes. This motivates the
new OUT-before-IN sequence; physical-board timing remains unqualified.

`src/spi_pipeline.S` provides bounded block and count-prefixed packet receivers.
The block API accepts 1..128 writable bytes; the packet API accepts the original
even 14..100-byte count prefixes and copies packet contents unchanged. Both
retain one pending byte and preserve the source/LUT allocation. Invalid block
counts do not touch SPI or destination; invalid prefixes do not write destination
and require stream restart. Neither API checks packet masks or writes external
memory. The caller owns a selected sequential READ and supplies zero r1.

In native AVR emulation, OUT and the following IN appear at the same traced
clock because the trace samples OUT after execution and IN before execution.
Block receives occur at `17+16*k`; packet prefix reception is at 17 and body reads
at `33+16*k`. Every write precedes its corresponding read in event order. Valid
block calls take `16*N+12` clocks; valid packet calls take `16*N+28`. The maximum
100-byte packet drops from 1,829 to 1,628 clocks, saving 201. Initial, loop and
prefix waits use two-clock relative jumps where possible, reducing the library
by 34 bytes while preserving every event time. The complete transport is 100 bytes.

`tools/check_spi_pipeline.py` checks 1,172 timed block calls and 476 timed packet
calls, including all 256 input counts, continuous bank/chip-boundary chains,
destination tails, ABI/state/lookup guards and WCOL. It also receives all 5,520
rows of the 23 native version2 fields sequentially without offset lookups between
rows. The 16-clock path has no observed collisions or byte mismatches. A 15-clock
negative control succeeds only for a single byte; its other three cases produce
both write collisions and incorrect bytes. This checks the timing boundary in
the emulator and does not substitute for measurements on a physical board.

`tools/build_pipeline_field_video.py` replaces only the prepared-field fixture's
packet receiver with this new API. Native metadata loading, palette conversion,
packet preparation and raster output remain connected through real SPI reads.
The 46 preparations across both buffers of all 23 native fields pass 67,584 logical
pixel checks; the same two emphasis preparations reject before scanout. The
display still repeats two prepared rows rather than receiving a complete field
during pixels.

`tools/audit_spi_pipeline_resident_budget.py` selects the new transport in place
of the old 112-byte packet reader and retains the preceding game/audio/producer,
metadata and bounded-shadow raster roots. It counts 61,407 program bytes and 3,895
SRAM bytes, leaving 33 program bytes and 201 SRAM bytes before missing code, final
services and stack. The transport object is protected from linker relaxation;
the native-tested instructions and all 26 relative relocations match this link.
The complete-game allocation and relaxed gameplay remain unqualified.

`pipeline`, `pipeline-negative`, `pipeline-field-video` and `pipeline-budget`
are available in `default/Makefile.packed`. `tools/summarize_spi_pipeline.py`
binds the reports to their actual cartridges, appended payloads and source
hashes, the earlier receive/pixel evidence and current normal executable.
The existing repeat-cell shadow receiver still uses its verified 18-clock
spacing and still fails the optimistic whole-field bound in 19 cases. The new
transport is not an added pixel receive slot or a completed row-buffer handoff.
Complete streaming, game/source pacing, audio controls and rollback remain open.

### Zero-copy packet ownership

`src/row_queue.S` adds a native FIFO for three contiguous 128-byte row slots.
The 13-byte caller-owned context stores the base, three lengths, FIFO indices,
ready count, displayed slot and active receive pointer/count. It has no permanent
globals and copies no packet bytes during publication or acquisition. These are
new transport routines, not claimed translations of original 6502 addresses.

`spy_row_queue_begin` consumes one count prefix through the verified write-first
receiver only when an empty slot exists. It accepts even 14..100 counts, arms the
bounded destination and leaves the first body byte pending. Busy/full/fault
returns leave SPI and packet slots untouched. A malformed prefix latches a fault
until reset without writing any slot. Recovery requires restarting the selected
source READ as well as resetting queue state. The bounded receiver advances the
saved pointer and remaining count; `spy_row_queue_publish` accepts only an active
packet whose remaining count reached zero. `spy_row_queue_take` exposes READY packets in
order and releases the preceding displayed slot only after a successor exists.
On underrun it leaves that displayed slot owned and unchanged.

All operations have one owner, either the raster ISR or a caller with interrupts
disabled. They do not implement interrupt-atomic state sharing, packet mask
validation or a line deadline. The SPI source stays immutable and selected until
the owner ends it. Reset requires exclusive ownership of all three slots. The
caller must also stop at the field's validated row count; the FIFO does not infer
field boundaries. Palette/source data remain outside the writable slot region.

`tools/check_row_queue.py` exercises all 256 prefix values, all 256 fill quotas and
all 2,464 interior split positions across the 44 legal lengths. It compares native
state, ordered packet contents, untouched slot tails, source/LUT/stack guards,
API register preservation and SPI side effects. A native batch records every
intermediate publication/acquisition status in each split experiment. Field
tests read the original 23 native v2 packet streams, fill a three-slot queue,
check full/duplicate-publication stalls and cycle the slots through all 240 rows.
Foreground batching reduces debugger round trips; it is not a pixel scheduler.
The complete run passes 5,520 original row packets and 2,464 split cases, with
8,284 publications and acquisitions including the generated boundary tests.
The general acquisition entry takes 60 clocks on success and 22 on empty.

`src/row_queue_fill.S` supplies the runtime bounded foreground/blank-phase
operation, taking the queue and a 1..128-byte budget. It copies at most the
remaining packet length, advances pointer/count and preserves the displayed and
READY slots. It never publishes, leaving ownership transfer explicit. Bad budgets,
fault/idle state and completed-but-unpublished packets make no SPI or slot writes.
`tools/check_row_queue_fill.py` passes 746 calls: all 256 budgets, every 1..100
remaining count, non-active/error cases and 69 original packets across all 23
native fields. The maximum valid service is 100 bytes; measured native cost is
`16*N+65` clocks, including the verified write-first transport. The wrapper is 72
program bytes and allocates no additional state. It cannot be called as a
pixel-time receive slot; timed inline reception/handoff remains required.

`src/row_queue_raster.inc` separates acquisition into a nonmutating 15-clock
peek and a 17-clock commit. Peek returns the next READY address plus its head
index in r0; on underrun it returns the currently displayed address and a NONE
marker. Commit releases the preceding displayed slot only for a valid peek.
It reads the current ready count, preserving any producer publication between
the two stages. No consumer/reset may intervene. r0/r22/r23 must survive until
commit, which must precede the next HSYNC mixer because that mixer owns r0.
The macros preserve the pixel masks, r21 receive count and X/Y/Z. They perform
no SPI transfers or packet copies and allocate no extra state.

`tools/check_row_queue_raster.py` passes 27 cases across all 21 reachable
ownership states after the first display acquisition, including latched faults,
underruns and publication between peek/commit. It compares state against the
native general acquisition, verifies exact writes and preserved registers, and
measures 19/21 clocks with RET, giving 15/17 inline. That isolated suite does not
qualify pixel placement, full-field reception or a row deadline. The queue-mode
integration below now places an equivalent peek between pixels and uses commit
at the following row boundary.

`tools/audit_row_queue_budget.py` retains every preceding game/audio/producer and
compatibility root and adds the queue/filler plus 13 state bytes. This link counts
61,785 program bytes, 345 above the 60 KiB executable limit, and 3,908 SRAM bytes before
final services and stack. It reuses the existing total 384 bytes of row/shadow
capacity only in the allocation model; that shadow mode has two rows and a
separated receive buffer. The new queue mode below rearranges this allocation.
The old three-byte receiver state is conservatively retained in that audit.

A second explicit cost candidate retires only `spy_sparse_frame`,
`spy_sparse_prefetch_read`, `spy_sparse_packet_read`, `spy_sparse_schedule_load`
and `spy_sparse_view_load`, the superseded version1 field interfaces. It retains
every game/audio root, the source-derived line/encoder, v2 field producer,
metadata/palette loaders and fast SPI transport. Garbage collection recovers
1,822 program bytes, giving 59,963 counted bytes and 1,477 before missing code.
This configuration is a size candidate, not selected gameplay or a complete fit.
Both audit ELFs are intermediates and are not packaged for deployment.

The `row-queue`, `row-queue-fill`, `row-queue-raster` and `row-queue-budget` targets
are in `default/Makefile.packed`. `tools/summarize_row_queue.py` binds all three
native tests, their padded single-UZE fixtures, the actual tested/resident
queue/fill instructions and both cost candidates in `data/tests/row-queue-summary.json`.
The normal static-room executable and original repeat-cell shadow raster are
unchanged. Complete receive/framing/publication during pixels, sufficient receive
slots in nonrepeating rows and incremental production remain implementation work.
The earlier optimistic repeat-only bandwidth failures still apply. Source/game
pacing, original audio controls and Uzenet rollback remain unfinished.

### Queue ownership in scanout

`videoModeSpyQueue/` rearranges the same packet storage into three contiguous
128-byte slots, followed by 22 palette/legacy-metadata bytes, the reused 24-byte
mixer and the 13-byte queue. The raw producer workspace aliases the first 278
slot bytes while scanout is inactive. The former separate receive pointer/count
now alias queue context bytes 10..12, removing their three extra SRAM bytes.
The full 2 KiB canonical source image and 1025-byte color LUT remain reserved.

`tools/generate_queue_scanline.py` replaces only the final pixel cell in the
bounded receive raster. It now publishes a completed receive before peeking,
between pixel writes at clocks 0/6/12/17/24/30/35/40. Completed, pending and
idle/fault paths enter peek at clock 27; READY/underrun pointer paths finish at
clock 45. Pixel clocks remain unchanged. The current prefix helper below removes the
27-clock draw lead, making the draw duration 1479 clocks.
r0/r22/r23 carry the prepared head/address until the
following row's 17-clock commit. Commit runs before HSYNC so the mixer can then
use r0. The new 18-clock commit/pointer selection replaces the former 8-clock
alternating selector; the interline wait changes 26 to 16. Field entry computes
the existing DISPLAY address, seeds NONE for its first commit and changes the
startup wait 1329 to 1309. The 159-clock sync helper and 75-clock prefix are unchanged.

`tests/queue_field_video_fixture.S` loads a native v2 view, builds the LUT from
its published original colors, initializes the queue and receives/publishes three
adjacent original packets through the real native prefix/fill/publish APIs. It
acquires the first slot before enabling scanout. Native scanout consumes the two
READY successors and holds the final slot for the rest of the field. Packets,
queue metadata and palette conversion are not installed by the host. Preparation
runs with CLI for SPI timing; two blank sync fields restore physical sync phase
before the first displayed row is armed. The three selected source rows share
one 16-line palette-map band, appropriate to this bounded preparation fixture.

`tools/check_queue_video.py` passes 46 preparations across both buffers of all 23
native fields. The 44 supported preparations pass 90,112 logical pixel checks at
display rows 0/1/2/3/16/17/238/239, including slot transitions and underrun. The two
emphasis preparations reject before modifying queue/LUT/slot bytes. Tests check
source/LUT/view preservation, exact slot tails, native ownership, stale external
PPU palette isolation and unchanged external field data. Late pixel probes stop
at line clock 1780, before commit starts in that line's black tail.

`tools/check_queue_cadence.py` passes 192 kernel phase/state/register cases and
eight complete fields with 2,096 matching PWM samples. Both the initial queue
consumption and later empty-queue fields retain 1,820-clock samples and 476,840-clock
fields, with the same 68/142/774 sync widths and 14-clock falling-edge/PWM phase.
Blank fields preserve the queue. This qualifies reused output-stage cadence,
not original source audio controls or waveform fidelity.

`tools/audit_queue_video_budget.py` links this actual layout/raster with the
preceding game/audio/producer roots. With active prefix arming, the
retained-format link counts 62,263 program bytes, 823 over 60 KiB. Omitting only
the same five obsolete version1 interfaces gives 60,441 bytes and 999 before
missing code. Both links count 3,905
SRAM bytes, leaving 191 before final services/stack. The old bytecode-free resident
code architecture remains; there are no flash loaders or executable overlays.
These partial cost ELFs are not packaged for deployment. Timed queue/fill/raster
objects are protected from relaxation; the sizing helper can now explicitly
skip packaging an analysis link. Existing candidates were relinked and rebound.

`tools/summarize_queue_video.py` checks both padded single-UZE native fixtures,
their appended original payload, source/report hashes and actual tested/resident
instructions. It verifies SRAM and negative-address immediate relocations,
every local branch/relative call and the field's three absolute helper calls.
Results are bound in `data/tests/queue-video-summary.json`. Targets are
`queue-video`, `queue-cadence` and `queue-video-budget` in `default/Makefile.packed`.

This candidate implements pixel-time ownership/publication, including the armed
receive and bounded prefix arming below. Delivery of every original scene and
continuous original field updates remain unfinished; repeated rows are not
presented as original gameplay. The old optimistic
repeat-only receive bound still fails 19/23 fields. Additional receive slots,
incremental production, source/game/audio timing and rollback remain open, as do
physical NES geometry and hardware qualification. The normal executable remains
the silent title/options/initialized-room checkpoint.

### Pixel-time receive publication

The final cell publishes only when r21 reached zero and BUSY equals 1. The last
prior cell's deferred byte store has already completed. It advances TAIL modulo
3, clears BUSY, increments READY and then peeks, allowing the following row to
acquire the completed slot. Pending receives and idle/fault states make no
publication writes. r25 caches READY at draw entry; the active prefix helper
below now supplies that value on its common return.

Z/r21 are authoritative receive pointer/count registers during the active field.
The RAM pointer/count remain their entry snapshot until the existing six-clock
field exit saves them. Generic queue APIs run only while inactive, when that
snapshot is coherent. READY is the last publication write, before peek reads it.

The native preparation fixture adds a receive variant: two rows are received and
published before scanout, then a third prefix is consumed and its packet armed.
An optional native partial fill leaves a chosen remaining count. The raster
receives the rest in the porch and repeated-cell pixels, then publishes and displays it when
complete. Empty-ring rotations exercise all three write slots. Packet bytes and
lengths still come from the original native field. No later prefix is consumed.

`tools/check_queue_receive.py` passes 327 cases, including six emphasis rejects,
with 986,112 pixel checks and 8,159 bytes received during active scanout: 1,931
in the porch and 6,228 in repeated-cell slots. Native triples
from all 23 fields run in both buffers with zero, one and a full packet remaining.
An original maximum-capacity triple checks every 0..62 remaining count at all
three rotations. Tests compare bytes/tails, live registers, publication/consumer
state, source/LUT preservation and the final RAM snapshot. Of the 321 supported
cases, all 321 armed packets now complete within a field; 20 still publish
after the third-row deadline. The previous repeat-only path left 28 pending
and another six late. Late completion is a fallback outcome, not successful
original field delivery or accepted final fidelity compromises.

Three critical traces receive 62 bytes: three in the porch and 59 in repeated
cells. The final byte uses the first receive slot in cell 29, at draw clock 1356;
publication starts at 1445. All 62 draw packet/metadata writes and 62 return-address
writes are accounted for. Draw duration is 1479 clocks and the following source row uses
the received bytes. Partially filled slots never become READY.

`tools/check_queue_cadence.py --receive` passes eight full fields with 2,096 PWM
samples while the first armed packet is received and published. The standard
variant retains 192 kernel ABI/phase cases and another eight fields. Both use the
same cartridge, with 1,820-clock samples, 476,840-clock fields and unchanged sync
widths/PWM phase. The three-byte porch service saves 60 program bytes over its
two-byte implementation and adds no SRAM. The retained $856F wrapper below uses those
60 bytes, leaving the current partial resident totals unchanged. Current
partial allocation figures are above; complete game fit remains unproven.

Targets are `queue-receive` and `queue-receive-cadence` in `default/Makefile.packed`.
`tools/summarize_queue_receive.py` binds the reports, appended original payload,
actual cartridge, resident instruction proof and current normal build in
`data/tests/queue-receive-summary.json`. This suite leaves later prefix arming
disabled; the streaming suite below enables it.

### Bounded active prefix arming and first original field

`src/row_queue_arm.inc` implements a fixed 53-clock helper (including RET,
excluding CALL). It reads a prefix only when BUSY is zero, a validated remaining
row budget is nonzero, and READY is below two while DISPLAY owns the third slot.
Accepted even lengths 14..100 set the live Z/r21 receive pointer/count, record the
slot length and BUSY, and decrement the unarmed-row budget. Invalid lengths latch
FAULT without writing packet bytes. Full/end-of-field checks stop new prefix
reads; fault states touch no SPI. BUSY=1 now receives up to three body bytes in
the former busy-padding clocks, including on nonrepeating rows. Zero remaining
bytes skip SPI; one or two remaining bytes perform exactly that many reads/stores.
Read clocks 11/27/43 are 16 apart. Keeping the unarmed-row budget in r25 until
admission commits removes a redundant load; shared guard waits fund the third
read and reduce code size. All paths remain exactly 53 clocks. The helper
never publishes a packet. Its live Z/r21 changes are saved at the existing
field exit, and the last pixel cell retains sole publication ownership.
All paths return READY in r25 and preserve live pixel masks/RGB/X. A valid arm
restores YH from the first palette entry after temporarily using Y for metadata.

The 53-clock helper plus its four-clock CALL replace the old 30-clock porch and
27-clock draw lead. The draw takes 1479 clocks; HSYNC remains 159 and the first-cell
prefix 75. The first pixel remains at line clock 299, all pixel holds and line
boundaries remain unchanged, and fields still take 476,840 clocks. The one-byte
`spy_queue_stream_left` follows the 13-byte context, filling a previous alignment
hole in the measured resident link; counted SRAM remains 3905 bytes.

`tools/check_queue_arm.py` checks 1445 isolated native cases: all 256 prefixes in
each physical slot, all 241 legal row budgets, busy/full/EOF guard combinations,
every 0..100 body count in each physical slot, and non-active BUSY fault values.
Every path takes exactly 53 clocks. Trace checks establish write-before-read SPI
ordering, fault isolation and ABI preservation. Prefix-only paths do not write
slots. The bounded body paths change exactly their owned byte range; source RAM,
LUT, other slot bytes and external memory remain unchanged.
The helper requires a validated 0..240 budget and an already acquired DISPLAY;
it does not independently validate packet masks or replace the inactive APIs.

The native field fixture's streaming variant preloads two source rows, arms the
third, and supplies 237 still-unarmed rows for a field starting at source row zero.
`tools/check_queue_stream.py` passes 28 cases. Six combinations (both SPI frame
banks and all three physical slot rotations) stream `captured-after-second-start`
(the level-introduction screen) through all 240 original rows. All 61,440 logical
pixels per combination match the original per-row palette maps, totaling 368,640
pixel checks. The field reads
237 active prefixes and 3972 body bytes and finishes with no unarmed/pending rows.
Three initial body bytes are received in the porch; the rest use repeated-cell
slots. Across other scenes the porch adds 129..686 body bytes per tested field,
but it does not supply enough receive capacity for faithful full-field delivery.
The captured logical image is `data/tests/queue-stream/native-first-field.png`.
This is one captured field, not playable or continuously updating gameplay.

The other 21 supported scene probes verify native packet bytes, ownership,
live receive registers and field-exit state, but each still displays some source
rows late. Their reported wrong-source-row counts expose receive service failures;
they are not pixel fidelity passes or accepted final compromises. One emphasis
fixture rejects before scanout. Palette-band updates are still absent; the exact
captured scene happens to match despite holding its initial map. It does not
establish correct palette behavior for other scenes.

`tools/check_queue_cadence.py --stream` checks eight full fields and 2096 matching
PWM samples with the same cartridge as the prepared-row and one-packet suites.
The first field consumes all 237 active prefixes and 3972 body bytes; later
fields retain the final displayed row. Normal/equalization/serration sync widths,
1820-clock sample spacing and the 14-clock sync-edge/PWM phase remain unchanged.
This verifies the reused SMB3/Zelda output stage's cadence, not original audio
control integration or analog waveform fidelity.

`tools/summarize_queue_stream.py` binds the unit arming instructions to the
pixel-tested raster and both resident cost links, including all branch/address
relocations. It checks original field/archive hashes, the exact captured logical
image, all three report dependencies, single padded UZE payloads and CRCs, the
preceding queue proofs, and the current normal executable. Its result is
`data/tests/queue-stream-summary.json`. Reproduce tests with `queue-arm`,
`queue-stream` and `queue-stream-cadence` in `default/Makefile.packed`.

Further receive capacity in explicit/nonrepeating rows, full palette-band
updates, incremental production, successive original fields, source/game/audio
timing and Uzenet rollback remain unfinished. Hardware geometry and timing still
need board validation. The normal executable remains the silent static setup
checkpoint; no release or complete game fit is claimed.

### Unreferenced original inventory wrapper

`src/inventory_all.S` translates the complete 15-byte routine `$856F..$857D`.
It calls the existing source-derived `$85AE` discard for player 0 and then
player 1, including case1, and returns the incoming source X as A while restoring
X. The native API returns status in r24 and the original X/returned A in r22.
Its backend-error path stops before the second operation; error injection and
original source flags/timing remain unqualified.

`tools/check_inventory_all.py` passes 452 direct original/native comparisons:
196 item-pair cases and all 256 incoming X values. It checks original RAM/video
effects and returned A, native ABI, source-stack exclusions and external/render
memory guards. This is not evidence that the original main loop reaches this
routine. No reachable caller is known. `analysis/entries.json` records the
verified direct entry and report/source hashes instead of inventing a caller.

Both queue resident cost candidates retain the 60-byte wrapper. Its two calls
and conditional branch match the native-tested instructions after verifying
actual target addresses. `tools/summarize_inventory_all.py` binds those proofs,
the 452-case report, single padded UZE/payload, reviewed entry and byte-perfect
original PRG reconstruction in `data/tests/inventory-all-summary.json`.
`inventory-all-oracle` in `default/Makefile.packed` reproduces the native test.
The code/data map now has 19,215 recovered code bytes, 13,307 reviewed data bytes,
180 dispatch-table bytes, six vectors and 60 unresolved bytes. Native gameplay,
source scheduling and network integration remain unfinished.

## Direct background stream and composed foreground candidate

`videoModeSpyDirect/` replaces the packet queue in a separate diagnostic mode.
Each scanline consumes 64 sequential SPI bytes for 256 background pixels. A
background cell decodes its two 2bpp pair indexes directly from SPI; a foreground
cell discards the same two background bytes and reads four composed 4bpp pair
indexes from SRAM. This keeps all sixteen foreground color identities and four
independent background palette pages. It does not impose a final RAM tile limit.
The current foreground raster store contains only one repeated 128-byte row.
A complete resident foreground cache and continuous production are missing.
Native full-field preparation and live-input background scanout are described
below; they replace host-installed planes in a separate integration fixture.

`src/direct_split.S` atomically validates the original raw row and separates it
using a 278-byte workspace. Foreground pairs occupy bytes 0..127, the original
mask remains at 128..131, background pairs occupy 192..255, and palette selectors
remain at 256..271. It copies the source into a shadow area, then consumes that
copy backwards so output can overwrite already-consumed bytes. Invalid sizes,
odd lengths, more than sixteen foreground cells, and inconsistent masks fail
without changing the workspace. The sixteen-cell admission rule follows the
existing raw compositor format; it is not an accepted final cache restriction.

The complete background plane occupies 15,360 external bytes at `$18000`.
The field renderer releases SPI at field exit and restarts its read each field.
The prototype retains the complete 2 KiB source image and 1,025-byte palette LUT.
Its 256-byte palette table has sixteen live selectors, fourteen subsequent
bands and a wrap copy of band zero. After fetching the final cell's RGB values,
the renderer copies the first eight selectors for the next band between pixel
outputs. A fixed 43-clock helper copies the other eight in the following porch.
The field-entry prologue completes the wrap before restarting at band zero.

`tools/check_direct_line.py` passes 3,656 native cases, including 257 atomic
validation failures, all 5,520 rows from 23 original native archives, and 152
explicit emphasis rejections. Supported cases check 831,232 pixels and every
pixel hold against the independent original-color oracle. Each valid row starts
64 SPI bytes without write collisions or active writes to the foreground store.
Measured helpers take 159 clocks for HSYNC, 75 for prefix and 1,479 for drawing.

`tools/check_direct_field.py` passes 46 preparations and 442,112 pixel checks.
Five background-only original images use every source row and palette band,
with second-field wrap probes. For these images the host installs the full
background plane from existing native archives after native preparation. This
does not implement an on-device full-field producer. The remaining supported
cases repeat a native-prepared foreground row and probe palette boundaries.
Poisoning the preparation background scratch leaves scanout correct, proving
that displayed background pixels come from SPI. The physical geometry remains
provisional: all 256 logical pixels span 1,472 clocks, beginning at cycle 299;
black begins at 1,771 and scanlines remain 1,820 clocks apart.

`tools/check_direct_cadence.py` passes 192 kernel phase/register cases and eight
complete fields with 2,096 PWM samples. Sample intervals remain 1,820 clocks and
fields 476,840 clocks through rendering, blanking and vertical sync. This
qualifies the reused inline output stage's cadence, not source-driver timing or
final NES waveform fidelity. `default/Makefile.packed` exposes `direct-line`,
`direct-field`, `direct-cadence` and `direct-budget` for these checks.

The resident cost link retains all preceding game/audio roots, the raw
compositor and the new split/raster, while removing superseded packet/queue
interfaces. It measures 57,245 program bytes and 3,923 counted SRAM bytes,
leaving 4,195 program and 173 SRAM bytes before missing cache, services and
stack. Explicit memory roots retain the full source image and LUT despite their
fixed-address consumers. `tools/summarize_direct_video.py` verifies all report,
archive, source, package and object hashes, plus normalized native-to-resident
instructions and relocations. It binds the field raster and palette helper,
the shared row/field HSYNC and prefix, and the native split in
`data/tests/direct-video-summary.json`. The field generator intentionally changes
the final two cells for palette handoff; whole row and field draw functions are
not claimed identical. Gameplay, full foreground caching, production scene
updates, board qualification and networking remain unfinished. The normal UZE
is unchanged and continues to display the silent static setup checkpoint.

`src/direct_frame.S` now constructs a complete direct field from stable original
source RAM, cached ROM CHR and live nametable/palette inputs. It uses the existing
native compositor and the 278-byte split workspace, adding no static SRAM. The
background remains at `$18000` for direct scanout. A 64-byte header follows the
15,360-byte background plane, then 241 foreground offsets, sixty packed palette
selectors, 240 four-byte cell masks and the packed four-byte foreground cells.
The stable 64-entry OAM bound permits at most 2,048 foreground cell-rows, or
8,192 bytes. The complete reservation is 25,118 bytes, ending at `$1E21E` within
128 KiB SPI RAM. This retains every foreground cell rather than imposing a
resident tile quota. Header magic is invalidated first and published only after
all background, foreground, metadata and original palette bytes are complete.
The caller must keep source inputs stable and own SPI during preparation.
The current fixed buffer is rebuilt with rendering stopped; its final header
publication does not make an in-place visible update atomic.

`tools/check_direct_frame.py` passes all 23 original/synthetic fields and 46
native calls, including snapshot replay. Each result reconstructs the exact
earlier native raw archive, retaining identities, masks and palette bands.
The suite checks unpublished header ordering, return status/extent, saved
registers, balanced stack, complete source RAM and LUT preservation, workspace
guards and all external bytes outside the actual output. Emphasis fields remain
lossless identity data; their unsupported RGB output is not silently accepted.
CLI preparation measures 3,342,153..6,699,804 clocks, exceeding a video field.
Incremental production and publication at the source cadence remain work.

`tools/check_direct_live_video.py` feeds the same native producer directly into
the existing raster. Its separate assembly adapter replaces the earlier
fixture's row/map reads with native construction and native metadata reads,
and skips the obsolete repeated-row upload. The host supplies only original
ROM-derived payload, source RAM and nametable/palette inputs; old row/map
locations are poisoned. Five background-only images pass all 240 rows and four
next-field boundary probes, totaling 312,320 logical pixel checks. Native field
bytes, source RAM and LUT remain unchanged through scanout, and SPI is released
at field exit. This does not implement mixed foreground field scanout.

The field audit also measures composed 8x8 tile reuse. Its representation
includes background pixels on inactive rows of a mixed tile and marks a tile
active if any of its eight rows needs foreground. The corpus requires up to
220 distinct tiles (7,040 bytes) in a complete field and sixteen distinct tiles
in one eight-row band. These are measurements of the current corpus, not
exhaustive capacity bounds. A small fixed whole-field cache is insufficient;
the next renderer stage needs a cache that can refill while preserving every
valid scene's pixels and palettes.

`direct-frame`, `direct-live-video` and `direct-frame-budget` in
`default/Makefile.packed` reproduce the new checks. The added resident link
retains every preceding game/audio/raster root and the new producer. It measures
57,851 program bytes, leaving 3,589 before missing code, with the same 3,923
counted SRAM bytes and 173 before missing cache/services/stack. The producer's
570 bytes are protected from relaxation; all eleven calls and internal branches
match the native-tested instructions with verified target relocations. The
entire live-tested raster also matches the resident raster. This does not
qualify execution of relaxed gameplay callees or prove a complete-game fit.
`tools/summarize_direct_frame.py` binds reports, all field round trips, live
pixel results, retained roots, actual sections, code proofs and single padded
UZE/payload packages in `data/tests/direct-frame-summary.json`. Gameplay,
foreground caching, runtime scheduling, source audio controls, board geometry
and Uzenet rollback remain unfinished.

## Compact foreground bands and isolated OAM window

`src/direct_band.S` loads one of thirty eight-row bands from the native SDIR
field into an unpublished 512-byte foreground bank and 48 bytes of metadata.
Each metadata row contains an absolute foreground pointer and its original
four-byte cell mask. Only foreground cell bytes are resident; background cells
consume no foreground capacity. The source admits at most sixteen composed
foreground cells per scanline, so eight rows require at most `8*16*4=512` bytes,
irrespective of tile identity or the number of distinct tiles across the field.
Two such banks and their metadata occupy 1,120 bytes. This is a band buffer,
not a fixed whole-field tile quota.

The loader reads nine source offsets into eighteen staging bytes inside the
unpublished bank, checks the total span, reads its thirty-two mask bytes and
expands metadata backwards without overwriting unread masks. It validates each
row's order, 64-byte bound and mask population against its byte span, then reads
the contiguous foreground payload. A zero-length band leaves staging bytes in
the unused bank prefix; zero foreground masks ensure those bytes are not read
as pixels. Invalid band indexes return without touching either destination.
Invalid metadata can modify the unpublished destination, returns an error and
must not be published. The other bank and the source field remain unchanged.
The caller owns SPI and supplies a stable published field; header publication
is a caller responsibility, not an extra check performed by this loader.

`tools/generate_band_scanline.py` derives the row raster from the direct raster.
Its prefix reads a metadata row and selects the foreground pointer. Background
cells leave that pointer unchanged; foreground cells consume exactly four pair
indexes. All pixel holds, 159-clock inline-mixer HSYNC, 75-clock prefix and
1,479-clock draw duration remain unchanged. The isolated fixture advances
through all eight original rows in a loaded band. It stops between rows for
pixel inspection and restarts SPI for each source row; it does not establish
continuous 1,820-clock scanlines or active bank replenishment.

`tools/check_direct_band.py` checks all 690 original bands in both banks, six
fully occupied 512-byte loads, two empty bands at the upper source-offset bound,
226 invalid indexes and sixteen malformed-offset/mask calls. All supported
original rows are checked against the independent original RGB oracle; emphasis
identity data is loaded losslessly but its unsupported RGB output is excluded.
All 1,388 valid loads, 242 error calls and 5,280 supported original rows pass,
with 1,351,680 pixel checks. The 240 emphasis rows remain explicit exclusions.
SPI timing, byte counts and lack of cache writes are traced on the first
occurrence of every cell-mask/bank combination. Draw duration, foreground
consumption, all pixel holds and write-collision status are checked on every
rendered row. There are 292 distinct traced mask/bank combinations. Standalone
native loads take 2,234..11,543 clocks; these calls are not scheduled into the
active raster and do not establish a refill deadline.
`tools/summarize_direct_band.py` binds source/package hashes,
complete band coverage, per-row image hashes, error cases and previous native
field evidence in `data/tests/direct-band-summary.json`.

The compositor's only direct source-RAM dependency is its 256-byte OAM image.
`src/sparse_oam_line.S` includes the existing compositor with that window
relocated; `src/direct_oam_frame.S` copies original canonical OAM from SPI
`$10200..$102FF` into the window before calling the same field producer body.
It does not require a full 2 KiB internal source image. It preserves the native
source sprite admission, priority, opacity, palettes and pixels. Source inputs
must remain stable while the caller owns SPI and prepares the field.

`tools/check_direct_oam_frame.py` passes all 23 fields and 46 native calls with
snapshot replay, exactly reproducing the preceding field bytes. It poisons the
local OAM window before each call, verifies its native copy, checks header
publication ordering and preserves the canonical SPI image. Separate 416-byte
hot state, 1,024-byte foreground banks, 96-byte metadata, 256-byte palette
selectors, 24-byte audio and 1,025-byte LUT allocations remain unchanged.
Preparation adds exactly 4,721 clocks for OAM loading on every case and still
takes multiple video fields. The isolated fixture includes its own alignment
padding and ends BSS at `$1000`, leaving 256 bytes for its stack. This is not a
full game/kernel/services allocation or a final memory-fit result.

`tools/summarize_direct_oam_frame.py` verifies the native packages and compares
the actual compositor and producer instructions against the preceding tested
ELF. Its reference copy only renames symbols and names the original `$0300`
OAM address; its text bytes remain identical and executed files are unchanged.
All 606 compositor bytes and 570 producer bytes match after checking every
relocation, including the new OAM pointer and all call targets. The wrapper's
OAM read and the complete path are additionally exercised by all 46 calls.
Bindings are in `data/tests/direct-oam-frame-summary.json`. Makefile targets
`direct-band` and `direct-oam-frame` reproduce these suites. The normal game
build is unchanged; autonomous refills, incremental preparation, continuous
mixed-field scanout, gameplay/source timing, hardware and rollback remain work.

## Multiplexed background and foreground refill row

`tools/generate_mux_scanline.py` overlaps direct background decoding with native
foreground-cache writes through Z. Alternating lookahead paths consume three
and two SPI bytes. A background path decodes its two original packed bytes;
a foreground path reads the existing compact SRAM pixels and reuses an otherwise
discarded SPI byte for refill. Every even output cell's lookahead stores one
refill byte, and odd output cells do so when their lookahead is foreground.
Three further bytes arrive during the held final cell; the fourth is received
in the following porch. The total is 84 sequential SPI bytes and
`20+popcount(mask & $55555554)` refill bytes, or twenty through thirty-five.
The first displayed cell has no preceding lookahead refill slot.

The next foreground/background flag is cached in SREG T. Short BRTC branches
reach nearby foreground/background bodies without a long trampoline. Lookahead
uses r18/r21/r25 to retain RGB values whose previous pixels are still live.
Background and foreground paths use different safe read/write-first SPI phases;
the first byte for an even path is launched by its predecessor's tail. This
avoids a stalled transfer between cells. The existing sixteen palette selectors
are retained; packed-palette lookup is not part of this kernel. The common
SMB3/Zelda HSYNC/output-stage instructions are unchanged.

`tests/mux_line_fixture.S` prepares the original row with the native split,
native foreground compaction and native LUT builder. It starts the interleaved
SPI test stream, draws all 256 logical pixels and receives the foreground bytes.
HSYNC remains 159 clocks and prefix 75. Drawing takes 1,481 clocks, with the
extra two clocks occurring after black to store the third held-cell byte.
All pixel holds and the 1,472-clock active span remain unchanged. These are
row entry/exit costs, not a continuous field or physical-geometry qualification.

`tools/check_mux_line.py` passes 3,399 cases, 831,232 pixel checks and 67,567
refill-byte checks. The cases represent all 5,520 original archive rows and
include the synthetic pair/mask patterns; 152 unsupported-emphasis row tuples
are explicitly rejected before drawing. There are 291 distinct cell-mask
profiles with traced SPI starts/stores and all three native helper timings.
Every supported row checks draw duration, all pixel holds, exact received
bytes, foreground consumption, scratch/guard preservation and no SPI write
collision. Each profile starts 84 SPI bytes at least sixteen clocks apart.
Source interleaving is a host transport test vector. The native field planner,
cache credits/publication, autonomous fields and source sound control are absent.

`tools/mux_format.py` supplies a host reference cache planner with contiguous
foreground rows. It preloads complete rows, admits future rows only into free
space and preserves the displayed row. Fixed refill slots that cannot accept
new data echo their existing destination byte. This permits unconditional native
stores without changing occupied cache data. A thirty-five-byte guard absorbs
the physical end of a refill burst; consumer rows never cross the cache end.
Each eventual field record has an eight-byte read-pointer/mask/write-pointer
header and the 84 transport bytes. Incomplete plans cannot be packaged.

`tools/audit_mux_plan.py` admits all 23 current fields with a 1,536-byte cache
and independently reconstructs 1,413,120 original pixel identities, including
emphasis identity data. Its packages under `data/mux/fields/` retain palettes,
initial cache bytes and all 240 records. These are analysis products, not
separate runtime SD files. A 1,024-byte cache misses two 8x16 synthetic fields at
row 141; capacities are measured for this planner and corpus, not universal
or monotonic bounds.

The audit also constructs a valid rendering input from original CHR tiles
16/17 at source ROM file offsets `$8110/$8120`. Sixty-four straddling 8x16 OAM
records occupy consecutive sixteen-line groups, producing 2,048 foreground
cell-rows and 8,192 bytes. No reachable original game state is asserted for this
synthetic arrangement. The current 1,536-byte reference cache fails at row 41;
even 4,096 bytes fail, while a theoretical 5,120-byte cache succeeds. That last
size is a host analysis result and exceeds total Uzebox internal SRAM. The
candidate still needs better reuse or refill throughput to cover this input;
the failure is retained instead of adopting a scene/tile fidelity limit.

`tools/summarize_mux.py` binds source/archive/package hashes, native case counts,
independent pixel/refill digests, every original row, host plans and the challenge.
It also verifies all relocations in the reused HSYNC body against the earlier
native-tested executable, using a symbol-only reference copy whose text remains
unchanged. Results are in `data/tests/mux-summary.json`; `mux-line` and `mux-plan`
in `default/Makefile.packed` reproduce the checks. A complete resident link,
native field planning, continuous mixed-field scanout, incremental game rendering,
gameplay timing, hardware and Uzenet rollback remain unfinished. The normal
single padded UZE is unchanged and still displays static initialized rooms.

## Continuous multiplexed fields and native preparation

`videoModeSpyMux/` consumes sequential MUXR version2 records, including each
eight-byte FG read-pointer/mask/write-pointer header. Its 159-clock HSYNC and
132-clock prefix overlap those reads with the unchanged SMB3/Zelda inline audio
block and sixteen native palette-selector copies. The 1,481-clock draw body
keeps all original pixel holds. The fourth held-cell refill byte arrives in the
following porch using a write-first SPI pair; line intervals stay 1,820 clocks,
with logical pixels at 299..1770 and black at 1771. The source palette-band
table has 240 bytes; every sixteen rows advance it by sixteen. Header fetch,
palette updates and cache writes run without host row intervention.

Plans whose cache changes during a field set a reset flag. During blanking,
`src/mux_cache_reset.S` reloads the 1,571 initial bytes with ordinary kernel
interrupts enabled and scanout disabled. The field loop waits for a safe boundary
before enabling video; a late-reset counter detects a missed rearm window.
Current tests record no late reset. This is a cold reset for replaying a static
plan, not an incremental producer or gameplay work scheduler.

`mux-field` passes 22 supported images, 1,374,208 original logical pixel checks,
660 cache checkpoints and next-field rewind probes. Unsupported emphasis is
rejected before cache/LUT publication. `mux-cadence` passes 192 kernel mixer
phase/register cases and eight full display/blank fields with 2,096 PWM samples;
the 476,840-clock field period, sync widths and source-bound reference audio
states match. `mux-header` rejects 22 malformed/unsupported input cases before
publication; it does not validate every row pointer. `mux-preview` captures
61,440 actual native DAC pixels in the uncropped 256x240 room PNG. The report
`data/tests/mux-field-summary.json` binds these results, packages and resident
instructions, including the earlier raster/audio bodies. All plans in these
continuous tests are still supplied by the host; audio source control, real
hardware and gameplay are not qualified.

`src/mux_foreground.S` removes the need to keep a complete 25 KiB direct field
beside the new raster plan. It copies canonical SPI OAM to a 256-byte window,
calls the same original-CHR/NT/OAM compositor and split code, then publishes only
the compact foreground cells, 241 offsets, 240 masks and fifteen palette bands.
The original mask, colors and controls remain exact. Magic is invalidated first
and written last. The MFGS snapshot at `$15924` has a 1,566-byte directory/header
and up to 8,192 pixel bytes, ending at exclusive `$17F42`, below the MUXR output
at `$18000`. Neither canonical state/history nor PPU inputs are overwritten.
These are transient SPI bytes, not additional runtime SD files.

`src/mux_background_row.S` recomposes background with only the sprite-enable
bit cleared in its call arguments. It never changes the canonical PPUMASK.
Every cell selected by the stored FG mask uses the complete original composed
cell, including background visible through sprite transparency and behind-BG
priority. All other cells use the new BG row unchanged. No OAM data is required
by this second pass. The eventual producer can consume each 64-byte BG row
directly into a raster record, without retaining a full BG plane.

`mux-foreground` compares native snapshots byte-for-byte to the preceding native
direct-field archives and reconstructs every sparse row using independently
recomposed native BG. It passes 24 fields, 48 FG calls, 5,760 BG rows and
1,474,560 original pixel identities, including the valid original-CHR dense OAM
challenge at the full 8,192-byte pixel bound. That input's original gameplay
reachability remains unproven. Its earlier streaming-plan failure is retained
in the historical reports; the exact-reuse planner below now admits it.
OAM is poisoned before BG recomposition. The tests check register ABI, publication
ordering, canonical SPI preservation, untouched output tails, hot state/audio/LUT
guards and all sixteen invalid scanline arguments. Native FG preparation takes
millions of clocks; no active-field preparation deadline is asserted.

The cold fixture places 416 bytes of hot-state guard, 256 bytes of OAM and
24 bytes of audio below `$0400`. Its 278-byte workspace aliases the blanked
1,536-byte FG cache at `$0400`, with a 35-byte guard and the LUT still at `$0B00`.
The linker reserves through `$1000`, leaving 256 bytes for stack. Kernel palette
tables and other phase allocations are not linked here; this is not a complete
game SRAM/flash fit. Source inputs must remain stable and scanout disabled
through preparation; source state must be committed before reusing phase storage.

`src/mux_interleave.S` translates the fixed 84-byte row encoder to native AVR.
It consumes one BG row, the original FG mask and 20..35 refill bytes, preserving
the first-cell, even/odd and final-cell stream layout. Invalid masks or refill
counts return before any workspace writes. `mux-interleave` checks it against
the host plans and parity/argument probes. The allocator supplying read/write
pointers, safe refill bytes and cache credits is still a host reference.

`tools/mux_shared_format.py` first attempts to keep every distinct complete FG
row payload once. Identical payloads share their pointer; current palette-band
selectors still apply at each destination cell. All refill slots echo existing
bytes, including any overlaps with immutable rows. The cache remains unchanged
and no blanking reload is necessary. If distinct rows exceed cache capacity,
the planner retains the earlier streaming-credit algorithm. The new path is
lossless and introduces no scene, sprite, palette or tile quota.

The dense original-CHR challenge needs fifteen distinct 64-byte FG payloads,
960 bytes total instead of 8,192 repeated bytes. `mux-shared` verifies all 24
host plans and 1,474,560 identities, then runs every changed plan through the
unchanged 7,814-byte native raster fixture: nine images, eighteen full fields
and 1,105,920 native pixel checks. The challenge now passes both fields. Each
case checks exact pixel holds, line cadence, cache invariance, no blanking reset,
SPI source preservation and no write collision. This is host dictionary
construction followed by native raster execution, not a native cache planner
or an exhaustive proof for all valid OAM inputs. Historical reports continue
to record the original nonsharing algorithm's rejection.

`data/tests/mux-producer-summary.json` binds the native two-pass, interleaver
and shared-plan reports to their sources, packages and original ROM, and checks
each reconstructed snapshot/row/plan again. Native dictionary and streaming
cache planning, incremental publication, source work/audio scheduling, complete
game memory fit, hardware, game integration and Uzenet rollback remain open.
The normal deployable single UZE is unchanged.

### Native shared-cache field production

`src/mux_dictionary.S` now consumes the stable native MFGS snapshot and performs
exact complete-row comparison on AVR. It checks header dimensions, total and
per-row lengths, monotonic offsets, terminal extent and mask populations before
assigning shared pointers. Each unique descriptor has the source FG offset,
cache offset and row length. The dictionary at `$1DD00..$1E39F` holds a 16-byte
header, 240 two-byte row pointers and at most 240 five-byte descriptors. The
1,571-byte initial cache/guard is written directly into MUXR's SPI payload.
No extra resident dictionary array or full source RAM is allocated.

The routine invalidates both output magics before work. On success it publishes
the dictionary magic last; on malformed input it returns1, and on a dictionary
larger than 1,536 bytes it returns2 with zero output counts. These are explicit
unpublished outcomes for the streaming allocator below, not reduced scenes.
`mux-dictionary` passes 48 calls: 21 admitted inputs, 19 malformed rejections and
eight capacity rejections. Synthetic transport vectors additionally exercise
exact-capacity sharing across the full 8,192-byte source payload, overflow at
1,600 distinct bytes, equal prefixes with different lengths and a difference
only in the final row byte. They are not substitute game art.

`src/mux_native_field.S` calls native foreground composition and the dictionary,
then recomposes each background row, fetches its native mask/pointer and echo
bytes, calls the native interleaver and writes all 240 MUXR records. Palettes
and controls remain from the original state. Complete MUXR2 magic is published
last, after all records and metadata. No host plan, cache contents or row
pointers are inputs. The normal source snapshot/PPU/history regions are
preserved. Workspace is still 278 bytes aliasing the blanked foreground cache.

`mux-native-plan` verifies two native source-to-plan calls for every one of the
24 original/synthetic source fields. All 17 fitting plans match byte-for-byte;
the other seven return2 before writing records, keeping both magics invalid.
It checks ABI, replay determinism, publication order and separate hot-state,
audio/LUT/unused-cache guards. This shared-only entry retains its explicit
capacity result; the complete entry below implements the streaming fallback.
The emphasis input remains lossless identity data but is rejected by DAC setup.

`mux-native-video` links this producer and the existing inline-mixer raster into
the same 11,610-byte resident executable. During cold preparation OAM aliases
the 256-byte palette-table region at `$0100..$01FF`; audio at `$0200..$0217`
stays disjoint. The palette tables and cache are then rebuilt from the native
plan before enabling scanout. All 16 supported fitting images pass two complete
fields: 32 fields, 1,966,080 pixel checks, 1,820-clock lines, 476,840-clock fields,
exact pixel holds, unchanged shared caches and no late/extra blanking reloads.
Seven capacity errors and one unsupported-emphasis outcome remain explicit.
This phase layout does not include the full game/hot state during active video.

`data/tests/mux-native-summary.json` binds packages, source/state archives,
dictionary and plan bytes, error cases and original ROM. Relocation-aware
instruction checks compare the actual cold and raster-linked producer bodies,
using a symbol-only OAM alias whose executable text is unchanged. Full cold
rebuilds still take multiple video fields. Incremental production,
source work/NMI/audio timing, a complete resident game fit, hardware,
playable local logic and rollback remain unfinished. The normal single UZE
continues to use the earlier static title/options/room checkpoint.

### Native streaming credits and complete field planning

`src/mux_stream_init.S` validates every MFGS row's offset, length and mask, seeds
both the immutable initial cache image and a mutable SPI simulation, and preloads
complete foreground rows in source order. The 32-byte MCST header at `$1DD00`
records row progress, next target, partial-row fill, cursor and byte counts.
Lengths occupy `$1DD20..$1DE0F`, row cache offsets `$1DE10..$1DFEF`, and the
1,571-byte simulated cache/guard `$1E000..$1E622`. The arena replaces dictionary
scratch in this cold phase and ends at exclusive `$1E623`, below 128 KiB.
It does not require an additional resident cache or runtime SD file.

`src/mux_stream_row.S` translates the reference credit allocator to native AVR.
It preserves complete current/future rows, reserves new rows contiguously and
carries partially filled rows across scanlines. Allocation overlap scans include
the displayed row; a row leaves the live range only when the next row advances.
Unused fixed refill slots echo the existing destination byte. The row helper
reads the destination burst once, replaces only admitted foreground bytes and
commits the whole simulated burst together. This is equivalent to bytewise
simulation because no later slot reads an earlier slot's address. Caller BG
bytes at workspace192..255 survive while header/refills are produced.

Only offsets/data are in SPI: executed instructions stay resident. The 278-byte
workspace aliases the blanked foreground cache as before; source CPU/PPU/CHR,
foreground snapshot, hot-state/audio/LUT guards and output bounds are preserved.
Invalid call order, row range or checked state fields return1 without SPI
mutation. A row whose foreground is not complete returns2 and records its first
missing row; MUXR remains invalid. This is not a fidelity-reduced display.

`mux-stream-plan` executes two native allocator passes for all 24 source inputs,
checking exact pointers, masks, refills and final simulated cache: 5,561 rows and
114,387 refill bytes. Forced streaming retains the dense challenge's expected
underflow at row41; exact sharing still admits that input. `mux-stream-errors`
passes nineteen malformed-snapshot cases and seventeen invalid row/state calls.
The original snapshots, state guards and unused output tails are checked.

`src/mux_complete_field.S` first attempts the tested native shared path. If its
dictionary overflows, the complete foreground snapshot already exists; the
wrapper initializes streaming and recomposes each BG row, allocates safe refill
bytes, interleaves the native stream and writes its 92-byte record. Successful
streaming sets the between-field cache-reset flag. Metadata and full MUXR2 magic
are published only after all 240 records. Source palette/controls are retained;
there are no host plans, row updates, crop/scale or palette substitutions.

`mux-complete-plan` passes 48 source-to-plan calls, byte-for-byte against all
24 reference plans: seventeen shared and seven streaming. Cold preparation
takes 7,073,804..14,805,228 AVR clocks. This is not an incremental rendering
deadline. `mux-complete-video` links the producer and inline-mixer raster into
the same 14,014-byte resident test executable, with unchanged cold OAM/palette
phase allocation. All 23 supported images pass two complete fields: 46 fields,
2,826,240 logical pixel checks and 1,380 cache checkpoints. All streaming fields
reset to their native initial cache during blanking with IRQs enabled; tests
record no late rearming. Line/field cadence stays 1,820/476,840 clocks. Source
SPI contents remain unchanged throughout scanout. Unsupported emphasis is still
an explicit DAC rejection, not a successfully rendered image.

`data/tests/mux-complete-summary.json` binds the packages, sources, original-ROM
archives, allocator/error reports and complete field/beam results. It checks
each plan again, verifies the same planner instructions in cold/raster links,
and verifies the inherited raster/controller/inline-audio instructions against
the preceding executable. All named targets are in `default/Makefile.packed`.
Passing this corpus does not prove admission of every reachable game scene or
arbitrary OAM arrangement. Incremental composition/publication, source timing,
audio control, full game fit, local gameplay, hardware and Uzenet rollback remain
unfinished. The normal deployable single UZE remains the static setup checkpoint.

### Native selected cells, admission and retained rows

`src/sparse_oam_cell.S` provides uncached and cached native composition of one
eight-pixel cell. The input ABI retains the existing 278-byte workspace,
PPUCTRL/PPUMASK and source Y, adding a cell index0..31. Only that cell's eight
identity/opacity/ownership bytes, its shared background palette selector and
the established scratch/result bytes change. Source NT/CHR reads still use SPI;
the source OAM window remains the caller-owned 256 bytes at SRAM `$2A0` during
this cold phase. No source pixels, palettes or sprite admission are simplified.

`src/sparse_row_admit.S` prepares twelve caller-owned bytes once per row: count,
Y, height, enable and eight source OAM indices. Transparent, horizontally
unrelated, right-clipped and left-clipped records still consume the original
first-eight admission slots. Cached calls validate the header and increasing
index range before workspace writes. They require stable source OAM until the
row's cells finish; header checks do not detect arbitrary caller cache staleness.
The common pixel path preserves flips, 8x16 banks, nonwrapping right clipping,
left masks and ownership claimed before behind-background priority.

`sparse-cell` executes every cell of all 24 original-ROM input fields: 184,320
cells, 1,474,560 pixel identity/opacity/ownership comparisons and 5,760 exact
admission-cache rows. Another 768 individual cell calls check retained pixels
and selectors, cached/uncached equivalence and the saved-register ABI. The 312
row probes measure the existing whole-row encoder and admission preparation.
Cached cells take 401..1,990 AVR clocks across these probes; uncached cells take
377..3,777, whole-row composition/encoding 10,409..25,937 and admission
141..1,275. These ranges cover different source inputs and do not imply every
cached call is faster than its uncached equivalent. `sparse-cell-errors` checks
539 bad Y/cell/cache calls, with retained workspace, source OAM and SPI guards.

`src/sparse_patch_row.S` reads a four-byte dirty mask, prepares admission once
and patches selected cells in order. A zero mask is a true raw-row no-op, costing
100 AVR clocks in this fixture. The optional encode entry repacks through the
existing source-identity encoder; its workspace byte276 becomes packet length,
as on the older whole-row path. `sparse-patch` checks both entries on 225 rows
from fifteen scene pairs, with 2,165 changed cells and 112 unchanged rows.
The supplied masks here are host reference inputs. Raw patch calls take
100..52,019 clocks and encoded calls 5,673..57,603. Many changed cells can cost
more than a whole-row rebuild; this primitive alone establishes no deadline.

`src/sparse_dirty_row.S` removes host masks from the comparison/update path.
Its eight-byte caller descriptor identifies the previous physical NT and OAM
SPI bases and previous controls. Current NTs use the existing source PPU layout;
current OAM uses the native caller window. Eighty-four disposable scratch bytes
hold the old/new tile/attribute rows and one old OAM record. Changed tile IDs
mark cells; changed two-bit attribute selectors mark their two sharing cells,
including when BG is disabled. Stable-Y sprite tile/attribute/X changes mark
old and new spans. Changing Y marks the complete affected row because admission
can expose a remote ninth record. Pattern-bank, height or clipping/visibility
changes conservatively mark the row. Grayscale/emphasis and palette RGB changes
remain palette-LUT concerns, outside this raw-identity dirty mask. CHR is ROM.

The dirty routine writes no SPI data and destroys its scratch. The retained row
must be loaded after comparison before patching. `tests/sparse_dirty_fixture.S`
does that sequence entirely on AVR, followed by optional encoding. Its history
and retained-row addresses are test inputs, not production rollback allocations.
The test supplies source snapshots and a previous raw row, never a dirty mask;
new rows are checked against the independent source-pixel model. Unaligned
previous NT/OAM addresses exercise 256-byte and 64-KiB carry, with source data,
SPI, descriptor, surrounding SRAM and saved-register checks.

`sparse-dirty` passes 561 row cases from 33 source pairs, using 1,122 composed
native calls, plus 32 invalid-Y calls. It checks 8,127 conservatively marked
cells and 273 zero-mask rows. Cases include original room movement snapshots,
title/options transitions, early-Y edits exposing remote ninth sprites, sprite
tile/flips/priority/palette changes, clipped X255, banks/height/visibility,
nametable selection, tile corners and attribute quadrants. Palette-only,
grayscale/emphasis and irrelevant control edits leave the raw mask zero.
Comparison costs 108..18,057 AVR clocks; comparison plus retained-row load and
raw update costs 19,175..74,284, or 24,748..79,868 including encoding. These are
row measurements. Repeated OAM scans are a correctness baseline; field-wide
invalidation and reuse still need optimization and measured scheduling.

All four targets are in `default/Makefile.packed` and use the existing ROM asset
build. `tools/summarize_sparse_cell.py` binds reports, source/ROM hashes, archived
cells and padded single-UZE payloads. It compares inherited native instruction
bodies across separately linked test executables and records the executed dirty
detector's relocation/instruction binding. Fixed instruction bits are also
compared with freshly compiled source objects after masking the independently
validated relocation fields. The routines require stable inputs
and blanked ownership of SPI/cache scratch. Native field allocation/publication,
retained-row storage and source-time integration remain unfinished; these row
checks do not qualify full-game memory, incremental deadlines, original audio,
hardware or Uzenet rollback. The normal executable remains static room setup.

### Native whole-field invalidation

`src/sparse_dirty_field.S` replaces repeated per-scanline source comparison with
one native field pass. Thirty tile rows are compared once each; the chosen
attribute quadrant is constant across the row's eight scanlines. Their masks
initialize all 960 output bytes directly, so no separate map-clear pass is
needed. The old/new 64-record OAM comparison then runs once. Stable-Y edits OR
old/new X spans into eligible rows; Y changes overwrite the affected old/new
rows with full masks, preserving remote admission effects. Visibility/clip and
pattern-bank/height changes fill the whole map conservatively. Original source
Y eligibility and nonwrapping right clipping remain unchanged.

The ABI takes 112 disposable workspace bytes plus new controls. Existing
`spy_sparse_previous[8]` and the local 256-byte source OAM window are retained.
Caller-owned `spy_sparse_dirty_target[3]` identifies a disjoint 960-byte SPI
output map, with four little-endian mask bytes per scanline. Output range is
checked against the current SPI allocation limit before workspace/SPI writes.
No production history allocation or valid raster header is published. The
caller must keep previous/current inputs stable and hold blanked ownership of
SPI/cache scratch; executed instructions remain resident.

`sparse-dirty-field` passes 33 complete source pairs, including every case from
the preceding native row-update corpus. There are 68 native field/batch calls,
7,920 exact native row-mask comparisons, and 253,440 source cell comparisons
covering 2,027,520 old/new pixel pairs. Every independently changed identity,
opacity, ownership or background selector is included. Unchanged scenes and
palette-LUT-only changes produce zero masks. The fixture also checks a map
crossing 64 KiB, a map ending exactly at 128 KiB, five rejected output ranges,
the 112-byte scratch boundary, saved-register ABI, source OAM/descriptor/hot
state/audio guards and every SPI byte outside the output map. Each complete
map is archived under `data/tests/sparse-dirty-field/fields/`.

Whole-field comparison takes 23,836..254,292 AVR clocks; the equivalent native
240-row batch takes 71,600..4,229,368. Per-pair speedups range 3.00..31.33x.
An unchanged captured room takes 132,593 versus 4,087,360 clocks. These are
comparison-only measurements, excluding retained-row composition, raster
allocation/publication, game logic, original audio, UART and source scheduling.
Full-frame scans may still need write-driven invalidation/reuse; the result does
not establish a production render deadline or complete-game memory/timing fit.

`tools/summarize_sparse_dirty_field.py` binds source/report/archive hashes,
original ROM/capture inputs, padded single-UZE payloads and actual executed
instructions. It compares the old row detector across both test executables
and compares fixed instruction bits with freshly compiled source objects while
checking every relocation's executed target. The native test executable is
2,070 program bytes. Run `make -C default -f Makefile.packed sparse-dirty-field`.
Incremental field composition/publication and gameplay integration remain open;
the deployable single UZE continues to show static initialized rooms.

### Native retained image and selective recomposition

`src/sparse_retained.S` now connects native field invalidation to persisted
source-identity rows. Initialization composes all 240 original rows, writes
their packets/selectors/admission and snapshots both physical source NTs and
the current OAM. Update reads the previous controls, derives the complete native
dirty map, and skips zero-mask rows without reading or changing their slots.
Partially dirty rows are decoded, recomposed by the existing selected-cell path
and encoded again. Fully dirty rows use the original whole-row compositor,
avoiding 32 separate cell calls. No host packets or masks are supplied.

`src/sparse_decode.S` expands a retained packet in place to 256 identity bytes.
It validates length, mask population and their exact geometry before any
workspace writes. All pair codes for a cell are prefetched before expansion;
the leftmost four-bit cell otherwise overwrites unread codes. The generated
257-byte pair-vertex table reconstructs all original identities. Opacity and
sprite ownership are composition scratch, so unchanged cells retain identities
only. Changed cells are rebuilt completely from current original NT/CHR/OAM;
packing uses those low identities and never stale ownership/opacity flags.
Background selectors and admitted counts remain separately retained metadata.

The explicit experimental layout is:

| Region | SPI range | Bytes |
| --- | --- | ---: |
| Retained header | `$20000..$2001F` | 32 |
| 240 fixed row slots | `$20020..$2781F` | 30,720 |
| Previous physical NTs | `$27820..$2801F` | 2,048 |
| Previous OAM | `$28020..$2811F` | 256 |
| Field dirty masks in existing cold arena | `$1E640..$1E9FF` | 960 |

Each 128-byte slot holds an encoded packet of 68..100 bytes, selectors at100,
admitted count116 and packet length117; unused bytes are preserved. RAM must be
addressable through exclusive `$28120` (164,128 bytes), tested with a 256 KiB
SPI configuration. This measured allocation is not a final complete-game or
rollback memory bound. The normal static executable's allocation is unchanged.
`sparse-retained` repacks its test UZE with `spiram=4` and the original appended
asset payload using packrom `dependency=`. Deployment still needs one UZE only;
executable instructions remain resident, with no runtime flash loading.

The 278-byte scratch still aliases only the blanked cache. Source NT/OAM and
other live SPI regions remain unchanged during construction/update. An operation
invalidates the retained header before modifying rows and publishes it after
all rows and the previous-source snapshot finish. Failed or interrupted work
must be reinitialized; it is not an atomic double-buffered raster publication.
The producer records new controls even when only palette/LUT state changes and
no retained row needs composition. Original color conversion stays a raster
concern, not a palette-reduction permission.

`sparse-retained` passes all 33 original-ROM scene pairs: 15,840 initialized/new
row checks, or 2,027,520 old/new pixel pairs. Every packet, sixteen selectors and
admitted count matches the independent original source model. It checks complete
previous-source snapshots, untouched row slots and packet/slot tails, every SPI
byte outside the arena/map, hot state/audio/OAM, scratch boundaries, saved
registers and stack balance. Sixteen additional decoder cases cover all 256
pair codes with left/right/alternating foreground cells. Fifty-two malformed
packet-geometry calls reject without workspace writes; one missing-header call
rejects without SPI writes. These are format guards, not exhaustive corruption
or interruption recovery tests.

Initialization costs 3,526,182..6,263,170 AVR clocks; source-driven updates cost
261,541..6,335,277 across this corpus. Several movement snapshots are 120 source
frames apart, so these are scene-transition measurements, not per-game-frame
budgets. Even unchanged updates still scan source fields and copy history.
Write-driven invalidation, cheaper scheduling and actual incremental raster
allocation/publication remain necessary; no gameplay deadline is established.

`tools/summarize_sparse_retained.py` binds reports, source/ROM/capture hashes,
retained archives, the four-bank padded UZE and actual native instructions.
Inherited field/compositor/admission/patch bodies match their preceding tested
executables. The decoder's private LUT is located by its unique complete source
bytes in the executed program, so its LDI targets and fixed instruction bits
are verified too. The isolated test executable is 5,326 program bytes. Run
`make -C default -f Makefile.packed sparse-retained`. Live raster publication,
source work/NMI timing, gameplay, audio, physical hardware and Uzenet rollback
remain unfinished; the deployable game still stops at initialized rooms.

### Retained image through native mixed-raster planning

`src/sparse_retained_packet.S` reads encoded retained rows with the original
compositor ABI. It validates the completed retained magic/version/controls,
row/stride metadata, sixteen selectors, admitted count and packet-length range.
The existing direct splitter validates the mask/length geometry. It changes no
SPI data. Background transport comes from the retained composite row: bytes
under foreground cells are zero and are ignored by the mixed interleaver.
Every background cell actually displayed retains its original encoded data.

`src/mux_retained_field.S` instantiates the existing foreground compactor,
shared planner and complete streaming fallback with named entry/call targets.
Their instruction bodies remain the same. The foreground compactor's source
row call reads the native retained image; the second-pass background call reads
that same stored row. The existing cold canonical-OAM copy remains in the
compactor and requires canonical OAM consistent with the retained snapshot.
No source-graphics recomposition is needed during this planning pass. Current
source palette data still feeds the plan, so LUT-only changes remain visible.
All instructions are resident; only image, history and planning data use SPI.

`mux-retained-plan` checks all 24 source scenes and five chained native room
updates, including a repeated unchanged room: thirty complete plans. The host
supplies original ROM/CPU/PPU inputs only. Native initialization creates the
retained image, native updates preserve its history across chained calls, and
native retained-row compaction/shared/streaming allocation publishes the plan.
Every compact foreground snapshot and complete MUXR byte matches its preceding
original-source reference. The test stops before magic publication to check
that the rest of each complete plan is already committed. Nine retained-header
or first-row metadata faults leave both foreground and raster magic invalid.
Retained images, source state, dirty maps, workspace/stack/hot/audio guards and
all SPI bytes outside the planning arenas remain preserved during planning.

The thirty plans include 23 shared and seven streaming cases. Retained-to-plan
preparation takes 3,191,324..5,599,220 AVR clocks in this corpus, excluding prior
retained initialization/update and later raster setup. The isolated linked
test program is 10,864 bytes. This is a full-plan rebuild after selective image
updates; incremental cache allocation and a gameplay deadline remain open.

`mux-retained-video` links the retained initializer/updater, adapter, complete
planner and existing continuous raster into one 18,138-byte test executable.
Its cold preparation stages initialize an original room, update the retained
image to the target source scene, then build its MUXR plan before arming video.
The raster consumes that native updated image with no host packets, row updates
or plans. Streaming fields keep the tested interrupt-enabled cache reset path.
This fixture demonstrates pixels from an updated image; it does not update an
image while the preceding one is actively scanned or establish source timing.
The physical DAC emphasis rejection remains an explicit unsupported outcome.

All 23 supported images pass two continuous fields: 46 fields, 2,826,240 logical
pixel checks and 1,380 cache checkpoints. The remaining emphasis input is
rejected before video is enabled. Line/field cadence remains 1,820/476,840
clocks. Streaming caches reset correctly with interrupts enabled between fields,
with no late rearming; LUT, retained image and all SPI contents remain unchanged
during scanout. Source graphics/identity fidelity in this corpus does not prove
every reachable scene's admission or physical board geometry/color accuracy.

`tools/summarize_mux_retained.py` binds source/report/ROM/capture/plan hashes,
four-bank padded packages, chained updates and complete field pixels. It checks
the compactor and planners against both the original-source and retained-input
executables, resolving each deliberately renamed call target. The packet reader,
retained initializer/updater and decoder match across cold/raster links and
fresh source objects. The relay verifies CALL versus JMP opcodes as well as
their destinations. Decoder LUT destinations are checked against their complete
source bytes, allowing the identical table also used by the palette producer.
Inherited raster and inline-mixer instruction bodies match the preceding link.

Run `make -C default -f Makefile.packed mux-retained-plan mux-retained-video`.
The experimental layout still uses 256 KiB SPI and one padded UZE with its
appended payload. Full-game capacity, incremental/live plan publication, source
work/NMI scheduling, gameplay, original audio, hardware and Uzenet rollback
remain unfinished. The deployable game still displays static initialized rooms.

### Native plan reuse and background patches

`src/mux_patch_retained.S` adds a native preflight and patch path after a
completed retained-image update. It requires a valid coherent previous MUXR
plan/MFGS snapshot and dirty masks covering every change since that plan.
Pending masks must not be discarded by another retained update before planning;
the future source scheduler still needs to enforce this ordering or accumulate
changes. Stable inputs, blanked scratch and owned SPI remain preconditions.

Preflight validates plan/snapshot headers and retained controls, then compares
each dirty row's foreground mask and complete compact foreground bytes against
the previous snapshot. It checks old offset bounds/geometry before reading FG
payloads. A mismatch requests full native planning without any SPI writes.
This includes background changes visible through sprite transparency inside a
foreground cell; those cached composed pixels are compared too. It never
changes shared foreground cache bytes on the assumption that only one row uses
them. Malformed preflight input similarly leaves the previous plan unchanged.

When all foreground data matches, immutable and streaming allocation remain
exactly valid. The patcher preserves the initial cache, per-row cache pointers,
foreground masks and refill schedule. It recovers refill bytes from each old
interleaved record, combines them with the new retained background through the
existing native interleaver, and replaces only dirty row bodies. Packed palette
bands are validated before commit; controls and original source palette bytes
are updated in both MFGS and MUXR. Foreground and plan magic are invalidated
during commit and published last. Unexpected commit errors retain invalid magic;
this is still blanked publication, not active double buffering.

The dispatcher returns a complete plan for every admitted input: exact no-op,
metadata-only update, BG patch, or the existing full retained-image planner for
foreground changes. No-op plans make no SPI writes. The helper adds no static
SRAM or SPI allocation and uses the existing 278-byte workspace. Its isolated
test executable is 12,484 program bytes, including retained initialization,
updates and the full shared/streaming planner. All executable code stays resident.

`mux-patch-retained` uses original ROM CPU/PPU inputs and six successive updates
per source scene: unchanged, source palette, a BG tile outside FG cells,
attribute selectors, sprite visibility and a second no-op. Native retained
updates supply the dirty maps; no host masks or plans are runtime inputs.
Complete output plans and MFGS snapshots are checked against fresh independent
original-pixel reference plans. Reuse cases additionally check the unchanged
cache image, every row header and SPI outside the allowed plan/snapshot arenas.
Foreground rejection is checked before the dispatcher rebuild, with every SPI
byte unchanged. Twelve malformed headers, offsets, packets or selectors check
that preflight rejects without writes, including a bad palette band outside
the dirty rows. These are scoped format checks, not universal corruption tests.

An unchanged plan takes 58,421 AVR clocks; palette-only maintenance takes 61,248
in the current corpus. These costs exclude retained-image comparison/composition,
source gameplay, original audio/UART and raster arming. BG patch cost grows
with dirty rows; foreground changes still incur a complete plan rebuild.
Incremental FG cache reallocation and actual live deadlines remain open.

The complete suite passes 144 sequential plan updates over all 24 source scenes:
48 no-ops, 24 metadata updates, 49 BG patches and 23 foreground rebuilds. All
23 foreground-change preflights return2 without SPI mutation before the
dispatcher rebuilds. All twelve malformed-input preflights return1 without
writes. BG patch calls take 232,940..3,407,860 clocks and foreground fallback
calls 3,205,723..5,087,877, including preflight. Large patches can approach or
exceed a cold rebuild's cost; this fast path establishes exact reuse rather
than a universal speedup. No new raster or source-scheduler deadline is claimed.

`tools/summarize_mux_patch_retained.py` binds the reports, original source/ROM,
plan archives, four-bank padded UZE and freshly compiled instruction bodies.
It checks inherited producer/retained/interleaver instructions against the
preceding executable. Run `make -C default -f Makefile.packed mux-patch-retained`.
The experimental 256 KiB SPI layout and single appended-payload UZE remain;
complete-game capacity, live scheduling, local gameplay, original audio,
physical hardware and Uzenet rollback are unfinished. The normal executable
continues to display static initialized rooms.

### Guarded foreground appends and shared-row lifetimes

`src/mux_guard_plan.S` converts an immutable complete plan to isolated refill
writes. Foreground pointers and pixels stay unchanged; every refill writes zero
to the already allocated 35-byte guard at SRAM `$0A00..$0A22`. The SPI initial
cache guard is zeroed too. This removes refill aliasing with live foreground
bytes when later allocations use previously unused cache space. MUXR header55
marks this protocol as1 and header56..57 records the allocated byte count.
Streaming plans are preserved and explicitly return the streaming outcome.

`src/mux_append_retained.S` compares each dirty retained row with its current
cached row. Equal payloads keep their cache pointer, even when placement changes.
Different foreground payloads append to unused storage; new masks, pointers,
background bodies and zero refills are staged in private SPI data. The old
allocated cache prefix is never overwritten, so shared rows remain intact.
Candidate admission finishes before published data changes. A failed admission
may change candidate scratch but preserves the published plan, initial cache,
retained image and source data. Commit invalidates plan magic, copies only the
appended interval and dirty records, then publishes updated metadata/magic.

This first allocator does not reclaim old allocations or deduplicate newly
appended rows. Exhaustion invokes the full native planner. Compact MFGS offsets
become stale after a foreground append, so commit invalidates that snapshot;
subsequent callers must use the new increment dispatcher rather than the older
MFGS-based BG patch API. All composition/planning still requires blanked scratch
and stable SPI ownership. An old image requires reloading its initial AVR cache
before resuming scanout after a rejected candidate.

Testing exposed a real capacity failure in the earlier complete fallback:
changing the first dense challenge sprite's original-ROM 8x16 tile bank creates
31 distinct rows totaling 1,972 bytes. Sixteen are used only at rows1..16;
fifteen recur later. Whole-field immutable storage cannot fit 1,536 bytes, and
the earlier per-occurrence streamer underflows at row41. This input remains
included; no sprite, palette or pixel is dropped to admit it.

`src/mux_unique_stream.S` builds exact first-occurrence aliases and last-use rows
on AVR, using original native MFGS payloads. Only first occurrences are preload/
stream targets; displayed duplicates resolve their owner's cache pointer.
Overlap checks protect an owner through its last use. Single-use early rows can
therefore be released while frequently repeated rows stay cached. The failing
tile-bank edit now preloads 1,524 unique bytes and refills the remaining448.
Its complete native plan matches the independent lifetime reference byte for
byte, and native scanout verifies the original changed pixels and cache resets.

The row loop and initializer retain the preceding native streaming mechanics.
`tools/generate_mux_unique_row.py` makes explicit entry, pointer, target-length
and overlap substitutions, records the source hash and writes AVR assembly plus
metadata under `data/native/mux-unique/`. Runtime aliasing, comparison, lifetime
checks and allocation execute in AVR assembly; no host plans or row decisions
are supplied. The init read hook uses the initializer's stable row register to
read the original source offset after duplicate targets are skipped. MUXR
header55=2 identifies the shared-lifetime streaming result. The raster format
and inline-mixer instruction bodies remain unchanged.

Additional SPI allocations are candidate cache `$28200..$287FF` (1,536 bytes),
candidate row records `$28800..$2DE3F` (22,080), candidate palette bands
`$2DE40..$2DE7B` (60), and owner/last-use/unique-total metadata
`$2E000..$2E1E1` (482). These are data only; executed code stays resident. The
tested layout needs addressability through exclusive `$2E1E2` (188,898 bytes),
within the 256 KiB SPI configuration. This is not a full-game/rollback memory
bound. Both native test targets still use one padded UZE with appended assets.

`mux-append-retained` compares seven sequential source edits for every original
scene: no-op, sprite tile, X, flip, BG tile, palette and restore. It reconstructs
each actual plan row through its cache pointer and refill writes, checks original
pixel identities and complete native lifetime plans, and guards all other SPI
regions and SRAM. Separate admission tests inject capacity/header/retained-data
faults and check that the published data survives rejection. `mux-append-video`
checks the original corpus plus a real captured-room sprite edit and the dense
tile-bank edit through continuous native scanout. Preparation occurs before
video is armed; this does not qualify live updates or source gameplay timing.

The complete rerun passes 168 updates: 111 use the incremental cache path,
including 35 allocations, and 57 use full fallback. Incremental plan calls take
121,998..343,641 AVR clocks in this corpus; the captured-room tile/X/flip cases
are about 220,000. Full fallback takes 4,887,315..11,193,680, including failed
admission and any lifetime fallback. These exclude retained-image composition,
source game work, audio/UART and raster arming. The new append path does not yet
provide the older background-only path's no-write no-op optimization.

All nine fault/capacity admissions preserve published/source SPI data outside
private candidate scratch, and a valid append still succeeds afterward. The
video suite passes all 25 supported images twice: 50 fields, 3,072,000 logical
pixel checks and 1,500 cache checkpoints; one emphasis input still rejects at
the DAC stage. Field/line cadence remains 476,840/1,820 clocks. The dense edited
image uses the new lifetime plan and checked between-field cache resets; the
captured-room edit uses actual appended FG data. No host cache/plan/row inputs
are supplied. The isolated native producer and video links use 16,356 and
23,706 program bytes respectively. This does not qualify complete-game flash,
stack, external-memory capacity or a live update deadline.

Run `make -C default -f Makefile.packed mux-append-retained mux-append-video`.
`tools/summarize_mux_append.py` binds package/source/ROM/capture/plan results,
fresh compiled instruction bodies and the explicit inherited-loop call changes.
Native game integration, reclamation, live deadlines, original audio controls,
hardware and Uzenet rollback remain unfinished. The normal game remains static
initialized rooms.

### Reclaiming immutable foreground spans

`src/mux_reclaim_retained.S` adds a separate native allocator over the existing
guard-protocol MUXR2 format. The older append-only implementation and its test
bindings remain available. `spy_mux_reclaim_retained_field` takes the same
278-byte workspace, controls and native field-dirty map. It requires blanked,
exclusive SPI ownership and stable inputs. Status0 commits, status1 rejects a
malformed input, and status2 requests the complete native fallback.
`spy_mux_reclaim_increment_retained_field` supplies that fallback through the
already verified immutable/last-use-streaming planner.

The allocator validates all 240 old row references, including dirty rows, then
reconstructs occupancy from unchanged references. Old payloads remain protected
when any unchanged alias still uses them. Dirty rows compare their complete
foreground bytes with unchanged rows and already staged dirty rows; exact
matches share a pointer. Other payloads use a contiguous first-fit span of
four-byte units. This permits reuse below the historical high-water mark without
losing shared pixels. Header56..57 becomes the highest live byte, rather than a
monotonically growing historical allocation count. Holes and unused historical
bytes are allowed below/above that bound; the bound alone is not occupancy.

Every dirty foreground span and complete row record is staged in the existing
private candidate arena, including byte-identical aliases of unchanged data.
All row, retained-header and palette-band checks finish before publication is
invalidated. Commit copies dirty spans from private storage, copies dirty row
records and metadata, invalidates the stale compact MFGS snapshot, and publishes
MUXR magic last. Rejection may change candidate storage and occupancy scratch,
but must preserve the published plan/cache, retained image and source data.
This is preparation for a blanked image, not atomic publication during scanout.
The initial AVR cache must still be reloaded after workspace use before an old
image can resume.

The only additional allocation is a 48-byte SPI bitmap at
`$2E200..$2E22F`, disjoint from candidate storage and the streaming lifetime
tables. The tested data address range therefore extends through exclusive
`$2E230` (188,976 bytes), within the existing 256 KiB configuration. There is
no additional static SRAM reservation. Code remains resident and both fixtures
are single padded UZEs with appended asset payloads. This remains a partial
rendering allocation, not the final game/rollback memory bound.

`mux-reclaim-retained` reconstructs every actual plan through its cache and
refill pointers and compares the original source pixel identities. It also
checks that unchanged records/cache spans survive, the native bitmap equals
the union of published live spans, and header56..57 is the exact highest live
byte. Repeated captured-room tile changes check that history does not keep
growing. `mux-reclaim-video` uses the existing full-field raster verification,
including a changed captured-room sprite and the dense lifetime-streaming case.
No host plan, row packet, dirty mask or cache decision is supplied to AVR.

The complete suite passes 192 updates across the 24-case original-CHR/captured
corpus: 137 use the reclamation path and 55 use the complete fallback. This
includes 24 successive captured-room tile changes alternating between live
bounds 640/648, 57 updates that overwrite released old cache bytes and 19 that
reduce the live bound. Fourteen malformed/capacity admissions preserve all
published/source SPI bytes outside private scratch. A separate success case
sets the old historical bound to the full 1,536 bytes and confirms that unused
space is reclaimed instead of treating the bound as a full live cache.

Native video passes 50 fields, 3,072,000 pixel checks and 1,500 cache checkpoints.
The one DAC-emphasis input still explicitly rejects. Line/field periods remain
1,820/476,840 clocks. Reclamation calls take 289,751..2,201,499 AVR clocks in this
corpus; complete fallback takes 5,054,610..14,909,138 including failed admission.
These costs are substantial and do not establish a gameplay frame deadline.
The isolated native producer/video links use 16,740/24,090 program bytes.
`data/tests/mux-reclaim-summary.json` binds the reports, single-UZE packaging,
original ROM/captures, fresh compiled native instructions and inherited raster/
inline-mixer instructions. The normal package remains byte-for-byte unchanged.

The captured-room tile/X/flip sequence uses a 648-byte live bound and returns to
640 on restore, versus 676/700/724/756 bytes in the earlier append-only sequence.
Allocation searches and occupancy reconstruction are still linear and can be
expensive. All plan timing excludes retained composition, source game work,
source audio control and UART. Live deadlines, complete game/stack/flash fit,
hardware execution, playable integration and Uzenet rollback remain unfinished.
The normal deployment continues to display static initialized rooms.

Run `make -C default -f Makefile.packed mux-reclaim-retained mux-reclaim-video`.
`python3 -B tools/summarize_mux_reclaim.py` verifies the resulting bindings.

### Indexed foreground candidate searches

`src/mux_indexed_retained.S` and `src/mux_indexed_helpers.inc` retain the preceding
allocator's row order, first-fit placement, guard writes and publication format.
During native preflight they build six-byte row descriptors: cache pointer,
payload length, availability/source and a two-byte filter signature. Signatures
use two wrapping byte sums. They are lookup filters only: a candidate must still
match every payload byte before sharing a pointer. Exact comparisons read up to
16 bytes at a time into scratch 168..183, preserving the descriptor chunk,
new foreground, mask and background plane.

An exact pointer/length memo avoids rehashing old aliased cache rows. Three
presence bytes skip ten-row descriptor groups containing no available nonempty
foreground. Unavailable/empty descriptors are zeroed; staged dirty rows become
available in their original row positions. This preserves the preceding native
allocator's first matching row and resulting plan bytes. All descriptor,
signature, availability, memo and allocation decisions execute in AVR assembly.
They are not assets or plans supplied by the host.

Occupancy updates also use the existing workspace instead of SPI reads/writes
per four-byte unit. Preflight holds the map at 192..239, before composition needs
the background plane. A new allocation reads its map into 132..179, claims its
span locally and writes the completed 48 bytes once. This area is free during
allocation and is subsequently reused for row construction. The existing 278-byte
workspace and static SRAM reservations are unchanged. SPI/cache ownership still
must be exclusive and blanked.

The additional private SPI data is row descriptors `$2E240..$2E7DF` (1,440 bytes),
pointer/length signatures `$2E7E0..$2EC5F` (1,152), and chunk flags
`$2EC60..$2EC62` (3). Exclusive end is `$2EC63` (191,587 bytes), within the tested
256 KiB configuration. This is a partial rendering layout, not the final
game/rollback memory requirement. The isolated native/video links use
17,390/24,740 program bytes and still package their assets into a single padded
UZE. The executable remains resident.

`mux-indexed-retained` checks original source pixels, live aliases, occupancy,
register/stack guards and all other SPI regions. Every plan must also equal the
preceding allocator's archived native result byte for byte, with clocks measured
against that result. `mux-indexed-video` exercises the existing complete native
raster and inline mixer. The separate admission fixture checks malformed/full
live-cache rejection, reclaiming a conservative historical bound, and deliberate
signature collisions. That last check injects false filter values for one native
lookup and restores the private metadata before the next row; the first eligible
candidate must contain different bytes. The final source-pixel comparison must
still pass. This is verification-only fault injection, not production metadata.

The complete run passes all 192 plans byte for byte, including 137 indexed updates
and 55 complete fallbacks. Of the incremental calls, 72 are faster and 65 slower
than the preceding allocator. Indexed calls take 339,279..872,636 AVR clocks;
complete fallback takes 5,054,610..11,836,841 including failed admission. Fourteen
fault/capacity rejections preserve published/source data. The collision probe
forces 18 differing twelve-byte candidates through one filter signature; source
pixels still match after the native full comparisons reject them.

Native video again passes 50 fields, 3,072,000 pixel checks and 1,500 cache
checkpoints, including the changed room sprite and dense shared-lifetime stream.
The DAC-emphasis case still rejects explicitly. All inherited raster/inline-audio
instruction bodies and line/field periods match. The normal UZE is unchanged.
`data/tests/mux-indexed-summary.json` binds original sources, preceding/current
plan archives, packages, timing, collision injection and fresh compiled native
instructions.

Captured-room tile/X/flip planning takes 708,356 clocks versus about 1.7 million
in the preceding allocator. Rebuilding the index makes unchanged and palette-only
calls slower: about 433,000 versus 347,000. These are measured tradeoffs, not a live
deadline qualification. Persistent index reuse and a no-op/metadata fast path
remain needed; source composition, simulation, audio control and UART costs are
additional. Live publication, full game fit, hardware, playable integration and
Uzenet rollback remain unfinished. The normal package remains the static room
setup checkpoint.

Run `make -C default -f Makefile.packed mux-indexed-retained mux-indexed-video`.
`python3 -B tools/summarize_mux_indexed.py` verifies the resulting bindings.

### Zero-dirty idle and palette service

`src/mux_idle_retained.S` adds `spy_mux_try_idle_retained_field` and
`spy_mux_service_retained_field`. The try entry scans all 960 dirty-map bytes in
bounded bursts and returns 2 without SPI writes if any bit is set. A zero map
permits a smaller metadata path, independent of MFGS validity. It validates the
retained header/row 0 metadata, MUXR layout/protocol and all fifteen palette-band
selector groups before comparing controls, palette bytes and packed bands.
Relevant bank/size/enable/clip changes with a zero map reject as inconsistent.
Other control bits and grayscale/emphasis remain metadata changes; unsupported
DAC emphasis is still rejected later by the existing raster loader.

An identical plan executes no SPI writes. A metadata change invalidates MUXR
and the stale compact MFGS snapshot, writes only controls, palette and band
metadata, then publishes MUXR magic last. Cache templates, row records, refill
schedules, allocation metadata and source data remain unchanged. Completed
guarded, classic-streaming and shared-lifetime-streaming plans are supported.
The new service dispatcher returns mode 0 no-op, 1 metadata, 2 indexed update or
3 complete rebuild, with the existing plan extent and changed-row count. Dirty
images use the preceding unchanged indexed allocator/fallback.

Callers still own stable, blanked SPI and provide dirty masks covering every
change since the published plan. This is not active double-buffer publication.
The 278-byte workspace remains disposable and aliases the blanked AVR foreground
cache in the current fixtures. Even a no-SPI-write result therefore requires
restoring the AVR cache before scanout; the published SPI cache is preserved.
Reported service clocks exclude that restore, retained-image composition,
source simulation, LUT/arming, audio control and UART. Avoiding that workspace
reload and proving a complete live deadline remain open.

The source/capture matrix passes 192 byte-identical plans: 39 no-ops, 24 metadata
updates, 89 indexed updates and 40 full fallbacks. No-op service calls take
44,655..44,665 AVR clocks and metadata calls 47,007..47,017. In the captured room
these replace 433,332/433,489-clock indexed calls. The bounded dirty check adds
6,544 clocks to its sprite tile/X/flip calls, now 714,900. The isolated producer
and video links use 18,422/25,772 program bytes. There are no additional static
SRAM or SPI allocations; the existing 256 KiB layout and single padded UZE with
appended assets remain in use.

`mux-idle-retained` checks the complete source matrix, registers/stack guards,
all other SPI data and byte equality with preceding native plans. AVR profiling
counts both SPI write entries: zero for no-op/rejection, two byte-write calls
and four block-write calls for metadata commits. `mux-idle-video` adds explicit
palette, grayscale/control and classic/shared-stream idle cases to the full
raster suite. It verifies changed DAC pixels and the existing between-field
cache resets without host plans or row packets.

The separate admission suite probes every one of the 960 dirty-map bytes and
checks that all route away without executing SPI writes. Twenty-four malformed
header/protocol/retained-data cases also make no SPI writes. Fifteen valid calls
across all three protocols cover no-op, palette, control, grayscale and no-op
after MFGS invalidation. Native raster checks pass 64 fields, 3,932,160 logical
pixels and 1,920 cache checkpoints; the one DAC-emphasis input still rejects.
`data/tests/mux-idle-summary.json` binds these results, preceding/current plan
archives, packages and fresh native service/indexed/raster/mixer instructions.
The normal single-UZE package remains byte-for-byte unchanged.

Run `make -C default -f Makefile.packed mux-idle-retained mux-idle-video`.
`python3 -B tools/summarize_mux_idle.py` verifies the resulting bindings.
Live source timing, full-game flash/stack fit, source audio controls, hardware,
playable integration and Uzenet rollback remain unfinished. The normal package
continues to display static initialized rooms.

### Preserving a loaded cache during idle service

`src/mux_warm_retained.S` reduces idle scratch to 216 bytes. It reads/validates the
retained header and row 0 metadata directly instead of fetching an unused row
packet through the 278-byte compositor interface. Header, current palette, new
bands and old bands occupy 0..63, 64..95, 96..155 and 156..215. Selector reads reuse
the old-band area before that comparison buffer is needed. The dirty-map scan,
metadata decisions, no-write no-op, rejection and publication contracts remain
the same as the preceding service.

Both current links place the cache/guard at `$0400..$0A22`, followed by 221 bytes of
alignment padding before the LUT at `$0B00`. `src/mux_warm_retained.h` assigns
`$0A23..$0AFA` (216 bytes) to warm scratch, leaving five padding bytes. The bare
try accepts a caller-owned 216-byte buffer. The service entry accepts the normal
278-byte cold workspace, selects the fixed warm buffer for the idle attempt,
and uses cold workspace only when dirty rows require the existing indexed path.
Compile checks and both linked symbol tables verify the selected boundaries.

Warm success preserves the entire 1,571-byte AVR cache/guard and its published
SPI template. Metadata updates still require applying palette/LUT changes. A
streaming plan still requires its normal between-field cache reset because its
refills alter cache contents. A dirty image still uses cold composition/planning
and must restore the appropriate cache. Stable source data, a complete pending
dirty map, blanked video and exclusive SPI ownership remain prerequisites.

The video fixture primes the old cache natively after source composition, then
runs warm service. Fast arming gates off a second cache load; dirty outcomes use
the ordinary reload. The fixture's preparatory priming is explicit and is not
an end-to-end source-producer reload elimination. Source retained composition
still aliases the cold cache workspace. No live gameplay deadline is claimed.
Classic/shared streaming resets continue for subsequent fields.

All 192 resulting plans match the preceding native service byte for byte. The
39 no-op calls take 42,933..42,943 AVR clocks; 24 metadata calls take 45,285..45,295.
The indexed/rebuild paths add two clocks to the previous dispatcher. These
measure service calls, excluding source composition, fixture priming, palette
arming, audio control and UART. The isolated producer/video links use
18,576/26,016 program bytes. The video fixture adds one ready-flag byte; the
warm buffer occupies existing linker padding. SPI allocations remain unchanged,
with the same 256 KiB configuration and one padded UZE with appended assets.

`mux-warm-retained` primes the actual AVR cache from the native SPI plan and
checks that warm calls preserve it alongside registers, live guards, all other
SPI data and exact preceding plans. `mux-warm-video` watches the entire padding
range for native reads/writes while arming and rendering. It profiles the real
cache-reset routine to verify the fast gate omits the post-service reload.
Existing line/field cadence, pixels and mandatory streaming resets are checked.

The complete video suite passes 64 fields, 3,932,160 logical pixel checks and
1,920 cache checkpoints, with no native read/write access to the 221-byte padding
while arming or rendering. Eight supported warm inputs omit the post-service
arming reload, including classic and shared-lifetime streams. The existing
DAC-emphasis case still rejects explicitly. The separate suite probes all 960
dirty bytes and 24 malformed admissions with the live AVR cache and LUT watched
for accesses, then checks 15 no-op/metadata calls across all three protocols.
Those watches stay silent, source/SPI data guards pass, and no-op/rejection
execute no SPI write entries.

`data/tests/mux-warm-summary.json` binds these results, actual SRAM boundaries,
single-UZE packaging, original sources, preceding/current native plans and fresh
service, indexed producer, raster/mixer and arming-gate instructions. The normal
single-UZE package remains unchanged. Fixture priming demonstrates a valid warm
input and is not included in the service timings or advertised as a removed
source-composition reload.

Run `make -C default -f Makefile.packed mux-warm-retained mux-warm-video`.
`python3 -B tools/summarize_mux_warm.py` verifies the resulting bindings.
The normal package still displays static initialized rooms. Live source timing,
full game/stack/flash fit, hardware, source audio and Uzenet rollback remain open.

## Banked source NMI and resident code-size integration

The former native NMI/device adapter required the complete 2 KiB source RAM
internally, which conflicts with the MUX cache and LUT. `src/nmi_banked.S`
now instantiates the unchanged `$8066/$92FE` native body with banked ZP.
`tools/generate_banked_devices.py` retains the original native device dispatch
and changes only the logical DMA source descriptors and two transfer hooks.
It records the input/output hashes under `data/native/banked-devices/`.
`src/banked_dma.S` reads canonical page2 through a caller-owned 16-byte buffer
and publishes all 256 OAM bytes with the original OAMADDR rotation. This does
not overwrite source RAM, the supplied ROM or executable flash.

During source work, the loaded ZP, `$0400..$047F` and `$07A0..$07BF` bytes can
be newer than their SPI snapshot. `src/banked_ppu.S` wraps the physical U8 read
primitive for exactly those source ranges and uses live SRAM. All other source
RAM, ROM, video and history addresses retain their physical SPI behavior.
This lets the original native `$930C` PPU producer consume coherent buffers
inside a banked NMI without an intervening full state commit.

`banked-nmi` passes all 3,914 original scenarios, 7,828 native calls and 43,617
ordered device boundaries, including 1,192 captured PPU inputs re-enclosed in
full original NMIs. The original timestamp feed is test-only; native PPU/APU
state and status are computed by the adapter. Both apply and register-preserving
interrupt entries produce identical state/output on replay. The interrupt
wrapper checks all 256 SREG values and nonzero interrupted `r1`. Canonical hot
SPI bytes are poisoned after native load to expose stale PPU reads. A further
380 device API cases and 379 snapshot replays include every OAM rotation offset.
`banked-ppu` checks all 131,072 physical byte addresses, with 2,048 independent
canonical source reads, ABI checks and hot/SPI/other-SRAM guards.

`src/compact_source_abi.{h,S}` is an optional native code-size form for source
work. Shared enter/leave routines preserve the established eight-register stack
frame, parameters and entry flags. Clearing `r1` uses a saved register, avoiding
an SRAM-zero dependency: the first gameplay test caught the SD loader overwriting
an earlier zero-byte proposal. No persistent ABI scratch is now needed.
The shared entry temporarily holds an inner return byte in `r1`; these tests
run with physical timer IRQs suppressed. Compatibility with real kernel IRQs
at every prologue instruction is still unqualified. This ABI is not selected
in the normal executable or timed raster/kernel/SPI objects.
The shared-enter/leave NMI form also passes the complete 3,914-scenario,
7,828-call suite and the 380 device APIs with identical source/output/feed
hashes. Its measured CLI body range is 22,419..184,292 AVR clocks versus
21,528..183,401 for the ordinary banked ABI. These include test callbacks and
are not production deadline measurements; saving flash adds execution work.

`tools/generate_compact_native.py` preprocesses source with the actual build
flags and factors exact repeated native pointer arithmetic, source stack frames
and constant data-address calls. Generated `.S`, dependencies, conversion counts
and hashes are under `data/`. Pooled pointers retain the exact MOVW/SUBI/SBCI
sequence, including SREG; the data helpers read an inline native address word
and return after it. They call the existing native data service and never fetch
or dispatch 6502 opcodes. `compact-helpers` passes 524,288 pointer/SREG comparisons
at eight bases and 556 read/write operand/return/register contract checks, with
program flash unchanged. The compact and factored forms each pass all 1,075
original gameplay orchestration cases with identical vectors and results.
Those tests retain explicit video-only wait/input/work/device adapters; they do
not turn a work iteration into a source frame or establish live gameplay timing.

`src/mux_source_state.h` proposes source ZP in 256 caller-owned BSS bytes below
the cache, page4 at `$0F01..$0F80`, and page7 at `$0F81..$0FA0`. These upper
pages occupy alignment padding after the LUT at `$0B00..$0F00`. The separate
`mux-hot-padding` probe replays the unchanged, pixel-qualified warm-video ELF
and its 32 supported native plan archives. It watches every read/write to all
255 bytes at `$0F01..$0FFF` during arming and 64 complete displayed fields;
the watches remain silent and seeded bytes stay intact. These are host-supplied
archived plans for a memory-lifetime probe. They do not exercise source work
concurrently or prove the complete game's stack bound.

`mux-game-budget` retains all previous gameplay/audio roots and explicitly
replaces superseded direct-raster/producer/test roots with MUX/native planning.
All AVR executable code remains resident. Fresh partial links measure:

| Native source form | Program bytes | Bytes above 60 KiB |
| --- | ---: | ---: |
| Original ABI, fixed calls | 76,840 | 15,400 |
| Original ABI, linker relaxation | 74,820 | 13,380 |
| Shared source enter/leave | 71,086 | 9,646 |
| Shared frames, pointers and constant data calls | 69,064 | 7,624 |

The last form saves 5,756 bytes against the relaxed original ABI. Kernel,
SPI, inline mixer and timed raster objects remain protected from linker
relaxation. This size link contains trapping providers for the still-unbound
source clock, input/work, wait and palette-delay services. It never produces a
UZE. Production reset/title/menu integration glue, live publication, output audio
control, input scheduling and rollback are also outside this partial link.
Its proposed upper pages, 256-byte stack reservation and lower BSS are
allocation measurements, not a complete game-memory or timing proof. Factored
NMI/audio paths and real hardware IRQ interaction need their own qualification
before this optional form can be selected in production.

Reproduce these steps after the preceding `mux-warm-video` report/ELF/plan corpus:

```sh
make -C default -f Makefile.packed banked-nmi banked-ppu compact-nmi \
    compact-mainloop factored-mainloop compact-helpers mux-hot-padding mux-game-budget
python3 -B tools/summarize_banked_integration.py
```

The summary checks current source/generated-code/object/ELF/report hashes and
identical original/native result corpora; it is not a gameplay completion gate.
All test packages continue to
use one padded UZE with appended payload through `dependency=`; the size-only
ELFs are deliberately not deployment artifacts. The normal silent static-room
package is unchanged. Production source-clock/raster/audio integration, further
resident-code reduction, full local gameplay and Uzenet rollback remain open.

## Sharing native straight-line instruction sequences

`tools/native_outline.py` adds a build-only optimization after the preceding
factored AVR assembly. Repeated sequences share one native AVR helper ending
in RET; their original sites use static CALL relocations. There is no opcode
dispatcher or original instruction fetch. Branches, skips, stack and IO
instructions, return-PC-sensitive helper calls, and interior runtime entry
points bound the selected regions. Original source files, source-address
references and input objects remain intact. A manifest maps every site and
helper to original object/section/offsets and hashes. The generated optimized
objects omit debug line sections, whose addresses would otherwise be stale.

The selected modules exclude the kernel, SPI primitives, asset-loader modules,
source-data/state-cache backends, inline mixer and timed raster/prefetch code.
`tools/build_outlined.py` builds isolated fixtures using exactly that selection.
All output code is AVR assembly/native machine code resident after launch.
Every fixture still uses a padded UZE with the asset payload appended through
`dependency=`. The normal static-room executable is not changed by this option.

`tools/verify_native_outline.py` reparses the written objects, independently
disassembles helpers with AVR binutils, checks instruction boundaries and the
allowed instruction set, then expands every site back to its original bytes
and runtime relocations. It checks allocated data, native symbols and branch
targets too. The current partial integration verifies 940 sites, 64,700 expanded
allocated bytes and 7,869 relocations. Cross-object interior code pointers are
explicitly rejected; the current inputs use none. Normal CALL semantics are
assumed: native return PC/SP bytes are not game-data inputs. Extra stack and
timing need separate execution/hardware qualification.

`outlined-mainloop` passes all 1,075 original gameplay orchestration cases with
the same vectors and per-case results as `mainloop-factored`. Its isolated
fixture decreases from 40,538 to 36,948 program bytes. `outlined-mux` produces
the same 192 complete cache plans, modes, row counts and allocation results as
the existing warm-retained producer, preserving source/cache/SPI guards and
call-saved registers. The isolated renderer producer uses 16,916 program bytes.
These are CLI producer checks; the protected active raster is unchanged, and
no live publication or frame deadline is established by them.

`outlined-nmi` passes all 3,914 original scenarios, 7,828 native calls and
43,617 device boundaries, followed by the 380 device API cases and 379 replays.
State/output, bus-feed and primary command-stream hashes match the ordinary
compact NMI. The interrupt wrapper again preserves all seeded registers and
all 256 SREG values. Native body measurements span 22,510..191,359 AVR clocks
versus 22,419..184,292 without outlining. These include the explicit test clock
feed and suppressed physical IRQs; they do not prove a real deadline. This
covers the factored legacy source NMI/control paths, while advanced output
audio scheduling, physical playback and real IRQ interactions remain open.

`outline-budget` retains the complete preceding root set and uses the same
source selection as the execution fixtures. The partial resident game/audio/MUX
link decreases from 69,064 to **63,736 program bytes**, saving **5,328 bytes**.
This remains **2,296 bytes above the 61,440-byte application limit**, before the
still-unbound production clock, boot/menu glue, live publication, output audio,
input and rollback work. BSS still ends at `$03D8`; cache/LUT and proposed hot
pages keep the preceding addresses. The measurement ELF is not packaged.

Each active outlined helper adds two return-address stack bytes. Nested native
calls can have several helpers active, so the total addition is not bounded to
two bytes. CALL/RET also adds AVR cycles; virtual source timing, real kernel
IRQ interaction and the complete game stack/deadline remain unqualified.
The optimization does not authorize relaxing image fidelity or removing game
routines to satisfy a size number.

Reproduce after the preceding banked/renderer reports and size link:

```sh
make -C default -f Makefile.packed outlined-mainloop outlined-nmi outlined-mux outline-budget
make -C default -f Makefile.packed outlined-summary
```

The summary binds current source/generated-code/object/ELF hashes, independent
expansion checks and original-code test results. It does not qualify the final
game fit or enable the option in the normal executable. Local gameplay,
source-clock integration, audible output, hardware and Uzenet rollback remain
unfinished.

## Fixed loaded-source RAM access specialization

`tools/native_hot_state.py` optionally specializes accesses to the single
loaded source zero page. The required native base is the build's `spy_oam`
symbol, matching `spy_state_load` and the banked PPU adapter. Source calls
using another native ZP instance are outside this option's ABI. The normal
generic source helpers and default game remain unchanged.

The pass tracks X and the six arithmetic SREG bits through native instruction
flow and known calls. Object-wide return gates conservatively join private
call continuations. The source AI's 22-entry native indirect dispatch is
explicitly included; unknown indirect flow forces conservative liveness.
Unsupported instructions retain all potentially read effects. Test callbacks
and unbound production trap providers remain opaque: a trapping size stub is
never evidence that a real service will not return. Pointer helpers are checked
against their exact MOVW/SUBI/SBCI/RET instruction bytes before specialization.

The current integration applies 828 edits: 771 pointer-helper plus LD/ST sites
become LDS/STS only when X and arithmetic flags are dead; 56 source-ZP pointer
calculations become constant LDI pairs when their flags are dead; one additional
constant-pointer access becomes LDS/STS when X is dead. Actor indexing and
other subsequent operations remain present. Fixed-ZP edits are restricted to
the translated source-state modules. `tools/native_edits.py` adjusts symbols
and all runtime relocation targets, rejects interior entries and keeps original
objects intact. Unchanged protected objects retain their original bytes.

`tools/native_outline_extended.py` adds support for matching the address-word
relocation inside native LDS/STS instructions. The preceding outliner remains
unchanged. Shared helpers remain static AVR calls. An extended independent
expansion check verifies every instruction and relocation against the hot-pass
inputs. The hot-access checker separately recomputes the conservative liveness
certificate, checks each replacement opcode/address and verifies all unaffected
allocated bytes, symbols and relocations. These checks are build-transform
checks; the original-ROM execution comparisons remain the behavioral oracle.

`hot-mainloop` passes all 1,075 orchestration cases with identical vectors and
per-case results to `mainloop-outlined`. `hot-mux` preserves all 192 complete
cache plans, modes, row counts and allocation results. They retain the preceding
test-only input/work/video services and are not live gameplay scheduling.

`hot-nmi` passes the full 3,914-scenario original suite, 7,828 native calls,
43,617 device boundaries, 380 device API cases and 379 API snapshot replays.
State/output/feed hashes match the outlined backend, including the 1,192
captured inputs re-enclosed in original NMIs. All 256 interrupt SREG seeds and
register-preservation checks pass. Native CLI body measurements decrease from
22,510..191,359 to 22,422..188,877 AVR clocks; these include test callbacks and
are not production deadline or physical IRQ measurements.

The partial native game/audio/MUX link uses **62,354 program bytes**, saving
1,382 against the preceding outlined link, with **914 bytes still above** the
61,440-byte application limit. The checker validates 828 access edits and 8,512
retained relocations; extended outlining covers 865 sites and 7,981 relocations.
The source ZP remains at `$02D8`, BSS ends at `$03D8`, and cache/LUT and proposed
hot-page locations remain unchanged. All preceding roots and exact timed
objects remain present. No UZE is produced by this size-only link.

`tools/build_hot.py` builds isolated execution fixtures. Renderer-only fixtures
do not require a fictitious source-ZP allocation; metadata distinguishes those
from fixtures using fixed source-state accesses. Code and assets stay resident
or in the sole UZE's appended payload as before; there are no runtime flash
rewrites, overlays or separate SD deployment data files.

Reproduce after the preceding integration reports:

```sh
make -C default -f Makefile.packed hot-mainloop hot-nmi hot-mux hot-budget
make -C default -f Makefile.packed hot-summary
```

Real source-cycle scheduling, actual IRQ interaction, the complete stack bound,
remaining resident code, live gameplay and Uzenet rollback remain unfinished.
The physical raster and default static-room package are unchanged by this
optional build pass.
`data/tests/hot-integration-summary.json` binds the completed source/binary
checks and exact original-code result comparisons.

## Cached original-PRG lookup data and shorter native branches

`tools/generate_rom_lookup_sources.py` emits optional copies of `gameplay.S`,
`graphics.S` and `ppu_tick.S` under each fixture's `data/` directory. The original
native sources stay intact. Exactly twelve LPM data reads become calls to the
AVR assembly helpers in `src/rom_lookups.S`; their table labels become original
CPU addresses. No executable instructions move out of resident flash.

The following duplicate tables are removed from this optional resident image:

| Original CPU address | Bytes | Extracted data |
| --- | ---: | --- |
| `$8914` | 264 | `animation-window.bin` |
| `$8331` | 256 | `timer-window.bin` |
| `$DAA6` | 6 | `boundary-table.bin` |
| `$959B` | 280 | `nmi-outline.bin` |
| `$8F65` | 34 | `graphics-service-pointers.bin` |
| `$91F8` | 58 | `graphics-block-pointers.bin` |

All 898 bytes already exist in the cached original PRG at SPI address
`SPY_SOURCE_PRG_OFFSET + CPU_address - $8000`. The generator checks the extracted
files against both original PRG bytes and the existing appended payload. It
records original ROM file offsets, CPU/SPI addresses, conversion counts and
source/generated/asset hashes. The full animation and timer windows are
retained, including original code bytes reached by unusual table indices.
The source NMI outline still stores original pointer values in source RAM.

`SPY_ROM_LPM` preserves every GPR except the selected destination, all SREG
bits, and Z unless the original instruction was `LPM Z+`. The post form also
preserves flags across pointer increment and wraps at 16 bits. SPI is owned by
the caller; these helpers do not supply bus arbitration or make an active
raster safe to interrupt. Their nested stack traffic and extra transfer cycles
must be included in the future production IRQ/stack/deadline analysis. The
separate ABI fixture disables linker relaxation so the SDK's SPI command/address
delays remain intact. The integration builders retain their protected SPI object.

`tools/build_lookup.py` retains original source roles when compiling generated
copies, then applies the preceding fixed-ZP access and extended outlining
passes. The native game/audio/MUX size link falls from 62,354 to **61,624 bytes**,
a net saving of **730 bytes** after the lookup helper and call overhead. It
remains 184 bytes above the 61,440-byte application limit.

`tools/native_short_branches.py` optionally replaces a conditional branch over
an RJMP with an inverted conditional branch to the RJMP's target. It admits
only same-section targets within AVR's signed seven-bit displacement, excludes
skip-adjacent sites and interior entries, and retains all symbols and runtime
relocations. The verifier expands every edit back to the original allocated
bytes, checks retained relocations and symbol positions, and evaluates both
actual branch predicates for all 256 SREG values. These instructions write no
GPRs, flags or stack; each path becomes one native clock shorter. Timed sources
and the ROM lookup helpers are excluded from this pass.

The partial integration has **120** shortened branch pairs, with **30,720**
checked SREG outcomes and **9,477** retained relocations. Linker relaxation
makes the final saving **230 bytes**, bringing this link to **61,394 bytes**.
Its **46-byte margin** does not cover the remaining production clock, input,
reset/title/menu glue, live presentation, audio connection or networking. The
root set, source ZP at `$02D8`, BSS end at `$03D8`, cache/LUT, proposed hot pages
and protected timed objects remain unchanged. Neither size audit produces a UZE.

Reproduce the isolated checks after the preceding hot integration reports:

```sh
make -C default -f Makefile.packed lookup-abi lookup-mainloop lookup-nmi lookup-tables
make -C default -f Makefile.packed short-mainloop short-nmi short-budget
make -C default -f Makefile.packed lookup-summary
```

The summary requires the complete original-execution comparisons, table-call
and all-PRG ABI checks, current source/object/ELF hashes, hot-access/outline
certificates and exhaustive branch checks. Its successful output is
`data/tests/lookup-integration-summary.json`.

The completed cached-PRG and short-branch builds each pass all **1,075** original
game-loop cases with identical vectors and per-case results to the hot build.
Each also passes **3,914** original NMI scenarios, **7,828** native calls,
**43,617** device boundaries, **380** device API cases and **379** API snapshot
replays. State/output, bus-feed and primary command-stream hashes match the
preceding hot backend; all 256 interrupt SREG seeds retain every register.
The additional **2,848** source-execution cases cover 1,024 clock/HUD calls,
1,024 animation calls, 768 boundary calls and 32 full room initializations.
The standalone lookup fixture checks **3,072** calls across all 256 SREG values
and all GPRs, reads back all **32,768** original PRG bytes, and preserves the
cached payload and program flash. Its wrapper measurements are 147..167 AVR
clocks with linker relaxation disabled; these are not live raster costs.

These remain CLI fixtures with
explicit test services, not source-time or physical IRQ qualification. The
normal package remains the silent static room checkpoint; local live gameplay
and Uzenet rollback remain unfinished.

## Second native outlining pass

`tools/native_outline_late.py` applies the existing straight-line selection
again after fixed source access, cached PRG, first outlining and branch
shortening. It uses the checked LDS/STS address-word parser and a distinct
`spy_native_late_outline_` namespace, so existing helpers keep their names.
Original source address comments, source/ROM bytes and the timed raster/kernel
objects remain intact. This is native instruction sharing, with no source CPU
opcode interpreter or executable overlay.

The partial game/audio/MUX link has **49** additional helpers at **119** sites.
The independent expansion checker reconstructs **58,180** allocated input
bytes and **8,181** runtime relocations. Actual linking reduces the preceding
61,394-byte image to **60,958 bytes**, saving **436 bytes** and leaving
**482 bytes** below the application limit. All preceding public roots remain;
source ZP, BSS, cache/LUT and proposed hot pages retain their addresses. The
size audit produces only an analysis ELF, never a game package.

Each active new helper adds a two-byte return address and CALL/RET cycles.
New helpers may call first-pass helpers, and source call chains may have
several helpers active. The total additional stack bound is not two bytes.
The static verifier checks helper instructions, exact expansion, retained
symbol locations and every runtime relocation. Hardware interrupts, source
clock accounting and full-game stack/timing remain separate work.

`tools/audit_native_helper_stack.py` also inspects the actual linked CALL/RCALL
and tail JMP/RJMP instructions. The partial link retains 272 helpers and 90
direct helper edges. Their contiguous helper-only chains need at most six
return-address bytes, including a late/first/late chain. There are 165 transfers
out of this subgraph; a source routine can call more helpers while earlier
frames remain active. This measurement therefore does not bound whole-game
stack use or interrupt nesting. Helper instruction sizes and direct target
bounds are checked against linked symbols and disassembly.

`tools/build_late.py` builds isolated original-code game/NMI and native-renderer
fixtures. Completed execution comparisons and object/ELF bindings are required
by `data/tests/late-integration-summary.json`; passing the expansion checker
alone does not qualify gameplay.

The NMI target supports guarded, independently checkpointed batches under
`data/tests/nmi-banked-late/parts/`. `--start`/`--stop` selects a native call
range while regenerating the original reference prefix. `--resume` reuses a
completed batch only when its recorded inputs, native/reference executables,
emulator and raw verification-feed hashes still match. The final batch runs
the complete device API suite after the full reference prefix.
`--reuse-build` uses `tools/frozen_nmi_build.py` to hold one checked executable,
HEX/UZE images and build-input manifest under the fixture's `frozen/` directory.
This avoids combining proofs from independently rebuilt ELF/provenance files.
The target saves 17 bounded batches and checks that their complete source
bundles, executable, reference and emulator hashes match.
`tools/merge_nmi_late_parts.py` requires gap-free coverage, identical build
inputs, matching original result records, all memory guards, all 256 interrupt
SREG seeds, and the full device API results. It hashes the concatenated checked
feeds and compares them with the preceding full oracle. This preserves the
original call-check scope; it is not a contiguous native gameplay trace.

The game fixture passes all 1,075 original orchestration cases with the same
vectors and per-case results as the short-branch build. All 192 renderer plans,
modes and row counts match the preceding hot renderer byte for byte. Their CLI
costs increase by 2..27,510 AVR clocks (median 2,499) compared with that hot
variant; this includes branch shortening and second outlining and is not a
live field deadline measurement.

The completed frozen NMI suite passes all 3,914 original scenarios and 7,828
native calls, including all 256 interrupt SREG/register seeds. Its 43,617
device boundaries, state/output digest, bus-feed digest and primary reference
command stream match the preceding short-branch backend. The final batch
passes all 380 device API cases and 379 snapshot replays. CLI native body
measurements span 22,422..188,877 clocks; these remain explicit-boundary
measurements with physical timer IRQs disabled. The combined summary verifies
the batch feeds, frozen artifact inputs/images, all earlier transformation
proofs and the unchanged normal package.

```sh
make -C default -f Makefile.packed late-mainloop late-nmi late-mux late-budget
make -C default -f Makefile.packed late-summary
```

The remaining production clock/input/work bindings still trap in the size
link. Reset/title/menu integration, live presentation, audio connection,
hardware validation and Uzenet rollback remain unfinished. A 482-byte margin
does not establish finished-game fit. The normal package remains unchanged.

A preceding native tail-call experiment found 64 CALL/RET pairs, but the AVR
linker already performs those conversions with `--relax`. Its linked text is
byte-for-byte identical to the preceding 61,394-byte program, so that pass is
not added to the build. The measurement and archived host experiment sources
are retained under `data/tests/mux-game-tail/` to avoid repeating that route.

## Short repeated native sequences

`tools/native_outline_small.py` uses a six-byte minimum for repeated native
sequences after the preceding transformations. Each selection must still save
space after its CALL sites, helper body and RET. It retains the checked LDS/STS
address relocations and excludes timed raster/mixer objects, branches, stack/IO
instructions and PC-sensitive helpers. New symbols use the separate
`spy_native_late_outline_small_` namespace. All executable code remains resident
AVR assembly, with original source address references retained in input modules.

The partial game/audio/MUX link adds **105 helpers at 949 sites**. Independent
expansion verifies **57,776 allocated input bytes and 8,159 relocations**, plus
helper instructions and retained symbol locations. Linking reduces the preceding
60,958-byte program to **58,928 bytes**, saving **2,030 bytes** and leaving
**2,512 bytes** below the 60 KiB application limit. Public roots, protected timed
objects, BSS end `$03D8`, source ZP `$02D8`, cache `$0400` and LUT `$0B00` retain
their preceding bindings. This size audit produces an ELF only. Production
clock/input/work services still trap, and the margin does not establish final
game fit.

`tools/audit_native_helper_stack.py` finds 376 linked helpers and 272 direct
helper edges. Their contiguous chains need at most eight return-address bytes.
The graph has 124 transfers to source/kernel code, which may call more helpers
while earlier frames remain active. This is not a whole-program stack bound or
physical interrupt qualification.

`tools/build_small.py` preserves the preceding build metadata and records the
new object replacements. `tools/frozen_small_fixture.py` freezes checked native
ELF/HEX/UZE images and build-input hashes for the game-loop and renderer suites;
`tools/frozen_nmi_small.py` does the same for NMI calls. Later batches reuse the
identical image. Game-loop input caching retains only vectors, with ROM, py65,
generator and reference hashes; every executed case still runs the original
6502 oracle. No expected native results are supplied from that input cache.

Game-loop checks save 16 independent ranges covering all **1,075** original
cases, including the long demo and ending paths as separate final ranges.
Renderer checks save all **24** corpus frame cases, with every mutation in a
case executed in order, covering **192** exact native plans. Their names, steps,
modes, row counts, input-vector hashes and results match the preceding build.
`tools/merge_small_execution_parts.py` requires complete coverage, identical
source/executable bindings, memory-guard assertions and the original results.
These independent fixtures do not establish a continuous native gameplay trace.

The frozen NMI suite saves 17 guarded batches covering all **3,914 original
scenarios and 7,828 native calls**, with all 256 interrupt SREG/register seeds.
The **43,617** ordered device boundaries, complete state/output feed, bus feed
and primary reference command stream match the preceding build. The final batch
also passes **380 device API cases and 379 snapshot replays**. Native body
measurements span **22,447..189,550 AVR clocks**, with explicit source timestamps
and physical timer interrupts disabled. `tools/merge_nmi_small_parts.py` requires
gap-free coverage and checks every saved feed, source and executable binding.

Renderer CLI operations add **152..450,685 AVR clocks**, median **21,081**,
versus the preceding outlining build. The largest increase is the full 240-row
rebuild of `original-chr-oam-challenge` after a sprite-tile change, taking
12,486,095 clocks in this fixture. These measurements exclude physical raster
interrupts and do not qualify a live preparation deadline. Timing and complete
stack work remain necessary before selecting this pass for production.

```sh
make -C default -f Makefile.packed small-mainloop small-nmi small-mux small-budget
make -C default -f Makefile.packed small-summary
```

Each execution target resumes only matching guarded checkpoints. The combined
summary checks source and image hashes, previous transformation proofs, exact
original results and the unchanged normal single-UZE package. Live game pacing,
presentation, audible output, hardware and Uzenet rollback remain unfinished.
Completed bindings are in `data/tests/small-integration-summary.json`.

## Source instruction clock and interrupted OAM publication

`src/source_clock.S` provides a deterministic 32-bit source CPU service clock,
with no AVR timer, SPI transfer cost or VSync substitution. Its caller-owned
12-byte context holds current time, an eligible service deadline, armed/busy
flags and the most recently completed source PC. Time wraps modulo 2^32;
deadline ordering requires service gaps below half that range. Reset, arm,
advance, boundary and instruction-work entries preserve the documented native
ABI. Invalid arm requests leave state unchanged. Event service disarms first,
suppresses recursive dispatch while its callback is active, and retains prior
effects on callback error. Quiescent snapshots include the entire context with
busy clear. This service policy is not a PPU edge/6502 NMI recognition model.

`src/source_work.S` supplies the production `spy_work_instruction` binding for
explicitly timed translated instructions. It records the completed source PC,
adds its source cycles, then checks eligible service. A linked event provider
must account for interrupt time and subsequent deadlines. Untimed routines do
not gain source timing merely by linking this bridge, and no fake provider is
supplied. The existing `$F11D/$EA82` interfaces can use the same work contract;
their full production device/phase integration remains open.

`src/timed_oam.S` translates original `$9085..$90A7` as native AVR instructions.
Each completed original instruction applies its source effect before calling
the work bridge. The copy retains a loaded staging byte across an interrupt
before writing it to published page `$02`; the clearing pass preserves all four
individual source INX boundaries. The full publication/clearing path executes
1,798 original instructions and 5,399 CPU cycles; direct `$909A` executes 1,282
instructions and 4,103 cycles. These totals include the final source RTS and
exclude the caller's JSR. `$8F37` dispatch and `$80A6` controller polling are
separate work and are not covered by these entries.

`tools/extract_source_timing.py` extracts the exact 35 original code bytes and
19 decoded instruction records into `data/source-timing/`. It verifies every
native WORK site against the original opcode cycle table, both branch outcomes
and the page-aligned indexed read. Metadata retains PRG/file offsets, original
bytes, ROM/native source and timing-table hashes. The runtime reads the existing
original PRG payload; no extra deployed data file or executable overlay is added.

`tools/check_source_clock.py` compares the native core with a host arithmetic
model over 3,403 cases, including modulo wrap, invalid/expired/future deadlines,
actual callback ABI preservation, deferred reentry, callback errors and replay.
`tools/check_timed_oam.py` runs original ROM instructions and the native OAM
path around a full original/native NMI comparison. Its full corpus includes
every one of the 1,798 publication instruction boundaries, both NMI entry forms,
separate copy-entry cases and uninterrupted controls. It compares the complete
PC/cycle/A work feed, non-stack source RAM, video/published OAM, native computed
APU/device state, source clock and event counts. Memory guards and immutable
payload checks remain enabled; the canonical banked `$0D1C/$0E34` fixture layout
is asserted explicitly.

Bounded ranges retain one source/image-bound executable and save raw verified
state/work feeds after all comparisons and guards pass. The collector rejects
gaps, mixed executables, changed inputs, bad feed lengths/digests and different
original instruction sequences. `data/tests/source-timing-summary.json` is the
combined qualification output. The completed run passes all **3,403 clock
cases and 1,818 OAM/NMI cases**, including **83 snapshot replays** and both
513/514-cycle source DMA stalls. All 16 guarded OAM ranges reuse one checked
ELF/HEX/UZE image; Makefile checkpoint reuse and the normal package verifier
also pass. Reproduce with:

```sh
make -C default -f Makefile.source-timing test
```

The NMI's bus timestamps and total source duration remain original-oracle inputs
in this fixture; device read results are computed by native code. The deadline
is an explicit eligible CPU boundary, not a guessed periodic video tick. PPU
phase, CPU interrupt recognition, other routine work, hardware IRQs, total stack
use, live field deadlines and continuous gameplay remain unqualified. The normal
single-UZE title/options/static-room executable is unchanged.

## Native NMI source-cycle accounting

`tools/generate_source_nmi.py` follows the original `$8066` call graph through
`$92FE/$930C`, audio `$CD06` and the ending noise helper. The graph has **740
instructions / 1,564 original code bytes**, with no unresolved indirect jump.
The build emits direct AVR labels, branches and calls under
`data/native/source-nmi/`; each block retains the original address, bytes and
cycle metadata. Runtime code never fetches or dispatches a source opcode.
All executable code remains resident; ROM tables come from the existing cached
single-UZE payload. Unsupported opcodes/control-flow forms fail generation.

The generated entry owns a native register context for the graph's A/X/Y,
carry and zero-result dependencies. This graph needs BEQ/BNE and carry-based
arithmetic/shifts; the generator does not claim an unrestricted 6502 register
ABI. Shared native cycle-add helpers account for original opcode costs,
taken/not-taken branches, branch-page crossings and indexed-read page crossings.
Pending cycles commit at every source I/O access and return, with a bounded
periodic service threshold. The source's seven-cycle NMI entry is included.
No AVR-wall-clock or VSync cost substitutes for original work.

`src/timed_nmi_io.S` reads the source clock to provide actual bus timestamps.
It computes the original 513/514-cycle no-DMC OAM DMA stall from the native
bus timestamp's parity. `src/timed_ppu_bus.S` adds `$2006/$2007` to the native
device path, retains the shared address/scroll latch, and reuses verified
nametable/palette/CHR-write behavior. A separate byte holds the first address
write's high bits. APU/device state advances from these native times, including
the final RTI work. There is no input bus packet stream, supplied read result
or supplied NMI elapsed duration.

The callable entry preserves the native saved-register ABI. Its five-byte
scratch context holds a saved native SP, active flag and last bus PC. Normal
and error returns clear saved SP/active; failed device operations unwind to the
entry's saved frame, retaining earlier effects. Reentry returns4 before
changing state. Quiescent snapshots include authoritative source/device/PPU
state and source time; they do not serialize an executing AVR call stack.

`src/source_nmi_event.S` now binds an eligible work-clock event directly to this
handler. `tools/check_source_work_live.py` executes native `$9085/$909A` OAM
work and original `$EA82` countdown waits through that production binding. The
NMI updates source state and published OAM during the ongoing work, advances
its own clock, then returns to the original instruction path. Its **51 cases
and eight snapshot replays** pass, including an interrupt between a staging
read and its published write, source-counter rollover and countdown polling
through a nearly full source-frame interval. Only eligible deadlines and initial
state are supplied; bus times and handler duration are native outputs. This is
a continuous-work fixture, not the playable game.

`tools/check_source_nmi.py` checks the complete preceding **3,914-scenario**
corpus against original ROM execution and the pinned primary APU counters. It
also observes every PPU address/data access and all NMI-side status/mask writes,
bringing comparison coverage to **251,288 ordered bus timestamps/addresses/data
and source PCs**. Original source duration is **717..16,566 CPU cycles** across
these cases. Non-stack source RAM, video/OAM, APU/device state, total source
time, ABI, immutable assets and all memory guards pass. Sixteen bounded batches
reuse one checked image; the collector rejects gaps or mixed inputs/images and
rechecks raw feed lengths, digests, source opcodes and the preceding oracle's
result records. Sampled AVR call clocks include output-trace instrumentation
and are not production raster-deadline measurements.

`tools/check_source_nmi_edges.py` passes **64** counter-rollover, future-APU-clock
error, rejected-reentry and recovery cases. Recovery runs in the same emulator
using the actual context left by the failed call, without resetting its saved
SP/active bytes or CPU. These paths retain the register ABI and memory guards.
Build/executable/feed bindings are in `data/tests/source-nmi-summary.json`.

```sh
make -C default -f Makefile.source-nmi test
```

The normal single-UZE executable is unchanged. This explicit-deadline fixture
does not derive eligible NMI entry from actual source PPU/CPU state, including enable and
status-read effects and CPU recognition latency. The pinned
[CPU cycle-sampling implementation](https://github.com/SourMesen/Mesen2/blob/b9fa69ddc6d0a331fb103fdb5eef6904305703c2/Core/NES/NesCpu.cpp)
and [PPU control/status/frame implementation](https://github.com/SourMesen/Mesen2/blob/b9fa69ddc6d0a331fb103fdb5eef6904305703c2/Core/NES/NesPpu.cpp)
are the primary references; a fixed frame period or post-instruction edge test
alone is insufficient. Foreground player/AI/world work, `$8F37` submission/
controller service and other currently untimed paths still need accounting.
Raster/SPI coexistence, full-program stack/capacity, physical audio output,
continuous gameplay and Uzenet rollback remain unfinished.

## Seeded NTSC phase and continuous native work

`src/source_phase.S` now implements the NTSC 2C02 phase needed for source NMI
recognition in AVR assembly. Its 27 caller-owned bytes preserve source time,
dot/scanline/frame, control and mask registers, vblank prevention, delayed
render-enable state, interrupt line/sample latches, CPU/PPU alignment, entry
acknowledgement and the cached vblank status bit. These bytes belong in future
quiescent rollback snapshots; the two bridge-operation bytes must be zero there.
The component accepts canonical Boolean state. Arbitrary snapshot loading still
needs validation.

The native phase accounts for three PPU dots per NTSC CPU cycle, all four
master-clock alignments, vblank at scanline 241 dot 1, the pre-render clear,
the `$2002` suppression race, `$2000` line changes, two-stage deferred `$2001`
rendering changes and the odd rendered field's skipped pre-render dot. CPU
recognition preserves both current and preceding interrupt samples. Accepting
an NMI schedules the source IRQ method's acknowledgement on entry cycle five;
the native NMI body accounts for its seven entry cycles itself.

`tools/prepare_source_phase.py` hash-pins the primary Mesen files at commit
`b9fa69ddc6d0a331fb103fdb5eef6904305703c2` and extracts 14 complete methods
unchanged into `data/reference-source-phase/methods.inc`. The host reference
compiles those PPU phase/control/status/render-enable and CPU cycle/IRQ methods.
Graphics, scroll/OAM processing, mapper, audio and debug callbacks are inert
where they do not drive this phase component. This verifies phase semantics
from known state; it is not a complete PPU or a hardware power-on reference.
The primary files and license remain under `data/reference-source-phase/`.

`src/source_phase_bridge.S` advances phase with each native source-clock flush,
placing control/mask/status operations at their source CPU bus phase. DMA
stall time also advances phase. `$2002` supplies the vblank bit only; the
qualified NMI read sites discard the other status bits. General startup/status
polling, sprite flags and open-bus semantics need separate coverage.
`src/source_phase_work.S` is the selected instruction callback for this build,
replacing `src/source_work.S`. It derives eligibility from the phase latches,
accepts the event, runs the resident timed native `$8066` NMI graph, and resumes
the foreground path. It also polls at the handler's return boundary. Neither
an eligible deadline nor host-supplied bus timing or handler duration is input.

`tools/check_source_phase.py` passes **16,027 comparisons**, 32 replay vectors,
both API register-ABI checks and memory guards. These cover every dot around
vblank/pre-render races, all alignments, complete fields, mask/control writes,
first-frame gating, acknowledgement, invalid arguments and counter rollover.
`tools/check_phase_work.py` then runs the original ROM foreground instructions
continuously through the actual original NMI handler, using the pinned primary
phase methods to decide entry. The corresponding native work passes **101
cases and six snapshot replays** across `$9085/$909A` OAM work and `$EA82`
countdowns, every original request bit and the multi-request case. Source RAM,
video/OAM, device/APU state, phase, source time, every observed bus timestamp,
ABI and SRAM/SPI guards match. Eligible-event inputs are absent.

The same bridge runs the entire native `$F11D` expiry delay without shortening
its loops: **1,374,488 foreground instructions and 5,033,815 foreground CPU
cycles**, interrupted by **174 phase-derived NMIs**. Including those handlers,
the reference and native execution agree on **5,163,011 source CPU cycles**
and 11,832 handler instructions. The delay's scratch counters reach their
original terminal state. Timer progress comes from the running source NMI,
not an injected display-frame decrement.

```sh
make -C default -f Makefile.source-phase test
# Recheck bindings for existing completed proofs without rerunning emulation:
make -C default -f Makefile.source-phase summary
```

`data/tests/source-phase-summary.json` binds the phase, work, long-delay and
preceding native-NMI proofs to their source files, images, primary methods and
emulator. The normal padded single-UZE package and original ROM remain unchanged.
No runtime executable loading or flash rewriting is introduced.

This remains a correctness fixture. Initial phase is seeded; physical power-on
alignment is unqualified. The generated native NMI body is non-reentrant, and
the corpus checks that no nested NMI becomes eligible inside it; general nested
source interrupt behavior is not qualified. The per-dot phase implementation
also needs production CPU-budget measurement and optimization alongside the
active raster and SPI traffic. Player/AI/world instruction timing, `$8F37`
submission/controller work, whole-program resident capacity and stack bounds,
audio output, playable local gameplay and Uzenet rollback remain unfinished.

## Timed player input and overlap graph

`tools/generate_timed_players.py` now translates the exact reachable source
graphs rooted at `$8E38/$8E3F/$8E68/$8EAC` (scripted input), `$E050/$E075`
(human/AI pad selection and direction retention), `$A5EA/$A5F1` (movement
inhibition) and `$F13C/$F145/$F17A/$F191/$F1AC/$F1F9` (overlap, candidate
comparison and rejection). The **241 instructions / 494 original code bytes**
become resident AVR labels and literal native calls. Runtime source opcodes
are never fetched or dispatched. Source lookup data is read through the
existing ROM-derived SPI payload cache. The manifest under
`data/native/timed-players/` binds every instruction's original bytes, source
address, file offset and base CPU clocks to the ROM, decoder, timing table and
generator.

Every completed original instruction calls the selected
`spy_work_instruction` bridge. Source JSR work precedes the native callee;
source RTS work is serviced before returning. Conditional branches retain
their decision across the callback and account for taken/page-cross clocks.
Indexed reads preserve eight-bit zero-page wrap, absolute-index carry and
indirect-index page penalties. Indexed RMW instructions keep their fixed
source duration. Source A/X/Y, carry and N/Z-result bytes reside in saved AVR
registers across an NMI; arithmetic uses the original binary overflow and
borrow behavior. The selected graph does not consume overflow-flag branches.

`src/timed_players.h` documents the raw source-register arguments/results and
three-byte caller-owned entry context. The context stores a native entry SP
and active flag, rejects reentry, and unwinds the entire source call graph on
an error. Successful and failed entries clear that context. Recovery can run
on the same native CPU without manually repairing its saved stack context.
Quiescent rollback snapshots require the context to be zero and do not
serialize an executing AVR stack.

`tools/check_timed_players.py` runs the original ROM routines continuously
through the original NMI, with eligibility derived from the pinned primary
phase reference. Its native counterpart uses the same phase bridge and
native-computed NMI duration as the preceding work tests. A test-only output
journal records each completed foreground PC, CPU clocks, accumulator and
absolute source timestamp, allowing comparison at every instruction rather
than only at function return. A separate journal checks NMI I/O timestamps.
The test also compares A/X/Y/carry/N/Z results, non-stack source RAM,
video/OAM, device/APU state, source/phase clocks, saved-register ABI and memory
guards. Initial state is supplied; eligible deadlines and timing feeds are
absent. Original CPU stack scratch `$0160..$01FF` is excluded from the RAM
comparison, as in the preceding timed-NMI tests; these native routines use the
AVR call stack.

The vector corpus covers both actors, every script pointer/record index byte,
flag and inhibition values, typed records and terminators, untyped command
table aliases, human/AI pad selection, released directions, wrapped overlap
bounds and candidate rejection. The complete run requires coverage of every
compiled source instruction and both outcomes of every conditional branch.
Selected snapshots are replayed, and same-process phase-error recovery,
output-journal overflow recovery and rejected reentry are checked explicitly.

The completed **3,623-case** run passes all **241 source instructions and 46
branch outcomes**, comparing **154,090 foreground instructions / 532,249
foreground CPU clocks through 2,743 phase-derived NMIs**. All 14 entry-point
ABI checks, 29 snapshot replays and five error/recovery checks pass. The linked
fixture is 31,358 flash bytes; this includes test drivers and tracing and is
not a complete-game fit or production performance measurement.
`data/tests/timed-players-summary.json` rechecks source/image/reference bindings
and verifies that the fixture's one padded UZE matches its ELF, program CRC and
attached ROM-derived data payload. The normal UZE remains unchanged.

```sh
make -C default -f Makefile.timed-players test
make -C default -f Makefile.timed-players summary
```

This fixture selects the new timed entry points directly; it does not switch
the static-room executable to a partly timed main loop. `$9AF8` action-button
stages, raw `$80A6` serial controller polling, `$8F37` graphics submission,
AI/world work and the rest of the gameplay loop still need source timing.
Physical raster/SPI coexistence, the production CPU budget, complete resident
program/stack bounds, startup alignment and live gameplay remain unqualified.
The earlier NMI/phase proofs retain their separate source/image bindings.

## Timed controller and graphics services

`tools/generate_timed_services.py` now compiles the complete reachable source
graph for `$80A6` controller polling, `$E663` held/fresh-edge polling and
`$8F37` graphics submission. Its **575 instructions / 1,156 original bytes**
include all 17 graphics services, `$FE44` palette fade, `$C58E` palette
submission, queue/attribute waits, OAM publication, text/metasprite staging
and all 29 rectangle-command targets. Build-time traversal resolves the two
reviewed source jump tables at `$8F65` and `$91F8`; generated AVR comparisons
select only compiled native labels. The runtime does not fetch source opcodes
or load executable overlays. Source lookup/graphics data still comes from the
original ROM-derived SPI payload. Bytes, source/file offsets, source clocks,
table targets and tool hashes are retained under `data/native/timed-services/`.

The instruction compiler retains source A/X/Y, carry and N/Z results in saved
AVR registers, accounts for branches and indexed-read page crossings, and
services every completed source instruction. Native source calls within this
graph share a three-byte saved-SP/active entry context, so nested source
graphics submissions within the fade work without reentering the public
entry. Errors unwind the whole foreground graph; public reentry is rejected.
Executing native stacks are not serialized, and quiescent snapshots require
that entry context to be zero.

`src/timed_service_io.S` extends timing from instruction boundaries to actual
foreground bus accesses. It advances source clocks and PPU/CPU phase through
the instruction's bus cycle before applying the PPU/controller operation.
The private prepaid-cycle byte in a saved AVR register prevents the following
instruction callback from charging that time again; the callback still
records the completed source PC and recognizes eligible NMIs. `$2000/$2001`
writes and `$2002` reads use the same phase operation model as the NMI bridge.
The selected graph has no peripheral RMW instructions. General peripheral
RMW timing and full PPU status/open-bus/sprite flags are outside this component.
Its source status-read sites discard those unmodeled bits before using A.

`spy_source_pad_bus` is a required deterministic device callback documented
in `src/timed_services.h`. It receives every `$4016` strobe write and
`$4016/$4017` read at the natively computed source timestamp, rather than one
combined sample at graphics-service return. Both original serial data bits
are processed by the actual translated ROR/ROL loops. The fixture in
`tests/timed_services_fixture.S` supplies explicit logical serial pins,
latched bytes and sparse input-change events; input timestamps describe button
changes only, never NMI eligibility or instruction/bus clock feeds. It covers
changes before/at/after strobe and read boundaries, and source time rollover.
Electrical pad behavior, sub-cycle output-pin/latch delays and the final
Uzebox local/Uzenet input-history binding are not qualified by this fixture.
The primary [control-device strobe implementation](https://github.com/SourMesen/Mesen2/blob/b9fa69ddc6d0a331fb103fdb5eef6904305703c2/Core/Shared/BaseControlDevice.cpp)
and [NES output-pin scheduling](https://github.com/SourMesen/Mesen2/blob/b9fa69ddc6d0a331fb103fdb5eef6904305703c2/Core/NES/NesControlManager.cpp)
identify that remaining physical-device timing boundary; these controller
methods are not compiled into the independent phase reference.

`tools/check_timed_services.py` executes the original ROM foreground and NMI
continuously against the pinned primary phase/APU references. It injects no
video-only wait callbacks and does not shorten palette busy loops. Native and
reference work/I/O are compared with FNV-1a64 digests and independent 32-bit
record counts, plus complete non-stack RAM, video/OAM, device/APU, source/phase
clock, input-state and A/X/Y/carry/N/Z comparisons. Hashing is test-only; it
avoids imposing a fixed output-buffer capacity on source fills, waits and
fades. This is a counted digest comparison, not retained byte-for-byte raw
trace archives. Source stack scratch `$0160..$01FF` is excluded as before.
The fixture also checks saved-register ABI, replay, error/reentry recovery,
immutable assets and SRAM/SPI guards.

The completed **815-case** corpus plus a focused **`$8F` palette regression**
passes all **575 source instructions and 60 branch outcomes**, all 17 service
selectors and all **43 unique native jump-table targets** (including every
rectangle command). The combined **816 cases** compare **645,814 foreground
instructions / 1,951,455 foreground source CPU clocks**, **35,095 bus
accesses**, **124,957 wait-poll instructions** and **856 phase-derived NMIs**.
Eight replay checks and ten error/recovery checks across the two runs pass.
The `$8F` case retains the original CMP N-bit behavior that reaches palette
subtraction paths skipped by ordinary six-bit palette values.

`data/tests/timed-services-summary.json` binds both reports and their source,
reference and executable images. The supplemental regression preserves the
main image and stores its own ELF/HEX/UZE under `palette-image/`; the collector
verifies both ELFs produce the same executable bytes and the two padded UZEs
are identical. Keeping both ELF witnesses avoids invalidating a proof when
AVR GCC changes temporary-object names in debug/file symbols. Each package
contains the sole appended ROM-derived data payload. These are intermediate
test images, not additional deployment files. The linked fixture is **46,168
flash bytes** including test hashing/drivers; this is not a complete-game fit.

The collector additionally verifies that the selected original NMI graph
cannot write `$5E/$5F`, including mirrored and indexed RAM writes. This proves
the native indirect dispatch's pointer read commutes with its instruction-end
NMI callback. Broader interrupt providers would require that invariant to be
reviewed or the pointer latched before the callback.

```sh
make -C default -f Makefile.timed-services test
make -C default -f Makefile.timed-services summary
```

The normal padded single-UZE executable remains the static-room checkpoint.
This graph is qualified through a dedicated resident native fixture. Action
buttons and AI/world work still need complete source timing, and the timed
components need to be assembled into the running game loop. Production raster/
SPI scheduling and CPU deadlines, complete resident program/stack bounds,
startup alignment, physical audio output and Uzenet rollback remain work.

## Resident timed action/input/graphics integration

`tools/generate_timed_actions.py` now compiles the combined source graph for
the complete `$9AF8` scripted/input/action stage, primary/secondary edges,
held-item selection/cleanup/discard, `$85EA` world placement, map enter/exit,
room redraw and their timed input/graphics dependencies. The **1,949 original
instructions / 3,902 source bytes** have 33 public native entry points and
share one resident image with the existing timed native NMI. This includes
the previously qualified overlap/movement-inhibit helpers; remaining AI and
world-rule paths are not implied by those roots.

To fit this combined graph, each memory/ALU or branch operation calls a
**statically selected AVR helper** with inline constant operands and source
address metadata. All source calls, returns and branch targets are native
labels/relocations. The 57 operation forms are selected at build/link time;
there is no source-opcode fetch, bytecode dispatch, emulated-PC control loop
or executable overlay. Shared helpers read constant words using the native
AVR call's return address and return past those words. Source A/X/Y, carry
and N/Z results remain in saved AVR registers across the instruction-work
callback. Implied operations, PHA/PLA and native call/branch control remain
explicit at their source sites. Device I/O uses the preceding bus-cycle
prepayment bridge, so its instruction clocks are charged once.

`tools/verify_timed_actions.py` independently checks every native source site
against the ROM decoder, literal operands and helper form; native calls and
branches against source targets; both constant-word/return-address shims;
and all jump-table targets and item-search escape sites. The new indirect
dispatch latches `$5E/$5F` **before** its instruction-end interrupt callback,
then compares those saved bytes against compiled native targets. The reviewed
`$C9EF` table includes the original direction `$FF` alias through `$CAF1/$CAF2`
to `$CB16`, in addition to its four ordinary direction targets.

The item-drop search has six successful-slot paths that execute two PLAs to
discard the inner source JSR return before RTS exits the search. These cannot
be treated as ordinary data-stack PLAs after native translation. The compiler
verifies the six unique source callers and their exact `PLA/PLA/RTS` bytes,
discards the corresponding native call frame, and supplies the original
source return-address bytes as A at the two PLA work boundaries. The literal
caller low byte lives in a saved register across NMI; the high byte comes from
the verified source caller address. The test vectors run every slot path and
seed PPU/CPU phase so NMI recognition occurs after each of the two PLAs, with
no externally supplied eligible interrupt deadline. They compare every work
record and final source registers/state against continuous original execution.
Original CPU stack scratch remains excluded as in the preceding native tests;
the runtime uses AVR call frames and does not serialize an executing stack.

`tools/check_timed_actions.py` uses one hash-bound ELF/HEX/UZE across the
service, player and action suites. Its fixture manifest prevents redundant
relinks from replacing an ELF witness due to temporary-object debug names.
The source reference requires both return PC and stack pointer to match when
an NMI returns, because foreground sound-effect initialization can share source
code with the NMI call graph. The native image links no legacy injected
`spy_gfx_wait`, `spy_gfx_sample` or `spy_palette_delay` providers. All waits,
fades, pad polls and graphics services execute through the timed graph.

`tools/check_timed_actions_aliases.py` adds focused raw-index and action-boundary
vectors using that immutable image. It checks `$FF` absolute-index page carry,
fixed indexed-RMW clocks, eight-bit zero-page wrapping, inactive-secondary
cleanup, pending-drop selection gates and a pending HUD request. The latter
uses seeded source phase and the actual NMI-driven wait rather than an
injected wait callback. The counted FNV-1a64 work/I/O digests, full non-stack
RAM/video/device/input/phase state, source-register results, ABI, replay,
error recovery and memory guards remain the comparison boundary.

The completed run passes **6,713 cases** on the same linked image: 816 service,
3,623 player, 2,264 action and ten focused boundary cases. It compares
**21,895,759 foreground instructions / 66,523,111 foreground CPU clocks**,
**394,700 I/O records**, **2,463,383 wait-poll instructions** and **7,189 derived
NMIs**. All 33 public entry ABIs, all **57 shared helper forms**, 55 replay
checks and 20 error/recovery checks pass. All six item-search escapes are
checked with NMI recognition after each PLA, covering 12 exact return-stack
boundaries. No source busy loop or input poll is removed to obtain those totals.

Runtime source-path coverage is **1,907 of 1,949 sites, 287 of 300 conditional
branch outcomes and 46 of 48 indirect-dispatch targets**. The remaining 42
sites, 13 outcomes and two direction-dispatch targets are listed in
`data/tests/timed-actions-summary.json`; full path coverage is not claimed.
Every generated source site still passes the independent static format,
operand and native control-flow audit. The collector rechecks parent proofs,
the immutable shared image, source/ROM/helper metadata and the sole padded
UZE's code CRC, padding and concatenated data payload.

```sh
make -C default -f Makefile.timed-actions test
make -C default -f Makefile.timed-actions summary
```

The combined fixture is **44,726 flash bytes**, leaving 16,714 application
bytes in this link. It is 1,442 bytes smaller than the preceding 575-instruction
service-only fixture despite adding 1,374 source instructions. It includes
test drivers/hashing and does not include the production raster/compositor,
all remaining logic or rollback transport; this is not a complete-game fit or
a physical CPU-deadline measurement. The normal original-ROM-derived padded
single-UZE package remains unchanged, with no runtime flash rewriting or
separate deployment data files. Full AI/world work timing, source startup,
input history, active rendering/SPI scheduling, audio output and playable
local/Uzenet integration remain unfinished.

## Deterministic simulation boundary

Translate game rules into address-identified AVR `.S` modules, preserving byte
overflow, comparison signedness, carry/borrow, RNG transitions, timer order,
collision results, and both-player update order. Do not use an on-device 6502
interpreter as a substitute for the requested native port. Python/desktop
emulation is appropriate as a reference oracle.

Define `Step(pad1, pad2)` at a quiescent source-equivalent logical frame boundary.
It must advance all simulation clocks and interrupt-driven game effects exactly
once and must not sample hardware pads, wall time, UART, or renderer state.
Rendering derives from authoritative state. Audio events are recorded by frame
and released after confirmation so corrected replay cannot duplicate effects.
Translate and compare small routines before integrating player movement,
interactions, AI, traps, timers, room generation, menus, endings, and audio.

## Uzenet rollback design (not implemented)

Use the existing repository's room/session and transport protocol after checking
its current implementation. Do not invent a new server protocol or enable
Wi-Fi by default. The local/Uzenet menu is part of the finished game.

Start with a provisional eight-frame history, then size it from measured replay
cost and actual latency. Store the **pre-frame** authoritative snapshot for
frame `f`, local input, predicted/confirmed remote input, and state checksum.
Predict held remote buttons from the last confirmed input. On correction,
restore the snapshot for the earliest differing frame and replay all affected
ticks with recorded inputs before drawing once. A correction older than retained
history must stall or resynchronize explicitly; never silently apply it late.

The snapshot inventory must cover both spies, world/room mutations, traps,
inventory, AI, RNG, all timers, scheduler phase, pending transitions and pending
audio. Include any other mutable state discovered by source/capture analysis.
VRAM and RAM tiles are presentation caches and must be rebuilt after restore.
Render-only palette/audio cursors may be excluded only after proving they do not
feed gameplay. Avoid uninitialized/pointer/padding bytes in serialized state.

With external SPI RAM approved, reserve a versioned, bounded history region
separately from read-only assets, active world state and SD/FAT metadata.
Do not depend on bootloader handoff mailboxes or cached filesystem structures
for runtime loading; initialize the needed SD/data access in the resident game.
Eight complete 2 KiB reference RAM
snapshots alone require 16 KiB; this is a sizing baseline, not a native-state
allocation commitment. Own the shared SPI bus explicitly and bound replay work
against the next raster deadline. Measure rather than assume eight corrected
ticks fit into one video frame.

Test two peers with delayed, duplicated, reordered and dropped packets; compare
canonical state checksums after confirmation and check frame wrap, session
identity, stale corrections, disconnects, and deterministic resynchronization.
Single-peer snapshot round trips alone do not validate network rollback.

## Gameplay captures

The supplied TAS is `resources/sirvg-spyvsspy.fcm`, preserved unchanged.
`make -C default tas-audit` decodes its 31,643 movie frames, 1,291 timestamped
events, initial power command and seven soft resets. It retains all lag/movie
frames, converts both pads explicitly into the original `$80A6` bit order and
writes deterministic verification inputs and an FM2 under `data/tas/`.
The decoder follows the pinned FCEUX `oldmovie.cpp` converter; its records also
match the independently converted FCEUX output. The installed converter writes
an FM2 output but exits with a shutdown fault, so that exit is not treated as
a successful conversion process. The independently decoded records are checked
instead. Original movie, generated inputs and ROM hashes are in the report.

The movie records ROM MD5 `22f4719a16fcf0defe1df7f4c6c7d83d`, whereas the
supplied ROM's PRG+CHR MD5 is `5fe496319e7ed35875df71152f9c2593`. That mismatch
is retained; neither ROM nor original movie/checksum is patched to hide it.
Input-format agreement alone does not prove the author's run synchronizes on
this ROM/emulator. The ultimate requirement remains source-equivalent gameplay,
including original work and NMI effects, not merely following these inputs.

`make -C default tas-reference` runs the canonical movie read-only in isolated
FCEUX/Xvfb, preserving movie frame numbers, lag frames, every frame-end 2 KiB RAM
image, source loop/NMI counts and every completed `$80A6` poll. Poll attribution
records each pad's separate latch frame; some calls straddle movie frames.
It also checks each original serial read against that movie frame's button bit
and reconstructs the bytes returned by the original routine. The complete run
captures 31,643 frames, 31,572 NMI entries, 25,902 source loop entries, 282,629
completed polls and eight resets. All 4,522,087 observed serial reads match;
all completed poll bytes match the serial-read predictions. A single per-poll
frame lookup is insufficient at button changes, so its remaining mismatches
are reported separately rather than removing calls or changing movie timing.
Only the initial coroutine yield with no emulated-frame advance is omitted;
lag frames are retained. The reports explicitly separate original input-read
agreement, ROM identity and unqualified author-run/native synchronization.

Preserve original input-capture files unchanged. Each verification set needs the
ROM hash, emulator/core version, region/timing, reset or initial save state,
controller type, frame numbering convention, lag-frame handling, and both pads.
Support the capture format actually supplied; do not silently reinterpret movie
frames as game ticks.

At the original `$80A6` boundary, the result bytes use NES order:
`A=$80, B=$40, Select=$20, Start=$10, Up=$08, Down=$04, Left=$02, Right=$01`.
Uzebox's raw pad masks differ, so convert explicitly before simulation.
Keep menu/setup frames and RNG initialization in the trace. Compare logical
state and presentation at named checkpoints: title, player selection, room
entry, movement/collision, trap placement/trigger, combat, pickups, timers,
death/respawn and ending. Add capture-proven targets to `analysis/entries.json`.

## Remaining milestones

1. Finish data/code classification and identify the frame scheduler and all
   mutable game state. Current byte-perfect reassembly is only the baseline.
2. Expand the verified input, direction, motion, animation and clock routines
   into world and scheduler routines checked against original execution;
   integrate deterministic local two-player game logic.
3. Integrate the verified native SPI background/OAM/palette renderer with the
   main gameplay loop. Setup now uses blanked phase ownership of SPI and the shared
   416-byte working set/metadata. Establish source-work/NMI scheduling and
   incremental composition/publication at measured deadlines while retaining
   an image during gameplay.
   Audit all valid game scenes against tile/palette capacity and add audio.
4. Compare supplied gameplay captures, including every gameplay mode and ending.
5. Implement optional Uzenet session integration, snapshot storage and corrected
   replay; test two peers under network impairment.
6. Verify actual hardware and release only the single padded, self-contained UZE.
