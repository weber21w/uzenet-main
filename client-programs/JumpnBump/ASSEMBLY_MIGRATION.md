# Assembly migration

Build 73's canonical production game assembles entirely from native AVR sources.
C reference routines remain for differential tests and explicit configuration
variants. Some newly migrated routines preserve compiler output and still need
hand optimization. Earlier build sections below describe their historical state.

## Build 73: native butterfly motion and row composition

`gameplay/jnb_butterfly_motion.s` adapts SDL `update_objects` to signed
velocity/acceleration scaled by 65,536 and 24-bit positions scaled by 256.
Its independent visual RNG, motion, wing phase and frame stamp occupy
20 SPI bytes at D0B0..D0C3. Reset invalidates the state at fresh-match entry.
It shares the existing map and RNG primitive without touching bot state.
The positive velocity cap is 32,767 instead of the original 32,768, and the
spawn is a fixed safe void cell. These are deliberate compact adaptations,
not a claim of bit-identical SDL trajectories.

The renderer retains the compiler-derived sparse admission/insertion body
but now supports world motion across the level, directional wing poses and
destination pointers computed once per row. Its local frame grows from
12 to 34 bytes; measured full-ROM stack peaks become 160/170 bytes for
host-or-local/client, within the existing 220-byte static stack reserve.
The optional capacity/time gate and whole-butterfly rejection remain.

To fit the new helper, five 3-bit font rows occupy one 15-bit word, with all
210 original rows verified. FMULS implements the exact signed SFX gain and
removes its 256-byte table; all 65,536 sample/output pairs and SPI spacing
pass with interrupts enabled. Nearby RCALLs, common SPI argument setup,
the unused pink palette and shorter status messages recover more space.

The link has 46 native objects. The original import replay, raster checks,
private kernel audit, 100,000 motion/ABI cases, 42,752 compositor/HUD cases,
280,898 UI cases and browser checks pass. All 32,000 final full-ROM rendering
updates are on time; the tightest host margin is 2,013 cycles. An earlier
ordinary-MUL version missed two deadlines and was rejected. Evidence and
scope: `tests/butterfly_motion_measurement.json`, verified by
`tools/summarize_butterfly_motion.py`. Flash/SRAM are 61,428/3,876 bytes;
12 application flash bytes remain. No publication or hardware claim.

## Build 72: native menu/chat and lossless asset packing

`gameplay/jnb_ui.S` implements START/BACK/QUIT, local pause and neutral online
input, page ownership, incoming channel-zero chunk validation and READ/NEXT
scheduling. `jnb_leave.inc` performs bounded cancellation through the real
UART transport, including an in-flight request, with reset fallback on
refusal, fault or timeout. Title entry initializes a fresh match.
Five persistent SRAM bytes and the existing SPI D090..D0AB gap hold UI/text
state. `jnb_text.S` replaces the imported text routine with a native
single-scanline helper. It renders/restores 28 HUD cells and preserves two
cached edge cells. The menu retains hidden chat; online physics continues.

The packed rabbit source stores two material IDs per flash byte. Descriptors
hold twice the physical base plus the original frame/row/pixel offset;
LSR/ROR recovers the physical address and the original low bit selects the
nibble. Descriptor construction adds the base twice, removing two additions
from each of the 16 unrolled opaque-pixel paths. The default generic blitter
continues to use byte material IDs; only the canonical native profile sets
`M18_PACKED_SOURCE_ROWS=1`. The nine original frames expand identically.
Spring frame 4 shares frame 1's table, with an explicit six-to-five mapping;
all original pointer rows remain identical.

Combat headings persist for the existing 16–31-tick intention and random
combat hops require two random bits, reducing the chance to 25%. The scalar
reference reflects these intentional behavior changes. The waypoint graph,
route data and navigation jump flags remain unchanged.

Production now links 45 native objects with no project C frontend or LTO.
The private kernel exports its existing vsync counter without changing
interrupt instructions. The private transport enables its existing guarded
long branches so retaining cancellation does not overflow branch range.
The original build-54 import replay and linked raster audits pass.

Verification: 330,816 bot navigation/ABI cases; 280,898 UI/chat/glyph cases;
76,452 combat cases per version; 221,185 packed row cases; seven bounded
UART leave scenarios; current firmware lobby-channel preservation; browser
controls, respawn and menu. All 32,000 full-ROM renderer updates meet their
deadline, including real framed UART chat and one forced footer row per
update. The minimum host margin is 2,796 cycles; worst client margin is
3,629. These are established-session emulated rendering measurements,
not displayed-FPS or hardware certification. See
`tests/features72_measurement.json` and `tools/summarize_features72.py`.

Flash/SRAM are 61,378/3,876 bytes (62 application flash bytes free).
Lossless packing trades rendering cycles for space; measured margins include
that cost. SD/audio data and the hardware-safe bulk SPI source are unchanged.
Build 72 remains local; public build 62 is unchanged.

## Build 71: bot hold scratch pointers and bounded player products

`JnbBotHold` uses X sequentially for its roam and hold pointers, leaving Y
untouched instead of pushing/popping it, and keeps the first state read in
a scratch register. Live enabled calls save 7–9 cycles; disabled calls are
unchanged. The routine loses eight bytes and uses two fewer stack bytes.
`JnbBotInput` forms Y with MOVW/SUBI/SBCI, saving four bytes. Its product and
the navigation player helper's product are at most 57 for valid slots in
either layout, so r1 is already zero; omitting the helper clear saves two
more bytes. No invalid-slot behavior is promised by either entry point.

All 330,816 scalar/ABI cases pass. Matched hold calls compare exact results,
player/timer writes and canaries in 524,288 cases across the two layouts
and two navigation settings. Measured canonical function bytes match the
production ELF. All 23,520 navigation traces match build 70. The headless
49,152-scene input/physics sweep improves cold/wet-walking/wet-jumping
combined peaks to 12,993 / 13,323 / 8,651 cycles. The worst reduction is
34 cycles (0.25%), outside rendering and without interrupts.

All 24,000 full-ROM renderer updates, browser controls/respawn, pixel and
client drain checks pass. The 43-object native link, original import replay
and private-kernel audit pass. Flash falls 61,436 -> 61,422 bytes, leaving
18; static SRAM stays 3,871. Whole-game measured stack peaks do not change.
Routing, PRNG and appended SD/audio data match build 70; the hardware-safe
SPI source and linked raster timing checks pass. See
`tests/bot_hold_measurement.json` and `tools/summarize_bot_hold.py`.
Build 71 is local; build 62 is public.

## Build 70: countdown nearest-waypoint loop

`JnbBotNearest` counts remaining candidates down from 28, replacing its
increment/compare/branch with decrement/branch. The best retained countdown
is converted to the original ID at return. Removing the loop comparison
and adding the return conversion have equal size: flash/SRAM stay at
61,436/3,871 bytes, with four application flash bytes free.

Exhaustive matched call/timer measurements on all 65,536 byte-coordinate
pairs reduce mean cycles 641.55 -> 616.02 (3.98%) and maximum 711 -> 684.
There are 65,024 faster cases, 256 equal cases and 256 first-candidate zero
exits that cost one extra cycle. Fixture instructions match production
apart from the relocated table address. All 330,816 scalar/ABI cases pass;
all 23,520 fixed-target trials match build 69's movement and outcome traces.

The 49,152-scene headless input/physics sweep improves the cold combined
peak 13,178 -> 13,026 and wet-walking 13,516 -> 13,357 cycles; wet-jumping
stays 8,681. This is a 159-cycle reduction in the worst measured scene,
without interrupts. It is outside rendering and does not establish FPS.

All 24,000 full-ROM renderer updates, browser controls/respawn, pixel and
client drain checks pass. The 43-object native link, original import replay
and private-kernel audit pass. A whole-image comparison limits changes to
the nearest function and build metadata; routes, SPI/raster instructions
and appended SD/audio data match build 69. See
`tests/bot_nearest_measurement.json` and `tools/summarize_bot_nearest.py`.
Build 70 is local; build 62 is public.

## Build 69: left-shelf waypoint adjustment with identical machine code

Anchor 13 moves from `(24,112)` to `(32,112)` toward the right-hand landing
edge. Regenerated data retains 28 points and 463 bytes, with 102 verified
actions and 343 alternate choices. All 784 mixed-choice graph-cost bounds
continue to pass. AVR machine instructions and all other flash data match
build 68 exactly, apart from navigation arrays and release metadata.

The frozen-target benchmark improves 80 -> 73 timeouts over twenty-six seeds
and 19 -> 15 over four fresh seeds. Combined timeouts are 99 -> 88 over
23,520 trials; the left-shelf target improves 17 -> 3. There are individual
regressions: 36 former failures recover and 25 successes time out. Mean
capped ticks improve 0.35%; p95/p99 also improve. This is a navigation result,
not a rendering-speed or combat-quality claim.

All 330,816 AVR cases and deterministic replay pass. The 49,152-scene
headless timing sweep retains a worst combined peak of 13,516 cycles.
Its cold phase rises 12,274 -> 13,178 cycles due to changed data-dependent
paths; wet phases remain unchanged. Full-ROM rendering passes 24,000 updates
without misses; host/local/client margins are 6,209 / 27,359 / 4,233 cycles.
Browser controls/respawn, pixel and drain checks pass. These measurements do
not establish displayed FPS or physical hardware timing.

Flash/SRAM remain 61,436/3,871 bytes, with four application flash bytes free.
The 43-object native link, original import replay and private-kernel audit
pass with unchanged replay restoration arguments. SPI/raster instructions
and SD/audio bytes remain identical. See `tests/bot_left_shelf_measurement.json`
and `tools/summarize_bot_left_shelf.py`. Build 69 is local; build 62 is public.

## Build 68: water recovery and smaller assembly bookkeeping

An active non-jumping intention is replanned when a bot decision observes
water. Jump/swim commitments retain their normal timer and arrival checks.
Unconditional water replanning was rejected after increasing timeouts to 273
from 82 on the existing seeds. The narrower policy improves combined
26-seed timeouts 84 -> 80 over 20,384 fixed-location trials, with five
recoveries, one regression and essentially unchanged mean capped ticks.

The new branches add eight bytes. Three optimizations recover six: fold the
water tag and arrival tolerance into `SUBI 126`, retaining the goal register;
replace the fresh-plan register test with `CLT`/`SET`/`BRTS`; and omit the
initial best-ID clear. Linked validation enforces mixed waypoint-X parity,
which guarantees at least one even score below 255 and thus an initialized
ID. It also checks that only the intended CLT/SET write T in the decision
and local helper region, and that the random helper retains T. Private
interrupt paths preserve T. Caller registers and r1 retain their ABI.

All 330,816 AVR checks pass, including 65,536 structured water cases plus
the previous nearest/policy/helper and ABI coverage. Deterministic replay
passes. A new 49,152-scene headless fixture tests all team assignments,
64 seeds and three simultaneous cold/wet-walking/wet-jumping decisions.
Cold combined peak is 12,283 -> 12,274 cycles; wet walking rises 8,675 ->
13,516 because it now performs three replans; wet jumping is 8,675 -> 8,681.
The worst new scene is about 0.47 ms without interrupts. This cost is
outside the rendering guard and is not an end-to-end FPS measurement.

Full-ROM rendering passes 24,000 updates without misses; minimum
host/local/client margins remain 6,209 / 27,349 / 4,233 cycles. Browser
controls/respawn, pixel and drain checks pass. Flash is 61,436 bytes (4 free),
static SRAM 3,871 bytes. The 43-object native link, original import replay
and private-kernel audit pass with unchanged replay restoration arguments.
SPI bulk sources, route tables and SD/audio bytes are unchanged. See
`tests/bot_water_recovery_measurement.json` and
`tools/summarize_bot_water_recovery.py`. Build 68 is local; build 62 is public.

## Build 67: icy-platform waypoint adjustment with unchanged machine code

Anchor 16 moves from `(200,128)` to `(208,128)` toward the platform's
right-hand landing edge. Regenerated data contains 28 waypoints, 99 verified
actions and 341 alternate choices in the same 463 bytes. Independent linked
validation retains the 1.5-times mixed-choice graph-cost bound for all 784
pairs. The production policy/helper sources match build 66 exactly; only
navigation data and release metadata change in the linked AVR flash.

Fixed-location navigation tests improve 89 -> 56 timeouts on eighteen seeds
and 30 -> 26 on four fresh seeds. Combined timeouts are 119 -> 82 over
17,248 cases; original two-seed timeouts fall 18 -> 6. Some individual routes
regress: 106 former failures recover and 69 successes time out. Mean capped
ticks rise 0.44%, p95 rises 975 -> 982, and p99 falls 1,585 -> 1,527.
Two measured departure-height variants were set aside in favor of the
stronger completion gain without added flash; exact sources are retained.

All 265,280 AVR cases and deterministic replay pass. Headless simulation
peaks at 12,434 cycles, versus 12,440 before. Full-ROM rendering passes
24,000 updates without misses; host/local/client minimum margins remain
6,209 / 27,349 / 4,233 cycles. Browser controls/respawn, pixel and drain
checks pass. These do not establish displayed FPS or hardware timing.

Flash remains 61,434 bytes (6 free), static SRAM 3,871 bytes. Raster/SPI
instructions, other flash data and the SD/audio bundle remain identical.
Production still links 43 native objects; original import replay and private
kernel audit pass with unchanged replay arguments. See
`tests/bot_icy_platform_measurement.json` and
`tools/summarize_bot_icy_platform.py`. Build 67 is local; build 62 is public.

## Build 66: bounded alternate choices in unchanged assembly lookup tables

The offline generator disables 39 alternate flags to bound every mixed
primary/alternate continuation toward a fixed goal to 1.5 times shortest
estimated graph cost. Dynamic programming in increasing shortest-distance
order accounts for later alternate choices as well as the next action.
`tests/validate_bot_routes.py` independently rebuilds shortest distances and
worst mixed-choice costs from the linked tables for all 784 source/goal pairs.
The cap is stored in `gameplay/jnb_bot_route_policy.json`; 331 alternate
choices remain. Primary choices, actions, adjacency and anchors are unchanged.

The 18-seed fixed-location benchmark retains 14,023/14,112 completions and
89 timeouts. Mean recorded ticks improve 337.52 -> 332.87 (1.38%); timeouts
retain the 1,800-tick cap. Four fresh seeds improve mean time as well, with
unchanged completion. Seven individual failures recover and seven successes
regress; overall p95 is slightly worse, 952 -> 954 ticks. A graph-cost bound
does not guarantee physical execution time or successful waypoint execution.

All 265,280 AVR cases and deterministic original-seed replay pass. Headless
simulation peak remains 12,440 cycles. Full-ROM rendering passes 24,000
updates without misses; host/local/client minimum margins remain
6,209 / 27,349 / 4,233 cycles. Browser control/respawn, pixel and drain checks
pass. The measurements do not establish displayed FPS or hardware timing.

Flash remains 61,434 bytes (6 free), static SRAM 3,871 bytes. Only 38 flash
bytes differ from build 65, all in routing bytes and build metadata. Production
machine instructions, SPI/raster code, other flash data and the SD/audio
bundle remain identical. Production still links 43 native assembly objects;
the original import replay and private-kernel audit pass with the same replay
restoration arguments. See `tests/bot_route_cost_measurement.json` and
`tools/summarize_bot_route_cost.py`. Build 66 is local; build 62 remains public.

## Build 65: navigation data adjustment with unchanged machine instructions

The spring-side bank anchor moves from x=128 to x=120 at y=208, leaving more
room before the bunny touches the spring. Its middle foot remains over the
bank. `gameplay/jnb_bot_waypoints.json` records the offline adjustment and
reason. The generator reprobes all 4,704 actions and regenerates 98 retained
connections with 370 alternate choices. Count stays 28 and data stays 463
bytes; no production instructions or persistent SRAM are added.

The movement test uses a frozen 28-position fixture, independent of current
AI anchors. Before/after trials share their physical starts, stationary
targets and seeds; the baseline reproduces all prior 7,840 build-64 outcomes
and movement traces. Ten-seed timeouts fall 103 -> 62, and four fresh seeds
fall 37 -> 13. Combined timeouts are 140 -> 75 over 10,976 cases. Some routes
regress, including the original two seeds (15 -> 17 timeouts). Deterministic
replay and all 265,280 AVR differential/ABI cases pass.

An AVR flash comparison permits differences only in the three navigation
arrays and release build number: 124 bytes differ; every machine instruction
and other flash datum remains identical to build 64. Headless combined peak
simulation is 12,440 cycles versus 12,516 due to different navigation paths.
Full-ROM rendering passes 24,000 updates without misses; host/local/client
minimum margins are 6,209 / 27,349 / 4,233 cycles. Browser controls, respawn,
client drain and pixel checks pass. Simulation is outside the rendering guard;
these measurements do not establish displayed FPS or physical hardware timing.

Flash remains 61,434 bytes (6 free), static SRAM 3,871 bytes. The 43-object
native link, original build-54 import replay and private-kernel audit pass.
SPI/raster code and SD/audio bytes are unchanged. Replay restoration arguments
are the same as build 64. See `tests/bot_waypoint_measurement.json` and
`tools/summarize_bot_waypoints.py`. Build 65 is local; build 62 remains public.

## Build 64: bounded nearest search and compact bot helpers

`JnbBotNearest` exits after the first zero score, preserving the original
unsigned-byte score and first-match tie behavior. All 65,536 byte-coordinate
pairs pass against the scalar oracle and ABI harness. Player-address setup
is factored into one local helper; bot-to-bot calls use `RCALL`, with range
enforced by the linker. Bit-conditioned team and enabled-mask shifts replace
short loops, and `JnbBotHold` drops a jump to its next instruction.

The maintained assembly policy adds a recovery jump for a grounded stationary
bot continuing a previously held horizontal direction. Its scalar oracle
uses the same full 16-bit zero-velocity condition. Policy tests now vary all
velocity bits; all 265,280 total nearest/policy/helper cases pass. The original
1,568 movement trials improve from 1,547 to 1,553 completed targets, with
15 timeouts remaining. Across ten seeds, 7,737/7,840 complete versus
7,726/7,840 previously; some individual routes regress. Broad automatic
jumping and shorter intention timers were rejected after measured regressions.

Three fresh bot decisions plus four-player physics/collisions peak at
12,516 headless cycles, down from 13,337 (6.16%). Full-ROM rendering passes
24,000 updates with no misses; maximum-load host and mixed-client margins
remain 6,209 and 4,233 cycles. The local maximum-load fixture executes three
bots and retains 27,321 cycles of minimum rendering margin. Simulation is
outside the render guard; these are emulator measurements, not displayed FPS.

Flash is 61,434 bytes (6 free), static SRAM 3,871 bytes. Native link/replay,
private-kernel integrity, pixel and browser control/respawn checks pass.
SPI timing and the SD/audio bundle are unchanged. Original import replay
uses the same restoration arguments as build 63, including the retained
build-62 bot module and exclusion of `jnb_bot_nav.o`.
See `tests/bot_recovery_measurement.json` and `tools/summarize_bot_recovery.py`.
Build 64 is local; build 62 remains published.

## Build 63: handwritten assembly platform-navigation policy

`gameplay/jnb_bot_nav.S` replaces the direct-pursuit decision routine when
`JNB_BOT_NAV=1`, the default native profile. It retains the existing PRNG,
input-hold mechanism and state arrays. The old policy remains available to
reference/configuration builds. The native link now contains 43 assembly
objects and no project C compilations or LTO objects.

The policy uses eight-pixel observations, committed waypoints, seeded rival
selection and safe alternate routes. Offline AVR physics probes generate
28 anchors, 99 directed actions and a 463-byte packed routing table. Every
selected graph action passes three hold seeds; linked-data validation checks
all 784 route pairs, both route preferences and cycle-free termination.
Graph reachability does not guarantee the online controller reaches every
target: 21 of 1,568 stationary-target trials time out. Completion improves
from 763 to 1,547 trials; deterministic replay and all 199,744 differential
policy/helper cases pass. Line-of-sight perception remains future work.

Fresh decisions for three bots plus four-player physics/collisions peak at
13,337 cycles without interrupts. Full-ROM emulated rendering passes 24,000
updates with zero misses, including a local fixture exercising three bots.
Host/client minimum rendering margins remain 6,209/4,233 cycles; these
network fixtures cover four human host slots and authoritative remote-client
play respectively. They do not measure end-to-end displayed frame rate.

Flash is 61,436 bytes (4 free), static SRAM 3,871 bytes. SPI timing and the
SD/audio bundle are unchanged. Native link/replay and private-kernel audits
pass. The private audit now reports drift in unrelated shared upstream files
while continuing to enforce archive integrity and private build dependencies.
It does not reset other work in the shared kernel.

For original import replay, add
`--baseline-native-source jnb_bot.o=tests/build/bot-nav63-reference62/jnb_bot.S`
and `--exclude-native-object jnb_bot_nav.o` to the build-62 restoration options.
See `tests/bot_navigation_measurement.json` and
`tools/summarize_bot_navigation.py`. Build 63 is local; build 62 is published.

## Build 62: collector size checks and inclusive bounds

Hand-tuned `m18_collect.s` checks both dimensions with a single unsigned
byte-biased OR/range check, then uses width-minus-one and height-minus-one
directly for inclusive clipping endpoints. All existing 1..16 sizes, null and
invalid descriptor behavior, signed coordinate wrap, sorting, overflow and ABI
remain supported. No additional configuration, stack, SRAM or SPI work.

335,649 rectangular AVR cases pass against the retained C reference, including
all width/height byte pairs with both null and valid pointers. The optional
opaque collector passes 578,441 independent pixel-coverage cases. The matched
512-update current-CUEX profile saves 776.17 collector cycles/update (11.57%).
Full-ROM tests pass 22,000 updates with zero misses: minimum host headroom
5,481 -> 6,209 cycles and mixed client 4,164 -> 4,233 cycles. Pixel/foreground,
HUD, sparse-head, edge-pointer and client drain checks pass.

Flash is 61,302 bytes (138 free), down 20 bytes; SRAM remains 3,871. The 42-object
native link and original full build-54 flash replay pass. For replay, also use
`--baseline-native-source m18_collect.o=tests/build/collect62-reference61/m18_collect.s`.
See `tests/collect_bounds_measurement.json` and `tools/summarize_collect_bounds.py`.
Build 62 is local; public build 57 is unchanged. Results are emulator deadlines,
not hardware certification or a real-room startup/late-join claim.

## Build 61: low-byte source stepping in the assembly pixel loop

The nine rabbit frames now align to 16 bytes in both the C asset declaration
and maintained native asset section. Within a clipped 16-byte source row,
`m18_blit.s` uses `INC`/`DEC` on the source low byte instead of two-instruction
full-pointer arithmetic. The next row reloads the high byte. This applies to
both drawing directions and discarded tile segments, without stack/SRAM growth.
The normal build checks the actual linked alignment and asset extent.
`M18_BYTE_STEP_SOURCE_ROWS` defaults to the game-only sprite profile; disabled
code reproduces the original generic instructions and relocations exactly.
General span functions retain full-pointer stepping.

The matched 512-update current-CUEX profile saves 1,001.13 exclusive blitter
cycles/update (4.56%). All 554,370 AVR pixel/clipping/ABI cases pass. Full-ROM
tests have zero misses across 20,000 maximum-load host and 2,000 mixed client
updates, with minimum margins 4,350 -> 5,481 and 3,928 -> 4,164 cycles.
Original pixels, foreground, HUD, sparse heads, edge pointers and client drain
checks pass. These are emulator results; real startup/late join remain outside
the fixture. SPI timing and SD/audio bytes are unchanged.

Flash is 61,322 bytes (118 free), down 36 bytes; static SRAM stays 3,871.
The 42-object native link and full original build-54 import replay pass.
For replay, also use `--baseline-blit-source tests/build/asm61-reference60/m18_blit.s`.
See `tests/source_row_measurement.json` and `tools/summarize_source_rows.py`.
Build 61 remains local; public build 57 is unchanged.

## Build 60: private kernel cleanup

The active private kernel now contains 16 files. Its 306 unused upstream files
are preserved, hash-verified, in `kernel-reference/unused-upstream.tar.gz` with
the original native/reference dependency closure. Shared sources are unchanged.
Only the Mode-18 private profile remains; other video modes need an external
full kernel and explicit reference configuration.

Kernel startup and the UART enqueue hook are now hand-maintained in
`kernel/startup.s`, `io_table.inc`, and `uart_tx.s`, included at their original
positions in `assembly/support.s`. The I/O table is byte-identical to build 59.
Startup saves 149 cycles (488 -> 339); enqueue saves three cycles on success
(25 -> 22) and four when full (19 -> 15), preserving payload-before-head ordering
and the register ABI. No raster, SPI timing, extra stack or SRAM change.

102,400 AVR UART/ABI/guard cases and actual startup I/O traces pass. Original
build-54 import replay and the 42-object native link pass. Current-CUEX tests
cover 22,000 render updates with zero misses; the small enqueue saving does not
establish a better worst-case frame margin. Flash is 61,358 bytes (82 free),
SRAM 3,871. Build 60 remains local; public build 57 is unchanged.
See `tests/kernel_cleanup_measurement.json`. The older `uzeboxCore.c` is retained
solely for scalar/configuration reference; production already has no project C.

## Build 59: optional last-drawn butterfly (local candidate)

One original 8x8 yellow butterfly uses six original frames and world-space drift.
Its independent final pass runs after primary sprites/foreground, reuses cells
and preflights the whole 1..4-cell footprint. A full pool, insufficient cells,
clipping or low remaining time skips the entire decoration without setting
overflow. The four rabbit slots and 36-tile pool remain unchanged. New sparse
entries and hot heads are finalized under the existing loading guard.

`gameplay/jnb_butterfly.s` is maintained native emission from the retained scalar
reference; `jnb_butterfly_heads.s` is hand-written. The production HUD body is
specialized to its sole arena-map caller and shrinks 390 -> 144 bytes. The game's
primary dispatcher rejects unsupported shapes, letting the unused general
compositor be discarded; explicit generic profiles retain it. Generation flags
and source hashes are in `gameplay/BUTTERFLY_BASELINE.json`. All 42 production
objects are native assembly; no project C frontend or LTO bytecode is used.

All 42,752 AVR admission/pixel/ABI/HUD cases pass. Current-CUEX full-ROM tests
pass 26,000 updates with zero deadline misses: 20,000 maximum-load host,
4,000 mixed-load host, 2,000 mixed-load client. The butterfly is drawn in 2,979
mixed updates. Minimum margins are 4,292 / 4,361 / 3,928 cycles, with full original
pixel, HUD, sparse-head and edge-pointer oracles. Client records drain completely.
Browser animation and minimum-RAM respawn checks pass. These are emulated
render deadlines, not hardware certification or a displayed-FPS claim.

Flash: 61,372 / 61,440 bytes (68 free), static SRAM 3,871. Observed peak stack:
146 bytes, minimum headroom 78. Bulk SPI timing and SD/audio assets are unchanged.
ROM: `07da98961bf3535f020f9fa2822a00d96badeeef8d8d0bfddecaa37f4e244c8f`.
See `tests/butterfly_measurement.json`, `tools/summarize_butterfly.py` and
`tests/run_avr_butterflies.py`. The original native import replay restores the
retained render sources using `--baseline-render-directory`, plus the earlier
`--baseline-mix-source`; it still matches the entire original build-54 flash.
Build 59 is unpublished; public remains build 57. The live-room E1 issue remains.

## Build 58: exact SFX scaling lookup (local candidate)

`audio/jnb_mix.s` uses a 256-byte flash table for the exact signed
`trunc((sample-128)*3/4)` result, replacing per-sample multiply/divide work.
PCM values, saturation, sample rate and receive-before-transmit sequencing are
unchanged. No SRAM/stack is added. Mixer SPI reads wait at least 24 cycles and
writes are at least 25 cycles apart; bulk SPI retains build 57's 17-cycle timing.

All 10,240 AVR/SPI unit cases pass across IRQ-off and real timer-ISR runs.
Each mode covers every PCM pair and all byte-sized counts/output alignments,
with independent C output, retained build-57 assembly, guards and ABI checks.
Timed calls with the same wrapper use 11.09% fewer cycles without interrupts.

Current-CUEX maximum-load target checks pass 24,000 rendering updates with zero
deadline misses and full pixel/HUD/edge oracles. Matched 20,000-case host minimum
margin improves 1,839 -> 4,159 cycles. Seed-7 host and client minima are 4,401 and
9,268 cycles. Peak stack remains 138 bytes. ISR/service phase contributes to
margin changes; these are emulator deadlines, not displayed FPS/hardware proof.

The native harness supports current CUEX's separate RX/TX readiness callbacks
and initializes UDRE for its explicitly idle seeded UART. RX/TX and accepted
record checks remain enforced; all matched checks record identical core hashes.
Controls, respawn and audio playback pass. Client traffic drains completely.

Flash is 61,346 / 61,440 bytes (94 free), static SRAM 3,871 bytes. The native-only
40-object audit and linked timing/memory gates pass. Original import replay
restores the retained mixer with `--baseline-mix-source`; it still reproduces
the complete original build-54 flash image. The SD/audio bundle is unchanged.
ROM: `21b08629b419e17ef5db1682bf615c0d4d37be812cd959b88a229841e20fede2`.
See `tests/sfx_lookup_measurement.json`, `tools/summarize_sfx_lookup.py` and
`tests/run_avr_sfx_mix.py`. Build 58 is unpublished; public remains build 57.
The pre-existing live-room E1 startup error remains outside this optimization.

## Build 57: restore 17-cycle bulk SPI timing

Build 56 is withdrawn: its 16-cycle bulk-write spacing and final chip-select
hold do not meet the project's hardware requirement. Emulator-only passes
did not establish hardware suitability. Do not use the build-56 ROM or review
archive on hardware.

`tools/build_spi_bulk.py` restores the previous 17-cycle data-write spacing
and final hold. The complete linked program/data matches build 55 byte-for-byte
apart from the release identifier, and the entire appended SD/audio bundle
is identical. Production still assembles from native AVR sources.

All 29,216 SPI checks pass across 128 KiB / 4 MiB RAM with and without a real
timer ISR. The harness now enforces a 17-cycle minimum for bulk writes and CS
hold; the withdrawn 16-cycle implementation fails that guard. Linked raster
timing, memory and native-link checks pass. These checks are emulator validation,
not a claim of new physical hardware testing. Build 55's rendering evidence
remains the baseline; a new rendering speed improvement is not claimed.

Flash: 61,102 / 61,440 bytes (338 free). Static SRAM: 3,871 bytes.
ROM SHA256:
`47ea47d3f862e97a5665910ba9e27f7cfa14ce3b698360c182437096719af7aa`.
Report: `tests/spi_hardware_restore.json`.
Reproduce: `tools/check_spi_restore.py` and `tests/run_avr_spi_bulk.py`.
Published on 2026-10-30, replacing build 32. The previously observed live-room
E1 startup error is not addressed by this timing restoration.

## Build 56: withdrawn hardware-incompatible SPI pacing

**Withdrawn:** the 16-cycle implementation below is not suitable for hardware.
Its results describe emulator behavior only. Build 57 restores 17 cycles.

The private `tools/build_spi_bulk.py` overlay removes one NOP from the bulk
write loop. Data writes now reach 16 clocks apart, with a complete 16-clock
final chip-select hold, instead of 17. Interrupts remain enabled; no state,
stack, wire bytes or transactions are added. The read instruction section is
byte-identical to build 55. Both shared and private `kernel/spiram.s` sources
retain SHA256 `785d9a4654b424faae7ac7af702f577aac16938143d827b3126398dcbb01a42b`.

For the same 1,254,664 written bytes per chip-size test, CS-active write time
falls 21,599,536 -> 20,344,872 cycles: exactly one cycle per byte, **5.81%**.
Read time remains 22,865,156 cycles. These are IRQ-off bulk-transfer timings,
not a whole-game speed/FPS claim.

All **29,216 candidate AVR SPI cases** pass: 7,304 cases each for 128 KiB
and 4 MiB chips, with and without a real Timer1 overflow ISR. A further
14,608 baseline cases use the retained build-55 overlay. Coverage includes
all lengths 1..512, lengths through 2,304, all destination alignments, bank
crossings and all 64 bank values. The tests check actual byte transcripts,
counts, CS/transfer timing, collision flags, SRAM/SPI guards, preserved
argument/Z registers, callee registers and interrupt state. Linked test SRAM
is bounded at 2,424 / 2,426 bytes. The nonzero-length API is unchanged.

An earlier read-ahead pipeline passed the IRQ-off byte test but failed the
game's independent edge-pointer oracle at attempt 4 and the IRQ unit at
case 830. An interrupt between starting the next transfer and reading the
previous byte can overwrite the receive latch. That experiment was discarded;
the retained read-before-write instruction sequence is unchanged. An earlier
attempt to sample at 16 clocks also returned stale data. Failed experiments
are excluded from all retained timing/deadline results.

All **70,000 matched rendering updates pass with zero deadline misses**,
36 distinct tiles and independent pixel/HUD/edge checks. Full service through
final audio stays within the guard; pump restore/blocked-raster checks pass.

| Host sweep | Build 55 minimum | Build 56 minimum | Preparation attempts/sec |
| --- | --- | --- | --- |
| Original 2,000 | 3,497 cycles | 3,669 cycles | 60.024 |
| Expanded 20,000 | 1,839 cycles | 2,391 cycles (83.50 us) | 59.932 |
| Seed 7, 2,000 | 2,790 cycles | 2,557 cycles | 59.964 |

Local minimum margins are 22,568 / 22,431 / 26,519 cycles; client minimum is
8,093 cycles. Faster transfers shift ISR/service phase, so individual minima
can decrease even when primitive CPU work falls. Cadence measures preparation
attempts, not displayed FPS. Seeded established-session UART tests do not
prove every state or model real internet latency/loss, setup or physics rate.

The client still accepts 8,234 records at cutoff, with 263 peer-queue bytes
remaining, then drains all 8,256 with an empty final queue. The same 123 sampled
input changes start UART transmission within 0.138 ms; physical polling and
internet/host processing remain outside that measurement. Browser controls and
respawn pass (32 blink transitions in the 128 KiB SFX-only fixture).
Real solo-room startup still reports the pre-existing **E1 invalid request**.
No successful live startup/late join or physical hardware validation is claimed.

Production remains a 40-object native-assembly link with no project C compilation.
Flash is **61,100 / 61,440 bytes** (340 free), static SRAM is **3,871 bytes**,
and the measured peak stack remains 138 bytes. ROM SHA256:
`7bc9a87bf45f789bfa5e81e049bac137982b4c787f0818347144b69f166ba6c0`.
Unpublished; public remains build 32.

The report is `tests/spi_pacing_measurement.json`, reproduced by
`tools/summarize_spi_pacing.py`. SPI tests are `tests/run_avr_spi_bulk.py`;
`--interrupts` enables the timer ISR, and `--baseline55 --overlay
tests/build/spi56-reference55/build_spi_bulk.py` selects the matched baseline.
The native-link audit uses `--build 56 --baseline-spi-object
tests/build/spi56-reference55/spiram.o` to replay the original import without
the new SPI change. The compact review snapshot is
`tests/build/JumpnBump-build56-review.zip`; it excludes emulator/SD scratch trees.

## Build 55: native assembly production build (local candidate)

The canonical production build now assembles every project object from AVR
assembly. `JNB_ALL_ASM=1` is the default; eight C-derived objects have been
replaced by five native sources in `assembly/`. The final link has 40 native
assembly objects, no project C compilation and no LTO bytecode. Existing AVR
startup/arithmetic/memory runtime libraries remain. C sources are retained for
references, tests and explicitly selected configuration variants.

The broad final migration preserves GCC 7.3's native output, including its LTO
decisions. Before hand edits it rebuilt the entire build-54 ROM byte-for-byte;
the audit reproduces equality of the whole linked flash image. This is an
assembly source migration, not a claim that every routine has been hand optimized.
The original hand-written renderer, gameplay, mixer and transport assembly remains.
See `assembly/README.md` and `assembly/LICENSES.md` for the source map and notices.

Two new hand edits in `assembly/audio.s` simplify bounded 32-bit stream remainder
comparisons and make the SFX-only silence fill advance a destination pointer.
They preserve zero-length/wrapping behavior, requests and published ring state,
save 22 flash bytes, and add no SRAM or stack. All 4,096 actual AVR differential
cases pass against the immutable original routine, including complete ring,
workspace, SPI-state and ordered callback arguments, ABI checks and a real timer
ISR. Mean routine time with the same memory-model callbacks falls
13,537 -> 13,337 cycles (1.48%); this is not a real SPI bus or whole-game benchmark.

All **70,000 matched rendering updates pass with zero deadline misses**,
36 distinct tiles and independent pixel/HUD/edge checks. Full service through
final audio remains inside the guard; pump restoration checks pass.

| Host sweep | Build 54 minimum | Build 55 minimum | Preparation attempts/sec |
| --- | --- | --- | --- |
| Original 2,000 | 3,423 cycles | 3,497 cycles | 59.994 |
| Expanded 20,000 | 750 cycles | 1,839 cycles (64.22 us) | 59.932 |
| Seed 7, 2,000 | 2,750 cycles | 2,790 cycles | 60.054 |

Local minimum margins are 22,524 / 22,398 / 26,479 cycles for seed 1, seed 7
and capacity; client minimum is 8,049 cycles. These are preparation attempts,
not displayed FPS or a proof over every state. The synthetic peer models an
established paced UART session, not real internet/server setup, latency, loss
or physics throughput. Interrupt/service phase changes contribute to worst-case
margins; do not equate the full margin change with primitive CPU savings.

The client still accepts 8,234 records at cutoff, with 263 peer-queue bytes
remaining, and drains all 8,256 records afterward with an empty queue.
Drain is excluded from deadline timing. The same 123 sampled input changes start
UART transmission within 0.138 ms; physical polling and internet/host processing
are outside that measurement.

Host regressions, browser controls and respawn protection pass (49 blink
transitions with the 128 KiB SFX-only fixture). Real solo-room startup still
reports the pre-existing **E1 invalid request** at the first host frame.
No successful real startup or late join is claimed. This is an unpublished
candidate; public remains build 32.

The native baseline is explicitly limited to the recorded ATmega644/private-kernel/
Mode-18/Uzenet/audio/36-tile/eight-bit-controller configuration. The build rejects
incompatible flags or changed embedded asset/layout inputs rather than silently
using old constants. Reference/other configurations use
`make -W Makefile JNB_ALL_ASM=0 all` in `default/`; restore production with
`make -W Makefile JNB_ALL_ASM=1 all`. Edit the new assembly sources for
production changes. Do not overwrite hand edits by rerunning the one-time importer.

Build 55 uses **61,102 / 61,440 flash bytes** (338 free), **3,871 static SRAM
bytes** and a measured 138-byte peak stack in these sweeps.
ROM SHA256: `f902eb7b372e99d5080d58335708262286b1d84160d894b61e5f53dbf49d36e9`.
Physical hardware remains untested. The report is
`tests/native_assembly_measurement.json`, reproduced by
`tools/audit_assembly_link.py`, `tests/run_avr_audio_fill.py` and
`tools/summarize_native_assembly.py`. Evidence remains in the `assembly55-*`
test directories. The optional `assembly55-candidate/` copy is incomplete:
the disk filled during archival, and automatic review blocked its cleanup.

## Build 54: private kernel and eight-clock assembly controllers (local candidate)

The complete kernel now lives in `kernel/`, copied from
`C:/uzebox-master/kernel`. The default build uses that private copy.
All 316 original file hashes are recorded in `kernel/UPSTREAM_MANIFEST.json`;
the shared kernel remains unchanged. Before customization, the private copy
rebuilt build 53 byte-for-byte. The linked-object dependency audit confirms
that this game now uses the private kernel.

`kernel/controllers8.S` replaces controller polling with AVR assembly.
Both SNES ports are sampled in parallel with eight clocks, retaining
B/Y/Select/Start/Up/Down/Left/Right. The existing 16-bit cache/API layout stays
intact, with zero upper bytes and an assembly zero-extending getter.
B can still jump; Start and the B+Y+Select+Start reset chord remain available.
The reader preserves shared GPIO bits and settling delays, leaves interrupts
enabled, and adds no private SRAM or stack frame. This ordinary-gamepad preset
omits device probing, mice, multitaps and A/X/L/R. Physical hardware is untested.
See `kernel/README-JUMPNBUMP.md` for configuration and scope.

All **327,680 AVR GPIO/ABI cases pass**, with a real timer ISR active.
The retained stock reference matches build 53's linked C instructions.
Polling takes **338 cycles without an interrupt, versus 685** (50.7% fewer);
observed interrupt-inclusive maxima are 381 versus 728. Both controller APIs,
all low-byte pairs, ignored upper bits, connection states, all byte selectors,
reset dispatch, cache guards, preserved registers and shared port bits are checked.
The getter drops from ten to nine cycles on the port-1 path.
The small test uses 37 bytes of static SRAM and checks its linked memory budget.

All **70,000 matched rendering updates pass with zero deadline misses**,
36 distinct tiles and pixel/HUD/edge checks. Full network service through final
audio remains inside the guard, with pump restoration checks passing.

| Host sweep | Minimum margin | Preparation attempts/sec |
| --- | --- | --- |
| Original 2,000 | 3,423 cycles | 60.054 |
| Expanded 20,000 | 750 cycles (26.19 us) | 59.866 |
| Seed 7, 2,000 | 2,750 cycles | 59.994 |

Local margins are unchanged; client minimum is 7,952 cycles. Controller polling
precedes the measured guard, so the polling CPU reduction is not a uniform
render-headroom gain. Build 53's expanded-host minimum was 837 cycles;
headroom is still tight. These are established-session synthetic UART tests,
not a proof over every state, displayed FPS, or real internet/server timing.
The client still accepts 8,234 records at cutoff and drains all 8,256 afterward,
with the same 263-byte cutoff peer backlog. The same 123 sampled input changes
start UART transmission within 0.137 ms; physical polling and network processing
are outside that measurement.

Host regressions, browser controls and respawn protection pass (58 blink
transitions, 128 KiB SFX-only fixture). The respawn test's silent-ring locator
initially matched four heap regions; it now requires a unique full SRAM match
before fixture writes. Real-room solo startup still fails with the previously
reproduced **E1 invalid request**. Startup/late join are not validated by the
established-session tests. Nothing is published; public remains build 32.

Build 54 uses **61,124 / 61,440 flash bytes** (316 free), **3,871 static SRAM
bytes**, and a measured 138-byte peak stack in these sweeps.
ROM SHA256: `aecc859130508de83985a4e3e4b6d164a6f56484eb01707e5bb0b1ac0a1545a3`.
`make -W Makefile JNB_CONTROLLERS_8BIT=0 all` in `default/` restores the
retained stock C/full-word input path; that configuration compiled successfully,
and the default eight-bit ROM was rebuilt to its identical hash afterward.
Network service, audio loading/refill orchestration, UI/HUD and other kernel
utilities still contain C. This step migrates controller input.

Reproduce with `tests/run_avr_controller8.py`,
`tools/check_private_kernel.py` and `tools/summarize_controllers.py`.
The machine-readable report is `tests/controller_kernel_measurement.json`;
the exact candidate and evidence are retained in
`tests/build/controller54-candidate/`.

## Build 53: assembly frame coordinator and rechecked admission (local candidate)

`videoModeRcProAm/m18_frame.S` now implements the complete production
`M18ProcessSprites` coordinator: flash display-list parsing, initial/duplicate
commands, camera clamps, malformed/stale events, split limits, audio borrowing,
run construction, collection/allocation/restoration, ordered composition and
final publication. Existing pixel/SPI primitives are unchanged. The configured
layout is checked at compile time; other configurations retain the C reference.
The coordinator saves 18 registers and uses 63 scratch bytes, versus the old
94-byte total C frame: eleven fewer stack bytes. Its SP updates use the same
bounded atomic sequence as the compiler. No long interrupt-disabled region,
new global SRAM, changed raster timing or extra SPI ownership is introduced.

`gameplay/jnb_prep.S` replaces the C line estimator and VSync wait. The default
policy now rechecks admission after waiting and requires 90 estimated lines;
idle pumping requires 24..91 lines and checks the fresh flag. This keeps full
service, descriptor preparation, commit and final audio inside the existing
guard. `JNB_STRICT_PREP=0` retains the former 50-line/no-recheck policy;
`JNB_PREP_ADMIT_LINES` sets the rechecked threshold (default 90).

The assembly-only preview still missed 56/512 updates. The old 93-line policy
reached zero misses but only 51.84 attempts/sec, and an upper pump bound alone
did not recover that cadence. A 90-line admission policy allowed the complete
work to finish near the normal field rate. The improvement is a combination
of lower coordinator cost and better scheduling, not language conversion alone.

Matched primary host misses fall 305 -> 0 per 2,000; client 144 -> 0.
The expanded host search passes **0/20,000**, and seed 7 passes **0/2,000**.
All 70,000 primary/extended updates retain 36 distinct tiles and pass independent
pixel/HUD/edge checks. Full service through final audio is included throughout.

| Host sweep | Minimum margin | Preparation attempts/sec |
| --- | --- | --- |
| Original 2,000 | 3,445 cycles | 60.054 |
| Expanded 20,000 | 837 cycles (29.23 us) | 59.938 |
| Seed 7, 2,000 | 2,727 cycles | 59.964 |

These are guarded preparation attempts, not displayed FPS or end-to-end physics
frequency. The sweep models an established UART session with valid paced peer
traffic. It does not prove every possible state or model real internet latency,
loss, connection setup or server physics throughput. Worst measured headroom is
still small; zero misses in these sweeps is not a universal timing guarantee.

All 44,000 local updates pass with zero misses. Minimum margins improve
20,683 -> 22,507 cycles (seed 1), 20,715 -> 22,068 (seed 7), and
25,412 -> 26,367 (capacity). Mean local full preparation falls
134,190 -> 132,781 cycles (1.05%); the coordinator's exclusive cost falls
5,842 -> 4,640 cycles (20.6%). The large online elapsed-guard reductions also
remove blocked-raster time and must not be quoted as primitive CPU savings.

No peer records are discarded to get the result. Host acceptance remains 2,063
records in the matched primary sweep; the expanded host accepts 20,063.
The client applies 8,234 rather than 8,252 records at the timing cutoff, with
263 rather than 30 peer-queue bytes outstanding. Both builds drain all 8,256
offered client records afterward with an empty peer queue. Drain is excluded
from timing; unchanged incoming world-state latency is not claimed. Pump
restoration and blocked-pump-raster checks all pass. All 123 sampled client
input changes start on UART within 0.154 ms in this run; this measures the
device path from Field, not physical polling or network/host processing.

All 606,720 AVR cases pass: two 33,024-case frame suites and two 270,336-case
estimator/wait suites. Frame suites compare 32,768 complete frames each over
512 display lists against C, including wide/overflowing coordinates, small maps,
null/invalid descriptors, clipping, duplicate/stale commands, split caps and
ordered callback arguments. Callback shims clobber all caller-scratch registers;
all preserved registers and r1 are checked. A real Timer1 overflow ISR runs
through conformance, and callback-inclusive timing uses an extended 32-bit
counter. The initial harness retained unused COMMON globals and exhausted AVR
SRAM; that fixture was rejected. The retained fixtures use `-fno-common`, linked
SRAM bounds and two layouts with 1,808 / 2,836 bytes free. No invalid-fixture or
16-bit wrapped-timer measurements are included. Estimator tests cover every
counter/first-line byte pair at four phase values and modeled wait/pump cases
for the new and legacy policies.

Flash is 61,178/61,440, leaving 262 bytes (260 freed from build 52). Static SRAM
remains 3,871. Observed peak stack is 138 bytes locally and online, down from
149 / 176 in the previous sweeps. Host regressions, controls, 128 KiB SFX-only
respawn, linked timing and memory checks pass. Live Room startup still returns
E1/invalid request at solo start, as reproduced with unchanged build 51 during
build 52 validation. This change does not fix live startup or validate late join.

The game is not fully assembly yet. Remaining production C includes network
service/lobby/reply routing; audio loading/refill orchestration; title/menu/HUD,
sprite-descriptor and commit orchestration; camera/map accessors; the generic
compositor fallback and some kernel utilities. These remain the migration work.

Report: `tests/frame_coordinator_measurement.json`. Exact ROM/ELF/sources/logs:
`tests/build/frame53-*`. Unit reproduction: `python3 tests/run_avr_frame.py`
(with optional `--compact`) and `python3 tests/run_avr_prep.py` (optional
`--legacy`). Regenerate the comparison with `python3 tools/summarize_frame.py`.
Public remains build 32; build 53 is not published. The build 42 legacy
asset-validator limitation is unchanged.

## Build 52: assembly input encoder and host pad expansion (local candidate)

`network/jnb_queue_input.S` replaces the early path's C packet construction
and general transport polling with `JnbQueueInput`. It computes the same
CRC-8/ATM using the existing transport table, reserves exactly 17..20 escaped
wire bytes, writes into free UART ring cells and publishes the complete frame
with one atomic byte store to the head. The existing ready-stream/control/
partial-frame gate and ordinary-service fallback remain in C. No SPI, tile
scratch, new SRAM or interrupt masking is involved; the HSync consumer and
baud are unchanged. The 42-byte temporary packet is removed. There are no
saved registers or private frame; nested local calls use at most four transient
return-address bytes beyond the caller's return. The full FIFO reject path
computes CRC before checking credit; the CPU saving below measures successful
queuing, not every possible fallback.

`JnbExpandPads` in `network/jnb_sample.S` replaces the host's variable-shift
loop with two byte iterations, copying each nibble's three input bits directly
to the controller bit positions. It handles every 16-bit input pattern, writes
exactly four bytes, returns success and is a leaf with no register saves.
C reference paths remain available when assembly is disabled and in host tests.

All 2,060,288 real-AVR cases pass across 32/64/128/256-byte FIFO variants and
an additional 64-byte concurrent-consumer suite. Tests cover every epoch, all
head/credit combinations at eight escape-boundary epochs, all client slots,
compact buttons, independent canonical wire bytes/CRC, complete buffer guards,
all 65,536 packed host patterns and callee-preserved/zero registers. Native
instruction observers require exactly one head publication after every frame
byte is present, or no writes when credit is insufficient. The consumer model
reads only published cells between instructions and consumed 2,829,297 bytes;
it tests ring ownership, while the full-scene runs execute the real HSync ISR.

Over 4,096 successful isolated records with the same measurement wrapper,
default-FIFO queuing falls 1,876.32 -> 648.92 cycles (65.4%); host expansion
248.5 -> 54 cycles (78.3%). Both helpers execute before the VSync wait, outside
the render guard in both builds, so these are not render-guard CPU savings.

Matched client runs contain the same 123 sampled input changes. Median whole
FIFO enqueue falls 0.0732 -> 0.0233 ms; mean 0.3354 -> 0.1999 ms. The complete
frame becomes visible at once. Mean complete UART transmission changes
3.5337 -> 3.4694 ms, but median is essentially unchanged, and maximum changes
14.1100 -> 14.1130 ms. Mean first UART start worsens 0.1512 -> 0.2430 ms,
with two delayed samples instead of one; median changes 0.0480 -> 0.0493 ms.
Raster preemption and fallback remain. This is not a uniform latency win or a
worst-case guarantee. Measurements start at Field's available sample and end
at device FIFO/UART; they exclude physical polling, network/server and host
processing. Native observers validate actual queued/transmitted frame bytes.

All 48,000 primary scenes retain 36 tiles and pass pixel/HUD/edge checks.
The 44,000 local scenes have exactly unchanged elapsed/margin measurements,
with zero misses and minimum margins 20,683/20,715/25,412 cycles for seed 1,
seed 7 and capacity. Host misses increase 283 -> 305 per 2,000; client decrease
146 -> 144. Host worst margin improves -333,917 -> -332,310 cycles; client
worsens -330,275 -> -330,428. Maximum guards change 487,216 -> 486,288 host
and 463,937 -> 464,170 client. Scheduling and idle-pump counts change, so this
is not a uniform worst-load rendering win. Full ordinary service through final
audio remains guarded; client drains all 8,256 offered records after timing,
with no blocked pump rasters or restoration failures. Online acceptance fails.

Flash is 61,438/61,440 (two bytes free, twelve more used than build 51).
Static SRAM remains 3,871; peak observed stack remains 149 local / 176 online.
Host regressions, controls, linked timing/memory checks pass. Initial browser
respawn sampling under concurrent tests counted only six transitions; the
sequential rerun passes with 56 transitions and 128 KiB SFX-only playback.
The live Room test currently fails at solo startup with E1/invalid request in
both the exact unchanged build 51 ROM and build 53. Candidate recheck also
fails. This startup failure is not fixed here; successful live admission is
not claimed. The logs and baseline ROM identity are retained in the report.

Exact candidate, sources and logs: `tests/build/queue52-*`.
Report: `tests/input_assembly_measurement.json`. Reproduce unit coverage with
`python3 tests/run_avr_queue_input.py --size 64` (also 32/128/256), adding
`--consume` for the modeled consumer. Rebuild the comparison with
`python3 tools/summarize_input_assembly.py`. The live test accepts optional
`JNB_ROM` and `JNB_SYMBOLS` paths for unchanged-baseline diagnosis. Public
remains build 32; build 52 is not published. The build 42 legacy asset-validator
limitation is unchanged.

## Build 51: send sampled input before rendering (local candidate)

Client input previously waited until the later render-preparation network
service, although the UART ring itself already drains during HSync. With
`JNB_EARLY_INPUT=1`, `JnbUzeNet_Field` now queues an input frame as soon as the
controller sample reaches it, including fields without a fresh host world.
The host also uses that field's fresh local input for both press and release,
rather than the preceding service sample. BTN_B and BTN_UP both map to jump.

The ordinary service caches the epoch and permission only when the active
stream is ready, with no pending control transaction, partial encoded frame
or unfinished capture. The early path uses the existing AVR assembly snapshot,
CRC and transport encoder with a stack-local 42-byte packet. Its unused RX
bytes hold the body; exact escaped FIFO reservation requires 17..20 bytes.
Only the foreground produces TX bytes, so ISR consumption can only increase
available space. A full frame is copied before returning; no borrowed stack
pointer survives. The path performs no SPI access or tile scratch borrowing.
Busy/full cases retain ordinary service fallback. Frame reservation prevents
queue failure/interleaving, but does not prevent a raster ISR pausing encoding.

Matched 2,000-update client runs contain 123 identical sampled input changes:

| Sample to device endpoint | Mean before -> after | Maximum before -> after |
| --- | --- | --- |
| Complete FIFO enqueue | 11.030 -> 0.335 ms | 12.184 -> 10.830 ms |
| First UART byte starts | 11.013 -> 0.151 ms | 12.189 -> 10.823 ms |
| Input pad byte completes | 13.289 -> 2.580 ms | 14.523 -> 13.157 ms |
| Entire UART frame completes | 14.242 -> 3.534 ms | 15.476 -> 14.110 ms |

122/123 candidate events start on UART within 1 ms. Three queue completions
exceed 1 ms: two start promptly but pause mid-enqueue, consistent with raster
preemption; one begins late. These are measured samples, not a worst-case
latency guarantee. Timing starts when a controller sample reaches Field and
ends at the device FIFO/UART. It excludes controller polling interval, WiFi,
internet, server and remote host processing. The native observer parses the
actual queued and transmitted bytes, checking payload, escaping and CRC; it
does not substitute a sender or add emulated work. Baud remains unchanged.

All 609,408 functional cases pass across normal/physical button mappings and
ASAN+UBSAN. Coverage includes every epoch, all raw button values, all client
slots, exact FIFO credits, fallback/readiness, guards and fresh host releases.
These tests are included in `make host-test`. Controls, 128 KiB SFX-only
respawn, live Room start/late join/retry, linked timing and memory checks pass.

All 48,000 primary scenes retain 36 tiles and pass pixel/HUD/edge checks.
All 44,000 local updates remain on time with unchanged timings and minimum
margins 20,683/20,715 cycles (seeds 1/7), 25,412 capacity. Host misses fall
319 -> 283 per 2,000; client 177 -> 146. Online deadline acceptance still fails.
Worst host margin changes -333,283 -> -333,917 and maximum elapsed guard
485,486 -> 487,216 cycles; client margin -332,050 -> -330,275, maximum guard
462,866 -> 463,937. Fewer misses do not imply a uniformly improved worst case.
Full ordinary service through final audio remains guarded. Early encoding is
before the VSync wait, outside that guard: guard gains include rescheduling,
not just CPU savings. Client drains all 8,256 offered records; no pump restore
failures or blocked pump rasters occur. Guard cadence remains near 60/sec,
which is not a displayed-FPS claim.

Flash is 61,426/61,440 (14 bytes free); static SRAM remains 3,871, observed
stack 149 local / 176 online, including the early input path. Report and exact
candidate: `tests/input_latency_measurement.json`, `tests/build/input51-*`.
Reproduce UART observations with `python3 tools/run_render_deadline.py
--suite search --network client --attempts 2000 --input-latency
--network-drain-audit --profile --output tests/build/input51-recheck`.
Regenerate the comparison with `python3 tools/summarize_input_latency.py`.
Set `JNB_EARLY_INPUT=0` to retain service-only client queuing. Public remains
build 32. The build 42 legacy asset-validator limitation is unchanged.

## Build 50: private bulk SPI write timing

The project now generates `default/spiram_bulk.s` from the shared kernel using
`tools/build_spi_bulk.py`. It verifies the complete normalized read/write
bodies before making a single instruction change: removing the padding NOP
before the bulk-write source load. Bulk data writes are 17 rather than 18
CPU cycles apart. The original bulk-read code, final write hold, command,
address and data counts, register contract, stack, interrupt state and SPI
ownership remain unchanged. The shared kernel source is untouched. Use
`make -W Makefile JNB_FAST_SPI_BULK=0 all` for the original bulk loops.

An initial candidate also shortened a read wait to 16 cycles. The new test
caught stale data in its length-two case, and the full scene edge oracle
rejected it at the first attempt. That read change was removed before the
retained measurements. The failed candidate/source/log are archived separately
under `tests/build/spi50-rejected-early-read`; its results are not included in
the selected candidate. Original reads remain at the measured safe timing.

All 29,216 real-AVR/SPI cases pass across original/optimized code and 128 KiB /
4 MiB devices. They cover every length 1..512, production lengths including
88/135/512, large transfers through 2,304 bytes, sixteen buffer offsets,
all 64 banks, address/bank/chip wraps and explicit register canaries. Every
command/address/data byte, read and CS transition is checked. Memory and guards
match the independent oracle; no write collisions, extra reads or extra data
writes occur. Each suite checks 1,254,664 read and 1,254,664 write bytes.
Minimum read and final-hold delays remain 17 cycles. The matched reference
and candidate transcripts have identical case signatures and transfer counts.

The local improvement is small: mean complete preparation falls
134,238 -> 134,190 cycles (0.036%). All 44,000 local maximum-load updates
meet their deadline. Minimum margins change 20,690/20,690 -> 20,683/20,715
for seeds 1/7, and 24,397 -> 25,412 in capacity. The smallest local margin is
seven cycles lower, so this is not a uniform worst-case headroom improvement.
All 48,000 primary scenes pass pixel/HUD/edge checks.

Host misses fall 340 -> 319 per 2,000; client 188 -> 177. Online acceptance
still fails. Minimum margins improve -334,065 -> -333,283 host and
-332,252 -> -332,050 client. Maximum elapsed guards fall 486,635 -> 485,486
host and 463,995 -> 462,866 client. Mean full service changes
18,790 -> 18,486 host / 15,443 -> 15,062 client cycles; these include scheduling
and batching effects. Full elapsed guards also include fallback rasters, so
mean guard changes are not isolated primitive CPU savings. Guard-attempt
cadence stays near 60.05/sec, not displayed FPS.

Full service through final audio fill, wait policy, UART baud and per-attempt
offers remain unchanged. Client applies 8,250 records at cutoff in both builds
and drains all 8,256 offered records afterward with an empty peer queue.
Drain work is excluded from timing. Pump restoration checks pass without
blocked rasters. See `tests/spi_bulk_measurement.json`.

Flash falls two bytes to 61,168/61,440, leaving 272 bytes; SRAM remains 3,871.
Observed stack remains 149 local / 176 online. Host regressions, controls,
128 KiB SFX-only respawn, live Room start/late join/retry, linked timing and
memory checks pass. The exact retained candidate and raw results are under
`tests/build/spi50-*`. Public remains build 32. The legacy asset-validator
limitation under build 42 is unchanged.

## Build 49: cheaper material-pixel steps and row calls

`M18_BYTE_STEP_RAM_ROWS=1` replaces ADIW X,1 with INC XL in the unrolled
material-row pixel steps. The existing eight-byte-aligned RAM-tile base and
64-byte tile stride make every row eight-byte aligned. A segment stops at or
before that row's end, so low-byte wrap can occur only after its final pixel;
X is reconstructed from the next RAM tile before another access. The final
pointer is caller-scratch. This saves one cycle per processed allocated pixel,
including transparent ones. The build checks the linked RAM alignment. Setting
the flag to 0 retains full pointer increments; standalone assembly defaults to
0. Generic destination-span functions keep their original full-width stepping.

`M18CompositeMaterialRows` calls the private
`M18BlitMaterialRowScratchMask` entry, which may clobber the consumed r14:r15
count/flip arguments. The next strip row reloads those registers, and the
outer strip frame preserves the caller's original values. Four registers are
saved instead of six, saving eight cycles and two stack bytes per row call.
The public row entry wraps the private body to retain the full AVR calling
contract; non-strip public calls cost eight more cycles and two stack bytes
than build 48. No SRAM, SPI behavior, pixels, draw order, foreground handling
or interrupt masking changes.

All 1,551,110 real-AVR pixel/register cases pass: four 221,185-case row suites
and two 333,185-case whole-strip suites. Row tests cover both entry contracts,
aligned/generic palettes and full/byte pointer steps. New combinations exercise
all 36 destination tiles, eight tile rows, eight pixel offsets, sixteen lengths
and both directions. Each row suite includes 2,448 page-end pixel positions,
1,458 opaque, checked against an independent native full-tile oracle. Public
and private ABI checks enforce their respective preserved-register contracts.
Whole strips retain complete mask, flip, foreground-call and input guards.

Mean complete local preparation falls 135,903 -> 134,238 cycles (1.23%).
All 44,000 local maximum-load updates meet the deadline. Minimum margins
improve 18,900/18,997 -> 20,690/20,690 for seeds 1/7, and
23,624 -> 24,397 in capacity. All 48,000 primary scenes pass pixel/HUD/edge
checks. Host misses fall 639 -> 340 per 2,000; client 246 -> 188. Online
acceptance still fails. Minimum online margins improve -350,256 -> -334,065
host and -334,036 -> -332,252 client. Maximum elapsed guards fall
490,097 -> 486,635 host and 472,015 -> 463,995 client. Online mean guards
include fallback rasters and are not isolated sprite CPU savings; client
service alone averages slightly more cycles as scheduling changes.

Guard-attempt cadence stays near 60.05/sec, not displayed FPS. Full service
through final audio fill, wait policy, UART baud and per-attempt offers are
unchanged. Client accepts 8,250 records at cutoff in both builds, and both
drain all 8,256 offered records with empty peer queues. Post-cutoff drain
work is excluded from deadline measurements. Pump restoration checks pass
without blocked rasters. See `tests/material_step_measurement.json`.

Flash grows six bytes to 61,170/61,440, leaving 270 bytes; SRAM remains 3,871.
Observed stack falls 151 -> 149 local / 178 -> 176 online. Host regressions,
controls, 128 KiB SFX-only respawn, live Room start/late join/retry, linked
timing and memory checks pass. The exact candidate and raw results are under
`tests/build/row49-*`. Public remains build 32. The legacy asset-validator
limitation under build 42 is unchanged.

## Build 48: assembly snapshot application

`JnbApplyWorld` moves received-world validation and selected-player updates
out of C. It checks epoch first, then spring and every selected player's
coordinates/animation before any mutation or sound. Stale epochs return
without applying; invalid worlds return to the existing C error handling.
Valid worlds update only wire fields, preserving velocities, pads, respawn
and historical fields. C still publishes the network changed/loaded flags.

Player slots retain their original order and death/splash/jump sound priority.
Each sound runs before that player's fields change; spring sound and header
updates follow all selected players. The helper supports both existing player
layouts, uses six saved register bytes only after successful validation, and
adds no SRAM, SPI operations or interrupt masking. Compile-time assertions
bind coordinates, animation, spring and sound constants to the assembly.

All 739,936 real-AVR cases pass, 369,968 for each layout. Tests cover every
16-bit X/Y value, animation bytes and masks, stale/invalid metadata, old/new
state and animation transitions, random worlds, pointer/page carries, complete
input/output guards and saved registers. A callback records full player/global
snapshots at every sound, then deliberately destroys all caller-scratch
registers. Rejected worlds must preserve every player and emit no sounds.
The longer trace suite uses its own 16-million-step emulator budget.

Isolated successful application averages 322 vs 535 C-reference cycles for
audio players, and 270 vs 433 for legacy players, using identical timer/call
wrappers and no SFX transitions or interrupts. Full client service averages
16,285 -> 15,255 cycles. Client deadline misses fall 301 -> 246 per 2,000;
minimum margin improves -334,720 -> -334,036 and maximum elapsed guard
474,199 -> 472,015 cycles. Online acceptance still fails. Guard-attempt
cadence remains about 60.05/sec, not displayed FPS; elapsed guards include
fallback rasters and their mean changes are not isolated CPU savings.

All 44,000 local maximum-load preparations remain on time, with minimum
headroom 18,900 cycles. Local and host timing CSVs are byte-for-byte identical
to build 47; host still has 639 misses per 2,000. All 48,000 primary scenes
pass pixel/HUD/edge checks. Full service through final audio fill, waiting
policy, UART baud and per-attempt offered records remain unchanged.

A new opt-in `--network-drain-audit` freezes timing/profile results, stops
new peer offers, then lets normal production code drain queued records.
Matched client replays preserve the complete original timing CSVs. Of 8,256
offered records including warmup, the cutoff contains 8,252 applied in build 47
and 8,250 in build 48; both drain to all 8,256 with empty peer queues and no
protocol error. The two-record cutoff difference is in-flight traffic, not
lost updates. Drain work is excluded from deadline measurements. Audit paths
and counts are retained in `tests/world_apply_measurement.json`.

Flash falls 88 bytes to 61,164/61,440, leaving 276 bytes. Static SRAM remains
3,871 and measured stack 151 local / 178 online. Host regressions, controls,
128 KiB SFX-only respawn, live Room start/late join/retry, linked timing and
memory checks pass. The exact candidate and raw results are under
`tests/build/apply48-*`. Public remains build 32. The legacy asset-validator
limitation under build 42 is unchanged.

## Build 47: assembly world capture and shared sprite frame

`JnbCaptureWorld` now captures the world header and all four players directly
in assembly. It preserves the original field order and skips velocity, pad,
respawn and historical fields. Player offsets/strides come from the existing
`jnb_core_abi.h` contract for both 14-byte audio and 19-byte legacy players.
Only call-clobbered registers are used; the callee-saved spring argument is
read without modification. It adds no stack or SRAM. The original C capture
remains for host/reference and non-assembly configurations.

The sprite dispatcher and row renderer now share the private frame in
`m18_material_frame.inc`. After saving all eighteen registers once, setup
clips/forms the same arguments and tail-jumps to `M18CompositeMaterialRowsSaved`.
The ordinary row entry saves the same frame; its body/restoration is shared.
This removes seven duplicate saved bytes and one nested return address,
saving 33 cycles for each nonempty common strip. Rejected shapes retain the
C fallback; an empty clip restores the complete frame without drawing. The
empty-clip path saves/restores eleven more bytes than build 46, but the
production active-list collector already rejects nonintersecting rectangles.
Drawing order, masks, flips, foreground, allocation and SPI behavior are unchanged.

All 831,329 real-AVR checks pass: 93,968 audio and 99,088 legacy capture
cases, 305,088 dispatch cases and 333,185 complete material-row cases. Capture
checks every epoch value, every byte of every player field, varied pointer
alignment/page carries, output/input guards and saved registers. The isolated
capture routine takes 169 vs 257 C-reference cycles with identical timer/call
wrappers and no interrupts; this is separate from full preparation timing.

Mean complete local preparation falls 136,354 -> 135,903 cycles (0.33%).
All 44,000 local maximum-load preparations finish on time. Minimum margins
improve 18,887/18,394 -> 18,900/18,997 cycles for seeds 1/7, and
22,699 -> 23,624 in capacity. All 48,000 complete scenes pass pixel/HUD/edge
checks. Host misses fall 1,128 -> 639 per 2,000 and client 327 -> 301. Online
acceptance still fails. Host minimum margin improves -380,626 -> -350,256,
but maximum elapsed guard rises 489,454 -> 490,097 cycles; not every worst
network timing measure improves. Network elapsed guards include missed-deadline
fallback rasters, so their mean changes are not isolated foreground CPU savings.

Guard-attempt cadence is about 60.05/sec for both online fixtures, not displayed
FPS. Full network service through final audio fill, wait policy, UART baud and
per-attempt offered records remain unchanged. Accepted state-update counts are
unchanged at 2,063 host / 8,252 client. Pump work still passes restoration checks
without blocked rasters.

Flash grows 30 bytes to 61,252/61,440, leaving 188 bytes; SRAM remains 3,871.
Observed stack falls 160 -> 151 local / 187 -> 178 online. Host regressions,
controls, 128 KiB SFX-only respawn, live Room start/late join/retry, linked timing
and memory checks pass. See `tests/capture_frame_measurement.json` and the
matching `tests/build/capture47-*` artifacts. Public remains build 32. The
legacy asset-validator limitation under build 42 is unchanged.

## Build 46: assembly material-sprite setup

`M18CompositeSpriteRun` moves the common 16x16 material-sprite shape checks
and row-argument setup out of C. It calls the existing assembly clipper, forms
the clipped source bounds, destination row/column and pixel offset, then calls
the existing material-row renderer. Other sprite formats tail-call the original
generic C compositor. Active descriptors have already passed collector support
checks. Drawing order, allocation, masks/flips, foreground, SPI ownership and
interrupt behavior are unchanged. The wrapper preserves seven register bytes;
compile-time assertions bind the descriptor layout. No SRAM is added.

305,088 real-AVR differential/ABI cases pass: every signed 16-bit X and Y,
every fine-X offset, tile row and legal run length across horizontal clipping
positions, random coordinates and six fallback shapes. An independent widened
rectangle oracle checks every material-row argument; fallback calls retain all
six original arguments. Descriptor/map guards and saved registers are checked.
There are 73,888 material calls, 85,714 generic calls and 145,486 empty clips.

Mean complete local preparation falls 140,215 -> 136,354 cycles (2.75%).
All 44,000 local maximum-load preparations meet the deadline. Minimum margins
improve 15,233/14,848 -> 18,887/18,394 cycles for seeds 1/7, and
19,096 -> 22,699 in capacity. All 48,000 complete scenes pass pixel/HUD/edge
checks. Host misses fall 1,597 -> 1,128 per 2,000; client 689 -> 327. Online
acceptance still fails. Guard-attempt cadence is about 59.99 host / 60.06
client per second, not displayed FPS. Full service through final audio fill,
UART baud/per-attempt traffic and the waiting policy remain unchanged. Both
fixtures accept the same state-update counts as build 45. Host service alone
averages slightly more cycles; the larger network mean guard improvement
includes fewer missed-deadline fallback rasters and is not isolated CPU savings.

Flash falls 124 bytes to 61,222/61,440, leaving 218 bytes. Static SRAM remains
3,871; observed stack falls 172 -> 160 local / 199 -> 187 online. Host
regressions, controls, 128 KiB SFX-only respawn, live Room start/late join/retry,
linked timing and memory checks pass. See `tests/sprite_dispatch_measurement.json`;
raw results and the exact candidate are under `tests/build/dispatch46-*`.
Public remains build 32. The legacy asset-validator limitation under build 42
is unchanged.

## Build 45: validated span entry without repeated checks

`M18FetchBackgroundSpanKnown` in `m18_background_setup.s` provides a private
entry for the width-44, nonempty, allocated/consecutive whole-list span that
`M18RestoreSpriteColumns` has already validated. It loads the first RAM index,
forms the original wrapping X term, and branches into the shared address/fetch
body. It preserves the checked entry's seven-argument ABI and return value,
including read-only callee-saved arguments. The walker tail-calls it after
restoring its probe arguments, so no additional stack or SRAM is needed.
General groups still use `M18TryBackgroundSpan` and the C fallback. SPI and
interrupt behavior are unchanged.

The setup differential suite now calls both entries on eligible cases:
291,115 real-AVR cases pass, comprising 151,072 checked calls and 140,043
validated calls. They cover every 16-bit map X/Y value, varied bases/carries,
row/column shapes, exact fetch arguments, input guards and all saved registers.
The walker suite adds an assertion that the validated entry's preconditions
always hold and explicit consecutive-index cases for long spans. All 171,488
walker cases pass, including 329 calls to the validated entry. Its full ordered
restore sequence still matches the original C algorithm.

Mean local seed-1 complete preparation falls 140,551 -> 140,215 cycles (0.24%).
44,000 local maximum-load updates meet the deadline. Minimum margins improve
14,838/14,762 -> 15,233/14,848 for seeds 1/7, with capacity unchanged at 19,096.
All 48,000 complete scenes pass pixel/HUD/edge checks. Host/client misses fall
1,648/699 -> 1,597/689 per 2,000; online timing still fails. Guard-attempt
cadence is about 57.14 host / 60.05 client per second, not rendered FPS. Full
service/final audio and the waiting policy remain unchanged.

Flash grows 18 bytes to 61,346/61,440, static SRAM remains 3,871, and observed
stack remains 172 local / 199 online. Host regressions, controls/respawn,
live Room start/late join/retry, linked timing and memory checks pass. See
`tests/known_span_measurement.json`. Public remains build 32. The existing
legacy asset-validator row-count limitation is documented under build 42.

## Build 44: sorted background-column restoration in assembly

`videoModeRcProAm/m18_restore.s` implements `M18RestoreSpriteColumns`, moving
the sparse-column grouping loop out of the C compositor. It consumes sorted
unique columns in 0..30, skips row-map entries equal to 255, and groups only
adjacent allocated columns. Post-increment map reads remove repeated pointer
adds while preserving call order and all seven restoration arguments.

A whole-list probe checks width 44, consecutive columns and consecutive
allocated RAM indices. On success it restores three transient argument bytes
and tail-calls `M18TryBackgroundSpan`, without a walker or intermediate C
frame. On rejection the general loop saves seven register bytes, retains map
X/Y, cursor and remaining count, and groups allocated spans. It calls the
assembly setup directly, saving first/span in two temporary bytes; a rejected
span reloads its arguments and calls the now-out-of-line
`m18_init_background_run` for the existing fallback behavior. Host and
non-assembly builds retain the C grouping loop. No SRAM, SPI behavior or
interrupt masking changes are introduced.

171,488 AVR differential/ABI cases pass against the original grouping logic:
all subsets of sixteen columns, every contiguous span/single missing-map
position over 31 columns, empty/full lists, and 100,000 randomized cases.
Tests compare exact ordered call records and coordinate/map/row arguments,
untouched arrays/state, and all callee-saved registers including arguments.
The eligibility model covers width 44 and 300 plus consecutive and arbitrary
RAM indices; 351,982 direct and 534,222 C-entry spans execute. Explicit
caller-scratch damage verifies preserved fallback arguments. Full scene
sweeps use real SPI/flash functions.

The first measured walker added about 102 local cycles per update. A tail
call through the C entry was slower in a short comparison; the validated
assembly tail path removes that C prologue. The original measurement remains
in `tests/build/restore44-candidate/first-measurement.json`; final comparisons
use only the separate `restore44-final-*` artifacts.

The selected walker reduces local seed-1 mean complete preparation
140,743 -> 140,551 cycles (0.14%). All 44,000 local maximum-load updates
remain on time. Minimum margins change 14,814/15,179 -> 14,838/14,762 in
seeds 1/7, and 19,279 -> 19,096 in capacity. The smallest overall local margin
is 52 cycles worse; only the average, not every worst case, improves. All
48,000 complete scenes pass pixel/HUD/edge checks. Host/client misses change
1,645/745 -> 1,648/699 per 2,000, so online timing still fails. Guard-attempt
cadence is about 56.81 host / 60.05 client per second, not displayed FPS.
Full service/final audio and the waiting policy are unchanged.

Flash grows 180 bytes to 61,328/61,440; static SRAM remains 3,871 and observed
stack remains 172 local / 199 online. Host regressions, controls/respawn,
live Room start/late join/retry, linked timing and memory checks pass. See
`tests/column_restore_measurement.json`. Public remains build 32. The existing
legacy asset-validator row-count limitation remains documented under build 42.

## Build 43: source clipping in assembly

`videoModeRcProAm/m18_clip.s` implements `M18ClipSpriteRun`. It is selected
only for AVR/audio assembly rendering with maximum width/height <=16; all
other configurations retain the original C clipping. The C entry still checks
descriptor support before calling it. Inclusive viewport-run bounds produce
four bytes in the normal AVR small-struct return registers r22..25: source X,
source Y, visible width and visible height. Width zero denotes an empty result.
The viewport is fixed at 240x168 and the run must be nonempty and within it.
Compile-time checks bind the return size and descriptor/viewport layout.

The helper rejects far-offscreen positions before subtracting source offsets,
so full signed 16-bit coordinates do not overflow intermediate source bounds.
For an intersecting 1..16 sprite, the remaining offsets/extents fit in bytes.
It uses only call-clobbered registers, with no stack, SRAM, SPI, multiply or
interrupt masking. The compositor reconstructs its source endpoints and uses
the existing stride/mask/flip/foreground paths.

296,864 real-AVR differential/ABI cases pass against an independent widened
rectangle-intersection oracle. Cases exhaust all 16-bit X and Y values, all
1..16 width/height combinations with varied edge positions, random full-range
and near-viewport positions, valid run bounds, descriptor guards and all
callee-saved registers. All 48,000 complete scene pixel/HUD/edge checks pass.

44,000 local maximum-load updates meet the deadline. Mean seed-1 complete
preparation improves 140,969 -> 140,743 cycles (0.2%). Minimum margins improve
14,703/14,812 -> 14,814/15,179 for seeds 1/7 and 19,165 -> 19,279 in capacity.
Host/client misses fall 1,651/751 -> 1,645/745 per 2,000, but online acceptance
still fails. Host guard-attempt cadence is about 56.74/sec, client 60.05; this
is not displayed FPS. Full service/final audio and the wait policy are unchanged.

Flash remains 61,148/61,440 and static SRAM 3,871. Observed stack falls
174 -> 172 local / 201 -> 199 online. Host regressions, controls/respawn,
live Room start/late join/retry, linked timing and memory checks pass. See
`tests/sprite_clip_measurement.json`. Public remains build 32. The pre-existing
legacy asset-validator row-count limitation is documented under build 42.

## Build 42: one-cycle material palette indexing

The production material palette is now 16-byte aligned, and all its material
IDs fit in the low nibble. `M18_ALIGNED_MATERIAL_PALETTES=1` replaces the
unrolled row blitter's ADD/ADC address step with OR. This saves one instruction
clock per opaque pixel and 32 flash bytes across the two traversal directions.
No extra branches, stack, SRAM or interrupt masking are introduced. Flag 0
retains the generic lookup for arbitrary palettes/IDs. Standalone span blitters
remain generic. The generator emits alignment, and the linked memory checker
enforces the palette size/alignment and every rabbit material byte's range.

Generic and aligned row/strip paths pass 961,284 real-AVR pixel/ABI cases.
The row test now exercises palette byte offsets 0..255 (including page carries)
in generic mode and all sixteen aligned offsets in optimized mode. Strip tests
retain flips, masks, clipping, map holes, overlap, foreground decisions and
register checks. A focused asset validator reconstructs all 9,216 original
sprite pixels, and the report checks linked sprite/mask/palette bytes against
build 41 to establish that only layout/indexing changed.

Mean complete local preparation falls 141,547 -> 140,969 cycles (0.4%). All
44,000 local maximum-load updates meet the deadline. Minimum margins improve
13,586/13,478 -> 14,703/14,812 in seeds 1/7, and 19,069 -> 19,165 in capacity.
All 48,000 local/network scenes pass pixel/HUD/edge checks. Client misses fall
764 -> 751 per 2,000, while host rises 1,630 -> 1,651. Online timing still
fails; wait policy and full service/final-audio guard are unchanged. Attempt
cadence is about 56.47 host / 60.05 client per second, not displayed FPS.

Flash is 61,148/61,440, static SRAM 3,871, observed stack 174 local / 201 online.
Host regressions, controls/respawn, live Room start/late join/retry, linked timing
and memory checks pass. The optional old full asset validator fails its stale
2,872-background-row assertion (current unchanged assets have 3,107); focused
sprite reconstruction, linked asset equality and full scene oracles pass.
See `tests/palette_alignment_measurement.json`. Public remains build 32.

## Build 41: background-span validation and address setup in assembly

`videoModeRcProAm/m18_background_setup.s` implements `M18TryBackgroundSpan`.
The existing C entry keeps zero-count checks, column clamping and fallback
row restoration. The helper checks width 44 and consecutive allocation,
computes the low 24 bits of base + map_y*704 + first_py*88 + the original
16-bit wrapping X term, and prepares the destination pointer and span ABI.
Its caller supplies a nonempty span within the 31-cell map and valid tile-row
range. Unsupported widths, 0xff first tiles and broken contiguity return zero
without fetching, allowing the unchanged C fallback. State offsets and tile
dimensions are checked at compile time.

The seven arguments include read-only callee-saved registers for the map,
first pixel row and row count. The helper saves only r16 while reusing it for
the span reader's column argument, restores it after the call, and clears r1
after every multiply chain before calling out. No new SRAM or interrupt
masking is added. The SPI/flash reader and wait policy are unchanged.

151,072 real-AVR cases compare eligibility and exact span-call arguments
against the old calculation. Successful spans cover every 16-bit map X/Y,
varied full 32-bit bases and address carries, varied valid column/row shapes;
20,000 additional cases mix valid and fallback paths, including width 300
whose low byte also equals 44. Tests check preserved map/state bytes and all
callee-saved registers, including argument-bearing ones. The span reader is
stubbed in this unit test; the full scene sweeps exercise actual SPI/flash.

Local seed-1 mean complete preparation falls 142,666 -> 141,547 cycles (0.8%).
All 44,000 local maximum-load updates remain on time. Minimum margins rise
12,924/13,335 -> 13,586/13,478 for seeds 1/7, and 18,329 -> 19,069 in the
capacity sweep. All 48,000 local/network scenes pass pixel/HUD/edge checks.
Host/client misses improve 1,641/967 -> 1,630/764 per 2,000, but online timing
still fails. Guard-attempt cadence is about 56.18 host / 60.05 client per
second, not rendered FPS; full service and final audio remain in the guard.

Flash is 61,180/61,440, 42 bytes less, and static SRAM remains 3,871. Observed
stack falls 176 -> 174 local / 203 -> 201 online despite the helper's saved
register, because the surrounding C call frame shrinks. Host regressions,
browser controls/SFX-only respawn, live Room start/late join/retry, linked
timing and memory checks pass. Removing an unused-typedef warning reproduces
the measured ROM byte for byte. See `tests/background_setup_measurement.json`.
Public hosting remains build 32.

## Build 40: controller sampling and stale-input aging in assembly

`network/jnb_sample.S` implements `JnbNetSample` for the per-service input
sampler. The header retains the original compact/age/pack loop as the C
reference and fallback, and checks AVR physical button constants. The new
routine compacts LEFT/RIGHT/UP/B into local bits 0/1/2, advances only ages
1..3 when requested by flag bit 1, and releases remote inputs at age >= 120.
It preserves the original update-before-stale-check behavior at 119 -> 120;
values already above 120 are unchanged. Three unrolled remote slots pack
directly into the output nibbles. Only call-clobbered registers are modified,
with no private stack, new SRAM or interrupt masking.

The remaining C sampler retains session run/change bookkeeping and clears the
advance flag after each sample, so the second sample in service does not age
inputs again. No protocol or wait-policy changes are involved. The include
is placed after all fail() sites, preserving their existing diagnostic line
numbers. C output bookkeeping moves after the pure pad/age helper; there are
no intervening callbacks or interrupt consumers of that bookkeeping.

369,696 real-AVR differential/ABI cases pass, covering every pad byte and age
value, advance flags, 119/120 boundary combinations, random states, all output
guards and unchanged local age/remote pad bytes. The 4,096-sample benchmark
averages 74.3 assembly / 283.2 reference clocks, including the same timer and
indirect-call wrapper, excluding interrupts. Flash is 61,222/61,440, 34 bytes
more than build 39; static SRAM remains 3,871.

At matched maximum render load, client misses improve 1,056 -> 967 per 2,000,
while host worsens 1,634 -> 1,641. Average service falls 18,490 -> 18,118
client / 19,638 -> 19,336 host cycles. Attempt cadence is approximately
60.05 client / 55.42 host per second, not rendered FPS. Online timing still
fails. Full network service and final audio fill remain inside the unchanged
deadline guard. See `tests/net_sample_measurement.json`. Public remains build 32.

All 44,000 local maximum-load updates meet the deadline with unchanged minimum
margins of 12,924/13,335/18,329 cycles. All 48,000 scene pixel/HUD/edge checks,
host regressions, browser controls/SFX-only respawn, live Room start/late join/
retry, linked timing and memory checks pass. Observed stack remains 176 local
/ 203 online bytes, with 225 bytes statically reserved.

## Build 39: snapshot packing in assembly

`JnbStreamPack` in `network/jnb_stream.S` replaces the portable packer only for
AVR with `JNB_ASM_GAME=1`. Both codec directions are now assembly in production;
the unchanged C functions remain the differential references. Direct bit
rearrangement replaces repeated coordinate shifts and builds the signed Y
bias by XOR of the high coordinate nibble. This preserves the full C behavior
for every 16-bit coordinate, not just in-bounds gameplay. The eleven wire bytes
and all metadata remain identical. Its fifth ABI argument, frame in r16, is
read-only; only call-clobbered registers are modified. There is no private
stack, new SRAM or interrupt masking.

237,984 encoder cases pass on the AVR core, covering all X/Y bit patterns,
all byte values in each state/argument field, random inputs, source preservation,
destination guards and all callee-saved registers including r16. A 4,096-record
benchmark measures 89 assembly / 182 reference clocks with the same timer and
indirect-call wrapper, excluding interrupts; this is not full service timing.
The decoder's 237,984-case suite remains unchanged and passes. Flash falls
86 bytes to 61,188/61,440 and static SRAM remains 3,871.

The matched maximum-load host fixture improves 1,649 -> 1,634 late updates
per 2,000, while client worsens 1,032 -> 1,056. Average service falls
20,471 -> 19,638 host / 18,596 -> 18,490 client cycles. Guard-attempt cadence
is about 55.05 host / 60.06 client per second (before 54.64 / 60.05); this
is not rendered FPS. The result is mixed and online acceptance still fails.
Full service and final audio fill remain inside the deadline guard, with no
wait-policy change. Compare `tests/stream_pack_measurement.json`.
Public hosting remains build 32.

All 44,000 local maximum-load updates remain on time with unchanged margins
of 12,924/13,335/18,329 cycles. All 48,000 pixel/HUD/edge checks, host
regressions, controls/respawn, live Room start/late join/retry, linked timing
and memory checks pass. Observed stack remains 176 local / 203 online bytes,
with 225 bytes statically reserved.

## Build 38: snapshot unpacking in assembly

`network/jnb_stream.S` implements `JnbStreamUnpack`, selected by the existing
header only for AVR with `JNB_ASM_GAME=1`. The unchanged portable function
remains the host/reference fallback. The assembly rearranges the packed bits
directly into Q10.6 X/Y, with the signed Y bias as XOR 0x80 in its high byte.
Validated ten-bit whole coordinates plus six fractional bits span exactly
-32768..32767, so the C decoder's widened intermediate is unnecessary.
It retains every metadata check, the unsigned X <= 21567 and signed Y <= 17408
limits, and commits only after all checks succeed. Z reads the record and X
writes the state; only call-clobbered registers are used, no stack or new SRAM.

237,984 real-AVR differential cases pass: all 16-bit X and Y values, all byte
values at every record offset with varied valid peers, random valid/malformed
records, unchanged input/destination guards and callee-save/zero-register
checks. A 4,096-valid-record benchmark using the same timer/indirect-call
wrapper measures 109 assembly versus 223 reference clocks per call. These
include wrapper overhead, exclude interrupts and are not a production service
timing claim. Flash is 61,274/61,440 (76 bytes less), static SRAM 3,871.

The matched complete-guard client fixture improves 1,158 -> 1,032 late updates
per 2,000, while host worsens 1,623 -> 1,649. Average service falls
19,542 -> 18,596 client / 20,529 -> 20,471 host cycles. Guard attempt cadence
is about 60.05 client / 54.64 host per second, not displayed FPS. Online timing
still fails; the wait policy and full service/audio guard are unchanged.
44,000 local maximum-load updates remain on time with unchanged margins;
48,000 pixel/HUD/edge checks, host regressions, controls/respawn, live Room
start/late join/retry, linked timing and memory checks pass. Observed stack
remains 176 local / 203 online bytes. See `tests/stream_decode_measurement.json`.
Public hosting remains build 32.

## Build 37: full-byte transport CRC lookup

The private transport overlay replaces the two nibble lookups with one
256-byte flash lookup. SUBI/SBCI add the full 16-bit table address, so the
table needs no alignment and the lookup handles low-byte carries. The body
is nine instructions / 14 cycles including RET, versus 29 cycles in build 36.
It preserves the existing internal ABI: r24 result, r22 unchanged, only
r20/r21 scratch, Z restored, no stack or interrupt masking. Exhaustive AVR
tests cover all 65,536 inputs and the register contract; an instruction audit
checks the branch-free timing. The independent scalar CRC oracle is unchanged.

Flash is 61,350/61,440 and SRAM remains 3,871. The shared transport source and
preparation wait policy are unchanged. Host/client misses improve from
1,651/1,454 to 1,623/1,158 per 2,000, but online timing still fails. Full guard
timing includes network service and final audio fill. Compare
`tests/crc_byte_measurement.json`; attempt cadence is reported independently
and is not a displayed FPS claim. Public hosting remains build 32.

All 44,000 local maximum-load updates remain on time, with identical timing
to build 36. All 48,000 local/network scenes pass pixel/HUD/edge checks. Host
regressions, browser controls, SFX-only respawn/blink, live Room start/late
join/retry, linked timing and memory checks pass. Observed stack remains
176 local / 203 online bytes, with 225 bytes statically reserved.

## Build 36: transport CRC work and measured window admission

The default transport CRC is now two four-bit flash lookups instead of eight
bit iterations. `tools/build_transport.py` checks the exact shared CRC body
and generates a project-local overlay, leaving shared firmware unchanged.
`JnbCrc8` preserves all original internal-register guarantees: r24 returns the
CRC, r22 is unchanged, only r20/r21 are scratch, and Z is restored from that
pair. There is no stack, SRAM or interrupt masking. The aligned 16-byte table
and instruction body cost 29 clocks including RET versus 54, excluding caller
RCALL and interrupts. All 65,536 input pairs and register checks pass on AVR.

Default build 36 retains the original wait policy. At the same 36-tile workload,
client misses change 1,898 -> 1,454 per 2,000; host 1,678 -> 1,651. Average
service cost falls 23,845 -> 21,155 client and 23,561 -> 21,533 host cycles.
Guard attempt cadence changes about 59.4 -> 60.1 client / 52.2 -> 53.6 host
per second; this is not rendered FPS. All 44,000 local attempts remain on
time; all 48,000 scene oracles, host regressions, browser controls/respawn,
live Room start/late-join/retry, memory and linked timing checks pass. Flash
is 61,144/61,440; static SRAM remains 3,871. Online acceptance still fails.
See `tests/crc_transport_measurement.json`.

Investigation found that late admission can leave only 89,867 cycles before
the client raster; build 35's median is 126,530. The opt-in
`make -W Makefile JNB_STRICT_PREP=1 all` reserves the complete field-end window
and rechecks it after waiting, with a 24-line idle-pump reservation. Its client
minimum becomes 167,692 cycles and host/client misses 577/526 of 2,000, but
attempt cadence falls to 33.8/48.4 per second. Its on-time guards per second
increase, yet it does not meet the user's 60-Hz goal; it is disabled by default.
Peer records are offered per attempt, so cadence changes offered traffic rate.
Service remains inside the guard; the separate cadence measurements prevent
claiming fewer misses as a throughput improvement. See
`tests/prep_window_measurement.json` for the archived strict variant.

## Build 35: raster-run records in assembly

`M18BuildHotRun` replaces `m18_build_hot_run` for exact-row/audio AVR builds
whose sparse stream fits the checked small-stream profile. It serializes all
eleven bytes, handles general 16-bit width/map arithmetic and 24-bit base
addition, decodes the tile-zero/tile-one selections and following stream
pointer, updates restoration bounds and tail-jumps to `M18PatchEdgeStrip`.
The eight AVR ABI arguments include read-only callee-saved registers; the
routine uses no saved registers or stack. Compile-time assertions check every
serialized field, VM offsets and packed edge storage. Other configurations
and host references retain C.

Flash decreases 134 bytes to 61,094/61,440, with unchanged static SRAM/peak
stack. The 150,001-case AVR oracle checks records, packed edges, bound updates,
all 16-bit map coordinates, broad width/base arithmetic, untouched memory and
register preservation. All 48,000 complete scenes pass pixel/HUD/edge checks;
44,000 local 36-tile updates meet their deadline. Mean local guard cost drops
146,939 -> 142,666 cycles (2.9%); minimum search margins improve from
8,156/8,214 -> 12,924/13,335 for seeds 1/7, with 18,329 in the capacity sweep.
Exclusive builder body instructions cost 4,521 -> 2,761 cycles, excluding
shared C prologue/epilogue code. Stack remains 176 local / 203 online bytes.

The active-network fixture remains failing: host late updates change
1,685 -> 1,678 per 2,000, while client worsens 1,794 -> 1,898. Do not infer an
online improvement from the local optimization. See
`tests/hot_run_measurement.json`; service remains inside the complete guard.

## Build 34: pipeline background SPI row setup

`JnbFetchBackgroundSpan` hides six clocks of next-row address/destination work
inside the low-address byte transfer. Carry/no-carry source-address paths
both take four clocks, destination advancement two, and the remaining wait
ten, retaining the full 16-clock SPI interval. After the final pointer of an
intermediate row is received, the routine closes its read and clocks the next
command and bank under two four-pixel copies, each taking 20 clocks. It then
continues at the next address bytes. The final row ends with CS high and no
speculative next read. Source and destination pointers remain valid until all
current pixels have been copied.

No extra SPI reads/writes, saved registers, stack, SRAM or interrupt masking.
Flash is 61,228/61,440 bytes. All 8,929 AVR/SPI span cases pass, including
64-KiB carry, physical chip wrap, output guards, SPI collision/CS state and ABI.
Complete guarded comparisons with build 33 are recorded in
`tests/background_pipeline_measurement.json`, including active network service.

Results against build 33: background-span work 25,701 -> 22,552 cycles
(12.3% less), mean complete local guard 150,460 -> 146,939 (2.3% less time).
All 44,000 local 36-tile updates meet the deadline. Search minimum margins
improve 5,230/4,474 -> 8,156/8,214 cycles for seeds 1/7; capacity sweep minimum
is 13,428. All 4,000 network scenes remain pixel/HUD/edge correct, but deadline
misses are 1,685 host / 1,794 client per 2,000, versus 1,808/1,781 before.
Online acceptance therefore still fails. Browser controls, SFX-only respawn,
host regressions, linked timing and memory checks pass; observed stack stays
176 bytes local and 203 online.

## Build 33: foreground work once per strip

`M18CompositeMaterialRows` now hoists the menu check and world-X calculation
out of its row loop. `JnbForegroundStripPresent` conservatively combines the
first and last 32x8 metadata cells of a 1..8-row strip. Potentially occupied
strips call `JnbForegroundVisibleKnown`, which retains row bounds checks and
the existing SPI bitmap/mask/flip path but skips the repeated metadata lookup.
Out-of-bounds and vertical-wrap intervals conservatively use the row path.
No pixels are omitted based on an unchecked strip assumption.

The compositor reuses r6:r7 for invariant world X and reloads the flash palette
pointer before the row blit. Bit 7 of saved map high byte r9 caches presence;
the bit is stripped before passing the valid ATmega644 SRAM pointer. Thus
no extra saved registers or SRAM are required. Flash is 61,188/61,440 bytes.
The 333,185-case real-AVR strip test now varies conservative metadata, verifies
pixel identity and expected row calls, and includes 16-bit coordinate wrap.
See `tests/foreground_strip_measurement.json` for the complete guarded timing
comparisons with build 32; active service remains inside the network guard.

Results: mean complete local preparation 153,637 -> 150,460 cycles (2.1%).
All 44,000 local 36-tile updates meet the raster deadline; minimum search
margins improve from 2,511/2,413 to 5,230/4,474 cycles for seeds 1/7. The
original 4,000-case capacity margin is 9,740. All 4,000 completed network
scenes pass pixel/HUD/edge checks, but deadline misses are still 1,808 host
and 1,781 client per 2,000, versus 1,786/1,798 in build 32. This does not
establish improved online scheduling. The AVR strip cases, host regressions,
browser controls and SFX-only respawn/blink pass. Stack remains 176 bytes
local / 203 online; the linked raster/audio timing checks pass.

## Build 32: persistent sorted insertion cursor

`M18CollectSpriteColumns` resumes its sorted-list search immediately after the
previous column of the same sprite. The ordinary rectangular collector keeps
Z and its search index live across columns, eliminating repeated scans and
pointer setup without adding saved registers or stack. Insertions use `ST Z+`;
duplicate lookups already use `LD Z+`. The cursor resets per sprite, so
arbitrary descriptor ordering and overlap retain the original sorted union.
Opaque allocation uses a saved index instead, since clearing the row map
borrows Z; transparent skips leave that index alone.

The offline full-eight-row union prototype did not fit: 61,654 application
bytes against 61,440. It failed the memory gate before timing and remains an
archived experiment, not a production optimization. Build 32 instead uses
61,054 application bytes and unchanged static SRAM/production stack.
Matched 36-tile scene measurements and replay paths are in
`tests/collector_cursor_measurement.json`. Network service remains inside the
measured guard; online misses still fail acceptance.

Validation: 848,554 real-AVR collector cases; 44,000 local 36-tile updates all
on time; 4,000 network scenes pixel/HUD/edge correct. Local collector work
falls 5.9% (7,127 to 6,707 cycles), whole guarded local preparation 0.31%.
Minimum local margins are 2,511 cycles for seed 1 and 2,413 for seed 7,
versus 1,617 and 863 before. The 4,000-case original capacity sweep leaves
7,351 cycles. Host/client late counts are 1,786/1,798 out of 2,000 each,
versus 1,818/1,789. These are still performance failures. Browser controls,
128-KiB SFX-only respawn/blink, host regressions, memory and linked timing
checks pass. Production stack use remains 176 bytes local / 203 online.

## Rendering acceptance criterion

The primary rendering performance gate is now `tools/run_render_deadline.py`.
Every measured update must use exactly 36 unique sprite RAM tiles with no
overflow, and finish its complete guarded preparation interval before the
first subsequent production raster entry. The copied emulator observes the
guard at the real decision point and checks that this agrees with its
instruction-level timestamps. No color threshold, screenshot sampling or
clustered-sprite result is used to accept a rendering optimization.

The original fixture uses four disjoint 3x3 sprite footprints, nonzero X/Y
world alignment, mirrored source frames, camera-cache invalidation, spring
pointer writes, four HUD score updates and an SFX request with music active.
Four layouts cover separate vertical bands, a horizontal row, a 2x2 grid and
left-edge patches. The camera traverses 113x25 positions with the complete
spring in view; alignment and sprite-image sweeps exercise additional paths.
All updates are deliberately forced together. The test covers maximum supported
tile/update load; it reports the worst measured case, not an exhaustive maximum
over every possible scene or a physics/network throughput result.

The measured interval begins at the linked main-loop guard store, before
service and SRAM descriptor preparation, and ends when the final guard clear
completes after the last audio refill. Deadlines are actual entries to
`sub_video_mode_rcproam`, before it latches the loading decision. ELF and UZE
code bytes must match. Native hooks do not add AVR instructions or mask IRQs.
The final clear instruction is allowed to execute before stopping the emulator.
Elapsed/margin values include interrupt time, including any blocked raster;
they are not isolated foreground instruction costs. Each attempt is late only
once, with blocked raster entries reported separately.

Results are in `tests/build/render-deadline/results.json` and `attempts.csv`.
The command exits 1 if any measured deadline is missed; invalid workload or
instrumentation fails separately. Browser checks continue to verify behavior
and visuals. Earlier browser visibility and spring-field counts below are
historical diagnostics, not this performance gate.

The harness now also checks every completed RAM-tile pixel against an independent
native oracle using flash scenery, sprite masks/palettes and the SPI foreground
bitmap, and checks every HUD digit-row pointer. Instruction-level stack tracking
rejects overlap with static SRAM. `--profile` adds per-PC instruction costs;
it does not add AVR instructions or change the timing workload. Retained matching
ROM/ELF pairs can be selected with `--rom`, `--elf`, `--build` and `--output`.
An incomplete run clears stale result metadata before starting. Optimization
acceptance now also requires the expanded search below, including the pinned
case that missed its deadline in build 28. The original 4,000-case sweep remains
a separate regression check; it cannot replace the expanded search.

Build-24 result: **0/4,000 on time; 4,000/4,000 late**, with exactly 36 tiles,
no overflow and one blocked raster entry per measured attempt. The 4,000-case
sweep covers 2,825 camera positions, 49 alignment pairs, nine images and all
four layouts. The earliest-clearing case still completes after its deadline.
The command exits 1 with `passed: false`. This is a measured performance failure,
not a workload-validation failure. The production ROM remains unchanged at
SHA-256 `fac047274ea34ec2a3c81490eb34a840ab64e466aba501eba08541fef8d89d9b`.

## Experimental build 31: mask-aware allocation

The experiment is retained with `M18_OPAQUE_CELLS=1`, disabled by default.
It is a direct opaque-mask coverage implementation, not offline piece artwork
packing. The collector ORs source rows intersecting a run, handles X/Y flips
and clipping, then projects the mask onto up to three destination columns.
General sprite formats keep rectangular coverage. A ninth ABI argument supplies
the row map; all potentially accessed columns are initialized to 255, including
skipped cells. Five additional saved registers preserve caller state.

The independent native oracle now checks the complete required cell union,
all allocated cells and every composed pixel, so a missing opaque cell cannot
pass simply because its RAM tile was never examined. Rectangular ROMs retain
their exact 36-cell requirement. The original 4,000-case candidate sweep still
reaches 36 tiles; actual capacity is unchanged.

Measured local results over identical 20,000 inputs: mean tiles 36 -> 28.193;
mean guarded elapsed cycles 154,117.019 -> 152,076.542. Both finish every update
on time, but minimum margin worsens 1,617 -> 1,079 cycles. Background-span costs
drop 25,700.301 -> 22,370.149 cycles/update; mask collection rises
7,126.630 -> 9,844.071. The scan tax consumes much of the benefit.

Online results remain failing and mixed. Host late updates are 1,818 -> 1,827
of 2,000; client 1,789 -> 1,782. The saved local case uses 27 tiles and clears
with 4,629 cycles, while saved host/client cases use 29 and remain late. A small
average reduction is insufficient evidence of better online worst-case timing.
Offline coverage metadata is the next alternative to measure.

Validation: 578,441 real AVR collector cases across all signed X/Y values,
source frames, X/Y flips, clipped ranges, mixed formats, empty/invalid sprites,
view masks, sorted column union, untouched inputs, row-map guards, sticky
overflow and ABI. All 28,000 candidate local/host/client/capacity scenes pass
pixel/HUD/edge checks, as do idle-pump restoration checks. Host regressions,
browser controls and 128 KiB SFX-only respawn/blink/expiry pass.

The candidate uses 61,432/61,440 application bytes: 380 more, eight remaining.
Static SRAM remains 3,871 bytes; local maximum measured stack is 178 bytes,
with 46 bytes of conservative headroom. Retained candidate SHA-256:
`412bb1df8a936bf160c05ca14f1f0494b748c3bbbb20e7caaf8cc15d2707155d`.
Matching ROM/ELF are archived in `tests/build/coverage31-candidate/`;
`tests/sprite_coverage_measurement.json` records results. Production build 30
and its SHA-256 are restored byte-for-byte. The option remains off by default.

## Build 30

Active-network deadline fixtures supersede local-only pass results as evidence
of online headroom. The CLI adds `--network host` and `--network client`, each
starting a synthetic established epoch-1 four-slot session. Production AVR UART
polling, framing/CRC, snapshot/input application, service/TX and idle pumping
execute unchanged. The native peer uses valid records, 4,960 cycles/byte and
PA7 credit. Connection setup, server latency, late join/admission, packet loss
and end-to-end physics throughput remain outside this fixture's scope.

**Online gate: FAIL.** With 2,000 seed-1 search attempts per mode, host finishes
182 on time / 1,818 late, client 211 on time / 1,789 late. All 4,000 completed
scenes pass pixel/HUD/edge checks with 36 tiles and no overflow. Measured network
service averages 22,551.921 / 21,669.362 cycles and reaches 27,429 / 25,181.
These timings include interrupts and are observed at linked service entry and
the real main-call return, without added AVR instructions. Adding timing hooks
reproduces every prior untimed-run timestamp.

The idle pump also shortens preparation: host/client median guard budgets are
132,292 / 128,755 cycles, with minima 89,765 / 89,871 and maximum 169,303.
There are 244 / 257 late cases even with at least 160,000 cycles available;
fixing boundary scheduling alone therefore does not establish a pass. Late
margins include fallback raster and subsequent refill work, not just CPU overrun.

The fixture exposed a bank-zero memory collision: `JnbUzeNet_Pump` backed up
the first 135 tile bytes at `0xd200`, the start of build 26's immutable edge
cache. Build 29 reproduces corruption before warmup completes. Build 30 moves
backup to `0xd140..0xd1c6`; transport remains `0xd000..0xd086`, audio state
begins `0xd100`, and the edge cache begins `0xd200`. Shared
`network/jnb_net_memory.h` constants and compile-time size/offset/boundary checks
bind the native fixture to actual AVR state and prevent region overlaps.
All 2,304 tile bytes, gate state and all cached edge rows are independently
checked after every idle-pump return: 135,088 host / 73,612 client checks pass.
No pump-only blocked raster is observed in the measured portions.

The expanded local search on build 29 also passes another 20,000 cases each
for seeds 3 and 7. Seed 7 is tighter at 863 cycles (~30 us). Build 30 repeats
seed 7 with every original timestamp unchanged. Host regressions, linked timing,
browser controls and minimum-128-KiB SFX-only respawn/blink/expiry checks pass.
Application size stays 61,052 bytes; static SRAM remains 3,871 bytes with a
225-byte stack reserve. Online maximum observed stack is 203 bytes, leaving
21 bytes of conservative headroom. ROM SHA-256:
`304b5dd6a0ac226a077f99d0dfaa6a640486fd3e192765902de9c371b3ba961c`.

Results and pinned inputs: `tests/build/network30-host/`,
`tests/build/network30-client/`, `tests/build/network30-summary.json`, and
`tests/render_deadline_network30.json`. Matching build-29 ROM/ELF are retained
in `tests/build/deadline-build29-baseline/`. The next optimization targets are
network service cost and preparation-window scheduling; do not drop active
service from the measured guard to manufacture a pass. Build 30 remains local;
public uzenet.us still serves build 23.

## Build 29

**Expanded gate: PASS — 20,000/20,000 on time, zero late or blocked raster
entries.** The unchanged seed-1 sequence clears the pinned build-28 miss at
attempt 15,455 with 1,617 cycles of margin; it remains the tightest measured
case. The independent CSV audit compares every camera, sprite position,
image, direction, alignment, layout, tile count and case index against the
retained build-28 run. All 20,000 inputs are unchanged.

`M18BlitMaterialRow` in `videoModeRcProAm/m18_blit.s` now uses fixed pixel
steps instead of DEC/BRNE per pixel. A segment of 1..8 pixels indexes an
actual RJMP instruction in a program-word-addressed table, then falls through
the appropriate suffix of eight steps. Normal and reversed traversal share
the same macro contract. Transparent pixels still skip source/palette reads;
missing tiles retain their original discard path. The dispatch adds no stack,
MUL, SPI, runtime state or interrupt masking. The raster kernel is unchanged.

The real AVR material-row suite passes 147,457 cases (all masks in both
directions, destination phases, partial spans, missing tiles and ABI). The
whole-strip suite passes 333,185 pixel/foreground-call/guard/ABI cases. The
secondary seed-2 search passes all 4,000 updates with 1,914 cycles of minimum
margin, and the original sweep passes 4,000/4,000 with 6,222 cycles. All 28,000
completed scenes pass pixel/HUD/edge and boot-cache checks. Host regressions,
linked raster/audio timing, browser controls and the minimum-128-KiB SFX-only
respawn/blink/expiry check pass.

In the identical 20,000-case search, exclusive material-row costs drop from
24,882.37 to 23,945.13 cycles per attempt. This is a routine-cost comparison,
not an FPS multiplier. The application occupies 61,052/61,440 bytes, 444 more
than build 28; 388 flash bytes remain. Static SRAM stays 3,871 bytes with
225 reserved for stack. Observed maximum stack use remains 176 bytes, leaving
48 bytes of conservative headroom. Matching build-28 ROM, ELF and both
baseline/search results are retained in `tests/build/deadline-build28-baseline/`.

ROM SHA-256: `2694bb374d01b22f13f44f952b597849573dc8fab8a2ed732aa795c07bd032f1`.
Build 29 remains local; public uzenet.us serves build 23. Full assembly migration
is still in progress.

## Expanded search on build 28

The original 4,000-case sweep is retained, and the unchanged ROM is also
tested with `--suite search --seed 1 --attempts 20000`. This closes gaps in
camera coverage (all Y=0..96 rather than 72..96), correlated sprite phases,
shared image/direction and only four fixed placement templates. Search layouts
are left-edge, vertically separated, foreground-biased and random; each rabbit
can have its own nonzero X/Y alignment, production frame and horizontal flip.
The denser frame 6 is deliberately common. Every candidate is fully visible,
uses nine tiles and has a disjoint tile footprint, preserving the exact
36-tile requirement. Camera invalidation, spring writes, four changed HUD
scores and music/SFX remain mandatory. Spring writes are forced even when
the spring is outside the viewport. Only native harness files changed.

**Expanded gate: FAIL — 19,999/20,000 on time, one late, one blocked raster.**
All 20,000 completed pixel/HUD/edge oracles and boot edge-cache checks pass.
Coverage includes 9,182 camera positions, 49 alignment pairs, nine images,
both horizontal directions and all four search layouts. A separate 4,000-case
seed-2 run passes, with minimum margin 889 cycles. The first 4,000 seed-1
cases pass with minimum margin 851 cycles, versus the original 4,397 cycles.

The miss is measured attempt 15,455, generator case 15,518, camera (61,77),
foreground-biased placement and four image-6 rabbits. The exact inputs,
ROM SHA and replay command arguments are pinned in
`tests/render_deadline_worst28.json`. Replay the complete seeded prefix to
preserve music/interrupt phase; geometry by itself is insufficient. The
measured margin -307,940 cycles includes the blocked fallback raster and
subsequent refill work; it is not an isolated foreground instruction overrun.
Results are in `tests/build/deadline-search28-seed1-20000/`,
`tests/build/deadline-search28-seed2/` and the failing replay directory.

The enhanced default harness reproduces every original build-28 timestamp.
An independent CSV audit also verifies geometry, 36 unique tiles, unchanged
ROM hashes and exact replay prefixes. The ROM stays build 28; public uzenet.us
still serves build 23. The expanded test supersedes the original sweep's
pass as evidence of sufficient rendering headroom.

## Build 28

**Deadline gate: PASS — 4,000/4,000 on time, zero late or blocked raster
entries**, up from build 27's 1,381 on time. The fixture, guard interval,
raster deadline, assets and audio settings are unchanged. Every attempt uses
36 tiles without overflow; the completed pixel/HUD/published-edge oracle and
boot edge-cache validation pass. Coverage remains 2,825 camera positions,
49 alignment pairs, nine images and all four layouts. The minimum measured
margin is 4,397 cycles and maximum elapsed preparation is 163,774 cycles.
This meets the defined rendering gate; physics/network throughput and every
possible scene are outside the sweep's scope.

`videoModeRcProAm/m18_material_rows.s` adds `M18CompositeMaterialRows`. The C
caller keeps its existing clipping and selects this path for 16x16 sprites
with nonnull pixels/mask/palette, pixel stride 0/16 and mask stride 0/2.
Compile-time layout assertions bind descriptor and camera offsets to the ABI.
The assembly reads and aligns masks, walks flipped source rows, applies arena
foreground masks, skips foreground reads on the exact menu map, and calls
`M18BlitMaterialRow` with clipped source/count/destination arguments. It saves
18 registers, adds no runtime state and preserves r1 and interrupt behavior.
Other sprite formats retain the original C compositor.

`videoModeRcProAm/m18_allocate.s` adds `M18AllocateSpriteColumns` for the
sparse, non-particle, no-cell-list profile. It uses two saved registers and
no calls, assigns RAM tile indices, marks exhausted columns with 255, preserves
sticky overflow semantics, emits sparse gaps and terminates the stream. The
existing C allocator remains the fallback for other configurations.

`tests/run_avr_material_rows.py` passes 333,185 real AVR cases against an
independent pixel and foreground-call oracle: every 16-bit mask word,
both X/Y flip flags, source clipping/counts, row ranges, destination phases,
missing tiles, arena/menu checks, wrapped world coordinates, unchanged inputs,
full tile-array guards and register preservation. `tests/run_avr_allocate.py`
passes 179,089 cases across the game's 0..12 touched-column domain, all starting
tile counts 0..40, output offsets, sorted column patterns, exhaustion and sticky
flags, complete output/input guards and ABI.

The application occupies 60,608 bytes, 348 more than build 27. Static SRAM
stays 3,871 bytes with 225 reserved for stack. Maximum measured stack use falls
from 200 to 176 bytes; conservative observed headroom is 48 bytes. Host
regressions, linked raster/audio timing, browser controls and the 128 KiB
SFX-only respawn/blink/expiry check pass. Matching build-27 ROM, ELF and deadline
results are saved in `tests/build/deadline-build27-baseline/`.

ROM SHA-256: `42dea4f05c8a91342904722f1005d882b94f76eacae0a3b4d6fa03c46c351708`.
Build 28 remains local; public uzenet.us remains build 23. The original rendering
sweep passed; the expanded search above fails. The full assembly target
remains unfinished.

## Build 27

**Deadline gate: FAIL — 1,381/4,000 on time, 2,619/4,000 late**, compared with
build 26 at 447 on time. All attempts use exactly 36 tiles without overflow;
all completed scenes pass the pixel, HUD and published-edge oracle, and startup
edge-cache validation passes. Coverage and acceptance criteria are unchanged.

`M18PatchEdgeStrip` in `videoModeRcProAm/m18_background.s` replaces the per-row
C edge-packing loop with one whole-strip assembly call. It branches once on
first/second/both edge selection, packs aligned pointers once, and increments
the packed values for successive eight-byte rows. Unselected pointer nibbles
are preserved. It uses only call-clobbered registers, keeps r1 zero, uses no
stack and does not touch SPI or interrupt state. The original loop remains
the fallback for non-AVR, non-assembly or non-audio renderer configurations.

`tests/run_avr_edge_patch.py` passes 116,197 real AVR cases against an
independent packed-pointer oracle: every representable aligned pointer,
carry boundaries, all three edge selections, legal line/tile-row/strip-length
combinations, full 520-byte guards and register preservation. The collector's
configuration guard now compares `M18_VISIBLE_LINES` directly: its previous
cast-containing expression was invalid in a preprocessor condition.

Application size is 60,260 bytes, 18 smaller than build 26. Static SRAM stays
3,871 bytes with 225 reserved for stack. Maximum observed stack use is 200
bytes, versus 207 before; conservative observed headroom is 24 bytes. Host
regressions, linked timing, browser controls and minimum-128-KiB SFX-only
respawn, blinking and protection expiry pass. Matching build-26 ROM/ELF and
results are saved in `tests/build/deadline-build26-baseline/`.

ROM SHA-256: `cd00aef5c52a724855e5471d13d7db734f3653a82c33b7dc3b12b1bd2ed3e58a`.
Build 27 is local; public uzenet.us remains build 23. The full assembly and
60-Hz worst-load targets remain unfinished.

## Build 26

**Deadline gate: FAIL — 447/4,000 on time, 3,553/4,000 late**, compared with
build 25 at 0/4,000 on time. Workload and raster deadline are unchanged: every
attempt uses 36 distinct tiles without overflow, camera invalidation, spring
animation, four changed scores and music/SFX. All 4,000 completed scenes pass
the independent pixel, HUD-row-pointer and published-edge-pointer oracle.
Coverage remains 2,825 camera positions, 49 alignments, nine images and four
layouts. This is partial progress, not acceptance of the performance target.

`videoModeRcProAm/m18_collect.s` implements `M18CollectSpriteColumns`. It checks
support/view membership, clips strip intersections and builds ordered active
slots and sorted unique columns. It saves five registers (10 stack bytes),
does not call other routines and leaves r1 and interrupt state unchanged.
Compile-time layout assertions limit it to the matching 16-byte, four-sprite
profile; other configurations use the original loop factored into
`m18_collect_ref.inc`. The AVR differential suite passes 270,113 comparisons:
all signed X/Y values, all width/height byte pairs, view/count combinations,
clipping boundaries, random overlapping scenes, sticky overflow behavior,
input/output guards and ABI preservation.

The other change removes per-scanline SPI setup for immutable arena edge rows.
`JnbBuildEdgeCache` in `m18_background.s` runs once after checked asset loading,
reusing 768 bytes of dead FAT/PCM tile scratch. It packs 15 adjacent-column pairs
of 256 rows into three-byte edge representations. The 11,520-byte table occupies
bank-zero `0xd200..0xfeff`, after audio/network state and before the bank-one menu
map. It fits the minimum 128 KiB device without changing audio caches or AVR
SRAM. Audio-state/menu bounds are checked at compile time.

Camera coarse X is 0..14. These edge pairs cover arena columns 0..15; the spring
starts at column 18, and runtime score/status writes affect line 256 or the
separate menu map. The arena cache is therefore immutable. Assertions bind the
geometry to this contract. Eligible arena restores use the stock assembly
`SpiRamReadInto` on one packed block; HUD/menu and other ranges retain the
original reader. No scanline code, SPI rate or IRQ masking changes.

Nine full-cache AVR/SPI tests compare every one of the 3,840 packed rows per
case, complete 128 KiB SPI memory, 800-byte scratch guards, WCOL/CS and ABI.
The production deadline harness independently validates the startup table and
every published edge row, including sprite RAM patches. Boot-cache validation
is conditional on the constructor symbol, allowing retained older ROMs to
run the same deadline fixture. Host regressions, linked timing, browser input
and bounds pass. The real browser's 128 KiB configuration also passes respawn,
rapid blinking and protection expiry, explicitly checking two detected banks
and SFX-only playback.

The application occupies 60,278 bytes, 192 more than build 25. Static SRAM is
unchanged at 3,871 bytes, reserving 225 for stack; the workload's maximum observed
stack use remains 207 bytes, leaving 17 bytes. Current results are under
`tests/build/render-deadline/`, collector tests under `tests/build/collect/`
and cache tests under `tests/build/edge-cache/`. Build-25 baseline field records
and ROM are retained under `tests/build/deadline-build25-baseline/`.
Build 26 remains local; public uzenet.us still serves build 23.

## Build 25

**Deadline gate: FAIL — 0/4,000 on time, 4,000/4,000 late.** Each attempt still
uses 36 unique tiles without overflow, with camera-cache invalidation, spring
updates, four HUD scores and music/SFX. All 4,000 completed scenes pass the pixel
and HUD-pointer oracle. Coverage remains 2,825 camera positions, 49 alignment
pairs, nine images and four layouts. This build is not accepted as a deadline fix.

Three render paths were migrated/optimized:

* `M18BlitMaterialRow` in `videoModeRcProAm/m18_blit.s` traverses a complete
  clipped material row across RAM tiles, replacing the C segment loop and its
  repeated span calls. It handles forward/reverse masks, 1..16 pixels, tile
  offsets and unallocated-column discard. Palette-less/generic paths remain C.
  It saves six registers (12 stack bytes), adds no runtime state and never
  touches SPI.
* `JnbFetchBackgroundSpan` in `videoModeRcProAm/m18_background.s` batches
  consecutive RAM tiles into one SPI transaction per source scanline. It
  overlaps each next pointer byte with four LPM/ST pairs (20 clocks versus a
  16-clock SPI transfer). Rows and columns share a packed counter, so all state
  fits in call-clobbered registers with zero stack use and r1 always clear.
  The C caller validates width 44 and consecutive allocation, retaining the
  original fetch path for other layouts. Row-address carries include the bank.
* `gameplay/jnb_hud_vram.S` loads both glyph row offsets and writes their four
  pointer bytes directly over SPI. It preserves score caching and keeps the C
  writer for other map banks and the C fallback. Its stack frame is four bytes.

HUD preparation stays out of line: its 24-byte temporary frame is released
before sprite processing, leaving the commit caller with a four-byte frame.
The full measured workload uses at most 207 stack bytes, leaving 17 bytes above
static SRAM. Interrupts remain enabled throughout; raster/audio timing is unchanged.

Validation: 147,457 AVR material-row comparisons cover every 16-bit mask in both
directions, all offsets/widths, missing-column combinations, all 2,304 tile bytes
and ABI preservation. Another 8,929 real AVR/SPI span cases cover 1..31 columns,
all valid row subranges, both banks, carry/wrap, read-only SPI guards and ABI.
The HUD writer passes 1,201 real AVR/SPI cases covering every digit pair at all
four score positions, three pointer bases, untouched RAM, WCOL, CS and ABI.
Host regressions, linked raster/audio timing and browser control/bounds checks
pass. Browser visibility is not used for performance acceptance.

The application occupies 60,086 bytes, 850 more than build 24. Static SRAM stays
at 3,871 bytes, with 225 bytes reserved for stack. Current deadline data is under
`tests/build/render-deadline/`; the retained build-24 ROM, ELF and 4,000-case
baseline are under `tests/build/deadline-build24-baseline/`. Unit results are
under `tests/build/material-row/`, `background-span/` and `hud-vram/`.
Build 25 remains local; public uzenet.us still serves build 23.

## Build 24

`gameplay/jnb_spawn.S` implements `JnbChooseSpawn`, including the 96-attempt
terrain search, spacing against enabled living rabbits, fallback positions,
ice flags, idle animation and respawn protection. It receives the existing RNG
state pointer, adding no runtime state. Column modulo 22 uses bounded byte
subtraction; row modulo 16 uses a mask. Candidate spacing tests compare signed
Q10.6 positions against an exact 63-pixel interval around the candidate,
preserving the original floor-to-pixel and strict less-than-32 behavior.
Candidate intervals remain within the signed Q10.6 domain, including those
crossing zero. The saved-register frame is 18 bytes and interrupts stay enabled.
The canonical C fallback is `gameplay/jnb_spawn_ref.inc`.

`tests/run_avr_spawn.py` passes 71,408 comparisons per layout (142,816 total).
It checks all 65,536 RNG seeds, all slots, zero-seed 96-attempt exhaustion and
fallback, fractional distance boundaries around an actual first candidate,
dead/enabled states, full player/RNG state, unchanged other player fields and
ABI preservation. Timings over 4,096 varied calls compare against C using the
same assembly RNG and terrain helpers, with identical timer/indirect-call cost:

| Player layout | Assembly clocks/call | C clocks/call | Reduction |
| --- | ---: | ---: | ---: |
| Audio | 1,282.80 | 1,911.02 | 32.9% |
| Legacy | 1,283.29 | 1,911.79 | 32.9% |

The full gameplay suite passes 4,428,719 checks per layout (8,857,438 total),
now exercising assembly spawn selection inside assembly event dispatch and
four-player traversal against C callback/world/RNG traces. Host regressions,
linked raster/audio timing, browser movement and world bounds pass. The browser
respawn test confirms protection, 57 blink transitions and eventual expiry.
The repeated spring fixture retains 0/4,000 black fields, all four sprites on
every commit, 372 spring changes, zero audio underruns and final simulation
hash `bf36eb79`; its writer-skipping control also has zero black fields.
Browser movement visibility is 14/15 samples. These are routine benchmarks
and controlled fixtures, not proof of globally flicker-free or 60-Hz play.

The ROM occupies 59,236 bytes, 116 fewer than build 23, with unchanged static
SRAM (3,871 bytes) and a 225-byte stack reserve. Spawn results are under
`tests/build/spawn/`, complete core results under `tests/build/game-core/`,
and current stress traces under `tests/build/spring-stress/`; the previous
aggregate is archived in `tests/build/spring-build23-baseline/`.
Build 24 is local. Public uzenet.us serves build 23, published and verified
on 2026-10-27 without changing the shared browser runtime.

## Build 23

`JnbCameraFocus` in `gameplay/jnb_camera.S` now implements the per-frame focus
policy in local, Uzenet and both cable roles. Uzenet selects the first local
slot, falls back to the first enabled living rabbit if that slot is dead,
and retains the local slot if no alternative lives. A living local slot wins
even if disabled. Empty/high-only local masks select P0. Local play searches
enabled living slots, defaulting to P0; cable play switches to the partner if
its own slot is dead or disabled. No simulation state is changed. The C
fallback is preserved in `gameplay/jnb_camera_focus_ref.inc`.

`tests/run_avr_camera_focus.py` passes 271,880 comparisons across all four
transport configurations in both player layouts. Coverage includes every
enabled/dead low-nibble combination, all 256 Uzenet local masks with inactive
and active sessions, every state byte per slot, high enabled bits, non-boolean
activity, unchanged inputs and ABI preservation. Each configuration measures
4,096 varied calls with identical timer/indirect-call overhead:

| Focus mode | Assembly clocks/call | C clocks/call | Reduction |
| --- | ---: | ---: | ---: |
| Local | 43.98 | 80.87 | 45.6% |
| Uzenet | 47.13 | 57.23 | 17.7% |
| Cable, either role | 18 | 18 | Same timing |

The 65,793 camera-coordinate checks also pass. These are routine benchmarks;
they do not establish a whole-game FPS improvement. The application occupies
59,352 bytes, 18 fewer than build 22, with unchanged 3,871-byte static SRAM and
225-byte stack reserve. Host regressions, linked raster/audio timing and browser
controls/bounds pass; browser visibility is 15/15 samples in this run. Focus
results are in `tests/build/camera-focus/results.json`. The controlled spring
fixture retains 0/4,000 black fields, all four sprites at every commit, 372
spring changes, zero audio underruns and final simulation hash `bf36eb79`.
Its writer-skipping control also has zero black fields. Current traces are in
`tests/build/spring-stress/`, with the build-22 aggregate archived in
`tests/build/spring-build22-baseline/`. General flicker-free gameplay remains
unproven. Build 23 was published on 2026-10-27 as catalog ROM 25, SHA-256
`3274ed910972660776568bb5b0a55372118d7dff3101739642dc3f8467fc7057`.
Public catalog/download and picker boot passed. The matching browser also
passed title, local play, error retry, solo online start with bots, late human
takeover and B-input checks. Shared browser/index/source files were retained;
the matching release sources are at `/downloads/jumpnbump-23/`.

## Build 22

`gameplay/jnb_camera.S` owns Mode-18 camera coordinate preparation. It clamps
signed Q10.6 positions before extracting pixel coordinates, using aligned
high-byte comparisons and a byte shuffle instead of six signed-shift iterations.
Assembler and C layout assertions bind the optimization to the current viewport.
It uses no stack or callee-saved registers and leaves interrupts enabled.
Focus selection and title/lobby camera overrides retain their existing C logic.
The canonical fallback is `gameplay/jnb_camera_ref.inc`.

`tests/run_avr_camera.py` passes 65,793 checks: all 65,536 signed values on each
axis (a permutation covers Y), 256 paired boundary values, separated output
guards, unchanged input words and ABI preservation. Two 4,096-call timing sets
include the same timer/indirect-call overhead on both sides:

| Coordinate distribution | Assembly clocks/call | C clocks/call | Reduction |
| --- | ---: | ---: | ---: |
| Full signed range | 47.91 | 110.76 | 56.7% |
| Within arena dimensions | 51.13 | 110.35 | 53.7% |

These are camera-routine timings, not whole-game FPS gains. The controlled
spring fixture retains 0/4,000 black fields, all four sprites on every commit,
372 spring changes, zero audio underruns and final simulation hash `bf36eb79`.
The writer-skipping control also has zero black fields. Browser controls and
bounds pass with 14/15 visible samples; general flicker-free play remains unproven.
Host regressions and linked raster/audio timing checks pass.

The ROM occupies 59,370 bytes, 52 more than build 21, with unchanged 3,871-byte
static SRAM and 225-byte stack reserve. Camera results are in
`tests/build/camera/results.json`, current field traces in
`tests/build/spring-stress/`, and the previous stress aggregate in
`tests/build/spring-build21-baseline/results.json`. Build 22 remains local;
public build 10 is unchanged.

## Build 21

`gameplay/jnb_spring_vram.S` replaces the default audio-map spring-pointer loop.
It walks the six-tile flash frame without repeated multiplications, preloads
the three row pointers, and emits low/high bytes with exactly 16 cycles between
successive data OUTs. It uses the stock command/address starter and completes
the final transfer before releasing chip select. The first data OUT has more
than 16 cycles of flash loads/arithmetic after the last address byte. No
interrupts are masked and no runtime state is added. Compile-time assertions
tie the bank-zero addresses and stride to the map layout. The loading guard
still owns SPI throughout this update. Audio-disabled and C-fallback builds
retain their existing writer.

`tests/run_avr_spring_vram.py` runs 37 full-patch checks on the real AVR and SPI
RAM emulator: every spring frame with three pointer bases, the independent C
reference, full 128 KiB memory guards, byte-order/carry/wrap, WCOL and CS checks,
and callee-saved register/zero-register preservation. Across 18 changed-frame
calls per implementation, assembly averages 3,357 clocks versus 5,400 for C,
37.8% fewer. The unchanged-frame early return remains in C.

The repeated four-rabbit spring fixture now reports 0/4,000 fully black fields
with animation enabled. Build 20 reported 62/4,000. The same 4,000 game steps,
4,000 four-sprite commits, 372 spring changes and final simulation hash
`bf36eb79` were preserved; audio underruns remain zero. The writer-skipping
control also reports 0/4,000. These results apply to the synchronized fixture,
not ordinary independent play. Browser movement/control checks pass with
14/15 visible samples; a general flicker-free result has not been established.

The application occupies 59,318 bytes, 10 fewer than build 20, with unchanged
static SRAM and a 225-byte stack reserve. Host regressions and linked
raster/audio timing pass. Current field traces are under
`tests/build/spring-stress/`, updater results under `tests/build/spring-vram/`,
and the build-20 baseline aggregate under `tests/build/spring-build20-baseline/`.
Build 21 remains local; public build 10 is unchanged.

## Build 20

A subsequent controlled spring/render stress run found 62/4,000 fully black
fields (1.55%) in this ROM. An emulator-only control suppressing spring VRAM
pointer writes had 0/4,000. All four sprite descriptors were visible on every
commit, both runs advanced 4,000 simulation steps, and player/bot/RNG/spring
hashes matched (`bf36eb79`); there were no audio underruns. Every blank was a
single-field drop with spring frame 1, overlapping a spring-change commit.
The fixture uses a naturally bouncing P0 and three same-team shadow rabbits,
without camera teleport resets. This establishes a spring-update contribution
for this scene, not the blank rate or frame rate of ordinary independent play.
The reproducible harness is `tools/run_spring_stress.py`; the baseline aggregate
is archived under `tests/build/spring-build20-baseline/`. The harness writes
current-ROM field traces under `tests/build/spring-stress/`.

`gameplay/jnb_dispatch.S` implements `JnbStepPlayers`,
`JnbDispatchPlayerEvents` and `JnbUpdateSpring`. The player traversal uses the
caller's fixed enabled mask, visits slots in order and skips dispatch when no
events are returned. Respawn runs before either jump sound, then spring state
and sound, then splash sound. Both jump bits still produce separate callbacks.
The cable path supplies mask 15; other modes use `player_enabled`. The spring
clock preserves byte underflow and leaves resting/out-of-range frames alone.
Its existing tick byte is exported as `jnb_spring_tick`, adding no static SRAM.

The canonical C fallback is `gameplay/jnb_dispatch_ref.inc`. Both layouts pass
4,428,719 AVR comparisons each (8,857,438 total). New checks cover every spring
frame/tick byte pair, every event byte for every slot, callback ordering and
spring state at callback time, actual C spawn selection and RNG state, complete
four-player results, and ABI preservation. C traversal with the same assembly
player core provides the separate timing baseline.

| Routine/path | Assembly clocks/call | C baseline | Reduction |
| --- | ---: | ---: | ---: |
| Player traversal and effects | 2,975.41 | 3,135.41 | 5.1% |
| Event dispatch with callbacks | 1,325.81 | 1,325.81 | Same timing |
| Spring clock | 16.12 | 16.14 | 0.1% |

The player average covers 4,096 varied worlds, event dispatch covers 1,024
slot/event combinations, and the spring average covers all 65,536 byte pairs.
Both sides use the same C spawn reference and instrumented sound callback.
These are routine timings, not whole-game FPS measurements. Host regressions
and browser controls/world bounds pass; 12 of 15 sampled gameplay frames were
visible. The dedicated browser respawn check verifies protection, rapid blink
(57 observed transitions) and expiry. The ROM occupies 59,328 bytes, 30 more
than build 19, with unchanged static SRAM and a 225-byte stack reserve. Linked
raster/audio timing checks pass. Build 20 is local; public build 10 is unchanged.

## Build 19

`gameplay/jnb_input.S` owns `JnbCollectInput` and `JnbApplyInputPads`. Local
collection remembers legacy pads before clearing disabled slots, reads only
enabled human controllers, and dispatches bots in ascending slot order.
Network/cable application remembers pads and applies the caller's human mask,
reading the pad buffer only for human slots and dispatching bots otherwise.
The cable path supplies two human bytes and mask 3. The network host supplies
the current field's roster mask after admission processing. Transport gates,
client early returns and roster ownership remain C.

The C reference remains in `gameplay/jnb_input_ref.inc`. Both layouts pass
4,353,961 AVR comparisons each (8,707,922 total). Input checks cover every
local enable/bot-mask combination, all byte-sized network masks, disabled
slots, controller-read order, low-byte casts, legacy pad history, full players,
bot counters and RNG state. ABI preservation is checked for both entry points.
Host regressions and browser controls/world bounds pass; all 15 sampled
gameplay frames were visible.

| Input loop/layout | Assembly clocks/call | C baseline | Reduction |
| --- | ---: | ---: | ---: |
| Local, audio | 378.26 | 466.26 | 18.9% |
| Network, audio | 561.25 | 663.25 | 15.4% |
| Local, legacy | 394.26 | 486.26 | 18.9% |
| Network, legacy | 577.25 | 683.25 | 15.5% |

Each average covers 4,096 varied four-slot worlds. Both sides call the same
assembly bot driver; local tests use the same instrumented controller stub.
These are input-loop microbenchmarks, not whole-game FPS measurements or
network delivery rates. The ROM occupies 59,298 bytes, two more than build 18,
with unchanged static SRAM and a 225-byte stack reserve. Linked raster/audio
timing checks pass. Build 19 is local; public build 10 is unchanged.

## Build 18

`JnbBotInput` now owns the bot reaction driver: slot enable selection, reaction
and roam countdown dispatch, tactical decisions, pad writes and the final RNG
draw for the 4..11-frame reaction window. All bot decision routines now execute
in assembly. Human input collection and the gameplay callers remain C.
The existing hold array is exported as `jnb_bot_hold`, adding no static SRAM.

Both layouts pass 4,337,569 AVR comparisons each (8,675,138 total). New driver
cases cover all slots and enable masks, dead/grounded/ready combinations,
held/expired reaction windows, idle/direction-only/active roam bytes and
non-actor state guards. Explicit ABI checks exercise disabled, held and
decision paths for every slot. Existing complete input snapshots, RNG checks
and four-bot movement traces also pass. Host regressions and the browser
controls/world-bounds check pass, with all 15 sampled gameplay frames visible.

The complete bot-input benchmark averages 474.95 clocks versus 511.83 for
build 17's C driver using the same assembly policy/helpers: 7.2% fewer clocks
over 4,096 varied calls. This is a routine measurement, not a whole-game FPS
measurement. The application occupies 59,296 bytes, 18 fewer than build 17,
with unchanged static SRAM and a 225-byte stack reserve. Linked raster/audio
timing checks pass. Build 18 remains local; public build 10 is unchanged.

## Build 17

`JnbBotDecide` in `gameplay/jnb_bot.S` now handles chase/velocity lead, aim
jitter, close-target evasion, direction dead zones, progress/roam watchdogs and
head/wall/held-jump terrain rules. It preserves RNG draw order and updates the
existing roam/distance arrays without adding static SRAM. The two-byte target
distance is temporary stack storage. The reaction driver and input collection
remain C.

The canonical C fallback is split into `jnb_bot_policy_ref.inc` and
`jnb_bot_input_ref.inc`; `jnb_bot_decide_ref.inc` includes both. Differential
tests compare complete players, pads, roam/distance/hold bytes and RNG state.
They include 65,536 direct policy cases, 6,561 close-target boundary cases,
complete input snapshots, four-bot movement traces and ABI preservation.
Both player layouts pass 4,332,949 checks each (8,665,898 total). The expanded
suite needs a larger emulator step budget; timeout diagnostics now include
the comparison count and masked AVR program counter.

| Routine/path | Assembly clocks/call | C baseline | Reduction |
| --- | ---: | ---: | ---: |
| Tactical policy | 637.62 | 715.49 | 10.9% |
| Complete bot-input path | 511.83 | 559.06 | 8.4% |

Each average covers 4,096 varied calls. Both sides use the same assembly RNG,
target/countdown helpers and terrain lookup, isolating the policy conversion.
These are routine/path timings, not a whole-game frame-rate measurement.
Host regressions and browser controls/world bounds pass, with all 15 sampled
gameplay frames visible. The application occupies 59,314 bytes, 68 more than
build 16, with unchanged static SRAM and a 225-byte stack reserve. Linked
raster/audio timing checks pass. Build 17 is local; public build 10 is unchanged.

## Build 16

`gameplay/jnb_bot.S` owns nearest-opponent selection, reaction/roam countdowns,
grounded jump-release handling and the bot's independent LCG. Target selection
retains index-order tie breaking, team/enabled/dead filters, whole-pixel taxi
distance and the no-target sentinel. Disabled/dead bots keep their original
early-return semantics. The generator uses the existing two-byte seed,
exported as `jnb_bot_seed`; it remains separate from the spawn LFSR.

The tactical chase/aim/watchdog and obstacle policy stays C in
`gameplay/jnb_bot_decide_ref.inc`. C helpers remain in
`gameplay/jnb_bot_helpers_ref.inc`. Both layouts pass 4,256,755 AVR comparisons
each (8,513,510 total), including every RNG seed, all hold/roam bytes, mask/team
combinations, complete bot-input snapshots and coupled four-bot/movement traces.
Pads, counters, complete players and RNG state are compared. ABI checks cover
the five-argument target helper and its callee-saved argument registers.

| Routine/path | With assembly helpers, clocks/call | C baseline | Reduction |
| --- | ---: | ---: | ---: |
| Bot LCG | 34.00 | 34.00 | Same timing |
| Nearest opponent | 215.27 | 418.18 | 48.5% |
| Reaction/roam handling | 30.25 | 37.75 | 19.9% |
| Complete bot-input path | 541.39 | 743.77 | 27.2% |

Each average covers 4,096 varied calls. The complete bot-input comparison uses
the same assembly terrain lookup on both sides. These are routine/path
benchmarks, not a whole-game frame-rate measurement. The ROM occupies 59,246
bytes, 186 more than build 15, with the same 225-byte static stack reserve.
Raster/audio timing is unchanged. Build 16 remains local; public build 10 is
unchanged.

## Build 15

`JnbResolvePlayers` now handles the ordered four-player collision traversal,
enabled/dead/team filters, overlap checks and final world-X clamp. A stomp
calls the existing kill/effects handler immediately, preserving later-pair
decisions and particle/random-event ordering. Pair response and stomp state
remain in their existing assembly kernels. Enabled/team parameters stay fixed
through traversal; the production kill handler does not modify them.

The C reference is retained in `gameplay/jnb_resolve_ref.inc`. Both layouts
pass 3,527,664 AVR comparisons each (7,055,328 total), including four-rabbit
worlds across every enabled mask, team assignment and dead mask, callback
attempt/effect order, protection, signed wrap and fractional world limits.
The four-argument call and callback path have explicit ABI register checks.

Across 4,096 varied worlds, assembly traversal averages 308.90 clocks versus
589.86 for C traversal calling the same assembly pair-response routine: 47.6%
fewer clocks. Both paths use the same kill callback. This is a routine
benchmark, not a measured whole-game frame-rate improvement.

Host regressions and browser gameplay checks pass; all 15 sampled frames were
visible. The ROM occupies 59,060 bytes, 20 more than build 14, with the same
225-byte static stack reserve and unchanged raster/audio timing. Build 15 is
local; public build 10 is unchanged.

## Build 14

`gameplay/jnb_step.S` owns the player-step core: death animation advancement,
respawn countdown, protection countdown/expiry, original pixel-coordinate
capture, motion-kernel ordering, contact flags and animation ticking. It
returns the jump/spring/splash/spawn event mask. The caller still selects
enabled players, chooses spawn positions and dispatches effects.

The C reference remains in `gameplay/jnb_step_ref.inc`. A separate timing
baseline uses C orchestration calling the same production assembly kernels,
so the comparison does not credit this change for previous conversions.
Timer/state combinations, signed coordinates and multi-frame input traces
are checked against complete C player states and event masks.

Both layouts pass 3,195,887 AVR comparisons each (6,391,774 total), including
register preservation. In the 4,096-call mixed-state benchmark, the assembly
core averages 845.64 clocks versus 888.39 for the matching C baseline: 4.8%
fewer clocks. This is not a whole-game FPS measurement. Host regressions and
browser controls/world bounds pass; 14 of 15 sampled frames were visible.

The ROM occupies 59,040 bytes, 62 bytes more than build 13, with the same
225-byte static stack reserve. Raster/audio timing is unchanged. Build 14
remains local; public build 10 is unchanged.

## Build 13

`gameplay/jnb_collision.S` owns pair response and stomp state updates. Side
bumps retain the original pair order, separation, velocity exchange and facing
of the reflected velocity. Stomps preserve upper/lower selection, rising-head
bonks, minimum rebound, protection, death animation/timer, saturating score and
legacy per-opponent counts. The pure C reference is retained in
`gameplay/jnb_collision_ref.inc`; the caller still handles particles and sound.
The outer collision loop, team/dead filtering and final world clamp remain C.

| Routine | Assembly clocks/call | C clocks/call | Reduction |
| --- | ---: | ---: | ---: |
| Pair response, both layouts | 77.80 | 98.87 | 21.3% |
| Stomp state, audio layout | 61.50 | 67.62 | 9.1% |
| Stomp state, legacy opponent counts | 67.50 | 72.12 | 6.4% |

The 4,096-call measurements use the same timer/ICALL wrapper; they are routine
benchmarks, not a measured whole-game FPS increase. Both layouts pass 3,044,334
AVR comparisons each (6,088,668 total), including signed separation/velocity
domains, equal-X order, protection, saturating counters, structure guards and
three-argument ABI preservation. The signed-minimum stomp input follows the
original compiled AVR C's pre-negation clamp.

Host regressions and browser gameplay checks pass, including all 15 sampled
visible frames. The ROM occupies 58,978 bytes, 84 fewer than build 12, with the
same 225-byte stack reserve. Raster/audio timing is unchanged. Build 13 is
local; public build 10 is unchanged.

## Build 12

`JnbMoveYCollide` now owns vertical integration, spring launch, head/floor
collisions, gravity, terminal speed, water entry, buoyancy, water speed clamps,
surface settling and fall/swim animation selection. The independent C path
remains in `gameplay/jnb_physics_ref.inc`. Its spring/splash event mask is
handled by the caller in the same order as the original effects.

The assembly reuses the initial foot-tile results until a spring or head
collision changes Y, then refreshes that cache. Speed/animation changes do
not invalidate immutable terrain. Cached tiles and the invalidation marker
fit in registers already saved by the routine, adding no static SRAM.

The shared 4,096-call timer harness measures 544.42 clocks/call versus 760.56
for the previous C logic using the same assembly terrain lookup (28.4% fewer
clocks). Independent C terrain is also retained for differential validation;
its timing is not used to credit earlier terrain optimizations to this change.
These are routine measurements, not a whole-game FPS result.

Both layouts pass 2,380,780 AVR comparisons each (4,761,560 total), including
complete player structures and returned event masks across map/fractional
edges, all signed incoming vertical speeds at representative air/water/spring/
ice locations, both buoyancy phases, velocity wrap and ABI register guards.
Host regressions and browser movement/input/world-bounds checks pass; all 15
sampled browser gameplay frames were visible.

The ROM occupies 59,062 bytes, 146 bytes smaller than build 11, with the same
225-byte stack reserve. HSync and PCM timing remain unchanged. Per-rabbit
motion physics now runs in assembly; player-to-player collisions, death/spawn
handling, protection timers and AI still include C. Build 12 remains local;
public build 10 is unchanged.

## Build 11

`gameplay/jnb_physics.S` now handles buffered ground/water-surface jumps,
BTN_B/Up jump release, horizontal integration with both wall corrections, and
the derived grounded/ice flags. The C fallback lives in
`gameplay/jnb_physics_ref.inc`; sound requests stay in the caller. A return
mask preserves both jump sound requests if both jump tests succeed.

| Routine | Assembly clocks/call | Previous C logic with assembly terrain | Reduction |
| --- | ---: | ---: | ---: |
| Buffered jumping and release | 133.80 | 171.12 | 21.8% |
| Horizontal movement and wall collision | 320.43 | 480.38 | 33.3% |
| Ground/ice contact flags | 209.46 | 282.95 | 26.0% |

These averages use 4,096 varied calls through the same timer/ICALL wrapper.
The comparison keeps the already-optimized terrain lookup and X integration
on both sides, rather than crediting this conversion for earlier work. The
independent reference still uses the original C terrain/integration routines.
These are routine measurements, not a measured whole-game frame-rate gain.

Both layouts pass 1,987,562 AVR checks each (3,975,124 total). Coverage includes
map contacts, fractional boundaries, both jump buttons, every signed jump
velocity, signed position domains, water flags, animations, full structure
guards, and preserved ABI registers. The production image is 59,208 bytes,
38 bytes larger than build 10, with the same 225-byte stack reserve.
The linked HSync and audio timing checks retain their previous exact counts.

Vertical movement, spring response, head/floor collision, gravity and buoyancy
remain C. Build 11 is a local candidate; public build 10 is unchanged.

## Build 10

Networking now captures once per video field and uses the existing assembly
UART framing path for full-duplex state streaming. The HSync receive path
releases PA7 before its 64-byte ring overflows. All five linked IRQ branches
retain the 59-clock sync decision and the 135-clock HSync envelope. The
buffered PCM reader retains both exact 60-clock branches.

Network persistence, compositor scratch backup/restore and audio state copies
now use the kernel's assembly `SpiRamReadInto`/`SpiRamWriteFrom` block routines.
Immutable display-list records moved to flash, and discarded compositor row
writes no longer need a RAM sink. These changes fund 64-byte RX/TX rings while
retaining all 36 sprite tiles, audio quality, and 225 bytes of stack reserve.
The application occupies 59,170 bytes. Gameplay assembly from builds 8/9
remains enabled; jumps and vertical collisions are still the next migration.

See [the stream contract](network/STREAM.md) and `tests/build/stream-rate.json`
for transport checks and separately measured AVR/browser rates. Stream-rate
measurements are not assembly microbenchmarks.

## Build 9

`gameplay/jnb_motion.S` owns horizontal input handling and horizontal position
integration. This includes left/right and simultaneous-direction input,
direction changes, normal acceleration, ice dithering and its original edge
quirk, friction, idle/run animation changes, and fractional world-edge clamps.
Jump handling, vertical integration, and terrain collision resolution remain C.

| Routine | Assembly clocks/call | C clocks/call |
| --- | ---: | ---: |
| Horizontal input and acceleration/friction | 263.36 | 465.46 |
| Horizontal position integration | 32.03 | 32.49 |

The same timing wrapper as build 8 measures 4,096 varied calls. The horizontal
comparison includes terrain queries, using assembly lookups in the production
path and C lookups in the reference. This is a function benchmark, not an FPS
claim. The production ROM is 58,514 bytes, 260 bytes smaller than build 8, with
the same 241-byte stack reserve and no new runtime state.

Both player layouts pass 1,385,447 AVR checks each (2,770,894 total). Added tests
compare complete player structures across all terrain triples present in the
level, normal and extreme signed speeds, four input combinations, both facing
directions, every ice phase, and every signed horizontal position with eleven
representative velocities. They also check register preservation. The host
suite checks full simulation worlds and the existing networking invariants.

## Build 8

`gameplay/jnb_core.S` now owns these production entry points:

| Routine | Measured assembly clocks/call | C clocks/call |
| --- | ---: | ---: |
| Terrain cell lookup | 31 | 33 |
| Terrain pixel lookup | 51 | 88 |
| Animation tick | 60.375 | 69.5 |
| Sprite-frame selection | 31 | 34 |
| Spawn random generator | 36 | 80 |

These are microbenchmarks over 4,096 calls in the AVR emulator, with identical
timer and ICALL overhead included through one shared assembly timing wrapper.
Animation results average normal
ticks and frame transitions. They are not whole-game FPS measurements.
The exact C routines from `JumpnBump.c` supply the reference, including signed
coordinate behavior, byte wrapping, corpse hold, animation restart, and the
random generator's full 16-bit state transition.

The shared `gameplay/jnb_core_abi.h` checks player offsets and AVR structure
sizes at compile time. The assembly supports both audio and legacy player
layouts, preserves callee-saved registers, and leaves the ABI zero register
clear. It does not disable interrupts or change raster timing.

Both layouts pass 461,317 AVR checks each (922,634 total), including explicit
callee-saved register tests. The full host suite and browser title, animated
cursor, link-error cancellation, and local gameplay smoke checks also pass.
The production application occupies 58,774 bytes with 241 SRAM bytes reserved
for the stack; these conversions add no runtime state.

Existing assembly also handles the scanline renderer, background and edge-row
fetches, material sprite spans, foreground masks, SFX mixing, and UART framing.

## Next stages

The source migration below was completed for the canonical profile in build 55.
Continue hand optimization of the compiler-derived assembly against the pinned
host/client fixtures. Live E1 startup remains a separate unresolved issue.

1. Convert the outer game-step orchestration and remaining gameplay callers,
   comparing complete worlds and random-generator state after every step.
2. Convert remaining particle updates and gameplay callbacks, comparing
   deterministic matches across complete game-state traces, including random
   seeds and late joins. Spawn selection and spring/player event dispatch
   already execute in assembly.
3. Convert camera and render preparation, HUD/menu updates, and the main loop.
   Preserve the single-buffer compositor's timing and SPI ownership rules.
4. Convert networking state, snapshot presentation, audio orchestration, and
   boot/SD loading. Maintain protocol framing, timeout wrap behavior, RAM
   detection, asset validation, and failure recovery.
5. Audit the final linked image for remaining compiler-generated functions,
   including kernel/support dependencies, and convert those needed to meet the
   fully assembly target. Keep reference C out of the production link.

## Reproduce checks

With AVR GCC on PATH and a local CUzeBox CPU source checkout:

```
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_game_core.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_hot_run.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_crc.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_stream.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_stream_pack.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_capture.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_capture.py --legacy
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_spi_bulk.py --banks 2
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_spi_bulk.py --banks 2 --reference
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_spi_bulk.py --banks 64
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_spi_bulk.py --banks 64 --reference
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_apply.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_apply.py --legacy
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_sample.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_background_setup.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_clip.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_restore_columns.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_sprite_dispatch.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_material_row.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_material_row.py --byte-step --scratch-mask
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_material_row.py --aligned --byte-step
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_material_row.py --aligned --byte-step --scratch-mask
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_material_rows.py --byte-step
CUZEBOX_SOURCE=/path/to/cuzebox python3 tests/run_avr_material_rows.py --aligned --byte-step
python3 tests/validate_material_palettes.py
CUZEBOX_SOURCE=/path/to/cuzebox python3 tools/run_render_deadline.py --attempts 4000
sh tests/run_host_tests.sh
```

The AVR test covers every byte-sized cell coordinate, both signed 16-bit pixel
coordinate domains, all pixels around the level bounds, every valid animation
frame and tick byte, all random seeds, horizontal terrain/input combinations,
signed position integration, output guards, and register preservation.
It runs separately for both player layouts and writes results to
`tests/build/game-core/results.json`.
CPU-only test carts run with an empty temporary virtual-SD directory, avoiding
an unrelated recursive import of the source tree during emulator reset.

The C fallback is selectable with `make -W Makefile JNB_ASM_GAME=0 all` in
`default/`; restore the production assembly with
`make -W Makefile JNB_ASM_GAME=1 all`. Forcing Makefile freshness rebuilds every
object with consistent compile options.


