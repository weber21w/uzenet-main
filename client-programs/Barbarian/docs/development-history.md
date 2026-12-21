# Historical development notes

These notes describe earlier development checkpoints. Resource totals, testing shortcuts, filenames and performance claims apply to the builds named in each passage. Use the root README for the current build and controls.

Released under GPL 3.0. Work in progress.

Build 21 adds a 30-second idle demonstration, immediate zero health on
decapitation, and the hardware SPI/sync and title-transition corrections.
B and Y are ordinary action buttons; testing shortcuts are removed. See
[build 21 changes and validation](release21.md). The ROM is
`default/BARBARIN.UZE`; it includes its SD data. Nominal simulation is 50 Hz;
consistent 50 fresh drawings per second remains unfinished.

Build 14 includes [consistent motion and complete
mode/connection menus](menus-and-motion.md): explicit solo/local/online
selection, controls, connection status, retry/cancel, and display smoothing
across attacks and landings, together with [multi-row blood
droplets and a Joust-style SFX filter search](blood-and-audio-filters.md).
Budget: 60,236 flash bytes and 3,576 static SRAM bytes.

Build 13 adds [gentle source cleanup and per-effect
leveling](source-audio-mastering.md), followed by a new ADPCM search.
Original PCM is preserved; decoded effects are approximately 3ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ11 dB louder.

Build 14's [SD sound-bank loader fix](sound-bank-loader.md) corrects a
12,093-byte addressing error in build 13. All 24 effects now match their expected
waveforms through actual AVR playback.

## Current backend: SFA2 SPI video and ADPCM sound

Build 18 publishes blood behind foreground columns, the compact three-row
health display and assembly audio refill. See [build 18 validation and budgets](release18.md).
Build 17 introduced the resident-pose renderer and preceding assembly work.

Build 16 adds [muscle definition across the fighter poses
and complete the blade across the chest](fighter-details.md).
They also restore [foreground pillar occlusion](foreground.md), so fighters,
swords, heads and the gnome pass behind the original stage edges.
See [build 16 validation and budgets](release16.md).

Build 17's [rendering-throughput work](render50-investigation.md)
uses resident poses, two full-world framebuffers and a 1 KiB music control
ring. Scrolling changes scanout addresses, and blade/pixel decoding is faster.
The 50 Hz presentation target is not yet achieved; see the measured results.
Reservations are 130,441 SPI bytes (631 free), with 3,620 static SRAM
bytes and 61,384 flash bytes (56 free). The [source-row repair
pass](rendering-row-shapes.md) reduced movement composition time, and
[blood command batching](rendering-blood-batches.md) halves sword-mask
command reads. The [separate blood repairs](rendering-blood-bounds.md)
reduce wound composition from 23.13 to 19.20 ms on average in that pass's trace.
The [assembly pair kernels](assembly-pair-kernels.md) speed up
palette-table preparation and repeated source-byte reads and save 20 flash
bytes, without a meaningful whole-render timing improvement. The
[blade decoder fast path](assembly-blade-probe.md) reduces blade-kernel
cycles about 15% and saves eight transient stack bytes. Its controlled
pose-changing render trace improves about 1.5%; ordinary draws are effectively
unchanged. A subsequent [edge-pixel extraction pass](assembly-edge-pixels.md)
saves 1ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ13 cycles per odd edge pixel and six flash bytes, without a consistent
whole-render speedup. The latest [decoded-row reuse pass](assembly-row-preparation.md)
removes repeated bounds lookups and hoists pose/y comparisons out of the row
loop: moving and camera composition improve about 10% and 11.4% in matched
traces, with smaller gains for wounds and pose changes.
Cached swaps
are excluded from composition means. Fresh 50 Hz drawing remains unfinished.

Build 18's [audio-refill assembly](assembly-audio-refill.md) moves
the compressed effect FIFO producer and idle music checks out of C. Matched
draw means improve another 2ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ3.3%, to 20.48 ms moving, 18.52 ms wounded,
20.39 ms with camera offsets and 27.73 ms on pose changes. SRAM and SPI
reservations were unchanged at that checkpoint, with 177 stack bytes untouched.
The subsequent [compact health display](compact-health.md) uses three rows,
steel behind blood-red gauges, and changed-player updates on alternating work
and rest slots. Both buffers stay synchronized; two stage rows become visible.
Death repair skips unused upper/lower rows while preserving high actor bounds.
The release also clips blood to the foreground column contours, sharing the
AVR decoder with sprites. Interior blood adds no contour reads; edge rows read
one byte and round odd boundaries inward by at most one pixel.
The build 18 ROM uses 61,414 flash bytes (26 free) and 3,618 static SRAM bytes,
with 179 stack bytes untouched. SPI reservations remain 130,441 bytes.
See [build 18](release18.md) for exact release validation.

The current build uses B and Y for fire, with no testing shortcuts. Menus use B
for confirmation and Y for back. The [eight-bit controller pass](eight-bit-controls.md) means both
controllers now read eight bits, with a game-local kernel and fixed-geometry
SPI guard. Flash is 61,332 bytes with 108 free; static SRAM is 3,617 bytes.
See the preceding [kernel/assembly measurements](kernel-assembly.md).
The local [title/menu redesign](title-and-menus.md) removes the unused
high-score table, enlarges the original banner and keeps the complete menu
header above the text. PNG inputs remain editable; native captures are checked
against the framebuffer.

Build 19's [in-game Back/Quit menu](in-game-menu.md) opens with Start.
Back resumes the frozen battle; Quit returns to mode selection. Local versus
lets either player open it, and UzeNet synchronizes the menu for both players.
It also includes the title redesign and eight-bit controller changes described
above. It uses 61,354 flash bytes, 3,621 static SRAM bytes and 130,928 reserved
SPI bytes (144 free). See [build 19 downloads and validation](release19.md).

The subsequent local [row-cursor and span assembly pass](assembly-span-cursors.md)
removes repeated cache-address work and moves span ordering/merging into AVR
assembly. The measured wound render improves from 18.25 to 17.77 ms; ordinary
movement remains about 20.76 ms. Sustained 50 Hz drawing is still unfinished.

The preceding local [source-phase and transparent-pair pass](assembly-source-phase.md)
prepares source coordinates once per row and skips fully transparent pairs.
Matched movement, wound and camera means improve to 20.32, 17.35 and 19.84 ms;
pose changes still average 27.05 ms. Static SRAM and SPI reservations are unchanged.

The preceding local [linear-scanout and old-pose repair pass](assembly-linear-history.md)
replaces presentation and actor setup with assembly and remembers tighter old
fighter silhouettes. Pose-changing renders improve to 25.16 ms on average;
movement averages 20.14 ms. Individual calls still exceed 20 ms, so steady
50 Hz drawing remains unfinished. Static SRAM falls to 3,559 bytes; flash uses
61,438 bytes and SPI reservations are unchanged. Public build 19 is unchanged.

The preceding local [pair-kernel and audio-service pass](assembly-pair-batching.md)
uses aligned palette lookup, dedicated source/table registers, direct opaque
writes and four-row audio checks. Movement averages 19.43 ms and pose changes
24.60 ms; the matched worst pose render is 30.60 ms. The every-frame 20 ms
target remains unfinished. Both effect lanes plus SID pass the service-gap
stress trace without underruns. Flash is 61,436 bytes and static SRAM 3,569.

The preceding local [history-bank and span assembly pass](assembly-history-banks.md)
resolves old bounds once per composition, removes redundant register saves and
skips general sorting for already ordered fighter spans. Movement composition
averages 19.29 ms and pose changes 23.88 ms. Fewer calls exceed 20 ms, but the
matched pose maximum rises to 33.03 ms; a reliable 20 ms deadline is unfinished.
Flash and SRAM totals are unchanged, and public build 19 is unchanged.

The preceding local [SID production assembly pass](assembly-sid-production.md)
hoists constant voice arithmetic, replaces the buffered control-byte reader
with assembly, and increases SD staging to 96 bytes. Linked sample/state
comparisons are exact; a separate trace uses 24% fewer SD sector reads.
Movement averages 19.02 ms and pose changes 23.59 ms; the matched pose maximum
falls from 33.03 to 30.32 ms. Other maxima rise, so reliable 20 ms rendering
remains unfinished. Flash falls by eight bytes; SRAM grows by 32 bytes.

The preceding local [two-pixel history-margin pass](assembly-margin-bounds.md)
remembers tighter old silhouettes without adding RAM. Pose-changing renders
average 23.25 ms versus 23.59 ms; foreground SPI RAM payload falls about 4.7%
in that trace. Movement is essentially unchanged. Every-frame 20 ms drawing
remains unfinished. Flash now fills the 60 KiB application area.

The preceding local [short SID loop](assembly-short-sid-loop.md) lets pulse
voices fall through and shortens the sample-loop branch. The three music-score
fixtures use about 7.8% fewer synthesis cycles with identical output, freeing
eight flash bytes. RAM is unchanged. Wider repair-span merging was measured
and rejected. This does not establish 20 ms rendering on every changed frame.

The adopted local [palette cursor pass](assembly-palette-cursor.md) keeps
the four pair tables in one build-checked SRAM page. The span painter uses
2.9% fewer CPU cycles with identical memory and SPI operations in 4,800 cases.
It frees another 16 flash bytes without adding RAM. Reliable 20 ms rendering
remains unfinished.

The later [span-tail and blade experiment](assembly-span-tails.md) passed
pixel/memory comparisons and reduced isolated span CPU cost by 0.78%, but late
compositions rose from 33 to 37 / 148. Its firmware changes were rejected and
the palette-cursor ROM restored. Candidate code and exact-ROM evidence remain
archived; every-frame 20 ms drawing remains unfinished.

The preceding adopted local [SD read window](sd-read-window.md) admits buffered
reads later in blanking while retaining the existing late-token rejection and
retry policy. Controlled emulator probes remove a roughly 9 ms guard wait at
two newly available positions, with exact file bytes and no raster misses.
Whole-frame timings remain mixed; consistent 20 ms drawing is unfinished.
The guard uses the last 24 flash bytes; static SRAM and SPI allocations are
unchanged, and native stack margin remains 173 bytes.

The preceding local [assembly SID refill](assembly-sid-refill.md) replaces the
remaining C music producer, including SD staging, control packets and PCM queue
management. Its mixed linked workload uses 9.36% fewer foreground cycles with
exact state and output, and the application recovers 84 flash bytes. RAM and
audio gains are unchanged. Movement rendering improves in matched traces;
pose changes still average about 22.94 ms. Consistent 20 ms drawing remains
unfinished. Public build 19 remains unchanged.

The preceding local [assembly frame dispatch](assembly-frame-dispatch.md)
replaces the remaining C compositor controller. Dispatch-only tests use about
23% fewer cycles; the local stack frame shrinks by 11 bytes and another 100
flash bytes are recovered, leaving 184 free. Heavy pose changes average
22.33 ms versus 22.94 ms. Movement/camera traces gain a late outlier, so the
whole-render result is mixed and consistent 20 ms drawing remains unfinished.
Public build 19 remains unchanged.

The latest local [assembly presentation helpers](assembly-presentation.md)
replace projection, smoothing and sprite submission with stack-free leaves.
All 94,728 linked cases match the preceding AVR C, including every coordinate
input. Actual presentation instruction groups use about 0.036 ms less per pose
evaluation. Whole-render means improve slightly for movement/wounds/camera,
while pose changes regress from 22.33 to 22.82 ms as the trace crosses three
extra scanouts. Consistent 20 ms drawing remains unfinished. Flash has 182
bytes free; SRAM and SPI allocations are unchanged. This build is local.

Build 15 uses the full scaled 214-pixel stage width,
including both snake pillars, through a 160-pixel viewport. See
[scrolling stages](scrolling.md) for camera behavior, editable PNGs and the
updated SPI allocation. It also separates steel blade colors from clothing, fully coats the attacker's sword on decapitation, and adds five opaque HUD scanlines.

Normal `make` builds use SFA2's custom SPI raster, two ADPCM effect lanes and
the streamed SID music described below. Mode 748 and the old foreground PCM
effect mixer are obsolete and are not linked into the normal ROM.

- **Video:** 160x128 packed 4bpp SPI front/back buffers, SFA2's nine-cycle pixel
  pipeline, palette lookup and raster-safe SPI transfers. Fresh graphics from
  the supplied Amiga remake share a cropped 240x128-to-160x128 transform. Full fighter
  canvases preserve foot placement; canonical game coordinates and hitboxes
  are unchanged. See [graphics provenance and checks](amiga-graphics.md).
  SFA2-style per-buffer pose histories skip unchanged actors; damaged row spans
  restore the background and blend up to four actors in one pass. Two full source-pose caches and
  141/56-byte caches retain the fighters, detached head and gnome independently.
  If the displayed scene already matches, it is retained without drawing or
  swapping buffers; the other buffer is repaired only when a change needs it.
- **Sound:** all 24 original effects are resident ADPCM2 in SPI RAM. Two compressed
  96-byte FIFO lanes feed SFA2's interrupt decoder/mixer. The interrupt reads
  SRAM and flash lookup tables while graphics own SPI. The music lane now feeds
  all three complete musical entries extracted from `resources/misc/Barbarian.sid`.
  Pulse, sawtooth and triangle voices with PC-prepared envelopes generate PCM4;
  normal/attract play uses entry 2, the sorcerer entry 3, and completion entry 1.
  Ordinary round changes keep the current theme. SD feeds a 1 KiB SPI control ring in the local performance backend.
  HSync timing remains 240 cycles. This is approximate C64 sound, without SID
  filters. Use `BARB_SID=0 make` for effects only. See [SID details](sid-prototype.md).
  Music and both effects share a guarded gain budget, keeping every possible
  three-channel sample sum within 24..229; overloads saturate rather than wrap.
  See [audio headroom](audio-headroom.md).
- **Storage:** SFA2's Petit FAT loading path reads the packed ROM and its appended
  assets. The old sdBase lookup is not used. Build provenance and the small
  scanout adaptations are recorded in `platform/sfa2/upstream.json`.
- **Game:** `tools/prepare_sfa.py` shares the existing game and pose routines from
  `Barbarian.c`; it does not translate or redesign the original rules.

Development build 11: **58,600 / 61,440 application flash bytes**
and **3,606 static SRAM bytes**, leaving **490 bytes for stack/dynamic use**.
The shared head arc frees flash without changing original behavior; see
[head pools and the test shortcut](head-pool.md).
The throne uses the custom seated Marianna from the original `80p-gfx.zip`,
scaled into the current Amiga scene. Cropped fight-stage edges no longer show
bright snake-coil remnants; the camera and gameplay scale stay unchanged.
The balcony uses the complete custom composition scaled together, preserving
the figures' proportions relative to the architecture. Old palette swatches
are cropped away before scaling to the current display size.
All seven backgrounds are persistent editable PNG inputs under
`resources/gfx/bg-*.png`. Normal builds pack those files directly. See
[background editing](background-editing.md) for filenames and palettes.
Boss fireballs, victory/defeat sequences and menu return are implemented;
see [ending behavior and validation](ending.md).

The [persistent blood extension](blood.md) adds eight decapitation
sprays, falling droplets and a pool that continues after the final body image.
Landed blood remains in the background until a new scene loads.
The subsequent [drag and opponent-color fixes](drag-and-colors.md) smooth
both kinds of corpse, leave tiny floor drops, and restore the eight original
skin/clothing palettes. Build 9 includes both extensions and uses 124,467 SPI RAM bytes.
The subsequent [head/wound blood update](head-and-wound-blood.md)
adds flying-head drips, larger bounce splashes and sword-only wound bursts,
rounds the exposed pool, and halves music gain. Build 10's
[neck trails and progressive sword stains](blade-blood.md) narrow the drag
emitter, add a little more blood, and preserve separate blade stains for each
fighter until the next battle. This build uses 61,380 flash bytes, 3,606 static
SRAM bytes and 126,013 SPI RAM bytes. The allocation table below records
build 9 as a reference; build 10's bank grows to 33,804 bytes.
Use `default/BARBARIN.UZE` on SD (the 8.3 filename matters). The `.hex` lacks the
appended graphics/sound assets. `default/Barbarian.uze` is the same ROM copy.

Build 9 SPI allocation for reference (fits the standard 128 KiB chip):

| Region | Address | Bytes |
| --- | ---: | ---: |
| Display buffers | 0x00000, 0x02800 | 10,240 each |
| Clean background | 0x05000 | 10,240 |
| Poses, animation programs, blood, text and setup tables | 0x07800 | 32,258 |
| Pristine floor backup | 0x0FD80 | 640 |
| ADPCM2 effects | 0x10000 | 50,609 |
| Rollback snapshots | 0x1F000 | 8 x 256 |
| SID streaming ring | 116,160 | 8,192 |

These fixed regions reserve **124,467 / 131,072 bytes (95.0%)**, leaving
**6,605 bytes** in gaps. The build checks overlap and generates
`data/platform-layout.json`. Build 9 rollback slots write 132 bytes of AVR game state
plus one scene byte. The local blade update adds two cosmetic bytes per slot,
using 135 bytes per slot and leaving 968 bytes of the 2,048-byte reservation as padding.
The streaming ring uses a
one-byte empty/full guard. There is no SPI heap. This is
capacity accounting; SPI bus occupancy and physical hardware timing still need
measurement under load. Internal AVR SRAM is accounted for separately above.

## Controls and networking

The title opens directly with mode selection. Up/Down chooses Solo, Local
Versus, UzeNet Online or Controls; B/Start confirms and Y returns from subpages. Offline
Start returns to the mode menu, including after either ending. D-pad supplies
the original lever; B and Y supply the action in local and online games.
Offline controller 2 controls fighter
B. UzeNet shows connection progress and errors; B/Start retries and Y cancels.

The local [combined-title, ending-art and SPI revision](title-ending-spi.md)
removes on-screen button hints, replaces the ending woman with a fuller red-outfit
sprite, and enforces a 17-clock minimum in the scanout SPI path. Public build 20
predates these changes.

**START + SELECT on controller 1 joins/leaves UzeNet.** Each online console
supplies its own controller 1. The server assigns fighter A/B. Use the same ROM
on both consoles and compatible UzeNet v4 ESP firmware with saved connection
settings. The game does not configure or flash the ESP.

Networking follows SFA2's four-frame prediction/repair design: shared seed,
canonical inputs, SPI snapshots, settle/replay, CRC32 every 64 updates, and
barriers before/after scene loads. Replayed sound requests are suppressed, and
compressed audio refills continue during network waits. UART is serviced in
SFA2's scanout slots and blanking hook; no normal USART interrupt is enabled.
This is a GGPO-style design, not the desktop GGPO library.

The published build 7's two actual AVR ROMs passed five distinct settled-state
comparisons through private local mutual-TLS Room/Identity services: **320
simulation updates**, matching state at every checkpoint and frame-number wrap.
No music underruns were recorded. The preceding music build passed 1,472 updates
in three sessions; that is historical evidence for build 2. This is emulator evidence; physical consoles,
packet-loss/jitter and long matches remain unverified. The ending build also
passes two sessions of five settled-state comparisons, 640 total updates with no music underruns.
Some connection attempts time out waiting for the backend ticket before play;
this intermittent connection failure remains unresolved.

## Build and validation

From `default/` under WSL:

```sh
make
make check-logic
make check-network
make check-audio
```

`BARB_NET=0` selects a build without networking. Override `UZENET_DIR` to locate
shared client sources (default `/mnt/c/uzenet-master/custom-firmware`). `make media`
refreshes the original graphics/sound conversion outputs. The normal build
rejects stale gameplay timeline generation before compiling. Platform outputs
are in `default/sfa/`; the shared Uzebox kernel is not modified.

Validated on the final ROM:

- Original-source logic regression suite and 1,536 rollback windows pass.
- All **202,436 decoded samples** from 24 effects match dconvert's independent
  debug output through SFA2's actual ADPCM lookup planes. Compressed producer
  FIFO wrapping, two lanes, replacement and halt are checked.
- **864 linked AVR mixer cases** pass: all 90 ADPCM2 states, saturation, reset,
  empty/full and wrap paths. HSync body is 240 cycles, sync rises at cycle 127,
  and the mixer never touches SPI.
- Boot/display and **35 actual AVR gameplay fixtures** pass. The round-intro
  PWM capture contains non-neutral audio and reports **zero SFX FIFO underruns**.
  Listen to `build/startup-check/round-intro-pwm.wav`.
- **15,768** independent pixel-oracle cases and **1,800** alternating-buffer
  composition sequences pass, including overlap, clipping, removal and facing
  or palette changes without motion.
- SID capture agrees with a second 6502 interpreter for 7,200 interrupts.
  All three full score streams pass two loops each: 394,986 packet comparisons,
  including SPI wrap, temporary SD-busy states and FAT callback re-entry.
  1,000 linked assembly kernel cases cover pulse/saw/triangle synthesis.
- `build/network-validation-summary.json` verifies the current ROM's five
  distinct matching checkpoints across 320 updates, including wrap and joining
  from the title screen.
  Earlier Room reports counted repeated stops at one breakpoint; their
  320-update claim is withdrawn. The harness now requires 64-frame advancement.
  Current ROM audio/gameplay evidence is in
  `build/startup-check/results.json`, `build/sid/` and
  `build/audio-check/three-mixer-checks.json`.
- Production gain bounds are checked by
  `build/audio-check/mix-headroom.json`: all possible production sample triples
  are bounded to 8..245, and 34,560 linked mixer cases verify correct saturation
  under deliberate overdrive. Intermittent pre-match UE_BACKEND failures have
  recurred in sequential-boot emulator tests. The latest test runs both consoles
  during boot; it passes but does not establish the earlier failure's root cause.

Run the AVR smoke test with a CUzeBox debug-API build:

```sh
python tests/check_startup.py --emulator PATH --audio --gameplay --performance --music-cues
```

The local room test is `tests/check_network_room.py --emulator LINUX_PATH`.
It requires a headless/API-enabled Linux CUzeBox and the support helpers named
by `--support` / `--api-tools`; it creates private loopback test identities.

The previous compositor advanced only 56 game ticks in 180 video fields.
The SFA2-style fused compositor and elapsed-field scheduler now meet the 50 Hz
target in emulator tests; `--performance` measures both ticks and completed
presentations during ten seconds of physical movement/attack input. Rendering
never changes the original logic coordinates or its 50 Hz tick rate. Catch-up
after scene loading is bounded to six video fields.

The cropped-view ten-second movement/attack test measured **499 game ticks**,
**47 changed images drawn and 504 unchanged images retained**: nominal 50 Hz
simulation with 55.1 scene evaluations per second. There were zero video deadline
misses or music/effect FIFO underruns. Full music loops are checked in the
native streaming test; live normal/boss/completion cue changes are checked in AVR.
Before unchanged
front images were retained, the no-music compositor swapped 510 times in ten
seconds and the SID prototype swapped 482 times. Swap count is no longer an
FPS measure because unchanged images deliberately remain on screen. These are
measured scenarios, not a worst-case guarantee. See `build/startup-check/results.json`.

**Remaining work:** source input/AI/collision and complete match progression
still need auditing, as do Timer/high-score presentation and physical hardware
timing. The original Amiga version has no music; this C64 music is optional.
SID filters, combined waveforms and chip-accurate envelopes remain unsupported.
The supplied C64 image and backdrop/cue findings are recorded in
[C64 reference notes](c64-reference.md).
Historical Mode 748 notes are in `docs/legacy-mode748-notes.md`.

## Original-source gameplay pass (2026-10-26)

The preserved user-selected `reference/amiga-remake/barbarian.c` is now the
behavioral reference for fighter states. This pass corrects translation errors;
it does not redesign the original game rules.

- 114 original source blocks, including both facing variants of guard clashes,
  now supply the standing, idle, rolling, attack, guard, damage, death, victory,
  turning and sorcerer handlers. Together with the shared walking/jump/crouch
  routines, this covers all 166 fighter-state slots (states 0..82 for A and B).
- Walking attack gates and held-pose/box order now match the original. Mirrored
  walking and backward walking retain their original 17/26-tick boundaries.
- Jumping uses the original 2/13/30/40/45-tick phases. Crouch/rise use ten ticks,
  transition before testing attack, and preserve source-specific A/B behavior.
- Source GOTOs that restart management now execute the selected attack in the
  same pass. Original independent IFs remain ordered, including overlapping
  kick/turn/victory conditions. Sound-counter event order is preserved.
- Round reset is generated from original `InitVariables` in assignment order,
  preserving fields that the source leaves untouched. Start positions are 1/36;
  intro and one-shot end-sound flags follow the source. Six render-only/reset
  variables without modeled runtime fields are listed in the coverage report.
- Reverse roll poses use mirrored roll-2/roll-1 images. The final hit/fall HUD
  markers hold the previous fighter image. The unrelated SDL serpent-expiry
  timers were removed; the original selects that art from reaction poses.

`make check-logic` under WSL passes 2,365,440 cases each for walking, jumping and
crouch/rise against independently translated original statements; 2,642,784
complete ordered-pass comparisons against source-derived animation expectations;
256 round-reset states; and the nominal 50/60 Hz clock checks. Input, AI and
collision portions of the complete-pass expectation still use the frozen port
template, so that test is not a complete-game fidelity claim.

`tests/check_startup.py --emulator PATH --gameplay` passes 64 checks in the
actual AVR build, covering phase boundaries, attack boxes, guard transitions,
damage/KO/decapitation, boss projectiles, round reset, retained serpent flags,
reverse-roll image selection, held reaction images, headbutt mapping, gnome spawning
and twelve head/gnome framebuffer comparisons. Detailed results and the
tested ROM hash are in `build/startup-check/results.json`. These are isolated
state fixtures plus boot/display checks, not a verified complete match or a
sustained frame-rate measurement.

The generated source coverage and timing reports are
`data/source-animation-audit.json` and `data/source-timing-audit.json`. The build
rejects unsupported original-source syntax and incomplete fighter-state
coverage. Regenerate with `make timelines`; generated includes should not be
edited directly. The original source copy and its provenance hash are unchanged.

**Remaining fidelity work:** audit the input/AI and collision passes and full
match progression against the original. Boss hit boundaries, eight solo round
transitions and both ending branches now have targeted source checks, described
in [ending.md](ending.md). Timer/high-score presentation, sustained SPI/render timing, full-match
playtesting remain pending. Complete music playback is implemented and tested
in emulation; physical-hardware verification remains pending. Fighter-state coverage
does not mean all gameplay has been verified.

Headbutt poses 32/33 now select the original headbutt images; only victim
poses 51..54 select the headless corpse. The renderer also submits the severed
head and four-frame gnome walk in original draw order. The original gnome
cleanup and head-kicking logic drives these actors. All stage palettes reserve
the gnome greens and other actor colors. See `docs/amiga-graphics.md`.

Walking now uses presentation-only fractional screen positions. Original game
cells, hitboxes, attacks and rollback remain unchanged; attacks and reactions
snap to the game position. The AVR walk comparison improves from 5.5 to 26
visible position changes per second, with maximum steps reduced from six to
two pixels. See [walking smoothing and its visual offset](walk-smoothing.md).
