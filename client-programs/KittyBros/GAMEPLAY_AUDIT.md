# NTSC gameplay and rendering audit

Target: original NTSC NES/Famicom, with PAL, V2, KT and CLS options disabled.
Audited 2026-10-08, updated 2026-10-26 against `disassembly/fc_mb-main`. This is a source audit;
there has not been a synchronized NES/Uzebox emulator comparison.

## Confirmed gameplay differences

| Priority | Area | KittyBros behavior | Reference and consequence |
| --- | --- | --- | --- |
| High | Actor geometry | Physics uses an 8x16 body and one support point at x+4. Entity contact now uses reference extents and wraps across the boundary. | `src/obj/actor/misc.s` samples ceiling at actor y-15 and floor at y+8; `src/obj/collision.s` and `data/platform_edges.s` provide additional geometry/edge rules. The current body stores a top-left coordinate; its center can be mapped to the reference anchor, but its head-to-floor span still differs. Changing art alone will not fix head bumps and edge falls. |
| High | Horizontal movement | `moveCat` uses a custom three-stage cadence; `updateEnemies` now has NTSC species-specific base periods and top cadence for the last rat/dog, but still allows at most one horizontal pixel per action. | `data/actor/motion_props.s`, `src/obj/motion.s` and `src/obj/scenery.s` use step/timer/acceleration triples. Base periods are 3/2/3 frames for shellcreeper/sidestepper/fighterfly. Higher tiers include nonzero acceleration entries applied during particular state transitions. Full action/timer semantics and later-phase tier selection remain to implement. |
| High | Actor capacity | Four slots are shared by enemies and reward tokens. A token can prevent another enemy from spawning. | `src/obj/actor/init_check.s` bypasses the normal moving-actor limit in original phase 2. Five enemies are scheduled there. The reference also distinguishes moving counts and other actor states/slots. Current capacity cannot reproduce every phase. |
| Medium | Kick and phase completion | `kick` now scores once and starts the reference motion program, falling through platforms and then splashing. Earlier defeats become tokens after the splash. Last kick freezes normal player movement, suppresses tokens, and waits for defeat animations before the existing 120-frame intermission. | `src/obj/player.s:actor_kick`, `actor_kill`, `actor_die_splash_end`, and `src/obj/actor/proc.s` provide the reference. The 25 motion pairs and fall/splash anchors match source data. Splash duration is provisionally 15 frames; token entrance motion, coin disappearance and full music/intermission timing are still adaptations. |
| High | Fireballs | `updateEnvironment` uses fixed 2480/3100-frame initial delays, 620-frame retry delays, simple straight/bouncing movement, and fixed lifetimes. Camping uses a vertical band. | `src/obj/fireball.s` uses a 62-frame debounce tick, actual platform IDs, a 240-frame normal camping threshold, phase-dependent delay tables, movement states and scenery reactions. `data/actor/fireball_misc.s` supplies the delay tables. Both fireballs exist, but their behavior is approximate. |
| High | Enemy vertical motion and recovery | Ordinary enemies use generic q4 gravity; a bump sets vy=-28. Recovery is the sum of animation dwell values, decremented only while grounded. Hopping uses a partial fall program and a fixed eight-frame rest. | `src/obj/motion.s`, `data/actor/motion_props.s` and `data/actor/ani_scripts.s` couple motion, timers, animation transitions and recovery. Correct ascent samples and dwell sums do not prove correct landing/recovery frames. |
| Medium | Death and respawn | A generic 60-frame death arc leads immediately to a fixed top platform; leaving it grants 60 frames of invulnerability. | `src/obj/player.s:player_kill` initializes a 64-frame timer, uses a death program, splash and respawn-platform states. These change when a player rejoins and where the player can move. |
| Medium | Two-player contact | `collideCats` now detects contact using NTSC 19x16 summed extents and wrapped X subtraction. It separates to 19 pixels, swaps velocities or starts a jump path based on a simple height threshold. | `src/obj/collision.s` includes direction/state-dependent bounce and collision handling. Contact while jumping, skidding or standing near an edge still needs the original reactions. |
| Medium | Ice | One snow critter walks with generic gravity; after a 128-frame warning, an entire platform becomes icy at once. | `src/obj/slipice.s` has additional movement/selection states and progressive scenery updates. Debut phase 9 and the warning value match; freeze spread and reactions do not. |
| Medium | Bonus timing/scoring | `updateBonus` counts 1200/900 whole frames and awards collected coins immediately, then a perfect-round award. | `src/game/bonus.s` uses the initial low/mid countdown state, fractional countdown ticks and a separate tally sequence. Duration labels and award amounts broadly match, but collection/tally timing does not. |
| Medium | Progression and intermissions | `nextWave` caps the phase at 99; every completed phase receives a fixed 120-frame freeze in `KittyBros.c`. Later speeds are approximate. | `src/obj/misc_render.s:game_phase_inc` performs BCD phase increment; `data/course_offsets.s` contains course/speed progression. Current cap and transition logic are replacements. Long-run rollover and course selection need explicit reference coverage. |

## Items requiring further trace or emulator evidence

On 2026-10-26, eligible enemy flips/re-flips gained the source's ten-point bump
award. The dog's first anger reaction skips it, as does an empty bump. Platform
and bell paths both use this rule. Host checks cover the value and these cases;
full bump eligibility/edge geometry still needs the reference state machines.
Fresh games now clear dormant enemy/camping state for deterministic network
session starts after unrelated offline play.

UART v4 Uzenet lockstep is integrated separately; see [UZENET.md](UZENET.md).
It uses no rollback or SPI RAM, and does not establish additional NES parity.

Implemented on 2026-10-09: held A/B jumping, including re-jumping after landing;
wrapped player/player, player/enemy and enemy/enemy X contact; NTSC player/enemy
half extents (rat 10x8, dog/rabbit 10x9, token 7x8), and player/player detection
extents (19x16). Boundary tests and reference-source checks cover these changes.
They do not establish the remaining collision reaction state machines.
Enemy base horizontal periods now match NTSC species data (3/2/3 frames), and
the last rat/dog uses top cadence while the rabbit is excluded. Host checks
cover both base and last-enemy cadence. Transition acceleration is still absent.

Kick sequencing now has three states within the existing `Enemy.active` byte:
walking, kicked and splash. During defeat, the hopper path index and rest timer
are reused, so `Enemy` remains 22 bytes on AVR. The 25 kick step pairs are stored
in flash and compared with `data/actor/motion_strikes.s`. Kicked actors ignore
platforms, collisions and bell bumps. The source's fall threshold at anchor
y=232 becomes body-top y=208; splash anchor y=224 becomes body-top y=200 after
the 16-pixel viewport offset and eight-pixel actor-center adjustment.

The last kick starts a distinct clearing state: normal player movement and
environment hazards stop; defeat animations continue; earlier tokens disappear;
completed splashes are removed rather than spawning new tokens. Host tests
cover duplicate-kick prevention, delayed token creation and collection, the
full kick path with horizontal wrap, and last-kick freeze/completion.

Art now includes six cat poses, separate orange/cream players, enemy walking and
overturned poses, wooden ledges, dim alley windows, lamps, brickwork and a large
title sign. The renderer still uses two 8x8 sprite tiles per actor; greater art
detail adds flash storage rather than static SRAM. Host framebuffer previews
are generated from the actual production renderer, not a separate scene mockup.

- Bonus coin y coordinates are not a uniform -16 offset from
  `data/bonus_props.s`. Confirm the reference coin drawing/collection anchor
  before replacing them; its actor anchor differs from KittyBros.
- The player ascent samples, bump/fall samples, seven platform segments,
  eleven spawn groups, combo award values and 52-frame combo constant pass
  `tools/reference_check.py`. Their use and the order of updates still need
  a frame trace. Spawn delays also depend on the original long timer's phase.
- Check POW/bell collision eligibility, repeated bump reactions, wrap-edge
  overlaps, first/last-enemy speed changes and score/life boundary behavior
  with controlled inputs. Existing tests verify KittyBros behavior, not NES
  equivalence for these cases.

Recommended implementation order: establish reference actor coordinates and
collision rules; port input/movement/timer semantics; separate enemy, death and
token states with enough slots; then match fireballs, ice, bonus and phase
sequencing. Use identical recorded inputs and compare positions, actor states,
scores and spawn frames. Keep gameplay coordinates independent of the viewport.

## Mode 13 and SRAM

The current build uses non-scrolling Mode 13, 30x26 tiles: **240x208**.
It removes the last two rows, retaining one floor row, and crops eight pixels
from each side. The simulation remains 256 pixels wide with unchanged wrap and
collision coordinates. Rendering translates world X by -8 and clips sprites;
the seven platform segments retain their world positions.

| Current Uzenet-enabled ELF | Mode 13 |
| --- | ---: |
| Program | 48778 B |
| Static SRAM | 3580 B |
| SRAM left for stack/runtime | 516 B |
| RAM tiles | 56 × 32 B = 1792 B |
| VRAM | 780 B |
| Palette lookup | 256 B |
| Background restore list | 168 B |
| Sprite array | 0 B |

Assets use 15 opaque palette colors and one transparent sprite index. Logical
font/background/logo tiles deduplicate to 117 ROM entries. The compositor uses
Joust's packed AVR span code; its lookup tables and Mode 13 flash/SRAM placement
are verified by both build paths. See `kitty_mode13/README.md` for local kernel
changes and provenance. No shared kernel files were modified.

Persistent scenery and dynamic overlay repair remain in use. Scanout repairs
temporary sprite mappings without losing the saved ROM cell; foreground drawing
resets allocation only after repair. There is no ordinary full-level redraw.
Unaligned 8x16 actors still touch up to six cells each, so the existing six actors
need at most 36 disjoint cells. Additional actors need state memory as well as
RAM tiles. Two unaligned 8x8 fireballs and two cell-aligned 8x8 coin bursts add at most ten cells, for a 46-cell bound. Ice and bonus coins use cell-aligned background art.

Validation: reference/gameplay checks and the 23-phase soak pass; production
renderer tests cover persistent backgrounds, 100 unchanged zero-write frames,
screen transitions and dynamic overlay cleanup. A pixel oracle checks 36,864
packed-blitter offset/flip/transparency/clipping combinations, exhaustion and
repair. A headless CUzeBox run displays the compiled AVR title and local game.
The release-ROM deadline test below also measures complete foreground steps.
This is not a synchronized NES comparison. Interrupt-inclusive stack peaks,
hardware timing and live two-console
Uzenet remain unverified. The 516-byte free budget is calculated by the linker.

### Collision and effects revision (2026-10-27)

Walking enemy contact now resolves overlap to an eight-pixel separation and
sets both directions outward before the existing turn pause. This prevents
overlapping mice from repeatedly turning without walking away, including across
the horizontal wrap. Host regressions exercise ordinary and wrap contacts.

Fireballs use transparent, animated 8x8 sprites at pixel positions. Platform
bumps animate a three-column raised arch using twelve flash tile cross sections,
including frozen variants, and repair the overhang after it settles. Coin
collection starts an eighteen-frame, three-pose sparkle for both reward tokens
and bonus coins. Two bursts can coexist, consuming six bytes of cosmetic state;
the background repair list grows by two bytes and caches eight original tile IDs. These effects are adaptations,
not a claim of exact NES animation timing.

The effects revision used 35558 of 61440 cartridge program bytes, leaving 25882 bytes.
Static SRAM uses 3486 of 4096 bytes, leaving 610 for stack/runtime. At that revision, the 99 of 128
background dictionary entries leave 29 entries. Six actors, both fireballs and
both coin bursts touch at most 46 of 56 RAM tiles, leaving ten in that bound.

The effects revision ROM passed 256 combined-effects AVR samples with zero missed
deadlines (minimum 1406 cycles, about 0.049 ms, maximum observed 44 RAM tiles)
and 64 forced arena rebuilds with zero misses (minimum 4833 cycles, 0.169 ms).
The combined case changes scores and ice while drawing six actors, two fireball
sprites, two coin bursts, snow and the ripple. Results are in
`build/frame-timing/effects-combined-final/results.json` and
`build/frame-timing/effects-rebuild-final/results.json`. Margin is narrow in this
deliberately repeated stress case; hardware and live online timing remain
unverified. Earlier unoptimized effect sweeps are retained under `effects-final`
and `effects-optimized` and contain misses; they are not final validation.

### Published build 1 AVR frame deadlines (2026-10-26)

`tools/frame_timing_test.py` measured the released AVR instructions directly in
CUzeBox, with no timing probes or extra game RAM. Execution breakpoints bracket
input/gameplay work, rendering and sound; a video-interrupt breakpoint detects
incomplete preparation at the next scanout. Pausing and fixture writes do not
consume guest cycles. Synthetic cases deliberately repeat expensive events
more often than normal play, including changing an ice bit and both scores
while six actors, a bump flash, snow and two fireballs are visible.

| Final ROM case | Measured frames | Missed deadlines | Smallest spare time |
| --- | ---: | ---: | ---: |
| Natural two-player movement/jumping | 300 | 0 | 1.565 ms |
| Six actors, all 64 alignments × four enemy flip states | 256 | 0 | 0.744 ms |
| Six actors and changing scores | 64 | 0 | 0.659 ms |
| Six actors, changing scores, ice, bump and hazards | 256 | 0 | 0.242 ms |
| Bonus coins and countdown | 64 | 0 | 2.189 ms |
| Full arena/HUD rebuilds, all 64 alignments | 64 | 0 | 0.310 ms |
| **Total** | **1004** | **0** | **0.242 ms** |

The six-actor cases reach **36 RAM tiles**. Consecutive natural-play scanouts
are 476840–476841 CPU cycles apart: approximately **60.05 Hz** at 28.63636 MHz.
The minimum tested headroom is 6930 cycles. This establishes the deadlines for
these local-play cases, not every possible game state or live network timing.

The earlier ROM missed 63 of 64 combined ice/overlay samples and all eight
forced rebuild samples. Fixes repair only changed ice segments, avoid repeated
platform-wide searches during bump cleanup, copy a 780-byte flash arena map on
transitions, and format changed decimal values without per-digit 32-bit divides.
Static SRAM stays at 3469 bytes; program storage increases to 33768 bytes.
Host checks verify all arena cells, independently frozen shared-row segments,
and decimal formatting including leading zeros and truncation.

Final ROM SHA-256:
`9f3717ac3dcf38df025200b8b57116e365ef398e6f6a23eac85a987eab4a79e3`.
Per-frame results and captures are in `build/frame-timing/final/`; the saved
baseline results are in `build/frame-timing/before/`. Reproduce with
`python tools/frame_timing_test.py C:/path/to/cuzebox.exe`.

### Historical Mode 3 measurements

The previous Mode 3 build used `RESOLUTION_EXT=1` and a 32x28 viewport: **256x224**.
The seven platform segments preserve the NES horizontal layout and subtract
16 pixels vertically. The measurements below document the earlier flicker fix
and are superseded by the Mode 13 table above.

Mode 3 sprite coverage is limited by distinct background cells touched by
sprites, not just by the number of sprite entries. An unaligned 8x16 actor
can touch six RAM tiles. Two cats and four enemies can therefore consume 36
without overlap. A fifth enemy, wider art, fireballs or coin sprites can exceed
that. Ice, bonus coins and fireballs currently use background tiles, so their
appearance is snapped to eight-pixel cells even when collision positions move
more finely. Original-sized art requires a new coverage calculation.

### Persistent backgrounds and SRAM tradeoff

The earlier `RTLIST_ENABLE=0` optimization required clearing and rebuilding
VRAM every frame. Following a user report of severe flicker, this has been
replaced with `RTLIST_ENABLE=1` and persistent backgrounds. `renderFrame`
repairs sprite cells before background edits; static scenery is rebuilt only
when the screen or phase changes. HUD/title updates skip unchanged tile values.
Moving tile overlays track their previous seven cells; disappearing respawn
pads, ice, fireballs, bonus coins, bell tiles and bump flashes restore scenery.
Normal unchanged frames no longer clear or repaint the level.

| ELF measurement | Full redraw version | Persistent version |
| --- | ---: | ---: |
| RAM tiles | 37 | 37 |
| Static SRAM | 3637 B | 3783 B |
| SRAM left for stack/runtime | 459 B | 313 B |

The restored sprite repair list occupies 111 bytes (three per RAM tile).
Small renderer caches and linker alignment account for the rest of the change.
Remaining stack space is a linker calculation, not a measured stack high-water
mark. No shared kernel files were modified. The title is now just a logo,
one/two-player choices, paw selection cursor and Start prompt on plain black.

The Mode 3 map allocated 896 bytes to VRAM, 2368 bytes to RAM tile pixels,
zero bytes to a sprite array (manual blitting), 56 bytes to cats and 88 bytes to the four
enemy/token actors. Constant gameplay tables and pixel assets are already in
flash. Optimizing a small timer saves much less than one 64-byte tile.

Next opportunities:

- Manual `BlitSprite` calls with `SPRITES_AUTO_PROCESS=0` now remove the former
  48-byte sprite array. Additional actors still need state and enough RAM tiles.
- Replace q4 bodies with byte coordinates and scripted pixel steps when the
  reference motion is established. Do not truncate the current fractional
  physics without changing its motion programs: that changes gameplay.
- Reuse RAM for mutually exclusive normal/bonus states after the required
  state machines are known. Measure linker output and stack use before
  increasing tile counts further. A fifth actor needs both state memory and
  potential pixel coverage; increasing only `ENEMIES` is insufficient.

Validation: AVR build and UZE packaging passed; host gameplay regression and
23-phase soak passed; reference constant checks passed. Production-renderer
host checks cover title/play/pause/transition/game-over/bonus screens, pose
indices and the 36-cell coverage case for six disjoint unaligned actors.
Renderer checks additionally simulate temporary sprite VRAM mappings and
background repair, verify 100 unchanged gameplay frames have zero tile writes
and no clears, and cover moving overlay/flash/ice/respawn/coin cleanup. Static
SRAM was 3783 bytes before Uzenet. The compact network adapter, UART rings and
direct sprite drawing resulted in 3860 bytes static SRAM / 236 bytes remaining.
Compiler C frame sizes are emitted to `.su` files, but these do not establish
interrupt-inclusive peak stack usage. These host checks do not reproduce AVR interrupt timing;
the reported flicker still needs verification in the user's emulator/hardware.
These historical checks did not include the Mode 13 compositor or its later
CUzeBox smoke run. Hardware verification of frame time and coverage is pending.

### Title presentation revision (2026-10-27)

A shaded gold marquee, two enlarged cat cameos and two pacing rooftop cats now
frame the original three-choice menu. Background art is built once on entry;
only the two small cat sprites animate, using the video counter rather than
additional static state. The AVR build uses 36328 program bytes and 3486 static
SRAM bytes, leaving 25112 cartridge bytes and 610 stack/runtime bytes. The
background dictionary contains 117 of 128 entries. Host render/gameplay/network
checks and link-layout checks pass. The earlier effects timing measurements
above refer to that earlier ROM; this title revision has not had a fresh full
AVR deadline sweep.

### Cat PCM revision (2026-10-27)

The stock inline mixer's fifth channel now plays three original synthesized
cat calls, generated by `tools/generate_cat_audio.py`: a 0.34-second meow for
starting/clearing an alley, a 0.14-second coin chirp, and a 0.42-second hurt yowl.
These are synthesized vocal effects, not recordings. Signed 8-bit mono samples
at 8000 Hz occupy 7203 flash bytes including silent loop tails. Playback uses an
8:8 step of 130 at the kernel's scanline audio rate. The PCM ISR reads flash
directly; it does not allocate a sample buffer in SRAM.

Metadata changes are atomic. Every sample ends in a one-byte zero loop until
its foreground timer mutes the channel. Hurt sounds take priority over coin
chirps. Tone sweeps remain for jump/bump/flip/kick/bell actions; no sequencer is
linked. `tools/pcm_smoke.py` verifies actual AVR output for all three samples,
no clipping, pointer bounds, and silent endings. Host regressions cover sound
priority, expiry, and sample tails.

PCM adds 10 mixer bytes and two foreground timer/priority bytes. To recover
scanline-mixer timing overhead, ripple cleanup now restores both affected rows
from saved tile IDs and drawing stops at the affected platform. The renderer
change uses another six SRAM bytes. The final build uses 43494 cartridge bytes
and 3504 static SRAM bytes, leaving 17946 cartridge bytes and 592 for runtime
and stack. Frame timing evidence for this revision is recorded separately from
the earlier effects-only ROMs above.

The final PCM ROM passed 256 combined-effects alignment/flip samples with zero
missed deadlines (minimum 1569 cycles, 0.055 ms, maximum observed 44 RAM tiles)
and 64 forced rebuilds with zero misses (minimum 3587 cycles, 0.125 ms). Cat
sample triggers were deliberately injected on every synthetic sample. Final
results are in `build/frame-timing/pcm-tilemap-final/results.json` and
`build/frame-timing/pcm-rebuild-tilemap/results.json`; the AVR audio checks are
in `build/cat-audio/emulator/results.json`. Earlier PCM sweeps found misses and
are retained for comparison, not final validation. Direct Mode 13 tilemap reads
also replace generic tile getter calls during background updates. Hardware and
live online timing and stack high-water remain unverified.

### Alternating sprite slots and four-cat rendering test

The normal build now renders even logical actor slots first on one video frame
and odd slots first on the next, then attempts the other parity. Both halves of
an 8x16 actor stay together. Cats, enemies, fireballs and coin bursts participate;
the phase uses the video counter, so it also rotates while simulation is paused
or waiting for network input. Under the tested four-cat load, every whole object
receives full tile coverage within two frames even when the 56-tile pool fills.

`KITTY_SPRITE_PARITY_ONLY=1` instead draws only one parity per video frame.
That makes each sprite visible at 30 Hz while simulation/video remain 60 Hz.
Build a playable two-player comparison with `build.ps1 -ParityOnly
-OutputDirectory build/parity-only`, or use `SPRITE_PARITY_ONLY=1` in the normal
Makefile (clean/rebuild when changing the option).

`build.ps1 -FourCatRenderTest -OutputDirectory build/four-cat-priority` creates a
separate render-load fixture with two additional Cat structures. Add
`-ParityOnly` for the other test variant. These are not four-player gameplay
builds: extra cats have no controller seats, physics updates, collisions or HUD.
The benchmark injects their poses into SRAM before rendering. Static SRAM is
3560 bytes, leaving 536 for stack/runtime, before the remaining four-player
gameplay/UI/network state is implemented.

Native allocation tests cover all 64 X/Y alignments and both frame parities
(128 frames per strategy), asserting full two-frame coverage for all twelve
objects: four cats, four enemies, two fireballs and two coin bursts. The AVR
test repeats changing scores/ice, ripple, snow and PCM triggers with the same
eight-actor render load; all 64 alignments and both priorities were measured.

| Four-cat rendering strategy | AVR samples | Deadline misses | Max RAM tiles | Minimum spare time |
| --- | ---: | ---: | ---: | ---: |
| Alternate priority, attempt all sprites | 128 | 110 | 56 | Overrun |
| Draw only the current parity | 128 | 0 | 29 | 25597 cycles / 0.894 ms |

Results and captures are in `build/frame-timing/four-cat-priority/` and
`build/frame-timing/four-cat-parity/`. The timing test accepts `--both-parities`
and `--four-cat-render-test` with the corresponding `--rom-dir`. Alternating
priority fixes starvation in this load, but does not reduce enough rendering
work for four-player 60 Hz deadlines. Parity-only rendering provides that budget
in this benchmark, with the explicit 30 Hz sprite appearance tradeoff.

The regular two-player alternating-priority ROM passed 512 combined-effects
samples covering all 64 alignments, four flip states and both draw priorities:
zero misses, minimum 1281 cycles (0.045 ms), maximum observed 44 RAM tiles.
Evidence is in `build/frame-timing/alternating-priority/results.json`.
This normal build uses 43750 cartridge bytes and 3504 static SRAM bytes, leaving
17690 cartridge bytes and 592 for stack/runtime. The playable two-player
parity-only comparison is `build/parity-only/KittyBros.uze`; the four-cat
benchmark ROMs require the harness to inject the additional cats.

### Four-player UzeLink and Uzenet integration

The title now offers 1 PLAYER, 2 PLAYERS, UZELINK and UZENET. The earlier
render-only experiment is superseded by actual four-cat game state, controls,
all six player-pair collision checks, independent scores/lives/combos, shared
pause/game-over, and four respawn positions. Four-player respawns sit below the
expanded HUD. Gray and dusk join the original tabby and cream sprite sets.
One/two-player mode retains full sprite drawing with alternating priority;
four-player mode automatically draws only the current even/odd parity. Simulation
and video remain 60 Hz; each four-player sprite is visible at 30 Hz.

UzeLink uses two consoles and two controllers on each. Host owns P1/P2; join owns
P3/P4. Its 9600-baud full-duplex protocol has two frames of fixed input delay,
CRC8, a source/assets compatibility handshake, eight-frame input history,
sliding resynchronization, duplicate suppression and missing-input retries.
Only canonical inputs advance game state. The ESP is held in reset while the
cable owns the UART. Timeout measures game/handshake progress, so garbage or
stale retry traffic cannot keep a dead session alive. Connection Start input
must be released before it can pause a game.

Uzenet requests four one-byte seats, one per console, through the custom UART
v4 firmware. Correction after tracing the real server path: this client uses
TLS tickets and authenticated UDP, not the legacy fixed-slot Pair8 protocol.
The server matches its declared configuration directly. The unnecessary Pair8
installer and patch have been removed. **The live Room service has not been
changed or restarted.** See UZENET.md for setup, ownership, cancellation and
provisioning requirements.

The mutually exclusive transports share a 69-byte union. RX is 32 bytes and TX
eight; bounded Room replies fit the usable ring. The periodic online state
check now packs two order-sensitive 16-bit sums modulo 65536, instead of doing
a costly 32-bit multiplication per byte. It is a desync check, not authentication.
Native regressions test agreement, state-change sensitivity and byte ordering.
This cut the expensive CHECK path enough to meet the four-player deadline.

| Four-player integration ELF before display prediction | Bytes |
| --- | ---: |
| Program | 47020 |
| Cartridge program capacity remaining | 14420 |
| Static SRAM | 3551 |
| SRAM budget for stack/runtime | 545 |
| RAM tiles | 56 × 32 |

Validation on the final ROM:

- Native cable test: 66000 matching four-cat frames at modeled 9600 baud,
  no steady-state stalls, and correct 16-bit frame rollover; another 1200 frames
  match under lost/corrupt packets, with retries. Incompatible ROMs are rejected.
- Adapter tests cover begin/close, noise and stale-request progress timeouts,
  including video-counter rollover. Four-seat modeled ESP tests pass 560 grants,
  retained reply retries, metadata WAIT, checksum and malformed-mask/input errors.
- Two real AVR emulators reach 120 matching four-player states over localhost
  TCP serial. Both pads on both consoles move their cats. The observed untouched
  SRAM watermark prefix is 395 bytes on both peers during this run; this is not
  a worst-case physical-hardware stack measurement.
- Four-player combined-effects test, with a real online CHECK/hash path injected
  every sample: 512 frames, zero deadline misses, minimum 8676 cycles (0.303 ms),
  maximum observed 29 RAM tiles. All 64 alignments, four flip states and both
  parities are covered.
- Four-player arena rebuilds: 128 frames, zero misses, minimum 14488 cycles
  (0.506 ms). Two-player worst alignment across all flips/parities: eight frames,
  zero misses, minimum 2694 cycles (0.094 ms), maximum observed 44 RAM tiles.
- Gameplay, four-player HUD/pause/survivor/respawn repair, 36864 blitter oracle
  cases, native allocation fairness and actual AVR PCM/silent-ending tests pass.

Final timing evidence is under `build/frame-timing/final-four-online-check/`,
`final-four-rebuild/` and `final-two-worst/`. Paired-cable results are in
`build/cable-emulator/results.json`. The earlier 1528-frame integration sweep
also passed but predates the checksum/start-guard refinements; it remains under
`four-player-integrated/`. Four-player Internet/ESP play and physical cable timing
are still unverified. SPI RAM is not required.

### Real Room protocol integration follow-up

`tools/room_integration_test.py` now runs four independent production game and
frontend states through the production ESP endpoint and an isolated, unmodified
Room server using actual TLS and authenticated UDP sockets. Temporary generated
test identities use the server's existing test identity hook; no saved ESP
credentials or live Room service are involved. This is a native test, not an
AVR/ESP hardware test. It complements the prior modeled-UART adapter tests.

Both clean and packet-loss scenarios passed 640 matching simulation frames per
console, ten periodic checks per console, distinct controls for all four cats,
P4 pause/resume, and separation of an incompatible source fingerprint. The
packet-loss run deliberately discarded 71 of 6889 outgoing UDP packets; the
clean run sent 6841 packets. Both negotiated two frames of input delay locally;
this is not a measurement of Internet latency. Evidence lives under
`build/room-integration/`. The ROM is unchanged, so existing AVR timing evidence
continues to apply. The earlier claim that a Pair8 profile deployment was needed
was incorrect; no server profile patch is required by this protocol.

### Initial local display prediction

Connected play now predicts only local cat movement on a disposable Cat copy.
The real simulation, hashes, HUD, scores, enemy interactions, bell, coins,
timers, sounds and player collisions remain confirmed-only. Prediction shares
the production motion code with an explicit non-committing physics path: it
respects arena wrapping, floor/platform/bell geometry and head contact without
triggering a bump or bell effect. Both cable controllers receive previews;
online previews only the assigned seat. Every preview rebases on the latest
confirmed cat; no predicted state is copied back. Pauses, death, respawn, phase
clearing, pending Start inputs and eight video fields without confirmation
suppress prediction.

UzeLink reuses its numbered input history. Online queries the negotiated delay
once and retains up to five sampled EXCHANGE bytes, retiring them only after
their canonical grants. Startup neutral grants drain a separate prefix;
retries/CHECK never append another sample. The display replays at most two
oldest pending samples plus one current sample. Longer replay candidates
overran the AVR frame deadline in stress cases, so the final three-step bound
preserves the current-input preview while limiting CPU cost. Longer transport
queues remain intact. Visible positional corrections can occur near actors.

The one-time NET_STATUS reply can exceed the 31-byte usable RX ring after
escaping. During that connection-screen transaction, the renderer temporarily
uses eight scanlines so foreground can drain fragments, then restores all 208
lines on success, error or close. The actual AVR setup fixture verifies delays
1..4, an oversized escaped reply in fragments, invalid delay rejection and full
raster restoration. This is SRAM-injected endpoint testing, not physical UART
or ESP timing measurement.

Initial prediction program: 47744 bytes (13696 cartridge program bytes free), static SRAM:
3558 bytes, stack/runtime budget: 538 bytes, RAM tiles: unchanged at 56.
Compatibility: `ad853c47`. ROM SHA-256:
`5e23ba3437b0560c017296bcd3421dafb67e6b87a9a7d735be0745e544d424b0`.

Validation on this exact ROM:

- 512 four-player online CHECK + maximum preview + effects/HUD/PCM samples:
  zero misses, minimum margin 3755 cycles, maximum 29 RAM tiles.
- Eight grounded/skid preview cases: zero misses, minimum 4487 cycles.
- Eight tight two-player cases: zero misses, minimum 2532 cycles.
- Eight four-player arena rebuilds: zero misses, minimum 18275 cycles.
- Paired AVR cable: 120 matching canonical states, all four cats moving;
  observed untouched stack watermark prefix 365 bytes on each console.
- Native regressions: pure-preview state isolation and correction/guards,
  both cable roles/ports, online P4, exact pending samples at negotiated delays
  1..4, retries, escaped status and invalid delay; existing gameplay, renderer,
  36864 blitter cases and 66000 clean/1200 faulty cable-frame tests pass.
- Real local TLS/UDP Room and production ESP endpoint: 640 matching native
  frontend frames per console, ten checks each, pause/resume, compatibility
  isolation and 71 intentionally dropped UDP packets; negotiated-delay status
  matches the endpoint. Physical Internet/ESP play remains unverified.

Evidence: `build/frame-timing/prediction-final-*`,
`build/prediction-setup/results.json`, `build/cable-emulator/results.json`, and
`build/room-integration/prediction-final-results.json`. Earlier prediction
candidates and their failed timing measurements are historical evidence only.

### Prediction presentation polish (current ROM)

Local predicted walk animation now follows the video clock while confirmed
ticks wait for input. Jump/landing poses use the predicted body's grounded
state. Remote and paused actors retain their confirmed animation clock.
The native renderer verifies an actual pixel change between video phases while
canonical ticks/hash hold, and verifies that the confirmed pose stays unchanged.

The existing movement replay records its first two queued grounded poses in
two local display tracks (22 AVR SRAM bytes total). When a matching confirmed
frame arrives, small horizontal discrepancies up to six pixels become a
display offset. Drawing applies the full offset, then half, then none across
three appearances. Each appearance still uses a freshly predicted target,
including current controls; the target itself is never interpolated. The
tracker does not add physics replay or save a world snapshot. Online tracking
waits until the neutral prefix drains. Both cable roles and ports have separate
tracks. These tracks are excluded from the shared checksum.

Only grounded horizontal corrections blend. Vertical changes, large errors,
death, respawn, pause, clearing phases and long stalls clear the offset. Jumping
discards it immediately. An offset crossing either arena boundary or putting
the cat's center outside its supporting platform is discarded. Native tests
cover correction decay, both ledge/seam directions, immediate jumping, stale
offset cleanup, independent cable tracks and unchanged shared state. Existing
remote-player contact and temporary visual overlap behavior are unchanged.

The shared automatic-delay policy was already enabled. Its production firmware
waits for path measurements, uses RTT/2 plus twice the measured jitter and a
scheduling frame, and agrees on the maximum peer proposal within the shared
cap. KittyBros retains the four-frame cap and does not change delay mid-match.

Repeated geometry lookups initially caused one demanding platform/checksum
fixture to miss the deadline. The final build reads a platform's height before
fetching its full bounds, reads heights directly in the landing loop and skips
unfrozen platforms before loading skid geometry. Collision rules and geometry
are unchanged. Native gameplay/reference, 23-phase soak, renderer/blitter and
transport regressions pass.

Current program: 48778 bytes, leaving 12662 cartridge program bytes; static SRAM:
3580 bytes, stack/runtime budget: 516 bytes. All 56 RAM tiles remain. Compatibility:
`15841952`. ROM SHA-256:
`3cfa7a389b4936922cc7148a1439b6c08f33ff6db3a288cf7db430b5d4e176f2`.

Final evidence is under `build/frame-timing/polish-final-*`,
`build/cable-emulator/results.json`, `build/prediction-setup/results.json`, and
`build/room-integration/polish-final-results.json`. Physical ESP/Internet timing
and a physical cable still require hardware testing. No live service or public
ROM release was changed.

Final-ROM validation: 536 timing samples, zero misses. The 512-case four-player
online/prediction/effects/HUD/PCM sweep has a minimum 19144-cycle margin;
eight final-platform correction cases have 17469 cycles, eight tight two-player
cases 7421 cycles, and eight rebuilds 25997 cycles. Maximum observed RAM tile
use is 29 in four-player tests and 44 in the two-player cases. These are emulator
stress-fixture measurements, not a proof of every possible hardware state.

Paired AVR consoles match 120 canonical states with both local controllers
active on each console. Observed untouched stack watermark prefixes are 335
and 344 bytes during this run. The native Room/production endpoint test matches
640 frames per console, ten checks each, with 72 deliberately dropped UDP
packets, pause/resume and incompatible-build isolation. The final AVR setup
fixture also passes delay negotiation 1..4, fragmented oversized status replies,
invalid delay rejection and raster restoration. Both build paths produce the
same ROM hash above.
