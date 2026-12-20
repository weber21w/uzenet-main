## ADPCM music and sampled effects

Build with `NET=1` for the event-driven Uzenet version of `default/Amoebax.uze`.
See [UZENET_PROTOTYPE.md](UZENET_PROTOTYPE.md) for automatic 9600-to-57600 baud setup,
immediate local input, delayed opponent playback and acknowledged garbage.

The default build now uses MegaBomber's hybrid scanline mixer with Title music,
Brave/Final/Classic round music, Round/Warning cues, and the RAW effects.
Music loads from the bundled UZE each round. 2 MiB SPI RAM is required.
See [ADPCM_AUDIO.md](ADPCM_AUDIO.md)
for build options, asset conversion, and validation details.

## Pass 2bc: player-local NEXT refresh + renderer split checkpoint

Hardware pass 2bb reported `PH 05 / LAST 00 / CAND 00 / EX 00`, guard 0, late 1.
The P2/transfer work was still inside the frame and no AI sub-phase ran; the
first missed-boundary observation moved to the render checkpoint. Pass 2bc
removes a large avoidable renderer spike: while the NEXT queue is already on
screen, a one-player pair-index change no longer restores all 72 center cells
and redraws both players. Each player's preview is an opaque 2x8 rectangle, so
the changed side is now replaced directly in 16 VRAM writes. The previous path
used 72 background writes + 32 preview writes (104 total) even when only one
player spawned; simultaneous changes now require 32 preview writes and no center
clear. Full center restoration remains for pause/result/countdown state changes.

The timing build also adds two coarse checkpoints: `PH 08` after board/HUD
rendering and `PH 09` after pending-clear spawn plus center UI. If an overrun
remains, `PH 08` points at board/HUD work, `PH 09` points at center/spawn work,
and the existing outer `PH 05` with both of those clean points at particle draw
or attack-orb compositing. Normal non-timing builds pay no checkpoint cost.

Next hardware check: `make clean && make timing` with
`CPU_TIMING_GUARD_LINES=0`.

## Pass 2bb: deferred gameplay sound edges

Hardware pass 2ba reported `PH 06 / LAST 00 / CAND 00 / EX 00`, guard 0, late 1,
frame 35. The render checkpoint was still on time and no AI marker ran, so the
miss became visible only after foreground sound dispatch. Pass 2bb stops adding
that dispatch cost to the same frame that generated the gameplay sound edge.

`AX_Board::sound_events` already remains set until `AX_SoundProcessFrame()`
consumes it. Active gameplay now consumes the previous tick's events immediately
after input sampling and before P1/P2 work; new events remain queued until the
next tick. This costs no SRAM and adds exactly one 60 Hz tick of latency to board
SFX, while preserving event priority, chain pitch, PCM arbitration, and immediate
menu/pause cues. The final queued event is consumed on result-screen entry.

Hardware timing check:

```sh
cd Amoebax/default
make clean && make timing
```

Keep `CPU_TIMING_GUARD_LINES=0`.

## Pass 2ba: exact-component FIFO peak reduction

Hardware pass 2az still showed a one-frame overrun during a completed one-chain
exact candidate (`PH 03`, `LAST 26`, `EX 01`). Input inspection confirms both
physical ports are sampled at the top of the synchronized frame and P1 gameplay
is applied before the CPU planner, so the already-sampled human action is not
held behind AI work. The remaining goal is to avoid delaying the following poll.

The exact simulator now borrows 90 more bytes of the existing Mode 3 compositor
scratch as a packed x/y FIFO during `AX_MatchStep()`. `AX_AI_FloodSim()` no
longer clears the 15-byte pending-row array for every connected component or
searches circularly through up to 15 rows for each queued cell. This is especially
important for the final no-clear verification generation, which has to visit every
component and was the path implicated by the `EX 01` hardware capture. The FIFO
is transient and adds no persistent AVR SRAM. Component discovery remains
row-major and the connected-cell set is unchanged, so exact planner results and
tie behavior are preserved. A 50,000-board differential run against pass 2az
produced the same target x/rotation hash (`773b9ca8`); the same host workload
fell from about 0.35 s to 0.28 s (about 20%), and the full host plus ASan/UBSan
game tests pass.

# Amoebax Uzebox port - pass 2az

This tree is a playable Uzebox port of Amoebax. Stage artwork is kept out of
AVR flash in a `packrom` dependency stored after the 60 KiB program region of
`Amoebax.uze`. Eight stage themes are currently packed.

## Pass 2az frame-sliced exact cascades

The pass 2ay hardware diagnostic is `PH 03 / LAST 26 / CAND 04 / EX 02`,
`GUARD 00 / LATE 01`, frame 66. The coarse phase 3 checkpoint is P2 gameplay;
`LAST 26` is the stored `AI SCORE` marker and `EX 02` is a completed exact
two-chain. In other words, the sampled one-chain peak was improved, but a real
two-chain still let the monolithic exact evaluator consume more than one 60 Hz
interval before returning to the outer P2 checkpoint.

Pass 2az changes scheduling rather than approximating the AI. A heavy candidate
performs at most one settled cascade generation per video frame. After a clear
and gravity compression, the simulated board is stable, so that boundary is a
natural place to yield. The next frame resumes with the following match search;
a final no-clear search completes scoring. Candidate order, cascade rules,
attack calculation and tie breaking are unchanged.

The exact 90-cell board normally aliases the Mode 3 compositor's temporary RAM
tiles, which the renderer is allowed to overwrite later in the frame. To make a
heavy candidate resumable without permanently consuming another 90 SRAM bytes,
pass 2az packs the clean compacted board to 45 persistent bytes (two 4-bit cells
per byte) between slices and restores it into compositor scratch on the next
frame. Six saved column heights plus attack and chain state bring the persistent
increase to 55 bytes.

A 20,000-board deterministic stable-board differential against pass 2ay produced
identical target x/rotation decisions. The full host suite and ASan/UBSan gameplay
checks pass. The normal picture remains 240x208 and the timing build still uses
zero guard lines.

Hardware timing check:

```sh
cd Amoebax/default
make clean && make timing
```

Keep `CPU_TIMING_GUARD_LINES=0`.




## Pass 2ay exact-cascade pair seeding

Pass 2ax hardware still caught `PH 03 / LAST 26 / CAND 03 / EX 01` at guard 0.
Phase 3 is the P2 gameplay checkpoint and decimal phase 26 is `AI SCORE`; extra
1 is a completed one-chain exact simulation. That means this sample crossed
VSync inside the CPU-board work itself, before the renderer or sound phase.

Pass 2ay removes more work from exactly that path without shortening the 208-line
picture or adding persistent SRAM. Since the live board is fully resolved while a
pair is falling, the first clear caused by a candidate must contain one of the
two newly placed cells. The exact simulator therefore floods only those two seed
components on cascade step zero instead of visiting every unrelated component.
Subsequent chain steps still search the resolved board normally.

The exact flood also marks a clearing component in-place as soon as its fourth
cell proves it is large enough, eliminating the old per-component 12-byte group
mask clear and the later board scan used only to transfer that mask into clear
flags. Finally, clear removal and hard-garbage normalization are folded into the
gravity compression walk, removing another occupied-board pass.

This cleanup exposed a separate setup-scoring typo: `AX_AI_OverlayFlood()` writes
its visited component to `ax_work_bits`, but the same-color pair test had been
reading stale `ax_work_group_bits`. Pass 2ay checks the correct mask. Against a
pass-2ax baseline with that typo corrected, 10,000 deterministic stable boards
selected identical target columns/rotations; versus the uncorrected pass 2ax,
100 of 10,000 decisions changed because the stale-mask bug is now fixed. A
200,000-board host planner benchmark improved from roughly 1.06 s to 0.86 s
(~19%). Full host tests and ASan/UBSan checks pass.

Hardware timing check:

```sh
cd Amoebax/default
make clean && make timing
```

Keep `CPU_TIMING_GUARD_LINES=0`.


## Pass 2ax exact-cascade empty-row pruning

Hardware `make timing` reported `PH 07 / LAST 26 / CAND 01 / EX 01` at guard 0.
`PH 07` is the frame-end checkpoint and decimal `LAST 26` is `AI SCORE`;
`EX 01` means the exact simulator had just completed a one-chain candidate.
Because the render and sound checkpoints had both still passed, this was a
narrow whole-frame miss caused by the heavy candidate consuming the remaining
margin, not a new renderer or sound spike.

Pass 2ax keeps the planner policy and full 240x208 raster unchanged, but removes
work the exact simulator was doing on cells known to be empty.  The simulator
already carries exact six-column heights before every cascade step, so it now:

- starts the row-major clear search at the tallest occupied row instead of row 0;
- applies clear marks, adjacent-garbage processing and clear removal only from
  that row downward; and
- compresses each column only across its previous occupied span instead of all
  15 rows.

The original row-major component order is intentionally preserved, so tie
behavior and AI decisions do not change. A 5,000-board stable-board differential
against pass 2aw selected the same target column/rotation in every case. Full
host tests and ASan/UBSan gameplay/sound tests pass. No persistent SRAM is added.

The next hardware check is `make timing` at guard 0.

## Pass 2av player-resolver timing + PCM priority

Hardware `make timing` profiling reached VSync at `PH 02` (P1 GAME) with
`LAST 00`, proving that the remaining sampled overrun was on the human board and
not caused by CPU planning. The gameplay clear detector still used the older
SRAM-saving connected-component flood that repeatedly rescanned all 90 board
cells while a group grew. Pass 2av replaces it with the same six-bit-row queue
idea already proven in the optimized CPU simulator: each connected cell is
processed once, and the 15-byte pending-row workspace is shared between gameplay
and AI, so persistent SRAM does not increase.

The clear-application frame is split as well. Removing the flashed cells,
updating score/garbage/attack state and the first full gravity pass no longer all
happen in one 60 Hz interval. `AX_PHASE_GRAVITY_START` defers only
`AX_StartGravity()` to the following resolver tick; gravity behavior and attack
transfer semantics are otherwise unchanged. The full 240x208 raster remains the
release default.

PCM channel 5 now has cross-frame priority. One packed state byte enforces
`score > garbage impact > pair stick/bloop`; higher-priority cues may pre-empt
lower ones, lower cues cannot restart channel 5 over a score, and equal-priority
score cues can retrigger for later chain steps. The hold times correspond to the
nominal 8 kHz one-shot asset durations. LAND/CLEAR noise and SEND/COUNTER tonal
cues remain on their existing non-PCM channels.

For hardware timing verification, use `make timing`; a normal `make` omits the
profiler.


## Pass 2ar peak scheduling

Hardware timing showed the remaining 208-line miss at `CAND 24 / AI DROP`: the
search had just completed and the CPU immediately steered/dropped in the same
frame. Pass 2ar keeps the Pass 2aq evaluator and decisions, but separates those
loads. A frame that completes planning only advances the normal fall timer;
steering begins on the following frame. Planning also yields whenever the CPU
pair is one tick from a half-cell transition or is in LAND, so exact/cheap
candidate work cannot coincide with the expensive active-footprint redraw.

Mode 3 `RestoreBackground()` is also now demand-driven. The orb is the only
manual sprite-compositor user, so ordinary frames skip the restore call; one
real restore at renderer initialization activates the 15-user-tile boundary.
The full 240x208 raster and guard=0 remain the default.


## Pass 2aq exact-simulator peak reduction

Hardware timing in pass 2ap caught the real missed frame at `P2 GAME` with the
last AI marker at `AI SCORE`, candidate 3, chain depth 1.  `AI SCORE` itself is
small; that marker means the frame had just completed a full clear/cascade
simulation.  The remaining peak was in the exact simulator.

Pass 2aq keeps the pass 2al decision policy and full 240x208 picture, but changes
how clear-producing candidates are evaluated:

- the exact connected-component flood no longer repeatedly rescans all 90 board
  cells while a group grows.  It uses fifteen six-bit pending-row masks, so each
  connected cell is processed once and no cell-index divide/modulo is needed;
- the final post-cascade 90-cell height scan is gone.  Gravity compression counts
  each column's final height while it is already walking those cells;
- a cheap candidate that is discovered to produce a clear is marked pending and
  its exact cascade is deferred to the following video frame.  Therefore a frame
  can contain two cheap setup candidates or one exact cascade, never a cheap
  candidate followed by an exact cascade spike;
- all 24 placements and the scoring policy are otherwise unchanged.  A 500-board
  host comparison against pass 2ap selected identical target x/rotation for every
  board.  The same synchronous planning benchmark ran about 2.1x faster on the
  host after these simulator changes.

`CPU_TIMING_DIAG=1` remains enabled so hardware can verify that the full 208-line
build no longer crosses a VSync boundary in `P2 GAME`.

## Pass 2ap CPU peak-time reduction and timing diagnostic

The default picture is restored to 240x208. Rather than permanently deleting
eight scanlines, this pass uses the kernel's dynamic `SetRenderingParameters()`
API only as a profiling guard. `CPU_TIMING_DIAG=1` and
`CPU_TIMING_GUARD_LINES=0` are the defaults, so a normal `make` renders all 208
lines and freezes on the first missed foreground-frame deadline.

The profiler remains disarmed during startup/title/countdown and arms only on an
active gameplay loop after `WaitVsync(1)` has synchronized the loop to a real
frame edge. Coarse input/game/render/sound boundaries read `GetVsyncCounter()`.
AI sub-phases now only store a lightweight `LAST` marker instead of reading the
counter themselves; this avoids making the diagnostic responsible for the very
overrun it is trying to find. If a coarse boundary crosses the deadline, the
fault screen shows that boundary plus the last AI phase/candidate/extra value.

To measure the missing margin without making a permanent video change, rebuild
with `CPU_TIMING_GUARD_LINES=2`, then 4/6/8 if necessary. The runtime call
centers the reduced raster while preserving the 30x26 VRAM and all gameplay
coordinates. Once the first phase that overruns at guard 0 is known, the goal is
to split or bound that specific operation and return to guard 0/full 208 lines.
`CPU_TIMING_DIAG=0` removes the profiler for a normal release-style build.


### Pass 2ap planner hot-path optimization

The first full-height timing run crossed VSync at `PHASE RENDER`. That means the
work before rendering had consumed almost the entire frame; it does not by itself
make the renderer the root cause. Inspection of the Pass 2al planner found that
its supposedly cheap setup flood repeatedly rescanned all 90 board cells until a
small component stopped growing.

Pass 2ap replaces that path with a four-entry packed `(x,y)` queue. Setup scoring
only needs exact component sizes 1, 2 and 3 versus "4 or more", so the flood visits
at most the three setup cells and returns immediately when a fourth cell proves
that exact cascade simulation is required. This adds no persistent SRAM. The
normal two-cheap-candidates-per-frame schedule remains unchanged, and full board
copy/cascade simulation is still paid only for candidates that actually clear.

`AI_PLAN_PER_FRAME=1` is still exposed in the Makefile for a hardware A/B if a
rare exact-cascade frame remains too expensive.

## Pass 2al smooth chain-building CPU

Pass 2ak's full resolved-position CPU successfully built chains, but three full
6x15 cascade simulations per frame caused visible gameplay hitching and its
anti-nuisance bias could make it preserve a setup until it topped out.

Pass 2al uses a bounded hybrid planner. It still checks all 24 column/rotation
placements, but ordinary setup moves use only local overlay floods plus a cheap
height/roughness score. The expensive scratch-board gravity/clear/cascade
simulation runs only for a candidate that actually creates a 4+ group, and no
video frame may perform more than one such full simulation. Up to two cheap
candidates can be processed in a frame, so typical planning finishes in about
12 frames and difficult boards remain bounded.

Planning is incremental from the first CPU pair as well; match initialization no
longer performs a synchronous 24-candidate planning burst.

The scoring now has a release threshold. The CPU still avoids an unnecessary
one-chain on a low safe board, but once the spawn column/overall stack reaches a
moderate height or garbage is incoming it strongly prefers clearing. This keeps
chain construction from turning into suicidal hoarding. Spawn-column height,
maximum height and surface roughness carry stronger nonlinear penalties, while
2+ chains remain the preferred offensive result.

The host regressions include an eight-seed unattended survival sweep requiring
at least 55 pairs per seed. In a broader 100-seed/20,000-frame harness, Pass 2al
self-topped on 2 seeds versus 74 for Pass 2ak; the minimum surviving run reached
82 pairs. Host runtime for the same harness also fell by roughly 4x. These are
behavior/performance indicators, not AVR cycle measurements.

## Pass 2aj hardware RAM-tile fix retained

The Pass 2aj hardware A/B test isolated the background corruption to short AVR
`memset()` clears used by the resolver/workspace. The production code retains
explicit noinline volatile byte clears for those small 12/15-byte buffers and
for the AI flood masks. The custom UzeVBP timing assembly also retains its
correct `r0` clobber declaration. The diagnostic RAM-tile checkers and unsafe
`SAFE_CLEAR=0` path remain removed.

## SD-backed stage backgrounds

`Assets/backgrounds.png` is the sole stage-art source and contains eight stacked
240x208 backgrounds. The previous separately generated `background4.png`..`background6.png`
variations have been removed. The asset build performs these stages:

1. `tools/prepare_sd_backgrounds.py` collects the eight screens and builds a compact 15-tile dictionary plus
   30x26 tile map for each theme. Only the outer border, center pillar and top/
   bottom rows participate in dictionary fitting because the two gameplay wells
   are overwritten before the first displayed match frame.
2. Uzebox `gconvert` converts the generated 8x8 PNG tile atlases to native
   BBGGGRRR tile bytes.
3. `tools/pack_sd_data.py` packs all eight tile banks and maps into
   `data/amoebax_sd.bin`.
4. `gameinfo.properties` declares `dependency=../data/amoebax_sd.bin`, so
   `packrom` appends that container to the generated UZE image.

The dependency container starts with an `AXSD` directory, so later music,
levels, portraits, etc. can be appended as additional typed entries instead of
inventing another sidecar format.

At runtime Petit FatFs opens `AMOEBAX.UZE`, seeks to byte 61952 (512-byte UZE
header + padded 60 KiB program region), reads the selected background's pixel
bank into reserved Mode 3 user RAM tiles, then reads its 30x26 map directly into
linear `vram[]`. Tile pixels are transferred in one 960-byte `pf_read()` and the
map in one 780-byte `pf_read()`; the packed map already contains the final raw
VRAM blank index, so no runtime map conversion is required.

## Mode 3 RAM-tile split

The build uses:

- `RAM_TILES_COUNT=24`
- first 15 RAM tiles: persistent SD-loaded background `user_ram_tiles`
- final 9 RAM tiles: sprite compositor workspace
- `MAX_SPRITES=0`, `SPRITES_AUTO_PROCESS=0`, `SPRITES_VSYNC_PROCESS=0`: no persistent Mode 3 sprite array is allocated or processed at VSync

`SetUserRamTilesCount(15)` reserves the background pixels. The renderer calls
`RestoreBackground()` at the start of a rendered frame and manually submits the
attack orb with four `BlitSprite()` calls only while an orb is visible.
Each 16x16 attack metasprite is free to move at arbitrary pixel X/Y coordinates
and can overlap a 3x3 background-tile footprint. P1 is rendered on even video
frames and P2 on odd video frames, so only one such footprint reaches the Mode 3
sprite compositor in a frame and nine compositor tiles cover the worst case.

## Stage geometry

The supplied backgrounds are used at their native 30x26-tile layout. Each well
remains the original Amoebax width of six 16x16 cells:

- tile x 0: left border
- tile x 1..12: player 1 well
- tile x 13..16: center/preview column
- tile x 17..28: player 2 well
- tile x 29: right border

The old procedural ROM-resident stage background tiles were removed.


## Clear particles and score/garbage PCM

Colored amoebas now burst into their four existing 8x8 quadrant tiles at the
end of the clear flash. The particle motion follows BlockAttack's bounded Q4
ballistic model (random outward velocity, upward launch, gravity) and draws as
Mode 3 tile overlays. This uses no additional hardware sprites or RAM tiles;
the 9 compositor tiles remain available to the shared 16x16 attack-orb metasprite.
The particle pool is fixed at 16 chunks.

The score PCM uses chain depth only and advances two note numbers per cascade:
23, 25, 27, 29, ... . Incoming small-stone PCM is raised when the staged
garbage wave actually stops falling, not when it first appears in hidden row 0.

## Pass 2l CPU/HUD/highlight changes

- The CPU planner now keeps only `top[6]` and `height[6]` on the planning stack.
  Floor/upper coordinates, height deltas, and max-height penalties are recomputed
  per candidate. This removes 48 bytes of peak planner stack without changing
  its scoring or target decisions. Mouse/joypad input is not involved in the
  single-player CPU path.
- The top row displays only each player's garbage icon/`Xnn` counter. The score
  renderer and its two 32-bit caches were removed; gameplay score accounting is
  unchanged.
- The main/planetary falling amoeba is highlighted on even frames and normal on
  odd frames while controllable, while the satellite remains unhighlighted.
  The cadence continues through half-step stretch poses; LAND keeps the explicit
  squash/rebound sequence.


## Pass 2u diagnostic compositor / AI rollback diagnostic

- The CPU planner is restored byte-for-byte to the Pass 2o version. The later
  nonlinear high-column penalty and rotating exact-tie rank are removed; those
  changes caused the visible left/right placement bias without improving play.
- A 200,000-plan randomized ASan/UBSan stress run plus the full host game test
  found no AI bounds violation. This does not prove an AVR assembly/global-memory
  issue impossible, but it makes the recent AI policy a poor explanation for the
  deterministic first-lock background damage.
- Mode 3 automatic sprite processing is disabled completely. Ordinary falling,
  landing and first-lock frames now make zero sprite-compositor blits. The attack
  orb is the only user of the compositor and is submitted manually with
  `BlitSprite()` after a per-render `RestoreBackground()`. P1 remains even-frame
  and P2 odd-frame multiplexed, preserving the 15 user + 9 compositor tile split.
- The planetary/pivot highlight returns to its older four-frames-on / four-frames-
  off staccato cadence, but the cadence now continues through STRETCH instead of
  pausing until the pair returns to its normal pose. LAND still uses the double
  squash/rebound sequence.

## Pass 2s first-lock/AI/blink diagnostic changes

- `SetUserRamTilesCount(15)` is again treated strictly as one-time Mode 3
  configuration in `AX_RenderInit()`; the redundant per-frame/per-load writes
  from pass 2r were removed.
- `MAX_SPRITES` is restored from 4 to 8 while Amoebax still touches only sprite
  slots 0..3. With `RT_ALIGNED=0`, Mode 3 places the sprite records immediately
  before `ram_tiles`; retaining the historical four unused records restores the
  older RAM-tile boundary for hardware diagnosis at a cost of 16 SRAM bytes.
  The 15-background/9-compositor RAM-tile split is unchanged.
- A first-lock regression now soft-drops both players through their first real
  settle/spawn cycle, snapshots all 960 protected background bytes, and places
  sentinels in sprite slots 4..7. The host application leaves both untouched.
- The planetary/pivot amoeba now alternates every video frame continuously
  through normal and stretch falling poses rather than blinking briefly and
  pausing during half-steps.
- The CPU planner adds a steep high-column penalty and rotates exact-score tie
  preference across the width, removing the deterministic left-edge scan-order
  bias without overriding tactical scores.

## Pass 2r preview/RAM-tile integrity changes

- P1/P2 next-pair previews now start at tile y=1 instead of y=3, moving the
  upper pair two tiles upward. Second-next previews now start at y=5 instead of
  y=8, moving the lower pair three tiles upward.
- Center artwork restoration now covers rows 1..18. The cache is nibble-packed
  because a freshly loaded center cell has only 16 possible raw values (15 user
  RAM tile IDs plus ROM blank), so the expanded cache uses 36 bytes instead of
  the previous 64.
- Particle previous-cell and lifetime state is packed into one 16-bit field,
  saving one byte per particle while retaining all 16 particles. Together with
  the center-cache packing this reclaimed 44 bytes of static SRAM versus pass 2q.
- A host stress regression snapshots all 960 bytes of protected background tile
  pixels, runs queue/pause/orb rendering, and verifies the application renderer
  leaves those bytes unchanged.

## Pass 2p landing/orb/RAM-tile changes

- A supported falling pair now renders the landing as an eight-frame double
  bounce: 2 frames squished, 2 normal, 2 squished, 2 normal, then locks. The
  existing LAND state/timer carries the sequence, so no new gameplay-state RAM
  is required.
- Attack-orb rendering is video-frame multiplexed: P1 uses even frames and P2
  odd frames. Both route/state machines still advance every tick, so the visual
  multiplexing does not double attack travel time.
- The two orb sprite groups are replaced by one shared four-sprite group. A
  freely positioned 16x16 metasprite touches at most a 3x3 background-tile
  footprint, reducing required sprite-compositor RAM tiles from 18 to 9.
- `RAM_TILES_COUNT` remains 24, reallocating the reclaimed nine tiles to the SD
  background dictionary: 15 protected background tiles + 9 compositor tiles.
  All eight bundled backgrounds and the AXSD dependency were regenerated with
  the 15-tile dictionaries.

## Pass 2o input/build consistency

- Title, pause, and result controls accept input from either physical controller
  port. This includes SNES mice translated by the existing UzeVBP-timed reader.
- In single-player, P1 gameplay accepts the OR of both ports so a joypad or
  mouse may be plugged into either port. Local versus still routes port 1 to P1
  and port 2 to P2 independently.
- The PCM asset regression test now matches Pass 2n's intentional move-sample
  policy: `move.raw` and `move-8khz.raw` are validated as archived source assets,
  but generated `move_pcm.c/.h` files are neither required nor linked.

## Pass 2n CPU/preview/audio changes

- CPU steering now moves through a rotation-safe column before applying the
  planned rotation, avoiding rotation-first wall-kick loops that could trap the
  CPU against a side wall.
- The center queue is player-local: P1 uses the left half and P2 the right half,
  with each player's next pair above its second-next pair. This stays correct
  when one board is resolving while the other has already advanced its queue.
- Move/rotation PCM playback is disabled. The original `move.raw` and
  `move-8khz.raw` assets remain archived under `Assets/`, but no generated
  `move_pcm.c/.h` is required or linked.

## Build

From `default/`:

```sh
make clean && make
```

The normal build expects the Uzebox `gconvert` and `packrom` executables in the
usual `bin/` directory. `tests/run_host_tests.sh` uses a small development-only
converter shim because the ChatGPT build environment does not contain the
Uzebox host tools; the release Makefile still uses real `gconvert`.

`Amoebax.uze` should remain on the SD-card root with its normal name because the
game opens its own packed image to read dependency data. The compile-time
`AX_SD_ROM_FILENAME` define can be changed if a different filename is desired.

If the SD card, UZE file, or dependency cannot be read, the game remains
playable with a blank stage background rather than dereferencing invalid data.


## Pass 1q runtime optimization

Pass 1q keeps the pass 1p graphics/SD format unchanged and focuses on CPU time.
Gravity no longer scans the whole board once to detect floating pieces and then
again to move them. Clear detection is seeded by changed columns, and the CPU AI
uses a precomputed component map plus local neighbour inspection rather than
flood-filling for every candidate placement. Garbage shuffling also avoids
32-bit modulo/multiply-heavy hashing in its per-cell loop.

## Pass 1t runtime optimization

Pass 1t keeps the pass 1s graphics, SD bundle, 16 protected background RAM
 tiles and eight sprite-compositor RAM tiles unchanged. It concentrates on the
 remaining resolver/render hot paths while preserving frame-visible behavior:

- gravity now carries a six-bit active-column mask. Only columns that can still
  contain a hole are visited, and the bottom-up move loop stops re-testing the
  cell below every piece;
- clear detection keeps exact six-bit row seeds for colored cells that actually
  locked or moved. The resolver no longer scans all 15 cells of every changed
  column before starting its group floods;
- board mutations maintain renderer dirty-row masks including color-connection
  neighbours. A settled-board revision now redraws only those logical cells;
  full 6x12 scans are retained for animation-token transitions where many cells
  can change appearance without a board mutation;
- cells leaving the previous gravity movement mask are explicitly dirtied when
  the next movement mask is installed, preventing stale stretch graphics while
  another column continues falling;
- five-digit score formatting no longer performs five 32-bit /10 and %10
  operations. The HUD tracks score modulo 100000 incrementally and emits decimal
  digits with subtraction-only conversion;
- clear attack calculation cancels the common factor of ten in score/70, turning
  the 32-bit divide-by-70 into a 16-bit divide-by-7 with identical results;
- garbage hard-block row position computes pending_garbage % 6 once per incoming
  wave instead of once per staged garbage cell;
- the obsolete `genre=1` property was removed because the project's packrom
  reports it as an unknown option.

A 12,000-frame deterministic host differential covering single-player, local
versus, gravity, clears, previews, sprites and SD backgrounds produced identical
semantic game state and VRAM/sprite output versus pass 1s. A focused host
renderer benchmark that repeatedly changes one settled cell improved from about
0.17 s to roughly 0.03-0.05 s for one million update/render iterations. These
are host timings rather than AVR cycle measurements.

## UART / UzeNet foundation (pass 1v)

- Kernel UART+PCM mode enabled (`UART=2`) with 32-byte RX / 8-byte TX buffers.
- RX ring buffer: 32 bytes.
- TX ring buffer: 8 bytes.
- USART0 starts at 9600 baud for ESP8266 setup and can be switched to 115200 baud with `AX_UartSet115200()`.
- Both rates use USART double-speed mode at the Uzebox 28.63636 MHz clock.
- No UzeNet protocol/game networking is enabled yet; this pass only establishes the UART transport foundation.


## Pass 1z optimization notes
- Added a resolve-row bitmap so seeded clear searches skip untouched rows.
- Removed redundant resolver clear-mask resets and reused the flood bitset for hard-garbage de-duplication.
- AI component labeling no longer clears a 90-byte ID table that is fully overwritten for all readable entries.
- Pair lock and incoming-garbage staging batch render-revision updates.
- Renderer reads valid clear/gravity row masks directly in hot connection/visual-key paths.
- Removed the unused main-loop player-2 shadow joypad value.
- The CPU AI frame-step API no longer passes an unused 32-bit seed on every falling frame.
- Sound processing and attack-orb rendering now have no-event fast exits for the overwhelmingly common idle case.

### PCM score sound (pass 2d)
- `Assets/score1.raw` is retained for later use.
- `Assets/score1-8khz.raw` is converted at build time to signed Uzebox PCM in `data/score1_pcm.c`.
- The converter appends two silent bytes for the non-looping PCM tail.
- Sound channel 5 is enabled and the PCM is patch type 2.
- Clears use `TriggerNote(4, ...)` so one PCM sample is pitch/speed shifted by chain depth.
- Chain 1 starts at MIDI note 23 (about 7.9 kHz playback for the 8 kHz source), then rises 1 semitone per chain (chain 8 is +7).


### Pass 2j visual FX
- Clear-particle tile chunks are constrained only by the left/right screen edges; they may cross the center, HUD, and opposite well, fly above the screen, and fall off the bottom. Their raw underlying VRAM tile is saved/restored in reverse draw order.
- Attack orbs now launch from the center of the flashing colored cells that generated the score rather than from the score HUD. Flights use a 32-step parabolic arc with a 32-pixel midpoint lift; counter-send leg two bows downward from HUD counter to HUD counter.


## Pass 2v continuous RAM-tile diagnostic
The Pass 2u hardware capture reported only protected tile 7 changed and first noticed it at GAME. That did **not** prove `AX_MatchStep()` was the writer: the old detector was armed only around landing and interrupts continue to execute while foreground C runs.

Pass 2v therefore snapshots the exact 64 bytes of protected RAM tile 7 immediately after the SD background is loaded and monitors it from that point onward, including the entire countdown. Checks run at START, loop TOP, INPUT, P1, P2, XFER, REND, SOUND, and VSYNC boundaries. P1/P2 are checkpoints inside `AX_MatchStep()`, so the test directly separates the human-board step from the CPU/P2-board step before attack transfer. The first mismatch freezes without repairing the tile and reports:

- stage and front-end state (TITLE / COUNT / GAME)
- tile number
- first and last changed byte offsets within the 64-byte tile
- number of changed bytes
- original and new value of the first changed byte in hexadecimal
- low two decimal digits of the gameplay frame

This is intentionally a hardware-diagnostic build. Once the writer is identified, remove `-DAX_RAMTILE_DIAG=1`. For a decisive audio A/B, `make SOUND=0` now sets `SOUND_CHANNEL_5_ENABLE=0` as well as disabling the Amoebax sound layer.

## Pass 2v CPU correction / bounds guards
The optimized AI had two separate edge-bias mechanisms: column 3 was penalized even when the well was nearly empty, and exact score ties inherited candidate scan order. Column 3 now receives extra penalty only near the hidden/loss rows. Exact ties use post-placement surface roughness (including both well boundaries) and then distance from the well center, without overriding a genuinely better tactical score. An empty well now chooses a centered horizontal placement instead of an outside column. Internal settled-cell writes and the final LAND-to-lock transition are also explicitly bounds checked. Host tests plus a 200,000-plan ASan/UBSan randomized stress run are clean.


## Pass 2x hardware diagnostic
Default AVR builds use `JIGGLE=0` to keep the eight-frame LAND delay while disabling the double landing redraw. Use `make clean && make JIGGLE=1` to restore it. Use `make clean && make CPU=0` to freeze P2 for a CPU-isolation test. Fault stages `PLAN`, `STEER`, and `DROP` subdivide the former `P2` interval.


## Pass 2x SRAM diagnostic options

The default Makefile intentionally disables only the clear-particle burst for
the current hardware memory test.  This removes its 160-byte state array but
does not disable the alternating attack orb or its source-position tracking.
Use `PARTICLES=1` to restore the burst.  `STACK_DIAG=1` watermarks unused SRAM
and watches protected background tile 7 only from the shallow main-loop
boundary; it no longer inserts diagnostic calls into gameplay/AI call chains.


## Pass 2aa diagnostic change
The stack watermark is now checked at every VIDEO_DIAG boundary before RAM/VRAM signatures. This closes the Pass 2z race where a deep `AX_MatchStep()` stack excursion could corrupt `.bss`, then freeze as `RAM PIXELS` before the next top-of-frame stack check ran. If the same failure is stack collision, hardware should now report `STACK LOW` on that frame.


## Pass 2ah compact tile-8 trace
The Pass 2ab all-tile/all-VRAM exact-reference diagnostic exceeded AVR flash. Pass 2ah keeps only physical RAM tile 8 exact bytes/signature for all eight themes, plus INPUT/GAME/REND/VSYNC stage, game TRACE, and Mode 3 U/F/T allocator values. This removes roughly 8 KiB of diagnostic flash data while preserving the hardware information needed to identify the writer.


## Pass 2aj resolver-clear / AVR ABI diagnostic

- The Pass 2ah hardware trace showed physical RAM tile 8 changing at offsets `17 1A 1E 1F 22 23 33 3E` (hex), with seven of eight changed bytes becoming zero. The first six offsets are exactly the non-zero bytes in the 15-byte range `0x17..0x25`, matching the size of the resolver row arrays.
- Replaces the resolver/spawn and shared flood-workspace 12/15-byte `memset()` calls with noinline volatile byte clears. This prevents AVR-GCC from folding those short clears back into the libc/builtin `memset` path while preserving semantics.
- Applies the same small-clear strategy to the AI workspace so CPU planning uses the same safe primitive style.
- Corrects the custom UzeVBP delay inline assembly to declare `r0` as clobbered by its two `lpm` instructions. The emitted delay remains exactly two `lpm` operations; only the compiler-visible ABI description changes.
- Retains Pass 2ah's lightweight physical RAM-tile-8 checker so hardware will freeze immediately if the corruption remains.

## Pass 2aj production cleanup

- Hardware A/B testing confirmed the background corruption is triggered by the AVR `memset()` path used for short 12/15-byte resolver/workspace clears. The explicit volatile-store clear runs without corruption; changing only those clears back to `memset()` reproduces the same physical RAM-tile-8 byte pattern.
- The explicit small-clear implementation is now unconditional; the unsafe `SAFE_CLEAR=0` fallback has been removed.
- Keeps the corrected `r0` clobber declaration in the UzeVBP timing inline assembly.
- Removes the RAM-pixel/video diagnostic from the production build and defaults clear particles back on.
- `AX_STACK_DIAG=0` and `AX_VIDEO_DIAG=0` are fixed production settings in the Makefile.



## Pass 2as budget cleanup

Normal `make` now compiles out the CPU timing profiler. Use `make timing` (or
`make CPU_TIMING_DIAG=1`) for hardware timing work. The timing screen was also
compressed to numeric phase IDs so the diagnostic build does not carry a large
phase-name string table. No AI scoring, 208-line rendering, particles, sound, or
15+9 RAM-tile allocation was removed.


## Pass 2at timing-build fix

- Fixes the compact CPU timing diagnostic prototype in `amoebax_render.h` to match `main.c` and `amoebax_render.c`.
- `make timing` now compiles the timing-only call site correctly; release gameplay code is unchanged.
- Host tests now compile `main.c` with `AX_CPU_TIMING_DIAG=1` so this interface mismatch is caught automatically.

### Pass 2av — Columns-derived adaptive CPU/budget pass
- Single-player CPU now uses levels **1–9**, starting at level 5. Level 5 maps to the old level-3 reaction cadence and strategy weights.
- After a single-player result, a player win raises the next CPU level by one; a player loss lowers it by one; draws leave it unchanged. Levels clamp to 1–9.
- Added AVR linker `--relax`, borrowed from Columns' build, to recover flash without slowing the hot planner/renderer.
- On AVR the 90-byte AI simulation board now reuses Mode 3 compositor RAM tiles 15+ after previous temporary sprite references are restored, reclaiming 90 bytes of static SRAM.
- Removed the redundant six-byte AI height cache; heights are the complement of the already-cached top row.


### Pass 2aw — scratch workspace + P1-priority scheduling
- AI decisions/scoring and the 1–9 adaptive ladder are unchanged from Pass 2av.
- On AVR the shared 12+12+15-byte flood workspaces now live immediately after the 90-byte AI simulation board in Mode 3 compositor RAM-tile scratch. This reclaims another 39 bytes of static SRAM without reducing the 15 persistent background RAM tiles or nine temporary compositor tiles.
- Host builds retain normal backing arrays for sanitizers/tests.
- P1 gets targeted frame-time priority only on expensive resolver ticks: clear-apply, gravity-start and active gravity/search frames pause AI candidate work; the garbage/spawn transition caps it at one candidate. Ordinary falling/movement frames retain two candidates, avoiding the cadence regression of a blanket one-candidate policy.

### Pass 2bd attack-orb render peak

- Attack flight state, duration, routing, and animation cadence are unchanged.
- The displayed 16x16 orb is snapped to the nearest 8-pixel tile boundary.
- On AVR a dedicated aligned compositor path reduces a fully visible orb from
  a worst-case 3x3 / nine-background-tile footprint and sixteen sprite-part
  operations to four background copies and four sprite-part operations.
- No persistent SRAM was added; the Mode 3 scratch allocation remains 15 user
  RAM tiles plus nine transient compositor/AI tiles.
- Timing builds add render-tail checkpoints 10 (particles complete) and 11
  (attack orb complete).


