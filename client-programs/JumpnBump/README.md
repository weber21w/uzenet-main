# Jump'n Bump Uzenet client

Build from the repository root with AVR GCC 7.3.0 and the Uzebox `packrom`
utility (with `dependency=` support):

```sh
make -C client-programs/JumpnBump/default all UZEBOX_ROOT=/path/to/uzebox-master
bash client-programs/JumpnBump/tests/run_host_tests.sh
make -C uzenet-jnb-arena test
```

The private kernel, native assembly and asset sources are included. The default
build does not modify a shared Uzebox kernel. Distribute only
[`default/JUMPNBMP.UZE`](default/JUMPNBMP.UZE); packrom pads the application and
appends its complete asset payload. No extra runtime SD files are needed.
Server source and deployment configuration are in
[`uzenet-jnb-arena`](../../uzenet-jnb-arena/README.md). Preserve production-specific
changes when updating a running server.

## Build 76: fresh player scores and KPH (published)

Each arriving human starts with **0 kills and 0 KPH**, taking over the bot's
rabbit in place. A departing human's replacement bot also starts fresh. Other
players keep their scores. The native server counts each occupant's kills and
time, and the HUD shows both kills and KPH beside all four rabbit icons.

KPH is `kills × 3600 / seconds since this occupant joined`, rounded down with
a one-second minimum denominator. For example, 10 kills in one minute is
600 KPH. It measures the player's current visit rather than room age, so late
arrivals can compare their pace. It updates about once per second. Online kill
tracking continues beyond 255; the small HUD displays `999+` at 1,000 or more,
with KPH up to 65,535. Offline bot logic and the local score HUD are retained.

**Published on uzenet.us on 2026-12-15 UTC.** Matching Room, native engine ABI 2,
browser gateways and browser endpoint are deployed. Public two-browser play and
continuation after the first player leaves passed. Reload `/try/` and select
build 76. Build 62 is retained in release history. Matching full-AT ESP firmware
is available as a manual update; physical hardware is not yet validated and no
automatic firmware channel or installed device was changed.
Only `default/JUMPNBMP.UZE` is needed on SD or in a ROM loader. It is padded and
contains the unchanged asset payload through packrom's `dependency=` support.

Validation:

- Engine/ASan/UBSan: occupant resets preserve physical state; session KPH math,
  rate limits, real stomps beyond 255 kills and independent worlds pass.
- Room and four-client TLS/UDP integration: fresh takeover stats, leave/rejoin,
  bot replacement, spillover and persistent empty arenas pass.
- Endpoint and Python/native gateway tests pass; malformed/tampered packets,
  stale epochs, zero/large scores, and score/KPH formatting are checked.
- Host regression suite and the linked AVR four-seat display-only check pass.
- 2,000 client updates plus 2,000 client/chat updates pass with actual stats UART
  frames, SPI text, packed glyph and icon/row preservation checks. Minimum
  deadline margins: 5,615 client and 7,992 client/chat cycles. Another 2,000 local
  updates pass with 22,910 cycles. Stack peaks remain 170 online / 160 local
  bytes within the existing reserve. These are emulator measurements.
- Flash: 61,088 / 61,440 bytes; static SRAM: 3,876 bytes. Single bundled UZE:
  1,127,424 bytes. The pre-existing full firmware checker failure at
  `tests/test_net_bridge.c:219` remains; no broad-suite pass is claimed.
- ROM SHA256: `262fb65a5f6004eb0121cf6a2672a5be70515243f5b8b11c0db1a9b32e08fed0`.

See [native arena notes](../../uzenet-jnb-arena/README.md) and
[stream format](network/STREAM.md). Earlier build sections are historical.

## Build 75: native server arenas (local candidate)

Online physics, bot decisions, collisions and scoring now belong to a native
server engine, following MegaDoom's shared gameplay compilation pattern. Room
loads the engine outside the four human seats. Every cartridge, including the
first arrival, sends inputs and displays server states with no local physics,
prediction or interpolation. Local play retains the existing AVR bot/navigation
and physics implementation.

With the engine enabled, bot-filled arenas are available at Room startup.
Existing compatible arenas fill first; full ones spill into another arena.
Explicit departures restore bots immediately, lost leases after three seconds.
Positions, scores, velocities and AI/spawn RNG are retained when humans leave,
join, or all leave. Empty arenas continue with four bots and remain joinable.
The current bound is eight arenas across the existing visibility pools. Room
restarts end sessions; persistent here means an in-memory arena while Room runs.

This remains **unpublished**. Enabling it requires coordinated updated Room,
native engine, Python/native browser gateway and portable ESP/browser endpoint
builds. The current public cartridge is not changed. See
[the native arena build/deployment notes](../../uzenet-jnb-arena/README.md).
Old JB/1 rooms are isolated by compatibility/configuration. The new cartridge
uses compatibility 75 and `JB 2 0`; Room retains older profiles for older ROMs.
Only `default/JUMPNBMP.UZE` is needed on SD; packrom appends all runtime assets
with `dependency=`. The payload is unchanged from build 74.

Validation on 2026-12-14:

- Native engine: 10,000 interleaved ticks, independent world contexts, all human
  ownership masks, retained scores, empty-arena bots and sanitized execution.
- TLS/UDP integration: one through four humans, first arrival leaving/returning,
  abrupt loss, all humans leaving, then a later human in the same running arena.
- Room: ready bot arenas, four human seats, spillover, revoked former keys,
  persistent empty worlds beyond the old lease, browser admission and the
  existing MegaDoom bot/browser regressions.
- Python/native browser gateways: server-only authenticated state, all four
  seats, compatibility fences and tamper rejection; legacy/wide tests pass.
- Actual linked AVR game step: every online seat is display-only. UART queue:
  364,544 cases, including slot zero and a modeled concurrent consumer.
- Host suite passes, including 270,848 early-input cases per mapping and
  sanitizer variants; the local bot fallback is exercised.
- Final-ROM render checks: 2,000 client and 2,000 local updates, no misses;
  minimum margins 5,298 client /
  22,923 local cycles. Stack peaks
  170 client / 160 local bytes,
  with the existing 220-byte reserve. These are emulator checks, not physical
  hardware or public Internet performance certification.
- Another 2,000 full-load client/chat updates passed with a 6,562-cycle minimum
  margin; all 128 chat bytes, ten acknowledgements and five pages were checked.
  The chat fixture can drain UART in guarded service without idle pumping;
  the decoration fixture separately requires and audits idle pumping.
- Full shared firmware checking stops at `tests/test_net_bridge.c:219`.
  Recompiling unchanged source reproduces this baseline failure. No full-suite
  pass is claimed; focused new and preceding relay/snapshot checks passed.
- Flash 60,148 / 61,440 bytes; static SRAM 3,876; bundled UZE 1,127,424 bytes.
- ROM SHA256: `2600ea3989f36373c59834d4bee20bd673cdad816b08b614ec66e73375d2f72a`.


## Build 74: immediate online play (local candidate)

Selecting UZENET now joins an existing compatible match or starts automatically
with bots filling all four rabbit seats. There is no separate human/bot count
screen or additional host START press. Four total rabbits are always active;
each arriving human inherits a bot after the existing shared admission pause,
keeping the match positions and scores. A full room causes normal matchmaking
to find/create another room. The host still owns physics and bot decisions;
clients still display the latest received positions without interpolation.

This change does not implement host migration or disconnected-seat reclamation.
An active disconnect can still end the online session. Public uzenet.us remains
build 62; build 74 has not been published.

Build 74 preserves the native assembly profile and the complete graphics/audio
payload. The Makefile now asks packrom to append that concatenated payload via
`dependency=`. Copy only `default/JUMPNBMP.UZE` to the SD card or load that file
in the browser. No separate runtime data files are needed.

Validation on 2026-12-14:

- Reproduced build 73 byte-for-byte before editing; repacking that build through
  packrom dependency support also reproduced the complete UZE byte-for-byte.
- Build/timing/alignment/route/memory checks and the host regression suite passed.
- `tests/run_avr_autostart.py`: nine cases executing the linked production AVR
  scheduler, including host auto-start, client polling and admission votes.
- `tests/test_online_e2e.py`: actual game C reference, current portable endpoint
  and loopback TLS/UDP Room; automatic solo start, then two/three/four humans,
  inherited scores and remote input. Updated the obsolete test harness to
  decode actual outgoing UART records and forward full-duplex streams.
- 2,000 host and 2,000 client adversarial rendering updates, zero missed deadlines;
  minimum headroom 3,786 host / 5,233 client cycles. Client drain and input checks
  passed. These use the local merged CUEX source recorded in the reports;
  they are emulator checks, not a public Internet or physical hardware test.
- 61,404 flash bytes; 3,876 static SRAM bytes; padded UZE 1,127,424 bytes.
- SHA256: `234dc57d9a8dd5b8e70b0ba10f83b757d31da5da34a21c0dbd31de1028837bc6`.


Working copy: `C:/uzenet-master/client-programs/JumpnBump/`.
Copied from `C:/uzebox-master/demos/JumpnBump/`; that source directory is unchanged.
This document supersedes the preliminary networking instructions in PASS07.

Moving development to Linux: read [HANDOFF.md](HANDOFF.md) first for the
build-73 checkpoint, transfer dependencies, portability traps, validation
commands and remaining work. The working game directory is currently untracked
in Git; copy its filesystem contents, not just the repository history.

For disposable build output, run `./tools/cleanup_workspace.ps1` in PowerShell
to preview cleanup, or add `-Apply` to remove it. This preserves source,
ROM/ELF baselines and measurements; temporary SD ROMs are removed only when
an identical retained copy is verified. The latest removal record is in
`tests/cleanup_report.json`, together with prior runs and cumulative totals.
Cleanup also checks nested test snapshots and removes obsolete generated
assembly from `default/`, preserving the assembly inputs used by the current
native build and all maintained sources under `assembly/` and `gameplay/`.

## Build 73: SDL-style butterfly flight (local)

The butterfly now wanders through the level using random acceleration,
capped velocity and gentle rebounds from obstacles and arena boundaries.
Its wings follow the original ten-step forward/back sequence at two updates
per pose, with facing following horizontal travel. This replaces build 59's
repeating triangular path. Source comparison:
[SDL main.c, pinned revision](https://github.com/fabiangreffrath/jumpnbump/blob/f5e7ae9a388fd085d9277230e2f12bf9c99c5619/main.c#L1634).

This is a compact adaptation: positions have 1/256-pixel precision, velocity
and acceleration use signed integers scaled by 65,536, and the positive
speed cap is one unit below the original. A fixed safe spawn and a separate
visual random seed keep decoration independent of bot/game randomness.
Twenty state bytes live in the SPI gap at bank-zero D0B0..D0C3, after chat
and before audio state. There is no new persistent AVR SRAM. Local menu
pause retains the position and wing pose. The existing optional pass still
draws last, skips a whole butterfly when cells/time are unavailable, and
freezes its hidden motion while primary sprites use all 36 RAM tiles.

Native composition now computes destination pointers per row. Lossless
15-bit status glyphs shrink the font from 210 to 84 bytes; FMULS replaces
the SFX scaling table with exact signed arithmetic. The sample rate, PCM
results, music and appended SD assets are unchanged. Shorter connecting,
host-wait and joining messages retain their control hints. The unused pink
palette is omitted from this one-yellow-butterfly build.

Checks pass: **100,000 motion/ABI cases**, including 50,000 consecutive
updates covering X=16..350 and Y=0..239; **42,752 composition/HUD cases**;
**65,536 audio sample/output pairs** with interrupts and hardware-safe SPI
spacing; **280,898 menu/chat/glyph cases**. Browser butterfly, controls,
respawn and START/BACK/QUIT checks pass. All **32,000 full-ROM rendering
updates meet their deadline**, including 20,000 maximum-load host updates.
The minimum host margin is 2,013 cycles. Client sweeps show 454–476 distinct
butterfly positions, check its pixels, and drain all network records.
Measured stack peaks are 160 host/local and 170 client bytes. The 46-object
native link, original import replay and private kernel checks pass.

An earlier ordinary-multiply SFX candidate missed two host deadlines and
was rejected. These final measurements use the fractional-multiply ROM.
They cover emulated rendering and established synthetic sessions, without
claiming displayed FPS, real-hardware certification or Internet startup.

Flash is **61,428 / 61,440 bytes (12 free)**; static SRAM remains **3,876**.
Build 73 is local. Report: `tests/butterfly_motion_measurement.json`;
verify with `python3 tools/summarize_butterfly_motion.py` on the AVR toolchain.
ROM SHA256: `d091465a65eba6b974e9ca81a8337ea5db075011d6d5cba955f6161d9552e961`.

## Build 72: softer combat bots, HUD chat and START menu (local)

Incoming Uzenet chat temporarily covers the score strip, using 28 characters
per page for about three seconds. Longer messages advance automatically;
scores return afterward. This follows Joust's incoming-message interface:
there is no controller text entry or send screen. Lowercase is capitalized;
unsupported font characters appear as `?`.

Press **START** during play for **BACK / QUIT**. Select with UP/DOWN and
confirm with **B**; START also returns to play. BACK consumes held buttons
before resuming so the confirmation cannot become a jump. Local play pauses.
Online play continues with neutral local movement, so the player remains
vulnerable. QUIT cancels the online session and returns to a fresh title/match.
The menu takes priority over chat and retains the hidden message.

Both overlays use the existing eight-pixel HUD without increasing video
height or consuming sprite RAM tiles. Updating or restoring one footer row
per game update bounds the SPI work. The first two HUD cells retain their
cached edge pointers. Chat uses 28 bytes in the existing SPI gap and the
menu/chat state adds five AVR SRAM bytes. Current lobby firmware preserves
channel-zero messages until READ/NEXT; Joust's drop-in firmware patch is
not required for this game's lobby profile.

Bots keep a combat heading for their 16–31-tick intention instead of
countersteering at every short think interval. Random combat hops fall from
50% to 25%; waypoint connections and navigation jump flags are unchanged.
The before/after test checks 76,452 cases per version. Across 10,912 active
intentions, reactionary heading reversals fall from 8,184 to zero; dead-target
replanning remains available. The independent 330,816-case navigation/ABI
suite passes. These are intentional combat behavior changes.

Lossless four-bit rabbit material IDs recover asset space (2,304 to 1,152
bytes). Sharing identical spring frames reduces their table from 576 to
480 bytes. The packed renderer shifts a doubled logical source base once
per opaque pixel, avoiding two per-pixel address additions. All 221,185
material-row cases pass; the build separately expands both assets and
compares them with the original source data.

The final ROM passes **32,000 full-ROM emulated rendering updates with zero
deadline misses**, including UART chat and maximum footer work. Minimum
margins in cycles:

| Fixture | Updates | Minimum margin |
| --- | ---: | ---: |
| Host, 36 sprite tiles | 20,000 | 2,796 |
| Host, forced footer row | 2,000 | 7,798 |
| Local, three bots and forced footer row | 2,000 | 27,147 |
| Client, optional butterflies and input latency | 2,000 | 3,629 |
| Client, forced footer row | 2,000 | 3,810 |
| Client, UART chat and menu | 2,000 | 3,629 |
| Host, UART chat and menu | 2,000 | 4,333 |

Both chat fixtures deliver all 128 message bytes, acknowledge ten chunks and
display five pages. Online menu input remains neutral through 234 checked
fields; host physics continues throughout. All client records drain. Stack
peaks are 138 bytes for host/local and 146 for client, with positive reserved
headroom. These established-session emulator fixtures do not establish
displayed FPS, real-hardware performance or real Internet startup/late joins.

Browser movement, respawn and START/BACK/QUIT checks pass. The menu/chat/
glyph unit suite passes 280,898 cases; seven actual UART cancellation
scenarios cover busy TX, success, refusal, timeout and fault. The 45-object
native assembly link, original import replay, linked raster timing and
private kernel audits pass. Hardware-safe bulk SPI code and the appended
SD/audio bundle remain unchanged. Packing costs some rendering cycles; the
reported margins include that cost.

Flash is **61,378 / 61,440 bytes (62 free)**; static SRAM is **3,876 bytes**.
Build 72 is local; the last published build remains 62. Report:
`tests/features72_measurement.json`; verify with
`python3 tools/summarize_features72.py` using the AVR toolchain on PATH.
ROM SHA256: `2b270e8e23942dc472d7c37dbd7e8c9dc0b036e906365944bda284046a422af4`.

## Build 71: leaner bot hold and pointer setup (local)

`JnbBotHold` uses scratch X pointers in sequence, avoiding a save/restore of
Y, and retains the initial player-state byte for its later jump check.
The bot driver forms its player pointer with `MOVW` and an immediate add.
The driver and navigation helper omit redundant zero-register clears:
valid slots 0..3 multiplied by either player size cannot set MUL's high byte.

The hold helper saves **7–9 cycles per live, enabled call**, with identical
disabled-slot cost, and needs two fewer stack bytes during that call.
Matched before/after comparisons pass **524,288 cases** across both player
layouts and both navigation settings; the timed canonical instructions match
the production routine. Independent scalar/ABI checks pass all **330,816
cases**. All **23,520 navigation trials** retain identical movement/outcome
traces, including the existing 88 timeouts.

| Combined input/physics peak, cycles | Build 70 | Build 71 |
| --- | ---: | ---: |
| Cold decisions | 13,026 | 12,993 |
| Active walking in water | 13,357 | 13,323 |
| Active jumping in water | 8,681 | 8,651 |

The worst measured scene improves **34 cycles (0.25%)** in the matched
49,152-scene sweep. These headless timings exclude interrupts and rendering;
they do not establish displayed FPS or real-hardware speed.

Full-ROM emulated rendering passes **24,000 updates with zero misses**.
Host/local/client minimum margins are 6,209 / 27,370 / 4,233 cycles. Local
executes three bots; the host fixture has four human slots and the client
receives authoritative worlds. Whole-game measured stack peaks remain
138/138/146 bytes. Browser controls/respawn, pixel and client drain checks
pass, as do the 43-object native link, original import replay and private
kernel audit. Routing, PRNG and appended SD/audio bytes are unchanged;
hardware-safe SPI bulk source and linked raster timing checks pass.

The changes recover **14 flash bytes**: eight in Hold, four in Input and two
in the navigation player helper. Flash is **61,422 / 61,440 bytes (18 free)**;
static SRAM stays at 3,871. Report: `tests/bot_hold_measurement.json`;
verifier: `tools/summarize_bot_hold.py`. ROM SHA256:
`481c8650c458c809417004d8168078ea0940a62a6adf9dcbd2d8f7689947eb06`.
Build 71 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 70: smaller nearest-search loop cost (local)

The nearest-waypoint assembly loop now counts down from 28, removing its
per-iteration comparison. The retained best countdown is converted back to
the original waypoint ID at return. Scores, first-match ties and all routing
data stay identical. Function size, flash and SRAM use are unchanged.

Across every byte-coordinate pair, matched AVR timer/call wrappers measure:

| Nearest-waypoint calls | Build 69 | Build 70 |
| --- | ---: | ---: |
| Mean cycles | 641.55 | 616.02 |
| Maximum cycles | 711 | 684 |
| Minimum cycles | 37 | 38 |

The mean improves **3.98%**. Of 65,536 pairs, 65,024 are faster, 256 are
unchanged and 256 first-point zero-score exits cost one extra cycle. The
fixture's measured instructions match each production function, apart from
the relocated point-table address. Independent scalar/ABI checks pass all
**330,816 cases**. All **23,520 navigation trials** retain identical success,
ticks, decision counts, movement hashes, final states and physics timing.
The existing 88 timeouts remain.

The matched 49,152-scene input/physics sweep measures simultaneous decisions
for one human and three bots, without interrupts:

| Per-scene combined peak | Build 69 | Build 70 |
| --- | ---: | ---: |
| Cold decisions | 13,178 | 13,026 |
| Active walking in water | 13,516 | 13,357 |
| Active jumping in water | 8,681 | 8,681 |

The worst measured scene improves **159 cycles (1.18%)**, to about **0.466
ms**. These timings exclude rendering and interrupts; they do not establish
displayed FPS or real-hardware speed.

Full-ROM emulated rendering passes **24,000 updates with zero misses**:
20,000 maximum-load host, 2,000 local with three bots and 2,000 mixed-load
client updates. Browser controls/respawn, pixel and client drain checks pass.
The 43-object native link, original import replay and private-kernel audit
pass. Only the nearest function and build metadata differ in AVR flash;
routing, raster/SPI instructions and appended SD/audio bytes are unchanged.

Flash remains **61,436 / 61,440 bytes (4 free)**; static SRAM remains 3,871.
Report: `tests/bot_nearest_measurement.json`; verifier:
`tools/summarize_bot_nearest.py`. ROM SHA256:
`6df620e67246f7abf9ba59d10bc9b6eff66112b4d1abb46bb4222c4db0e1bbd8`.
Build 70 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 69: left-shelf landing waypoint (local)

The left-shelf waypoint moves eight pixels right, from `(24,112)` to
`(32,112)`, toward its right-hand landing edge. Actions and route choices
are reprobed and regenerated. There are still **28 waypoints** and **463
routing bytes**, with 102 retained directed actions and 343 alternate
choices. The 1.5-times mixed-choice graph-cost bound remains validated.
Production assembly instructions are unchanged from build 68.

Starts and stationary targets remain at their frozen physical positions.

| Fixed-location navigation trials | Cases | Timeouts before | After |
| --- | ---: | ---: | ---: |
| Existing twenty-six seeds | 20,384 | 80 | 73 |
| Four fresh seeds | 3,136 | 19 | 15 |
| Combined | 23,520 | 99 | 88 |

Left-shelf target timeouts fall **17 -> 3**. Across all targets, 36 former
failures recover and 25 previously completed trials regress, for 11 additional
completions. Mean capped ticks improve **338.36 -> 337.19 (0.35%)**, p95
improves 990 -> 976 and p99 improves 1,520 -> 1,504. Timeouts retain the
1,800-tick cap. The original two-seed set improves six timeouts to five.
This is not an exhaustive navigation guarantee or a combat-quality score;
individual routes can regress and there is still no line-of-sight model.

All **330,816 AVR checks** and deterministic original-seed replay pass.
The 49,152-scene simultaneous-decision timing fixture has an unchanged worst
combined peak of **13,516 cycles**, about **0.47 ms** without interrupts.
Its cold-decision phase rises 12,274 -> 13,178 cycles, so the change costs
more CPU in those data-dependent decisions. Wet walking/jumping peaks remain
13,516 / 8,681 cycles. These measurements are outside the rendering guard;
no rendering-speed or displayed-FPS gain is claimed.

Full-ROM emulated rendering passes **24,000 updates with zero misses**:
20,000 maximum-load host, 2,000 local with three bots and 2,000 mixed-load
remote client. Minimum margins are 6,209 / 27,359 / 4,233 cycles. Browser
controls/respawn blinking, original pixel/foreground/HUD and client delivery
checks pass. These do not establish physical hardware timing or real internet
startup/late-join behavior; the existing E1 startup issue remains outside
this change.

Flash remains **61,436 / 61,440 bytes (4 free)**; static SRAM remains 3,871.
The AVR flash comparison permits changes only in navigation data and the
release build number. Machine instructions, other flash data, raster/SPI
timing and appended SD/audio bytes are unchanged. The 43-object native link,
original import replay and private-kernel audit pass.

Report: `tests/bot_left_shelf_measurement.json`; verifier:
`tools/summarize_bot_left_shelf.py`. ROM SHA256:
`1dad563945a265e43485c1dd47ddf7785f0a3d265f00123934ddf585a0312585`.
Build 69 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 68: recover walking intentions after entering water (local)

At the next bot decision after entering water, an active walking intention
can be replaced with a route from the bot's current position. Committed
jump/swim intentions continue normally. Replanning on every water decision
was tested and rejected: it increased 22-seed timeouts from 82 to 273.
The narrower rule retains useful swim commitments while recovering stale
walking routes. The graph, 28 waypoints and 463 routing bytes are unchanged.

The fixed-location comparison covers 26 seeds and **20,384 trials**.
Timeouts improve **84 -> 80**: five former failures recover and one previously
completed trial regresses. The existing 22 seeds improve 82 -> 78; four
fresh seeds retain two timeouts in both builds. Mean capped recorded ticks
are essentially unchanged, 336.2505 -> 336.2022. The original two seeds
retain six timeouts. This is a small aggregate improvement, with individual
regressions and no exhaustive navigation guarantee.

All **330,816 AVR checks** pass, including 65,536 added structured water
cases covering every representable coarse Y, eight alignment positions,
water/ground/ready combinations, both commitment types and four timer
phases. Deterministic original-seed replay also passes.

A new headless timing fixture measures three simultaneous bot decisions over
every team assignment and 64 seeds, **49,152 scenes per build**:

| Scene | Maximum combined input/physics before | After |
| --- | ---: | ---: |
| Cold decisions | 12,283 cycles | 12,274 cycles |
| Wet walking intentions | 8,675 cycles | 13,516 cycles |
| Wet jumping intentions | 8,675 cycles | 8,681 cycles |

Replacing three stale intentions costs more CPU than following them.
The worst measured scene is approximately **0.47 ms**, without interrupts.
These timings are separate from the renderer guard and do not establish
displayed FPS. Full-ROM emulated rendering passes **24,000 updates with zero
misses**; host/local/client minimum margins remain 6,209 / 27,349 / 4,233
cycles. Browser controls and respawn blinking, original pixel/foreground/HUD
and client drain checks pass.

Three assembly reductions recover six bytes to make room for the new rule:
fold the tagged-water Y bias into one subtraction; use the AVR T flag for
the fresh-plan marker; omit redundant nearest-ID initialization. The normal
build checks that helpers do not overwrite T and that waypoint X values
include both parities. Mixed X parity guarantees a score below 255, so the
nearest ID is assigned before it is returned. The private timer interrupt
preserves T; the short compare-B path uses no flag-changing instructions.
All byte-coordinate nearest cases and register-ABI checks pass.

Flash is **61,436 / 61,440 bytes (4 free)**, two bytes more than build 67.
Static SRAM remains 3,871 bytes. The 43-object native link, original import
replay and private-kernel audit pass. Bulk SPI source timing and appended
SD/audio bytes are unchanged. These are emulator checks rather than hardware
certification or real internet startup/late-join validation; the existing E1
startup issue remains outside this change. Line-of-sight perception is still
unimplemented.

Report: `tests/bot_water_recovery_measurement.json`; verifier:
`tools/summarize_bot_water_recovery.py`. The simultaneous-decision fixture is
`tests/run_avr_bot_water_budget.py`. Rejected broad-replanning sources are
retained under `tests/build/bot-nav68-rejected/all-water/`. ROM SHA256:
`cee01193597046204f8e222345821cb7fb33e06467bcba3a03ba573346693bc3`.
Build 68 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 67: icy-platform landing waypoint (local)

The icy-platform waypoint moves eight pixels right, from `(200,128)` to
`(208,128)`, toward its right-hand landing edge and upper-right departure.
Physics-probed actions and routes are regenerated. There are still **28
waypoints** in **463 routing bytes**, with 99 directed actions and 341
alternate choices. The 1.5-times mixed-choice graph-cost bound still passes
for every source/goal pair. Production assembly instructions are unchanged.

All starts and stationary targets remain at the frozen build-63 physical
locations. Two assembly departure-height checks were measured and set aside;
the waypoint change provides a larger completion gain without extra flash.

| Fixed-location navigation trials | Cases | Timeouts before | After |
| --- | ---: | ---: | ---: |
| Existing eighteen seeds | 14,112 | 89 | 56 |
| Four fresh seeds | 3,136 | 30 | 26 |
| Combined | 17,248 | 119 | 82 |

That is **37 additional completed targets** and **31.09% fewer timeouts**.
The original two-seed set improves from 18 timeouts to 6. There are individual
regressions: 106 former failures recover, while 69 previously completed
trials time out. Mean capped ticks rise slightly, **334.86 -> 336.33 (0.44%)**;
p95 rises 975 -> 982 and p99 falls 1,585 -> 1,527. Timeouts retain the
1,800-tick cap in these metrics. The change favors completion reliability,
with a small average-time tradeoff. This is not a combat-quality score or an
exhaustive navigation guarantee, and there is still no line-of-sight model.

All **265,280 AVR checks** and deterministic original-seed replay pass.
Headless three-bot/four-player simulation peaks at 12,434 cycles versus
12,440 before; that small difference is data-dependent, with unchanged
machine instructions. Full-ROM emulated rendering passes **24,000 updates
with zero misses**. Host/local/client minimum margins remain
6,209 / 27,349 / 4,233 cycles. Browser controls and respawn blinking, original
pixel/foreground/HUD checks and client drain checks pass. These are emulator
measurements, not displayed FPS, hardware certification or real internet
startup/late-join validation.

Flash remains **61,434 / 61,440 bytes (6 free)**; static SRAM remains 3,871.
Only navigation data and the release build number differ in AVR flash from
build 66. Raster/SPI instructions, all other flash contents and the appended
SD/audio bundle are identical. The 43-object native link, original import
replay and private-kernel audit pass. The existing E1 startup issue remains
outside this change.

Report: `tests/bot_icy_platform_measurement.json`; verifier:
`tools/summarize_bot_icy_platform.py`. The movement runner now accepts
`--reference-directory` for retained code/data comparisons without adding
another release-specific flag. Rejected height-policy sources are retained
under `tests/build/bot-nav67-rejected/`. ROM SHA256:
`31e5e8dedb6c2d304ad1b99a240ea59f36fb7b317c1e7a5bffd56176b7e208fa`.
Build 67 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 66: limit excessive alternate-route detours (local)

The offline route generator now limits the worst estimated cost of every
mixed sequence of primary and alternate choices toward a fixed graph goal
to **1.5 times its shortest graph cost**. It processes successors first and
disables an alternate flag when that bound would be exceeded. Primary
choices, waypoint positions and verified movement actions remain unchanged.
The policy is recorded in `gameplay/jnb_bot_route_policy.json`; the normal
build independently checks all 784 linked source/goal pairs and their mixed
choices. There are still **331 alternate choices**, down from 370.

The fixed-location movement benchmark covers 18 seeds and 14,112 trials:

| Navigation measurement | Build 65 | Build 66 |
| --- | ---: | ---: |
| Completed targets | 14,023 | 14,023 |
| Timeouts | 89 | 89 |
| Mean recorded ticks | 337.52 | 332.87 |
| 95th percentile ticks | 952 | 954 |
| 99th percentile ticks | 1,509 | 1,498 |

Mean recorded time improves **1.38%**; all means/percentiles retain timeouts
at the 1,800-tick cap. Four fresh seeds also improve mean time, 348.01 ->
341.78 ticks, with 14 timeouts in either version. Seven previously failing
trials recover and seven previously completed ones regress. The original
two-seed subset drops from 1,551 to 1,550 completions. This is a modest
average improvement, with unchanged aggregate completion and a slightly
worse overall 95th percentile. The graph-cost bound does not guarantee
physical traversal time or success when a bot misses a transition or
changes its target. There is still no true line-of-sight model.

All **265,280 AVR cases** and deterministic original-seed replay pass.
Headless three-bot/four-player peak simulation remains 12,440 cycles.
Full-ROM emulated rendering passes **24,000 updates with zero misses**;
host/local/client minimum margins remain 6,209 / 27,349 / 4,233 cycles.
Browser controls and respawn blinking, pixel/foreground/HUD and client
delivery checks pass. These checks are not displayed-FPS measurements,
physical hardware certification or real internet startup/late-join tests.

Flash remains **61,434 / 61,440 bytes (6 free)**, static SRAM 3,871 bytes,
and routing data 463 bytes for 28 waypoints and 98 directed actions.
Only 38 AVR flash bytes differ from build 65, all in route data and the
release build number. Machine instructions, other flash data, raster/SPI
timing and appended SD/audio bytes are unchanged. The 43-object native
assembly link, original import replay and private-kernel audit pass.
The existing E1 startup issue remains outside this change.

Report: `tests/bot_route_cost_measurement.json`; verifier:
`tools/summarize_bot_route_cost.py`. The movement runner supports
`--baseline65` using retained code and data. ROM SHA256:
`ead74306911c44cd484f0b8b9ca4153a0fd608287cd5dbdfc27f85de4ec87b2d`.
Build 66 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 65: safer spring-side waypoint placement (local)

The bank waypoint beside the spring moves eight pixels left, from `(128,208)`
to `(120,208)`. The bunny's middle foot still reaches the bank, with more
horizontal room before its right side can touch the spring. Physics-probed
actions and route choices are regenerated. There are still **28 waypoints**
and **463 bytes of navigation data**, with 98 retained directed actions and
370 alternate choices. The adjustment is recorded in
`gameplay/jnb_bot_waypoints.json` and consumed by `tools/build_bot_routes.py`.

Movement tests now use frozen build-63 start/target positions, independent of
the AI's waypoint locations. The frozen fixture reproduces all 7,840 prior
build-64 outcomes and movement traces before the adjustment, so moving an AI
anchor does not move the test goal or start. Every retained graph action
still passes three input-hold seeds using the real AVR physics.

| Fixed-location navigation trials | Cases | Timeouts before | After |
| --- | ---: | ---: | ---: |
| Previous ten seeds | 7,840 | 103 | 62 |
| Four fresh seeds | 3,136 | 37 | 13 |
| Combined | 10,976 | 140 | 75 |

That is **65 additional completed targets**, or **46.43% fewer timeouts**,
within the 1,800-tick limit. Individual routes can regress: 137 former
timeouts recover and 72 previously completed trials time out. The original
two seeds alone are slightly worse, with 17 timeouts versus 15. Deterministic
replay passes. This measures navigation rather than combat quality, and
there is still no true line-of-sight model.

All **265,280 AVR policy/helper/nearest-anchor cases** pass. The headless
three-bot/four-player simulation peaks at 12,440 cycles versus 12,516 before;
that small difference comes from changed routes, with unchanged machine
instructions. Full-ROM rendering passes **24,000 updates with zero misses**:
20,000 maximum-load host, 2,000 maximum-load local with three bots, and 2,000
mixed-load remote client. Minimum margins are 6,209 / 27,349 / 4,233 cycles.
Browser controls and respawn blinking, pixel/foreground/HUD checks and client
delivery checks pass. These are emulator results, not displayed FPS or
physical hardware certification.

Flash remains **61,434 / 61,440 bytes (6 free)**; static SRAM remains 3,871.
A byte comparison against build 64 shows only 124 changed AVR flash bytes,
all inside navigation data and build metadata. Raster/SPI instructions,
other flash contents, and the appended SD/audio bundle are unchanged. The
43-object native link, original import replay and private-kernel audit pass.
The existing E1 internet startup issue remains outside this change.

Report: `tests/bot_waypoint_measurement.json`; verifier:
`tools/summarize_bot_waypoints.py`. The movement runner supports `--baseline64`
using retained code and route data. ROM SHA256:
`3b4c22ac6b4e8cc4fb13717299a3e9e38c09e30263cbd43df26bcfdf9a881d3e`.
Build 65 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 64: cheaper route decisions and blocked-direction recovery (local)

The assembly nearest-anchor search now stops at its first zero score: no
later candidate can improve it, and first-match ties remain unchanged. The
policy shares player-pointer calculation, uses relative calls within the bot
modules, replaces team/enable shift loops, and removes a redundant jump.

A grounded bot with zero horizontal velocity can try a recovery jump when
its selected direction overlaps a direction it was already holding. It does
not add a jump to every newly started walking action. Broader automatic
jumping and shorter route commitments performed worse in comparison trials
and were rejected. Navigation remains imperfect and has no true line-of-sight
model yet.

The original 1,568 stationary-target trials improve from **1,547 to 1,553**
completions, leaving **15 timeouts instead of 21**. Across ten seeds and all
7,840 platform-pair trials, completion improves slightly from **7,726 to
7,737**, with 103 timeouts remaining. Some individual routes regress; this
is a small aggregate gain, not a guarantee for every route or a combat-quality
score. The original-seed deterministic replay passes.

The headless one-human/three-bot decision plus four-player physics/collision
benchmark improves from **13,337 to 12,516 peak cycles**, saving **821 cycles
(6.16%)**. Bot input alone peaks at 5,139 cycles versus 5,696. These timings
exclude interrupts and are separate from rendering. All **265,280 AVR cases**
pass, including every byte-coordinate pair for nearest-anchor scoring,
register ABI, input-hold state, and varied 16-bit horizontal velocities.

Full-ROM emulated rendering passes **24,000 updates with zero deadline
misses**: 20,000 maximum-load host, 2,000 maximum-load local with three bots,
and 2,000 mixed-load remote client. Minimum margins are 6,209 / 27,321 / 4,233
cycles respectively. Pixel/foreground/HUD, network drain, and browser control
and respawn checks pass. The synthetic host peer occupies all human slots;
the remote client consumes authoritative worlds without local simulation.
These checks do not establish displayed FPS, physical hardware timing or
real internet startup/late-join behavior.

Flash is **61,434 / 61,440 bytes (6 free)**, two bytes smaller than build 63.
Static SRAM remains 3,871 bytes; observed stack peaks remain 138 host/local
and 146 client. The 43-object native assembly link, original build-54 import
replay and private-kernel audit pass. SPI timing and SD/audio bytes are
unchanged. The existing E1 startup issue remains outside this change.

Report: `tests/bot_recovery_measurement.json`; verifier:
`tools/summarize_bot_recovery.py`. The movement runner accepts `--seeds`,
`--baseline63` and `--output` for reproducible retained-source comparisons.
ROM SHA256: `0e16781f7dcd90d2335ac3051ac41e7005cce4e5394ae3fdc889b266b5a69463`.
Build 64 is local; **build 62 remains published**. Earlier sections below
retain their historical status.

## Build 63: platform navigation for bots (local)

Bots now use a 28-anchor platform graph with 99 directed, physics-probed
walk/jump actions. The handwritten AVR policy commits to a waypoint instead
of continuously steering straight toward the nearest opponent. Seeded rival
selection and 397 alternate route choices add variation. Opponent positions
are sampled at eight-pixel precision without velocity prediction. Ledge
departures retain their horizontal direction, and water movement allows
repeated swim strokes. There is no true line-of-sight model yet.

The graph generator uses the actual collision map and AVR movement routines.
Each retained action passed three input-hold seeds within 120 ticks. Its
packed points, actions and routing tables occupy 463 flash bytes. Existing
bot state arrays hold the intentions; no persistent SRAM is added. The spring
is treated as a transition rather than an ordinary standing waypoint.

Across 1,568 stationary-target trials (every platform pair, two seeds, a
30-second limit), completion improves from **763 (48.66%)** with build 62 to
**1,547 (98.66%)**. **21 trials still time out**. This measures navigation,
not how enjoyable combat feels. Identical-seed replay produces identical
movement traces. All 199,744 AVR policy/helper cases pass against the scalar
reference, including register ABI, state and player-memory checks.

Three simultaneous fresh bot decisions plus four-player physics and pair
collisions peak at 13,337 headless cycles, approximately 0.47 ms, excluding
interrupts. Full-ROM rendering checks pass **24,000 updates with zero misses**:

| Workload | Updates | Minimum rendering margin |
| --- | ---: | ---: |
| Maximum four-rabbit host load | 20,000 | 6,209 cycles |
| Maximum local load with three bots | 2,000 | 27,321 cycles |
| Mixed-load remote client | 2,000 | 4,233 cycles |

Simulation is timed separately from the rendering guard. The synthetic host
peer occupies all four human slots; the remote client consumes authoritative
worlds without simulating bots. Pixel/foreground/HUD checks, client delivery,
and browser controls and respawn blinking pass. These are emulator results,
not displayed-FPS measurements or physical hardware certification.

Flash is **61,436 / 61,440 bytes (4 free)**; static SRAM remains 3,871 bytes.
The 43-object native assembly link, original build-54 import replay and private
kernel audit pass. SPI timing and SD/audio bundle bytes remain unchanged.
The shared upstream kernel has unrelated snapshot drift; this build uses only
the private kernel and does not restore or modify that shared tree.

Report: `tests/bot_navigation_measurement.json`; verifier:
`tools/summarize_bot_navigation.py`. Regenerate the graph with
`tools/build_bot_routes.py`; validate linked data with
`tests/validate_bot_routes.py`. Native tests are
`tests/run_avr_bot_nav.py` and `tests/run_avr_bot_routes.py --repeat`.
ROM SHA256: `e9d30f55640a2b81e847d6fc6a46daeb06ffca0828a996ede9aadf14c807e19e`.
Build 63 is local; **build 62 is published**. The existing E1 startup issue is
outside this change. Earlier sections below retain their historical status.

## Build 62: tighter assembly collector bounds (local)

`M18CollectSpriteColumns` now validates both byte dimensions with
`((width-1)|(height-1)) < 16`. The subtraction is byte-sized, so zero underflows
and is rejected; every existing width/height in 1..16 remains supported.
Keeping those biased dimensions in registers also removes the later minus-one
operations from the inclusive X/Y clipping endpoints. Sorting, duplicate
columns, invalid/null descriptors, overflow reporting and the register ABI
retain their original behavior. Both rectangular and optional mask collection
use the change; it does not impose a new rabbit-only restriction.

The matched 512-update current-CUEX profile reduces exclusive collector cost
from **6,708.69 to 5,932.52 cycles/update**, saving **776.17 cycles (11.57%)**.
Mean complete render-guard time is 149,785.03 -> 148,909.46 cycles, including
interrupt and network-service time.

| Workload | Updates | Misses | Minimum margin before | After |
| --- | ---: | ---: | ---: | ---: |
| Maximum four-rabbit host load | 20,000 | 0 | 5,481 cycles | 6,209 cycles |
| Mixed primary-load client | 2,000 | 0 | 4,164 cycles | 4,233 cycles |

All **914,090 AVR collector cases** pass: 335,649 rectangular cases versus the
retained C reference and 578,441 optional mask cases versus independent native
pixel coverage. The rectangular test now checks every width/height byte pair
with both null and valid pixel pointers, plus all 16-bit X/Y coordinates,
view/count combinations, signed clipping extremes, buffer guards and ABI.
Full-ROM tests retain original pixel, foreground, HUD, sparse-head and edge
pointer checks; the client draws the butterfly in 1,086 updates and drains all
8,256 offered records.

Flash **61,302 / 61,440 bytes (138 free)**, down 20 bytes. Static SRAM remains
3,871 bytes, with unchanged observed stack peaks of 138 host / 146 client.
The 42-object native link and full original build-54 import replay pass.
Replay adds `--baseline-native-source
m18_collect.o=tests/build/collect62-reference61/m18_collect.s` to the earlier
baseline restoration arguments. SPI timing and the appended SD/audio bytes
are unchanged. These are emulator rendering deadlines, not physical hardware
certification, displayed FPS or a real internet startup/late-join result.

Report: `tests/collect_bounds_measurement.json`, collected by
`tools/summarize_collect_bounds.py`. Units: `tests/run_avr_collect.py` and
`tests/run_avr_opaque_collect.py`, both defaulting to the current CUEX checkout.
ROM SHA256: `a2cbeec1558e242365d871e0d00b1dae1543d5b06e2d430c28d7d735cfa2ad74`.
Build 62 is local; build 57 remains published. The existing E1 startup issue
remains outside this renderer change.

## Build 61: faster assembly source-row stepping (local)

The rabbit compositor now uses one-byte `INC`/`DEC` source-pointer steps inside
each clipped 16-pixel source row. Aligning the nine material frames to 16 bytes
ensures that no read within a row crosses a flash page; each new row reloads
the full pointer. The optimization covers both directions and discarded tile
segments, with no new stack, SRAM, interrupt masking or SPI changes.

`M18_BYTE_STEP_SOURCE_ROWS` defaults to the canonical game-only sprite profile.
The normal build checks the linked 16-byte alignment and nine-frame extent.
Asset declarations, their generator and the maintained native asset alignment
agree. Other profiles default to full source-pointer stepping; with the option
off, the generic blitter's instructions and relocations reproduce build 60.
The general span routines retain their existing full-pointer behavior.

A matched 512-update current-CUEX profile reduces row-blitter cost from
**21,946.87 to 20,945.74 cycles/update**, saving **1,001.13 cycles (4.56%)** in
that routine. Mean complete render-guard time is 150,905.90 -> 149,785.03 cycles;
this includes interrupts and network service, so its difference need not equal
the exclusive blitter saving.

| Workload | Updates | Misses | Minimum margin before | After |
| --- | ---: | ---: | ---: | ---: |
| Maximum four-rabbit host load | 20,000 | 0 | 4,350 cycles | 5,481 cycles |
| Mixed primary-load client | 2,000 | 0 | 3,928 cycles | 4,164 cycles |

All **554,370 AVR pixel/clipping/ABI cases** pass, including every row-mask
value, both directions, missing tiles, clipped strips and source/destination
page ends. Full-ROM sweeps check original pixels, foreground, HUD, sparse hot
heads and edge pointers; the client also draws the butterfly in 1,073 updates
and drains all 8,256 offered records. The original build-54 import replay still
passes, restoring the retained build-60 blitter with `--baseline-blit-source
tests/build/asm61-reference60/m18_blit.s` in addition to the earlier replay
arguments. Production remains 42 native assembly objects.

Flash **61,322 / 61,440 bytes (118 free)**, saving 36 bytes. Static SRAM stays
3,871 bytes; observed stack peaks remain 138 bytes host / 146 bytes client.
The appended SD/audio bundle and bulk SPI sources are unchanged. These are
emulated rendering deadlines, not physical hardware certification or displayed
FPS. The established-session fixture does not validate real internet startup or
late join; the existing E1 startup issue remains outside this change.

Report: `tests/source_row_measurement.json`, generated by
`tools/summarize_source_rows.py`. Reproduce units with
`tests/run_avr_material_row.py --aligned --byte-step --scratch-mask --source-byte-step`
and `tests/run_avr_material_rows.py --aligned --byte-step --source-byte-step`.
ROM SHA256: `56a12be308f783a953d7c445a3d7d637cc6d825ce0d7fe0fdcf6c0c244c83a88`.
Build 61 is local; build 57 remains published.

## Build 60: pruned private kernel and hand-written startup/UART (local)

The private kernel is reduced from the full upstream snapshot to **16 files**.
306 unused upstream files (3,549,353 bytes) are retained in a verified compressed
reference archive, outside the active kernel. The remaining set covers both
native production and the explicit Mode-18 C reference. See
`kernel-reference/README.md`, `kernel-reference/PRUNED.json` and
`tools/check_private_kernel.py`. The shared kernel is unchanged; historical
other video modes require an external full kernel. Removing unused sources
does not itself change the ROM or improve frame timing.

`kernel/startup.s` and `io_table.inc` replace the compiler-derived kernel startup
body with documented hand-written assembly. All 25 register writes and their
ordering are preserved; the watchdog-disable sequence is retained. The startup
path to video initialization shrinks **488 -> 339 cycles**. `kernel/uart_tx.s`
reuses the producer head value and returns the transmit-ring boolean directly:
**25 -> 22 cycles accepted**, **19 -> 15 cycles full**, with no new stack or
interrupt masking. Payload is stored before publishing the head. These sources
are included at their original support-unit positions to preserve link ordering.

The remaining `kernel/uzeboxCore.c` is a reference only. Production still builds
from 42 native assembly objects, with zero project C compilation or LTO bytecode.
The original untuned import still replays the complete build-54 flash.

Validation: **102,400 AVR UART cases**, all head/tail combinations, every payload
byte at every head for empty/full queues, full buffer guards and register ABI,
plus instruction-boundary consumer interleavings. Actual full-ROM startup traces
check the 25 hardware writes against build 59. Current-CUEX render tests pass
**22,000 updates with zero deadline misses** (20,000 maximum-load host and 2,000
mixed-load client with butterfly, drain and input checks). This small UART change
does not establish a better worst-case frame margin. Reports:
`tests/kernel_cleanup_measurement.json` and `tests/build/kernel60-unit/results.json`.

Flash **61,358 / 61,440 bytes (82 free)**, static SRAM **3,871 bytes**. The appended
SD/audio bundle, raster implementation and 17-cycle bulk SPI sources are unchanged.
Build 60 is local; build 57 remains published. Earlier sections retain their
historical build-specific measurements.

## Build 59: optional last-drawn butterfly (local candidate)

One original yellow **8x8 butterfly** now flaps through six original frames
and drifts in world space. It is cosmetic and adds no network messages or
gameplay state. Its pixels are composited after all rabbits and foreground.
The HUD and the renderer's two special left edge cells are excluded.

The butterfly uses a separate final pass, rather than one of the four primary
sprite slots. This preserves rabbit priority across the entire frame: the
existing renderer allocates in screen-row order, so simply appending an extra
descriptor would not guarantee that lower rabbits keep their tiles.
The final pass reuses existing cells and preflights the whole footprint before
allocating any new tiles. If the primary pool is full, its required 1..4 cells
will not fit, or fewer than 16 estimated scanlines remain, the entire butterfly
is skipped. Optional drops never set `m18_sprite_overflow`. Sparse stream entries
and hot heads are updated before the ordinary final publication; the loading
guard remains raised throughout. The tile pool stays at 36.

Original sprite-sheet tiles 156..161 supply all six yellow frames. Shared packed
shapes and the two original color palettes occupy 144 flash bytes; this version
draws one yellow butterfly. Position follows a slow triangular path across
world X 64..191, Y 112..119. Palette values and transparency reconstruct the
original RGB332 pixels exactly. `tools/build_butterflies.py` verifies all 768
yellow/pink source pixels; the runtime uses only the yellow palette.

To recover flash, the canonical game's primary dispatcher retains its 16x16
rabbit path and rejects unsupported primary descriptor shapes. The generic
compositor remains in reference/other profiles. The sole gameplay HUD caller
already establishes arena map base zero; its specialized native body shrinks
390 -> 144 bytes and uses bounded decimal subtraction. All 256 scores, cache
hits and hidden-HUD behavior pass. An explicit generic C profile disables the
game specializations with `JNB_ALL_ASM=0 JNB_BUTTERFLIES=0 JNB_GAME_SPRITES_ONLY=0`.

The maintained production sources remain native AVR assembly. The new
decoration body and smaller HUD body are compiler-derived from retained scalar
references; the head refresh is hand-written assembly. No claim is made that
every new routine is hand optimized. Provenance and generation flags are in
`gameplay/BUTTERFLY_BASELINE.json`; default builds never regenerate or compile
the C references. The 42-object native link has no project C compilation or LTO
bytecode. The retained original import still replays the full build-54 flash.

Validation passes **42,752 AVR cases**: 41,984 decoration cases covering every
motion phase, pool sizes 0..36, overlap/reuse, missing cells, clipping, low-time
admission, whole-footprint skips, complete tile/stream guards and register ABI;
plus 768 HUD cases. Full-ROM tests use actual emulated SPI and current CUEX:

| Workload | Updates | Misses | Butterfly drawn | Minimum margin |
| --- | ---: | ---: | ---: | ---: |
| Maximum four-rabbit host load | 20,000 | 0 | 0 | 4,292 cycles |
| Mixed primary-load host | 4,000 | 0 | 1,924 | 4,361 cycles |
| Mixed primary-load client | 2,000 | 0 | 1,055 | 3,928 cycles |

Every completed frame passes independent original-pixel, HUD, sparse hot-head
and edge-pointer oracles. The mixed cases exercise both drawing and skipping,
including 33-tile primary loads where a four-cell butterfly must be dropped.
The client drains all 8,256 offered records; its final peer queue is empty.
All 123 sampled input changes start UART output within 3,933 cycles (0.138 ms).
These are emulator rendering deadlines, not displayed FPS or physical hardware
certification. Real internet setup/loss and exhaustive arrival phases are outside
the fixture. Browser gameplay shows the animated butterfly with no overflow;
the minimum-128-KiB respawn/blink/expiry check also passes. Preview:
`tests/build/butterfly59-browser.png`.

Flash: **61,372 / 61,440 bytes (68 free)**. Static SRAM remains 3,871 bytes;
the one-byte decoration flag fits existing alignment padding. Observed peak
stack is 146 bytes, with 78 bytes minimum headroom. The appended SD/audio bundle
and build-57 bulk SPI/kernel timing sources are unchanged; 17-cycle bulk timing
remains intact. ROM SHA256:
`07da98961bf3535f020f9fa2822a00d96badeeef8d8d0bfddecaa37f4e244c8f`.

Report: `tests/butterfly_measurement.json`, collected by
`tools/summarize_butterfly.py`. Unit check: `tests/run_avr_butterflies.py`.
Render check: `tools/run_render_deadline.py --suite search --network host
--attempts 20000`; use `--decorations` for mixed primary loads and the butterfly
oracle. The audit uses `--build 59 --baseline-mix-source
tests/build/assembly58-reference57/jnb_mix.s --baseline-render-directory
tests/build/butterfly59-reference58`. The browser fixture is
`tools/check_butterfly.js` and hides the other three rabbits to expose decoration.

Unpublished; public remains build 57. The pre-existing live-room E1 startup
error is not addressed; no successful live startup/late join is claimed.

## Build 58: exact SFX scaling lookup (local candidate)

`audio/jnb_mix.s` replaces the per-sample signed multiply/divide with a
256-byte flash table for exactly `trunc((sample-128)*3/4)`. Signed saturation,
PCM values, sample rate, receive-before-transmit order and the API are unchanged.
No SRAM or stack is added. The bulk SPI implementation and private SPI kernel
are byte-identical to the published build-57 sources; their 17-cycle timing
remains intact. The complete appended SD/audio bundle is also unchanged.

The real-AVR/SPI unit fixture passes 5,120 cases with interrupts off and another
5,120 with a real timer ISR. Each mode covers all 65,536 source/background PCM
pairs, counts 0..255, sixteen destination alignments, bank crossing, destination
guards and the complete callee-saved/zero-register contract. Both the retained
build-57 assembly and new routine match the independent scalar C oracle.
Each implementation processes 587,776 samples per IRQ mode. Timed calls with
the same ABI wrapper fall 18,555,142 -> 16,497,942 cycles without interrupts,
an **11.09% reduction**. Minimum observed mixer SPI read delay is 24 cycles;
minimum write period is 25 cycles. These remain above the 17-cycle floor.

All **24,000 maximum-load target rendering updates have zero deadline misses**,
36 distinct RAM tiles per update and complete pixel/HUD/edge oracle checks.
The matched 20,000-case host sweep on the same current CUEX sources improves
minimum margin **1,839 -> 4,159 cycles** (64.22 -> 145.24 us). Exclusive mixer
work averages 7,773.61 -> 6,830.91 cycles per host update. Changes to ISR/service
phase also affect deadline margins; the whole margin gain is not isolated CPU
instruction savings. A second host seed passes 2,000 updates with 4,401 cycles
minimum; 2,000 client updates pass with 9,268 cycles minimum. Peak observed stack
remains 138 bytes. These are emulated rendering deadlines, not displayed FPS
or an exhaustive proof over all states and real internet conditions.

The client accepts 8,234 records at cutoff and drains all 8,256 offered records
with an empty queue afterward. All 123 sampled input changes begin UART output
within 3,943 cycles (0.138 ms); controller polling and internet/host processing
are outside that measurement. Browser controls and respawn protection pass;
audio playback passes at 128 KiB, 2 MiB and 4 MiB without new steady-playback
underruns. The public browser runtime remains jnb10; these checks do not certify
it as the current native CUEX checkout.

Current CUEX added separate RX/TX readiness callbacks. The native deadline
fixture now supplies these callbacks and sets UDRE when seeding its explicitly
idle established UART. The core owns UDRE/TXC; the fixture no longer relies on
peer status to supply TX flags. RX/TX activity and accepted-record assertions
remain mandatory. Sources and headers are fingerprinted for every run; matched
before/after results and unit tests use identical core inputs.

Flash: **61,346 / 61,440 bytes (94 free)**. Static SRAM: **3,871 bytes**.
The 40-object native-only link, original build-54 import replay, raster timing
and memory gates pass. ROM SHA256:
`21b08629b419e17ef5db1682bf615c0d4d37be812cd959b88a229841e20fede2`.
Report: `tests/sfx_lookup_measurement.json`, collected by
`tools/summarize_sfx_lookup.py`. Unit reproduction:
`tests/run_avr_sfx_mix.py` and `--interrupts`. Host reproduction:
`tools/run_render_deadline.py --suite search --network host --attempts 20000`.
The retained build-57 ROM/ELF/mixer source are in
`tests/build/assembly58-reference57`; supply `--rom`, `--elf` and `--build 57`
to reproduce the comparison. Native import replay uses
`tools/audit_assembly_link.py --build 58 --baseline-mix-source tests/build/assembly58-reference57/jnb_mix.s`.

Unpublished; public remains build 57. The pre-existing live-room E1 startup
error is not addressed. No successful live startup/late join or physical
hardware certification is claimed.

## Build 57: restore 17-cycle bulk SPI timing

### CUEX source verification

Earlier native results used `tests/build/stream-browser-source`, a cached
emulator tree. It differs from the current checkout at
`C:/cuzebox-dev-green-led/cuzebox-ex-main` in `cu_avr.c` and `cu_avrc.c`.
The SPI helper `cu_avr_spi.h` is byte-identical and includes the earlier
collision/RX-buffer/status fixes. A direct AVR probe through each actual I/O
dispatcher observes WCOL at 15-clock OUT spacing, but not at 16 or 17.
Thus the current checkout still accepts that 16-clock boundary in this probe;
updating the snapshot alone does not enforce the game's hardware requirement.

The bulk-SPI and render-deadline tools now default to the current checkout.
`tools/cuex_source.py` rejects another source path unless
`CUZEBOX_ALLOW_SNAPSHOT=1` explicitly permits historical reproduction, and
records hashes of the copied C sources and headers in each result. It also
rejects a source change during a run. The fresh current-core checks pass
7,304 SPI cases with interrupts and 512 host updates with zero misses
(3,497-cycle minimum). This is a 512-update recheck, not a new 70,000-update
current-core sweep. Native tests compile the core directly with its default
optional hardware flags; they do not run the installed GUI executable.
Browser checks still use the publicly served browser runtime; its revision
is not certified by this source comparison.

Details: `tests/cuex_source_audit.json`, reproduced by
`tools/audit_cuex_source.py`. The game ROM is unchanged by this audit.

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
Published to https://uzenet.us/try/ on 2026-10-30, replacing build 32 in
catalog entry 25. The public ROM and all four release downloads match their
staged SHA256 values. Matching sources, private kernel and release notes:
https://uzenet.us/downloads/jumpnbump-57/README.txt . Fresh browser control
checks pass with 15/15 visible gameplay samples; respawn protection passes
with 58 blink transitions and correct expiry. Publication evidence is retained
in `tests/build/release57/deployment.json` and `public-verification.json`.
The previously observed live-room E1 startup error is not addressed by this
timing restoration; no successful live startup or late join is claimed.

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
test directories. The optional `assembly55-candidate/` snapshot was incomplete
when the disk filled during archival. Verification uses the dedicated
reference snapshots and test results; generated caches inside old candidates
can be pruned with the workspace cleanup script.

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
both the exact unchanged build 51 ROM and build 52. Candidate recheck also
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

## Build 50: private bulk SPI write timing (local candidate)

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

## Build 49: cheaper material-pixel steps and row calls (local candidate)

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

## Build 48: assembly snapshot application (local candidate)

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

## Build 47: assembly world capture and shared sprite frame (local candidate)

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

## Build 46: assembly material-sprite setup (local candidate)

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

## Build 45: avoid repeated background-span validation (local candidate)

The walker's fully validated whole-list path now tail-calls
`M18FetchBackgroundSpanKnown`. This private entry shares the existing address
and fetch body but omits the width/contiguity checks the walker just performed.
It retains the same seven arguments, 16-bit wrapping X term, 24-bit address
math, destination and return value. The checked entry and C fallback remain
for other spans. There is no new stack, SRAM, SPI behavior or interrupt masking.

The setup suite passes 291,115 AVR cases: 151,072 through the checked entry
and 140,043 through the validated entry, covering all 16-bit map X/Y values,
address carries, fetch arguments and saved registers. The 171,488-case walker
suite also passes and rejects any call to the new entry without its contract;
329 whole-list calls exercise that path, including long consecutive spans.
Its complete restore sequence still matches the original C grouping.

Mean complete local preparation falls 140,551 -> 140,215 cycles (0.24%).
All 44,000 local maximum-load updates meet their deadline. Minimum search
margins improve 14,838/14,762 -> 15,233/14,848 cycles; capacity remains 19,096.
All 48,000 local/network scenes pass pixel/HUD/edge checks. Host misses fall
1,648 -> 1,597 per 2,000 and client 699 -> 689. Online acceptance still fails.
Guard-attempt cadence is about 57.14 host / 60.05 client per second, not
displayed FPS; the wait policy and full service/final-audio guard are unchanged.

Flash grows 18 bytes to 61,346/61,440, leaving 94 bytes. Static SRAM remains
3,871, observed stack 172 local / 199 online. Host regressions, controls/SFX-only
respawn, live Room start/late join/retry, linked timing and memory checks pass.
See `tests/known_span_measurement.json`. Public remains build 32; the legacy
asset-validator limitation recorded under build 42 is unchanged.

## Build 44: assembly background-column walker (local candidate)

`M18RestoreSpriteColumns` replaces the C loop that groups sorted touched
columns into background-restore spans. It preserves skipped allocation holes,
span boundaries, argument values and call order. For a complete consecutive
list with consecutive RAM indices at width 44, it tail-calls the assembly span
setup without a walker or intermediate C frame. Other lists use the general
assembly grouping loop, direct span setup and the existing C fallback.
Post-increment map reads remove repeated pointer additions. The probe uses
three transient argument bytes, restored before the tail call; the general
path saves seven register bytes plus two temporary arguments. No new SRAM,
SPI behavior or interrupt masking is introduced.

171,488 real-AVR cases pass: every subset of sixteen columns, every contiguous
span and single-hole position across 31 columns, plus 100,000 randomized lists
and allocation maps. Tests compare exact ordered restore calls and all seven
arguments, untouched arrays/state and the callee-save ABI. Modeled width and
RAM-index eligibility exercises 351,982 direct and 534,222 C-entry spans,
including explicit caller-scratch register damage. Full scene tests use the
real span setup and SPI/flash reader rather than these unit callbacks.

The final walker reduces mean local preparation 140,743 -> 140,551 cycles
(0.14%). All 44,000 local maximum-load updates meet the deadline. Minimum
margins change 14,814/15,179 -> 14,838/14,762 for seeds 1/7, and
19,279 -> 19,096 in capacity; the overall smallest local margin is 52 cycles
lower, so this is not a universal headroom improvement. All 48,000 scene
pixel/HUD/edge checks pass. Client misses improve 745 -> 699 per 2,000;
host worsens 1,645 -> 1,648. Online acceptance still fails. Host attempt
cadence is about 56.81/sec, client 60.05, not displayed FPS. Wait policy and
full service/final-audio guard remain unchanged.

Flash grows 180 bytes to 61,328/61,440, leaving 112 bytes. Static SRAM stays
3,871; observed stack stays 172 local / 199 online. Host regressions,
controls/SFX-only respawn, live Room start/late join/retry, linked timing and
memory checks pass. See `tests/column_restore_measurement.json`; final ROM
and results are the separate `tests/build/restore44-final-*` artifacts. Public
remains build 32; the legacy asset-validator limitation under build 42 is unchanged.

## Build 43: sprite-strip clipping in assembly (local candidate)

`M18ClipSpriteRun` replaces the per-strip C source-bound calculation for the
AVR/audio renderer configured for sprites up to 16x16. It returns source X/Y
and visible width/height as a four-byte value. Far-offscreen coordinates are
rejected before source subtraction; the compositor still validates each sprite
and performs the same mask/flip/foreground drawing afterward. The original C
clipping remains for other configurations. Only call-clobbered registers are
used, with no private stack, SRAM, SPI or interrupt masking. Compile-time
assertions bind the return layout, descriptor offsets and viewport dimensions.

296,864 AVR differential/ABI cases pass against a widened independent rectangle
intersection: all signed 16-bit X and Y values, all 1..16 width/height choices
with edge positions, random viewport runs/positions, untouched descriptor guards
and saved registers. All 44,000 local maximum-load updates meet their deadline;
mean local seed-1 preparation falls 140,969 -> 140,743 cycles (0.2%). Minimum
margins improve 14,703/14,812 -> 14,814/15,179 for seeds 1/7, and
19,165 -> 19,279 in capacity. All 48,000 scene pixel/HUD/edge checks pass.

Client misses improve 751 -> 745 per 2,000, host 1,651 -> 1,645. Online timing
still fails. Host attempt cadence rises about 56.47 -> 56.74/sec, client stays
near 60.05; these are not displayed FPS. The wait policy and full service/audio
guard remain unchanged. Flash stays 61,148/61,440 (292 bytes free), SRAM 3,871.
Observed stack falls 174 -> 172 local / 201 -> 199 online. Host regressions,
browser controls/SFX-only respawn, live Room start/late join/retry, linked timing
and memory checks pass. See `tests/sprite_clip_measurement.json`. Public remains
build 32; the legacy asset-validator limitation recorded under build 42 remains.

## Build 42: aligned material-palette lookup (local candidate)

The game now aligns its four 16-entry material palettes to 16 bytes. With
`M18_ALIGNED_MATERIAL_PALETTES=1`, the unrolled assembly row blitter replaces
ADD/ADC with OR for each opaque pixel's palette address, saving one cycle
without changing traversal, allocation or transparency. The build checks the
linked palette alignment/size and rabbit material IDs <16; the asset generator
preserves alignment. Set the flag to 0 for the generic lookup when using
other palette layouts or material ranges. The standalone span blitters retain
their generic lookup. No stack, SRAM or interrupt masking is added.

961,284 AVR pixel/ABI cases pass across generic and aligned row/strip paths,
including all walking masks, flips, clipping, overlaps and missing tiles.
Generic row tests vary palette alignment through all byte offsets and page
crossings; aligned tests cover all sixteen aligned offsets in a page. All
9,216 original rabbit pixels reconstruct exactly, and linked pixel/mask/palette
bytes match build 41. Flash falls 32 bytes to 61,148/61,440, leaving 292 bytes.
Static SRAM remains 3,871; observed stack remains 174 local / 201 online.

Mean complete local preparation falls 141,547 -> 140,969 cycles (0.4%). All
44,000 local maximum-load updates meet the deadline. Minimum search margins
improve 13,586/13,478 -> 14,703/14,812 cycles; capacity 19,069 -> 19,165.
All 48,000 local/network scenes pass pixel/HUD/edge checks. Online results
are mixed and still failing: client misses improve 764 -> 751 per 2,000,
host worsens 1,630 -> 1,651. Host attempt cadence is about 56.47/sec, client
60.05; these are not displayed FPS. Wait policy and full service/audio guard
are unchanged. Host regressions, controls/respawn, live Room start/late join/
retry, linked timing and memory checks pass. See `tests/palette_alignment_measurement.json`.
The additional legacy full asset validator stops at its obsolete requirement
for 2,872 background rows; current unchanged background assets contain 3,107.
The focused sprite validator and full scene oracles pass. Public remains build 32.

## Build 41: assembly background-span setup (local candidate)

`M18TryBackgroundSpan` moves the width/contiguity checks, SPI address math
and destination setup out of the C compositor. It uses partial multiplies for
the 24-bit scanline offset and preserves the original AVR C's 16-bit wrapping
X term. Unsupported widths, absent first tiles and nonconsecutive allocation
still select the existing C fallback. The existing SPI/flash span reader and
wait policy are unchanged. The helper saves one register byte while making
the span call; no SRAM or interrupt masking is added. Compile-time assertions
bind the state offsets and tile dimensions.

151,072 AVR differential/ABI cases pass, including successful spans for every
16-bit map X and Y value, varied 32-bit bases/carries, varied column/row shapes,
and 20,000 mixed fallback cases. They check exact fetch arguments, untouched
map/state and callee-saved arguments/registers. Full preparation averages
142,666 -> 141,547 cycles on local seed 1 (0.8% less). All 44,000 local
maximum-load updates meet their deadline; minimum margins improve
12,924/13,335 -> 13,586/13,478 cycles for seeds 1/7, and 18,329 -> 19,069
in the capacity sweep. All 48,000 local/network scenes pass pixel/HUD/edge checks.

Client misses improve 967 -> 764 per 2,000 and host 1,641 -> 1,630. Online
timing still fails. Host guard-attempt cadence rises about 55.42 -> 56.18/sec;
client stays near 60.05. These are not displayed FPS. Complete service and
final audio work remain inside the guard. Flash falls 42 bytes to
61,180/61,440, leaving 260 bytes; static SRAM remains 3,871. Observed stack
falls 176 -> 174 local / 203 -> 201 online. Host regressions, browser controls
and SFX-only respawn/blink, live Room start/late join/retry, linked timing and
memory checks pass. See `tests/background_setup_measurement.json`. Public
hosting remains build 32.

## Build 40: assembly network input sampler (local candidate)

`JnbNetSample` replaces the controller compaction, remote-input aging and
four-slot output-packing loop used twice by network service. It maps physical
LEFT/RIGHT/UP/B to the same compact controls, advances only remote ages when
capture bit 1 is set, and suppresses remote pads at age 120 or above. Age 119
therefore releases input on the advancing call that reaches 120. The local
slot's age stays untouched. It uses call-clobbered registers only, with no
private stack, SRAM or interrupt masking. A C reference/fallback retains the
original loop; AVR button constants are checked at compile time.

369,696 real-AVR differential cases pass: every physical pad byte, every age
value across the remote slots, advance flags, combinations around 119/120,
random full-range states, array guards and the callee-save ABI. On 4,096
matching samples, the isolated benchmark averages 74.3 assembly / 283.2 C
clocks with the same timer/call wrapper and no interrupts. Flash grows 34
bytes to 61,222/61,440, leaving 218 bytes. Static SRAM remains 3,871.

At matching maximum rendering load, client misses improve 1,056 -> 967 per
2,000 while host misses worsen 1,634 -> 1,641. Average service falls
18,490 -> 18,118 client / 19,638 -> 19,336 host cycles. Guard-attempt cadence
is about 60.05 client / 55.42 host per second, not displayed FPS. The online
deadline gate still fails; the wait policy and complete service/audio guard
are unchanged. Compare `tests/net_sample_measurement.json`. Public hosting
remains build 32.

All 44,000 local maximum-load updates meet the deadline, retaining minimum
margins of 12,924/13,335/18,329 cycles. All 48,000 local/network scene oracles,
host regressions, browser controls and SFX-only respawn/blink, live Room
start/late join/retry, linked timing and memory checks pass. Observed stack
remains 176 local / 203 online bytes.

## Build 39: assembly snapshot encoder (local candidate)

`JnbStreamPack` completes the snapshot codec migration to assembly for AVR
assembly builds. It packs Q10.6 X/Y directly into the eleven-byte envelope,
including the signed Y bias, fractional positions and unchanged metadata.
The frame argument in callee-saved r16 is read without modification; all
scratch registers are call-clobbered. There is no private stack, SRAM,
interrupt masking, wire-format or wait-policy change. The portable C packer
remains the host/reference fallback.

237,984 AVR encoder cases pass, including every X/Y bit pattern, every byte
value in all state and argument fields, random full-range inputs, source
preservation, output guards and the register contract. The isolated benchmark
on 4,096 records takes 89 assembly versus 182 C clocks including the same
timer/indirect-call wrapper, excluding interrupts. The decoder's existing
237,984-case suite also passes unchanged. Flash falls 86 bytes to
61,188/61,440, leaving 252 bytes; static SRAM remains 3,871.

At the same maximum render load, host misses improve 1,649 -> 1,634 per
2,000 while client misses worsen 1,032 -> 1,056. Average service falls
20,471 -> 19,638 host / 18,596 -> 18,490 client cycles. Guard-attempt cadence
changes about 54.64 -> 55.05 host / 60.05 -> 60.06 client per second; these
are not displayed frame rates. Online deadlines still fail and the result
is mixed. The full guard includes service and final audio work, and the wait
policy is unchanged. See `tests/stream_pack_measurement.json`. Public remains
build 32.

All 44,000 local maximum-load updates finish on time, with unchanged minimum
margins of 12,924/13,335/18,329 cycles. All 48,000 local/network scenes pass
pixel/HUD/edge checks. Host regressions, controls and SFX-only respawn/blink,
live Room start/late join/retry, linked timing and memory checks pass. Observed
stack remains 176 local / 203 online bytes.

## Build 38: assembly snapshot decoder (local candidate)

`JnbStreamUnpack` replaces the C snapshot decoder in AVR assembly builds.
It reconstructs Q10.6 coordinates directly from packed bits, avoiding widened
32-bit arithmetic. Every metadata and coordinate check is retained; rejected
records leave the destination untouched. Only call-clobbered registers are
used, with no private stack, SRAM or interrupt masking. Host tests and
`JNB_ASM_GAME=0` retain the unchanged C reference.

The AVR differential suite passes 237,984 cases, including every 16-bit X/Y
value, all byte values in each record field, random valid/malformed records,
destination guards, input preservation and the callee-save ABI. On 4,096 valid
records the isolated assembly/reference benchmark averages 109/223 clocks,
including the same timer/indirect-call wrapper and excluding interrupts; this
is not the complete production service cost. Flash falls 76 bytes to
61,274/61,440, leaving 166 bytes. Static SRAM remains 3,871.

At matching maximum render load, client misses improve 1,158 -> 1,032 per
2,000, but host misses worsen 1,623 -> 1,649. Average service falls
19,542 -> 18,596 client / 20,529 -> 20,471 host cycles. Attempt cadence stays
about 60.05 client / 54.64 host per second; this is not rendered FPS. Online
acceptance still fails. The wait policy is unchanged. All 44,000 local updates
meet their deadline with unchanged 12,924/13,335/18,329 minimum margins; all
48,000 local/network scenes pass pixel/HUD/edge checks. Host regressions,
browser controls and SFX-only respawn/blink, live Room start/late join/retry,
linked timing and memory checks pass. Observed stack remains 176 local / 203
online bytes. See `tests/stream_decode_measurement.json`. Public remains build 32.

## Build 37: one-lookup assembly transport CRC (local candidate)

The transport CRC now uses one 256-byte flash table rather than two nibble
lookups. Full 16-bit address addition handles the unaligned table across page
boundaries. CRC-8/ATM and wire bytes are unchanged. The body takes 14 clocks
including RET, down from 29 in build 36, preserving the same register contract
without stack, SRAM or interrupt masking. Exhaustive AVR tests check all 65,536
accumulator/byte pairs, registers and the fixed-cost instruction sequence.

Flash increases 206 bytes to 61,350/61,440, leaving 90 bytes. Static SRAM stays
at 3,871 bytes. The original wait policy and shared firmware remain unchanged.
At the same maximum rendering load, client late updates fall from 1,454 to
1,158 per 2,000 and host late updates from 1,651 to 1,623. These remain failed
online deadlines. See `tests/crc_byte_measurement.json` for matching inputs,
complete guard timings and separate attempt cadence. Public hosting remains
build 32.

All 44,000 local maximum-load updates finish on time, with unchanged minimum
margins of 12,924/13,335 cycles in the two searches and 18,329 in the capacity
sweep. All 48,000 scenes pass pixel/HUD/edge checks. Host regressions, browser
controls and SFX-only respawn/blink, live Room start/late join/retry, linked
timing and memory checks pass. Observed stack stays 176 local / 203 online.

## Build 36: assembly CRC acceleration; waiting policy experiment

The default build keeps the original preparation admission/wait policy and
replaces the UART CRC byte loop with two flash-table nibble steps. CRC-8/ATM
polynomial 0x07 and all wire bytes remain identical. The routine preserves Z
in the already-clobbered r20:r21 pair, uses no stack or SRAM, and costs 29
instruction clocks including RET versus 54 before (caller RCALL/interrupts
excluded). All 65,536 accumulator/byte combinations and the internal register
contract pass on the real AVR core.

`tools/build_transport.py` generates a private transport overlay from the
unchanged shared firmware source. It verifies the exact old CRC body before
replacing it, so upstream changes require review. A 16-byte-aligned flash table
keeps each nibble lookup within its page. Flash is 61,144/61,440 bytes and
static SRAM remains 3,871 bytes. No shared firmware files are modified.

On matching maximum-load fixtures, client misses fall 1,898 -> 1,454 of 2,000
and host misses 1,678 -> 1,651. Average service costs change 23,845 -> 21,155
cycles (client) and 23,561 -> 21,533 (host). Client preparation-attempt cadence
is approximately 60.1/sec versus 59.4; host 53.6 versus 52.2. These are guard
attempt rates, not displayed frame rates or proof of online 60 Hz. Online
deadlines still fail. The local 44,000-case gate still passes with the same
12,924/13,335 minimum search margins and 18,329-cycle capacity margin. All
48,000 scenes pass pixel/HUD/edge checks. Host regressions, browser controls,
SFX-only respawn/blink, live Room start/late join/retry, linked timing and memory
checks pass. See `tests/crc_transport_measurement.json`.

An optional `JNB_STRICT_PREP=1` policy admits only a fresh full blanking window
(93 lines in this configuration), rechecks after waiting and reserves 24 lines
for an idle pump instead of 16. It raises the client fixture's minimum guard
budget from 89,867 to 167,692 cycles. With CRC acceleration it reduces host/
client misses to 577/526 per 2,000, but guard-attempt cadence drops to 33.8/48.4
per second. It is therefore **disabled by default**. Traffic is offered per
attempt in these fixtures; slower cadence also lowers offered bytes per second.
The complete guard still includes service and final audio work. Compare
`tests/prep_window_measurement.json`; this is not a sustained-60-Hz solution.
Both default and opt-in builds reproduce their measured ROMs byte for byte;
the default CRC-only ROM is restored in all three local aliases.
Public hosting remains build 32.

## Build 35: assembly raster-run descriptor builder (local candidate)

`M18BuildHotRun` replaces the exact-row/audio C descriptor builder. It decodes
the sparse stream head, calculates the 16-bit row offset plus 24-bit map base,
publishes the eleven-byte raster record, tracks the edge restoration range,
and tail-calls the existing packed edge updater when needed. It uses only
call-clobbered registers and reads the callee-saved arguments without changing
them. There is no private stack frame or new SRAM state. Compile-time checks
bind every record field and state offset to the assembly layout. The C path
remains for host tests and other renderer configurations.

Flash falls by 134 bytes to 61,094/61,440. Mean complete guarded local
preparation falls from 146,939 to 142,666 cycles (2.9% less time). Exclusive
builder body cost falls from 4,521 to 2,761 cycles; this excludes shared C
prologue/epilogue work. All 44,000 local 36-tile updates finish on time.
Minimum search margins improve 8,156/8,214 -> 12,924/13,335 cycles for seeds
1/7; the original 4,000-case capacity sweep leaves 18,329 cycles.

All 150,001 real-AVR record/edge/ABI cases and 48,000 complete local/network
pixel/HUD/edge checks pass. Unit tests span every 16-bit map X and Y value,
varied 16-bit widths/32-bit bases, stream choices, fine offsets, record guards,
packed edge nibbles and restoration bounds. Browser controls, SFX-only
respawn/blink, host regressions, memory and linked timing checks pass. Static
SRAM remains 3,871 bytes; observed stack remains 176 local / 203 online bytes.

Online timing still fails. Host late updates are 1,678 versus 1,685 per 2,000;
the client fixture worsens to 1,898 versus 1,794. The local rendering gain
therefore does not establish improved online performance. Service and pump
timing remain included, and no network deadline failures are excluded.
Comparisons are in `tests/hot_run_measurement.json`. Public hosting remains
build 32.

## Build 34: overlap background SPI commands and flash copying (local candidate)

`JnbFetchBackgroundSpan` now advances the source address (including bank carry)
and next destination row during the SPI low-address byte's wait. The useful
work plus the shortened delay still takes 16 clocks. At a row's last pointer,
the current read ends; if another row remains, the next read's command and
bank bytes transfer while two four-pixel LPM/ST groups copy the current row.
Each copy takes 20 clocks, exceeding the byte's 16-clock transfer time. The
final row closes chip select and copies its pixels without opening another
transaction. Rows, pointer bytes, pixels and allocation remain the same.

Flash grows by 40 bytes to 61,228/61,440; static SRAM is still 3,871 bytes.
The function still uses call-clobbered registers only, with no added stack
or interrupt masking. The 8,929-case real-AVR/SPI test covers all 1..31-column
and 1..8-row shapes, valid destination row offsets, both banks, 64-KiB carries
and physical chip wrap, all output guards, unchanged SPI memory, SPI collision
flags, final chip-select state and the callee-save ABI. Same-scene complete
guard comparisons are in `tests/background_pipeline_measurement.json`.
Public hosting remains build 32.

Against build 33, background-copy cost falls from 25,701 to 22,552 cycles
(12.3% less work); complete guarded local preparation averages 146,939 versus
150,460 cycles (2.3% less time). Both 20,000-case searches pass, with minimum
margins of 8,156/8,214 cycles versus 5,230/4,474 before. The original 4,000-case
capacity sweep passes at 13,428 cycles minimum margin. All updates still use
36 unique RAM tiles, and all 48,000 local/network scenes pass pixel/HUD/edge
checks. Host regressions, browser controls, SFX-only respawn/blink, linked
raster/audio timing and memory checks pass. Stack remains 176 local / 203
online bytes.

The active-network deadline gate still fails: host late updates change from
1,808 to 1,685 per 2,000, while client changes from 1,781 to 1,794. The mixed
online result does not establish sustained online 60 Hz or solve the short
preparation windows.

## Build 33: strip-level foreground preparation (local candidate)

The assembly material compositor computes world X and the menu decision once
per strip. It queries the existing conservative 32x8 foreground map once for
the strip, checking both vertical cells when needed. Empty strips skip all
foreground row calls. Potentially occupied strips use the same SPI bitmap
reader through `JnbForegroundVisibleKnown`, preserving per-row bounds checks
while avoiding repeated presence lookups. Boundary/wrapping cases use that
safe row path; foreground pixels and drawing order are unchanged.

The strip flag uses a spare high bit in the saved SRAM row-map pointer and is
removed before passing that pointer to the blitter. Valid ATmega644 SRAM
addresses need only its low five high-byte bits. World X replaces the saved
palette pointer; the immutable palette pointer is reloaded at each row blit.
No saved registers, SRAM state or interrupt masking are added. Flash is
61,188/61,440 bytes; static SRAM remains 3,871 bytes.

The real-AVR strip oracle covers 333,185 cases with both flip axes, clipping,
partial runs across foreground cells, empty masks/coverage, missing RAM tiles,
menu selection, 16-bit coordinate wrapping, pixel identity and the callee-save
ABI. Same-scene complete-guard comparisons and replay paths are recorded in
`tests/foreground_strip_measurement.json`. Public hosting remains build 32.

Against build 32, mean guarded local preparation falls from 153,637 to 150,460
cycles (2.1% faster). Both 20,000-case searches remain entirely on time:
minimum margins increase from 2,511 to 5,230 cycles (seed 1) and 2,413 to 4,474
(seed 7). The original 4,000-case capacity sweep also passes, at 9,740 cycles
minimum margin. Every update still allocates 36 unique RAM tiles. All 48,000
local/network completed scenes pass pixel/HUD/edge checks. Browser controls,
128-KiB SFX-only respawn/blink, host regressions, memory and linked timing
checks pass; observed stack remains 176 bytes local / 203 online.

Online timing is still failing and mixed: host misses 1,808 versus 1,786 of
2,000 updates before, while client misses 1,781 versus 1,798. Faster foreground
preparation does not resolve network service and preparation-window scheduling.

## Build 32: reuse the sorted-column insertion pointer (published)

The production assembly collector now keeps its sorted-list pointer and index
between consecutive columns of a sprite. Columns are strictly increasing, so
the next search starts after the previous match/insertion. `ST Z+` advances
the insertion pointer; duplicate matches already advance it through `LD Z+`.
The cursor resets for every sprite, preserving overlap and drawing order.
The opt-in opaque collector retains a separate index because its map clearing
uses Z; skipped transparent columns do not advance that index.

This costs two flash bytes: 61,054/61,440, with the same 3,871 static SRAM
bytes and production stack usage. The full 36-tile allocation remains enabled.
Replay paths and matched-input measurements are recorded in
`tests/collector_cursor_measurement.json`.

The collector averages 6,707 instead of 7,127 cycles (5.9% less); mean complete
local preparation improves by 0.31%. Both 20,000-case local searches finish
on time with 36 tiles. Minimum margins improve from 1,617 to 2,511 cycles
(seed 1) and 863 to 2,413 (seed 7). The original 4,000-case capacity sweep
also passes, with 7,351 cycles minimum margin. All 48,000 completed scenes
pass the pixel/HUD/edge checks, and 848,554 AVR collector cases pass.
Browser controls, respawn/blink, host regressions, linked raster/audio timing
and memory checks pass. Observed stack use remains 176 bytes local / 203 online.

Online deadline results remain mixed and failing: host late updates change
from 1,818 to 1,786 out of 2,000, while client changes from 1,789 to 1,798.
The smaller collector cost does not resolve network service/window scheduling.

A separate offline eight-row union lookup prototype failed the flash gate at
61,654 bytes, 214 over the limit. It was rejected before timing; it is not
evidence for or against the speed of offline packing/coverage. Its source and
rejection record are archived in `tests/build/coverage32-candidate/` without a
deployable ROM. Build 32 was published to https://uzenet.us/try/ on 2026-10-27.
The catalog download and source archives match the staged checksums; the public
browser loads the title and starts local play. A pre-publication live Room
check passes bot-filled start, late join, retry and button mapping. The shared
browser runtime remains unchanged. See `tests/release32_public.json`.

## Measured experiment: opaque-cell allocation (disabled by default)

The mask-aware assembly collector is retained behind `M18_OPAQUE_CELLS=1`.
It ORs the intersecting source-mask rows, applies flips/clipping, and allocates
only destination columns containing opaque pixels. It clears skipped map
entries to 255, preserves the existing assembly blitter and leaves artwork
unchanged. This measures the direct mask-aware alternative to piece packing;
it does not measure offline repacked artwork or precomputed coverage tables.

On the identical 20,000-case local sequence, average RAM tiles fall from 36 to
28.193 (21.7% fewer), and mean guarded preparation falls from 154,117 to 152,077
cycles (1.3%). The minimum margin worsens from 1,617 to 1,079 cycles. Host late
updates change from 1,818 to 1,827 out of 2,000; client from 1,789 to 1,782.
These results do not establish improved online deadline headroom.

The local profile explains the small net gain: background-span cost drops from
25,700 to 22,370 cycles/update, but collection rises from 7,127 to 9,844.
Offline coverage metadata could avoid that runtime scan cost and remains worth
testing. The candidate also uses 61,432/61,440 flash bytes, leaving only eight.

The candidate passes 578,441 AVR coverage/guard/ABI cases and 28,000 complete
pixel/HUD/edge scene checks. The original 4,000-case sweep still reaches the
full 36-tile capacity. The independent footprint oracle checks all required
cells, including cells incorrectly omitted by the allocator; the same sprite,
camera, asset and network traffic-generator inputs are retained.

The opt-in prototype is archived as private build 31 under
`tests/build/coverage31-candidate/`; summaries and replay paths are in
`tests/sprite_coverage_measurement.json`. Production defaults and ROM aliases
were restored to build 30 with the original SHA-256 after that experiment.
Build 32 subsequently optimizes the production rectangular collector above.

## Build 30: active-network deadline tests and SPI scratch fix (local candidate)

The rendering-only search understated online load. Two more 20,000-case local
searches on build 29 pass, but seed 7 leaves only **863 cycles (about 30 us)**.
Build 30 reproduces every timestamp of that seed-7 run. Active host/client
fixtures now exercise the production AVR service, framing/CRC, UART polling,
snapshot handling, stream TX and idle pump, with a synthetic established peer
providing valid traffic at 4,960 CPU cycles per byte and respecting PA7 credit.

The online timing gate **fails** on build 30:

| Synthetic workload | On time | Late | Maximum network service cycles |
| --- | ---: | ---: | ---: |
| Host | 182/2,000 | 1,818 | 27,429 |
| Client | 211/2,000 | 1,789 | 25,181 |

All 4,000 completed scenes pass pixel/HUD/edge checks with 36 tiles and no
overflow. Service averages 22,552 host / 21,669 client cycles. The idle pump
can also consume the beginning of preparation: median guard budgets fall to
132,292 / 128,755 cycles, versus a maximum of 169,303. Some updates still miss
with at least 160,000 cycles available, so processing cost and window scheduling
both need work. Large negative margins include the blocked raster/refill time.

The new fixture also reproduced a real memory overlap in build 29: idle-pump
tile backup at bank-zero `0xd200` overwrote the immutable edge cache. Build 30
moves its 135-byte backup to `0xd140..0xd1c6`, between audio state and the cache.
Compile-time checks bind the transport layout and prevent audio, backup and
cache overlap. Every idle-pump return checks all 2,304 compositor bytes, its
loading gate and the complete edge cache. The fixed host/client runs pass
135,088 / 73,612 pump restoration checks respectively.

Run the online regression targets with matching ROM/ELF and CUzeBox sources:

```
python3 tools/run_render_deadline.py --suite search --network host --attempts 2000 --profile --output tests/build/network-host
python3 tools/run_render_deadline.py --suite search --network client --attempts 2000 --profile --output tests/build/network-client
```

Inputs/results are pinned in `tests/render_deadline_network30.json`. These are
CPU/renderer tests of established sessions, not real-server latency, connection,
late-join or packet-loss tests. Host regressions, linked raster/audio timing,
browser controls and the 128 KiB SFX-only respawn/blink/expiry checks pass.
The application remains 61,052 bytes with 3,871 static SRAM bytes. Measured
online stack use reaches 203 bytes, leaving 21 bytes of conservative headroom.
Build 30 is local; public uzenet.us still serves build 23.

## Rendering performance gate

Rendering optimization now targets maximum tile/update load and a hard deadline.
Acceptance includes the active-network fixtures above; passing the local-only
sweeps below is insufficient evidence of online headroom.
The acceptance result is **on time or late at the next raster entry**, using
emulated AVR cycles and the production loading guard. Screenshot visibility
and the older clustered spring fixture are not performance acceptance metrics.
Browser checks remain useful for controls, networking and visual correctness.

Run `CUZEBOX_SOURCE=/path/to/cuzebox python3 tools/run_render_deadline.py
--attempts 4000` with AVR binutils on PATH. It uses the exact linked production
ROM, modifying only a private native emulator copy. Every attempt must allocate
all 36 unique sprite tiles without overflow. The fixture changes the coarse
camera, spring frame and all four HUD scores, requests SFX with music active,
and sweeps non-aligned mirrored rabbits through four separated layouts.
This intentionally forces expensive rendering updates together; it is not a
normal-match simulation or an exhaustive proof over all possible arrangements.

The test timestamps the main-loop guard store through its clear, including
service, descriptor preparation, rendering, final audio refill and interrupts.
It checks the guard at the first subsequent `sub_video_mode_rcproam` entry.
Any late update makes the command fail. Full results and per-attempt timings
are saved to `tests/build/render-deadline/results.json` and `attempts.csv`.
Elapsed times include any fallback raster interrupt; they are not exclusive
foreground CPU costs. Historical spring/browser numbers below do not establish
that this deadline is met.

**Build 29 passes the original sweep: 4,000/4,000 updates on time; zero late or blocked
raster entries.** Every attempt used exactly 36 tiles without overflow.
The tightest measured margin is 6,222 cycles. Coverage included 2,825 camera positions, 49 alignment pairs,
all nine rabbit images and all four layouts. Every completed scene passes the
independent RAM-tile pixel, HUD-pointer and edge-pointer checks, with 48 bytes of
minimum observed stack headroom.
Public build 23 is unchanged.

**Build 29 also passes the expanded search: 20,000/20,000 on time, zero late
or blocked raster entries, minimum margin 1,617 cycles.** Build 28 finished
19,999/20,000 on time, with one late attempt and one blocked raster. The original sweep
gave every rabbit the same frame/alignment and restricted camera Y to 72..96.
The search uses the full 0..112 x 0..96 camera range, independent rabbit
alignment, frames and horizontal directions, and seeded left-edge, vertical,
foreground-biased and random placements. All footprints remain disjoint,
fully visible and non-aligned, requiring exactly 36 RAM tiles. Camera, spring,
all scores and music/SFX still update together. Spring pointers update even
when the spring is outside the viewport. The rendering workload, assets, audio
quality and raster timing are unchanged by the blitter optimization.

Run both sweeps when assessing the next optimization:

```
python3 tools/run_render_deadline.py --attempts 4000
python3 tools/run_render_deadline.py --suite search --seed 1 --attempts 20000 --output tests/build/deadline-search
```

Build 28's seed-1 miss is measured attempt 15,455 (generator case 15,518 after warmup),
camera (61,77), four image-6 rabbits, in the foreground-biased layout. Exact
sprite inputs and replay arguments are pinned in `tests/render_deadline_worst28.json`.
The full prefix must replay to preserve audio/interrupt phase. That exact case
now clears with 1,617 cycles to spare. Seed 2 separately passes 4,000 cases
with 1,914 cycles of minimum margin. All 24,000 searched scenes pass complete
pixel/HUD/edge checks. An independent CSV audit verifies that every seed-1
scene input matches the retained build-28 run. Both gates now pass on build 29.

Use `--profile` for exclusive instruction costs; stack bounds and completed
pixels are checked on normal runs too. Results are marked incomplete until a
run finishes, so a failed validation cannot leave an old successful report.

## Build 29: unrolled assembly material spans (local candidate)

`M18BlitMaterialRow` now dispatches each 1..8-pixel segment into the appropriate
suffix of eight assembly pixel steps. This removes the per-pixel DEC/BRNE loop
while preserving masks, both horizontal directions, palette lookup, missing
tiles and source traversal. The two dispatch tables contain actual one-word
RJMP instructions indexed with program-word addresses. No stack or SRAM is
added, and no audio/raster timing or workload is reduced.

The formerly failing search case 15,455 is still the tightest measured case;
it now finishes 1,617 cycles before the raster entry. The full 20,000-case
seed-1 search passes, as do 4,000 seed-2 cases and the original 4,000-case sweep.
All 28,000 updates pass the pixel/HUD/edge oracle without overflow or a blocked
raster. The material-row suite passes 147,457 AVR cases, and the whole-strip
suite passes 333,185. Host regressions, linked timing, browser controls and
128 KiB SFX-only respawn/blink/expiry pass.

Exclusive blitter costs fall from 24,882.37 to 23,945.13 cycles per update in
the same 20,000-case search. Application size is 61,052/61,440 bytes (444 more
than build 28, 388 remaining). Static SRAM stays 3,871 bytes; measured maximum
stack use remains 176 bytes with 48 bytes of conservative headroom.
Build-28 ROM/ELF and baseline/search results are retained under
`tests/build/deadline-build28-baseline/`. Build 29 remains local;
public uzenet.us serves build 23.

## Build 28: assembly sprite strips and sparse allocation (local candidate)

`M18CompositeMaterialRows` prepares an entire clipped strip of a standard
16x16 rabbit in assembly: mask reads/alignment, source X/Y flips, foreground
protection, palette selection and traversal between rows. It calls the existing
foreground and material-row assembly helpers. The C caller retains geometry
clipping and dispatches other sprite formats to the original compositor.
`M18AllocateSpriteColumns` allocates touched RAM tiles and emits sparse gaps,
indices and the end sentinel, preserving overflow and untouched map entries.
Neither helper changes raster timing, audio quality, interrupt masking or assets.

The unchanged maximum-load test now passes **4,000/4,000 on time**, with zero
late attempts, blocked raster entries, invalid workloads or overflows. Every
attempt still requires 36 tiles, camera invalidation, spring animation, four
changed scores and music/SFX. Minimum measured deadline margin is 4,397 cycles;
maximum elapsed guarded preparation is 163,774 cycles. All completed pixels,
HUD pointers, published edge pointers and the boot edge cache pass their oracles.
This passes the original rendering sweep; the expanded search above finds a
deadline miss. Full assembly migration is ongoing.

The AVR strip suite passes 333,185 cases: all 65,536 mask words, both source
flips, clipped row/column combinations, missing tiles, menu/arena map selection,
foreground call arguments, untouched inputs/output guards and ABI. The allocator
passes 179,089 cases covering tile exhaustion, gaps, stream offsets, sticky
overflow, untouched entries and ABI. Host regressions, linked timing, browser
controls and the minimum-128-KiB SFX-only respawn/blink/expiry checks pass.

The application occupies 60,608 bytes (348 more than build 27), with unchanged
3,871-byte static SRAM and 225-byte stack reserve. Maximum measured stack use
falls from 200 to 176 bytes, leaving 48 bytes of conservative observed headroom.
Results are under `tests/build/material-rows/`, `tests/build/allocate/` and
`tests/build/render-deadline/`. Matching build-27 ROM/ELF and results are retained
under `tests/build/deadline-build27-baseline/`. Build 28 remains local;
public uzenet.us serves build 23.

## Build 27: assembly edge-strip patching (local candidate)

`M18PatchEdgeStrip` replaces the C loop that repeatedly packs each sprite edge
pointer. It selects first, second or both edges once, advances aligned pointers
by eight bytes per scanline, and preserves the neighboring background pointer.
The routine uses no stack, SPI or interrupt masking. Other renderer profiles
retain their original C path. The collector configuration guard also now uses
the preprocessor-safe line-count constant instead of a C cast expression.

The unchanged 4,000-attempt maximum-load test improves from 447 to **1,381 on
time**, with **2,619 late**; the performance gate still fails. All scenes pass
the complete pixel, HUD and published-edge oracle. The AVR edge-strip suite
passes 116,197 cases covering all 4,096 aligned pointer values, carries, edge
selections, legal destination/strip ranges, untouched bytes and ABI preservation.
Host regressions, linked timing, browser controls and 128 KiB SFX-only
respawn/blink/expiry checks pass.

The application occupies 60,260 bytes (18 fewer), with unchanged 3,871-byte
static SRAM and 225-byte stack reserve. Maximum observed stack use falls from
207 to 200 bytes, leaving 24 bytes of conservative measured headroom. Results
are in `tests/build/edge-patch/` and `tests/build/render-deadline/`. The matching
build-26 ROM, ELF and deadline results are retained under
`tests/build/deadline-build26-baseline/`. Build 27 remains local;
public uzenet.us serves build 23.

## Build 26: assembly strip collection and immutable edge cache (local candidate)

Sprite clipping, strip intersection and sorted-column collection now run in
assembly for the four-sprite profile. The original C collector remains the
fallback for other layouts. Its AVR comparison passes 270,113 cases, including
signed-coordinate domains, invalid/empty sprites, view masks, output guards
and register preservation.

The loader also packs immutable left-edge arena pointers once into unused SPI
RAM at `0xd200..0xfeff`. Each gameplay edge rebuild reads one contiguous block
instead of opening a SPI transaction per scanline. This uses 11,520 SPI bytes
and no extra AVR SRAM; it fits the minimum 128 KiB device. Menu-map and HUD
reads retain their existing path. The cached columns exclude the animated
spring and all runtime arena text updates.

The same maximum-load test improved from **0 to 447 on-time updates out of
4,000**, with **3,553 still late**. All 4,000 scenes pass composed-pixel, HUD
pointer and published-edge checks; boot cache contents also match the source
map. Nine complete-cache AVR/SPI cases verify all 3,840 packed rows per case,
full 128 KiB memory guards, scratch guards, CS/WCOL and ABI. Host regressions,
linked timing, browser controls and the 128 KiB respawn/blink check pass.

The application occupies 60,278 bytes, 192 more than build 25, with unchanged
3,871-byte static SRAM and a 225-byte stack reserve. Maximum observed stack
use remains 207 bytes. Results are under `tests/build/collect/`,
`tests/build/edge-cache/` and `tests/build/render-deadline/`; the build-25
baseline and ROM are retained under `tests/build/deadline-build25-baseline/`.
Build 26 remains local; public uzenet.us serves build 23.

## Build 25: assembly render traversal and SPI batching (local candidate)

Sprite rows now traverse their RAM tiles in assembly. Consecutive background
tiles share a SPI transaction, with flash copies overlapping the next pointer
read. HUD score pointers also have an assembly writer. Masking, flips, clipping,
foreground protection, score caching and source pixels retain their behavior.
No raster timing or maximum-load workload was reduced.

The three new helpers pass 157,587 AVR checks, including independent pixel
oracles, full memory guards, SPI bank carry/wrap and ABI preservation. The
4,000-case deadline run also checks complete composed tiles and HUD pointers.
HUD temporaries are released before sprite processing, reducing the commit's
live stack frame from 24 to four bytes. Host regressions, linked timing and
browser controls/bounds pass. **The deadline result remains a failure**, as
reported above; this is not a proven frame-rate improvement.

The ROM occupies 60,086 bytes with unchanged 3,871-byte static SRAM. Results are
under `tests/build/material-row/`, `tests/build/background-span/`,
`tests/build/hud-vram/` and `tests/build/render-deadline/`. The build-24 baseline
and matching ROM/ELF are retained under `tests/build/deadline-build24-baseline/`.
Build 25 is local; public uzenet.us serves build 23.

## Build 24: spawn selection in assembly (local candidate)

The terrain search, rabbit spacing checks and respawn initialization now run
in `gameplay/jnb_spawn.S`. It preserves the 96-attempt limit, random-number
order, fallback positions, ice flags and invincibility. Spacing uses an exact
fixed-point interval test instead of repeatedly shifting coordinates and
taking absolute distances. The original C fallback remains available.

Spawn search averages **32.9% fewer cycles** across 4,096 varied calls, compared
with C already using the same assembly terrain and RNG helpers. Its 142,816
AVR checks cover every RNG seed in both player layouts, fractional spacing
boundaries, fallback exhaustion, complete player/RNG state and ABI preservation.
The full gameplay suite passes another 8,857,438 checks, including event
dispatch and player traversal calling the new assembly spawn search.

The four-rabbit spring fixture retains **0/4,000 black fields**, no audio
underruns and final simulation hash `bf36eb79`. Host regressions, linked timing,
browser movement/bounds and respawn protection/blink/expiry pass. Browser
visibility is 14/15 samples; ordinary play is not proven flicker-free.
The ROM occupies 59,236 bytes, 116 fewer than build 23, with unchanged SRAM
and a 225-byte stack reserve. Routine timings do not establish whole-game FPS.
Results are under `tests/build/spawn/`, `tests/build/game-core/` and
`tests/build/spring-stress/`; the previous stress aggregate is archived in
`tests/build/spring-build23-baseline/`.

Public [uzenet.us](https://uzenet.us/try/) now serves **build 23**. The catalog
download hash and public-picker boot were verified, along with online bot start
and late human takeover in the matching browser. Game and browser sources are
at `/downloads/jumpnbump-23/`. Build 24 remains local.

## Build 23: camera focus selection in assembly (published)

Camera focus selection now runs in assembly for local, Uzenet and both cable
roles, preserving their distinct living/dead and enabled-slot rules. The
conversion changes no simulation state and retains the C fallback.

All 271,880 AVR focus checks pass across both player layouts and all transport
configurations, including local-mask combinations, every state byte, memory
preservation and ABI checks. Focus selection averages 17.7% fewer clocks in
Uzenet and 45.6% fewer in local mode; cable timing is unchanged. These are
routine benchmarks, not measured whole-game frame-rate gains. The previous
65,793 camera-coordinate checks also pass.

Host regressions, linked raster/audio timing and browser controls/bounds pass.
Browser visibility is 15/15 samples in this run. The ROM occupies 59,352 bytes,
18 fewer than build 22, with unchanged static SRAM and a 225-byte stack reserve.
Focus results are in `tests/build/camera-focus/results.json`.
The four-rabbit spring fixture retains 0/4,000 black fields, all four sprites
at every commit, no audio underruns and final simulation hash `bf36eb79`.
The writer-skipping control also has zero black fields. Current traces are in
`tests/build/spring-stress/`; the preceding aggregate is archived under
`tests/build/spring-build22-baseline/`. These samples do not establish
flicker-free ordinary play.
Published on 2026-10-27 as catalog ROM 25, SHA-256
`3274ed910972660776568bb5b0a55372118d7dff3101739642dc3f8467fc7057`.
The shared browser remains `cuzebox-jnb10.js`; it already supports this release.

## Build 22: camera coordinate preparation in assembly (local candidate)

Mode-18 camera shifts and viewport clamps now run in assembly. The updater
clamps signed Q10.6 coordinates before extracting pixels, with no stack use,
new runtime state or interrupt masking. Camera focus and title/lobby overrides
keep their existing behavior; the C fallback remains available.

All 65,793 AVR checks pass, covering every signed 16-bit coordinate on each
axis, paired clamp boundaries, memory guards and register preservation. Across
4,096 positions within the arena dimensions, camera math averages 51.13 clocks
versus 110.35 for C, **53.7% fewer**. This is a routine benchmark, not a measured
whole-game frame-rate increase.

The four-rabbit spring fixture retains **0 black fields out of 4,000**, zero
audio underruns and the same final simulation state. Host regressions, linked
raster/audio timing, browser controls and bounds pass. Browser visibility is
14/15 samples, so ordinary play is not yet proven free of flicker.

The application occupies 59,370 bytes (52 more than build 21), with unchanged
3,871-byte static SRAM and a 225-byte stack reserve. Results are in
`tests/build/camera/results.json` and `tests/build/spring-stress/results.json`.
Public build 10 is unchanged.

## Build 21: spring VRAM writer in assembly (local candidate)

The audio build now updates spring row pointers with an assembly writer that
advances addresses directly, preloads three pointers per row and streams bytes
at safe 16-cycle intervals. Interrupts stay enabled; the caller retains the
same loading guard and SPI ownership. The six animation frames and their flash
data are unchanged. The legacy and C-fallback writers remain available.

The controlled four-rabbit spring fixture now has **0 black fields out of
4,000**, versus build 20's 62/4,000. Both versions completed 4,000 updates with
all four sprites visible, 372 spring-change commits, no audio underruns and
the same final player/bot/RNG/spring hash (`bf36eb79`). The new updater averages
3,357 AVR clocks versus 5,400 for the C reference (37.8% fewer). Its 37 full-patch
AVR/SPI checks cover all frames, pointer carry/wrap, untouched memory, collisions,
chip-select release and ABI preservation. Host regressions and browser controls
pass. The broader browser movement check had 14/15 visible samples, so the
zero-blank result is specific to the controlled spring fixture.

The application occupies 59,318 bytes, 10 fewer than build 20, with unchanged
static SRAM and a 225-byte stack reserve. Linked raster/audio timing checks
pass. Current stress data is in `tests/build/spring-stress/results.json`,
with per-field CSVs alongside it; updater results are in
`tests/build/spring-vram/results.json`. Public build 10 is unchanged.

## Build 20: player update and event dispatch in assembly (local candidate)

Controlled native spring stress on this exact ROM: 62 fully black fields out
of 4,000 (1.55%), versus 0/4,000 when the emulator skips only the spring VRAM
pointer writes. Every blank was a single-field drop during spring frame 1;
all overlapped a spring-change commit. Both runs completed 4,000 game updates,
kept all four sprites eligible on every commit, had zero audio underruns and
finished with identical player/bot/RNG/spring state (`bf36eb79`).

This is a synthetic rendering fixture: neutral P0 follows natural spring
physics, while three same-team shadow rabbits synchronize beside P0 before
running their own bot input and physics each step. There are no periodic
P0/camera resets. It keeps four visible rabbits throughout; it does not measure
the blank rate of ordinary independent play. No production ROM was modified.
The baseline aggregate is archived in
`tests/build/spring-build20-baseline/results.json`. The reusable harness writes
the currently tested ROM's per-field CSVs to `tests/build/spring-stress/`.
Reproduce with matching release symbols and a
CUzeBox source checkout using `CUZEBOX_SOURCE=/path/to/cuzebox python3
tools/run_spring_stress.py --steps 4000`. The harness excludes 120 warmup steps
and partial boundary fields. Public build 10 is unchanged.

The ordered four-player update loop, respawn/sound event dispatch and spring
animation clock now execute in assembly. Spawn selection and sound callbacks
retain their original order. The player-dispatch benchmark uses 5.1% fewer
clocks than C traversal with the same assembly physics and callbacks; this is
not a whole-game FPS measurement.

Both layouts pass 8,857,438 AVR comparisons in total, plus host regressions
and browser controls, bounds, respawn protection, rapid blinking and expiry.
The application occupies 59,328 bytes, 30 more than build 19, with unchanged
static SRAM and a 225-byte stack reserve. Spawn selection, effects callbacks
and the network-gated outer game loop remain C. Public build 10 is unchanged.

## Build 19: input collection in assembly (local candidate)

Local controller/bot collection and network/cable pad application now use
assembly loops. Disabled local slots, controller-read order, legacy previous-pad
history and human/bot slot order are preserved. In the default audio layout,
the local and network input-loop benchmarks use 18.9% and 15.4% fewer clocks
than C loops using the same assembly bot driver. These are routine timings;
whole-game FPS has not been measured.

Both layouts pass 8,707,922 AVR comparisons in total, plus host regressions
and browser controls/world-bounds checks (15/15 visible sampled frames).
The application occupies 59,298 bytes, two more than build 18, with unchanged
static SRAM and a 225-byte stack reserve. Transport admission and game-step
orchestration remain C. Public build 10 is unchanged.

## Build 18: complete bot driver in assembly (local candidate)

The remaining bot reaction driver now runs in assembly, completing the bot
decision path. It preserves disabled/dead handling, held-jump release and the
4..11-frame reaction window. The complete input benchmark uses 7.2% fewer
clocks than build 17's C driver calling the same assembly policy. The
application is 18 bytes smaller at 59,296 bytes, with unchanged static SRAM
and a 225-byte stack reserve. Human input collection remains C. This is a
routine benchmark; whole-game FPS has not been measured. Public build 10
is unchanged.
Both player layouts pass 8,675,138 AVR comparisons in total, including new
driver-path and register-preservation checks. Host regressions and browser
gameplay checks pass, with all 15 sampled gameplay frames visible.

## Build 17: tactical bot policy in assembly (local candidate)

Bot chasing, velocity lead, aim jitter, evasion, progress watchdog and terrain
obstacle rules now execute in assembly. The policy benchmark uses 10.9% fewer
clocks; the complete bot-input path uses 8.4% fewer against C using the same
assembly helpers. Both layouts pass 8,665,898 AVR comparisons in total, plus
host regressions and browser gameplay checks (15/15 visible sampled frames).
The application occupies 59,314 bytes, 68 more than build 16, with unchanged
static SRAM and a 225-byte stack reserve. These are routine measurements;
whole-game frame rate has not been measured for this build. Input collection
and the small bot reaction driver remain C. Public build 10 is unchanged.

## Build 16: bot helpers in assembly (local candidate)

Nearest-opponent selection, reaction/roam handling and the independent bot RNG
now use assembly. The complete bot-input benchmark uses 27.2% fewer clocks
with the same assembly terrain lookup; tactical policy and human input
collection remain C. Both layouts pass 8,513,510 AVR comparisons in total,
including RNG and multi-frame bot/movement traces. ROM grows 186 bytes with
no static SRAM increase. This is not a whole-game FPS measurement. Public
build 10 is unchanged.

## Build 15: collision traversal assembly (local candidate)

The four-player collision loop, team/dead filtering and final world bounds
now run in assembly. Immediate kill callbacks preserve processing and effect
order. The traversal benchmark uses 47.6% fewer clocks than C calling the same
assembly pair-response routine; this is not a whole-game FPS measurement.
Both layouts pass 7,055,328 AVR comparisons in total, plus host and browser
gameplay checks. ROM grows 20 bytes with unchanged static SRAM. Public build
10 is unchanged.

## Build 14: player-step orchestration assembly (local candidate)

The player-step core now runs in assembly, including death animation, respawn
and protection countdowns, motion dispatch and animation ticking. It returns
events for the caller to handle spawn selection and sound. The complete core
uses 4.8% fewer cycles than C orchestration calling the same assembly kernels;
this is not a whole-game FPS measurement. Both layouts pass 6,391,774 AVR
comparisons in total; host and browser gameplay checks also pass. The ROM
grows 62 bytes with no static SRAM increase. Public build 10 is unchanged.

## Build 13: collision and stomp assembly (local candidate)

Pair collision response and stomp state updates now execute in assembly,
preserving knockback, protected-rabbit rebounds, scoring, death timers and
legacy opponent counts. Measured pair response uses 21.3% fewer cycles; stomp
updates use 9.1% fewer in the audio layout (6.4% with legacy opponent counts).
These are routine timings, not a whole-game FPS result. Both layouts pass
6,088,668 AVR comparisons in total, plus host and browser gameplay checks.
The ROM is 84 bytes smaller than build 12 with unchanged SRAM. The outer
collision loop and effects remain C. Public build 10 is unchanged.

## Build 12: vertical physics assembly (local candidate)

Vertical movement, springs, head/floor collisions, gravity, water buoyancy and
fall/swim animation selection now execute in assembly. Foot-tile results are
reused while Y stays unchanged and refreshed after spring/head corrections.
The measured vertical routine uses 28.4% fewer clocks than the previous C
logic with the same assembly terrain lookup. The ROM is 146 bytes smaller
than build 11 with no SRAM increase. This is a routine benchmark, not a
whole-game FPS measurement. See
[the assembly migration notes](ASSEMBLY_MIGRATION.md) for validation and
benchmark scope. Both layouts pass 4,761,560 AVR comparisons in total; host
regressions and browser gameplay checks also pass. Public build 10 is unchanged.

## Build 11: jump and terrain-contact assembly (local candidate)

Buffered jumping, water-surface jumps, jump release, horizontal wall correction
and grounded/ice contact flags now execute in AVR assembly. Against the previous
C logic using the same assembly terrain lookup, the measured routines use
21.8%, 33.3% and 26.0% fewer clocks respectively. Both player layouts pass
3,975,124 AVR comparisons in total. See
[the assembly measurements](ASSEMBLY_MIGRATION.md) for scope and checks.
The application is 59,208 bytes with the same 225-byte stack reserve. This
does not establish a whole-game frame-rate gain. Build 11 remains local;
the published website is still build 10.

## Build 10: field-rate network stream (published development release)

Steady gameplay now uses RCF1's full-duplex snapshot transport instead of
acknowledged CHAT transactions. Each host field captures all four rabbits;
each client field uploads controls. Eleven-byte records preserve fractional
positions, animation, score, state, spring phase and the host tick. Received
states apply immediately; the build-7 interpolation buffer is removed.

The portable firmware recognizes the explicit `JB/1` match option. The host
owns world state, clients own their input, and separate endpoint slots prevent
one from overwriting the other. Reliable messages still transfer the initial
world during admission. Roster changes arrive asynchronously during play.
Existing RCF1 identities keep their existing behavior.

UART RX/TX rings are 64 bytes each. The HSync assembly now stops module output
before RX overflow, preserving the negotiated in-flight reserve. All IRQ paths
still reach the sync decision in 59 clocks; HSync remains 135 clocks. Immutable
display lists moved to flash to fund the larger rings. Network/audio state
copies use the kernel's assembly SPI block transfers. Sprite capacity and the
15,180 Hz audio rate are unchanged.

Portable transport tests deliver all four rabbits and remote inputs at 60 Hz
with two and four players. Full browser/AVR performance is measured separately
by `tools/check_stream_rate.js`; its report records actual field and per-rabbit
rates, late-join/input delivery, connection state and sampled video visibility.
Build 10 was published to https://uzenet.us/try/ on October 26, 2026, with the
matching browser endpoint and corresponding source downloads. Public catalog,
download hash, title and local launch checks pass; the staged browser passed
solo start, late joining and remote movement/jump checks. Physical ESP/Uzebox
play remains untested and requires matching rebuilt module firmware.

Performance acceptance is still open. The latest isolated two-browser run
measured 45.35 emulator fields and host steps per second, with 38.43–40.29
updates per rabbit per second. A 60-second run kept both consoles connected
without increasing audio underruns, but also missed the delivery target.
The rate test intentionally fails these results. Field-driven capture alone
does not establish stable 60 Hz browser gameplay.

## Build 9: horizontal movement assembly

Horizontal input, acceleration, ice behavior, friction, and position integration
now execute in AVR assembly. The horizontal input routine uses about 43% fewer
clocks in the comparison harness, and the ROM is 260 bytes smaller than build 8.
Both player layouts pass 2,770,894 AVR comparisons in total, plus the host
regression suite. Jump, gravity, and terrain collision logic are the next stage.

## Build 8: gameplay assembly

Terrain queries, animation ticking, sprite-frame selection, and spawn random
generation now execute in AVR assembly. The terrain pixel lookup uses about
42% fewer clocks in the AVR comparison harness. The behavior, calling
convention, and both player layouts are checked against the C reference.
See [the assembly migration plan](ASSEMBLY_MIGRATION.md) for measurements,
validation commands, and the remaining conversion stages.

## Build 7: loading hints and client presentation (historical)

Initial asset loading requests emulator acceleration while the one-line
progress bar is displayed. Normal speed is requested immediately when the
loader returns, including on an asset error, before title or gameplay starts.
These kernel hints have no effect on physical hardware. Acceleration requires
an emulator that supports and honors the hints; the current public browser
test did not show a measurable loading-time improvement. Browser checks cover
normal title/gameplay pacing and the failed-load path.

Online requests now start transmitting in the service pass that selects them,
using a 32-byte TX ring instead of eight bytes. The network clock reads the
kernel's 16-bit field counter atomically so an interrupt cannot produce a
spurious timeout. The client interpolates displayed positions between complete
host snapshots, using the previous arrival interval (33–500 ms). Initial joins,
death/respawn transitions and movements over 96 pixels snap immediately.
Partial incoming messages cannot change an interpolation target. This adds
presentation buffering; it does not predict gameplay or change host authority.

Validation: a 185-second two-browser run against the real Room retained both
connections after solo start and late join. The client received 3.7 snapshots
per second and advanced displayed positions about 31.9 times per second.
Host regressions, snapshot bounds, interpolation/respawn tests and sanitizer
checks pass. The reported disconnect did not reproduce in these runs; the
atomic clock change fixes a possible timeout race, not a confirmed root cause.

## Playing

The default Mode 18 ROM opens the original Jump'n Bump lettering above a menu
with a walking rabbit cursor. Up/down selects
Local or UzeNet; START confirms. Local starts with three bots. In the browser,
connect online or as a guest before confirming UzeNet. The title can remain
open indefinitely without starting the UART handshake. If LINK ERROR appears,
connect the browser and press START to retry without reloading the ROM.

After selecting UzeNet, the ROM connects to the UART-v4 lobby. The title background stays visible while the bottom status strip shows
connection or admission state. The first console is the host and starts automatically
with any number of humans, including one; bots fill the other slots. Each console supplies one
controller. Left/right move and Up or BTN_B jumps, as in the original game.

A console joining a running match reserves the next free seat. All clients
briefly pause at a Room admission barrier. The host retains the entire live
simulation, including positions, velocities, deaths, respawn timers, scores
and random generators. It sends the current world to the admitted consoles,
then the match resumes with the new human controlling that bot's rabbit.
The match and scores do not restart. Up to four consoles can participate.

The host alone simulates physics, bots, collisions and scoring. Other consoles
send controls and display the latest authoritative states immediately.
Gameplay updates have no application-level ACK round trip or interpolation
buffer. Network travel and the next field still contribute input latency;
the client does not predict collisions, scoring or locally controlled movement.
Hardware playability/performance still needs
testing. Missing remote input releases held keys after 120 host simulation
steps. A failed connection freezes online play and shows LINK ERROR; START
reconnects to a new lobby. Host migration and disconnected-seat reclamation
are not implemented.

## Audio and SPI RAM

Startup detects the installed SPI RAM before loading graphics or sound. With
128 KiB, 256 KiB, 512 KiB or 1 MiB, the game plays SFX only. Music and SFX are
enabled with at least 32 64-KiB banks; standard 2 MiB and 4 MiB devices qualify.
The title reports the selected mode. Audio stays at MegaBomber's 15,180 Hz
asset rate in both modes; smaller RAM does not lower playback quality.

All three original MOD tracks and all five original samples are converted to
MegaBomber fast16 ADPCM4. The title plays `jump.mod`, gameplay plays `bump.mod`,
and the converted `scores.mod` is retained for a future results screen. The
current game has no results screen. ADPCM is the SD storage format. At startup,
the draft decodes it once into unsigned 8-bit PCM in SPI RAM. Playback reads
that cache, mixes one SFX voice with music, and fills a 256-byte SRAM ring
holding up to 255 samples. HSync outputs the PCM ring; this draft does not
use MegaBomber's real-time HSync ADPCM decoder. Runtime encoding is absent.

Jump, death, spring and splash events request their original samples. The
original fly sample is converted and retained but has no current game trigger.
A new SFX replaces the active effect; multiple effects do not overlap. Death
wins among pending requests in the same batch. The SFX voice is mixed at 75%
amplitude with music, with clipping to the 8-bit output range. Remote consoles
infer effects from received rabbit and spring state transitions.

SFX use about 22 KiB of decoded cache. Music uses about 1.90 MiB; 2 MiB and
4 MiB devices qualify without changing the sound rate. The original title
row map occupies SPI bank 1 at 0x10000, with music starting at 0x16000.
Network state remains at 0xd000, audio state at 0xd100, and temporary
compositor backup at 0xd200. The original
foreground mask uses 11 KiB at offset 0xd000 in the final installed RAM bank;
it is loaded from SD and works with both 128 KiB and larger devices. The renderer retains
all 36 RAM tiles. Compact row descriptors and 12-bit aligned edge addresses
provide space for the audio ring. Raster pulse lengths and scanline clocks
remain unchanged. Startup audio underruns and occasional blank fields still need resolution
on physical hardware. Public build 10 retains these development limitations.

Copy **`default/JUMPNBMP.UZE`** to the SD card, retaining that filename. Its SD
trailer contains the arena/title row maps and sound assets; the ROM reads that file at
startup. The browser mounts the same cartridge automatically. The complete
cartridge is larger than AVR flash because these assets stay on SD/SPI RAM.
Do not strip the trailer or rename the SD file.

To regenerate audio, install ffmpeg with libopenmpt and run `make audio-assets`
from `default/`. Generated ADPCM, decoded WAV previews and source hashes are in
`data/audio/`; the original MOD/SMP files remain untouched. The original odd
last byte of `spring.smp` is ignored as an incomplete 16-bit sample.

## Required firmware

Use the current custom UART-v4 firmware, PA7/GPIO0 flow wiring and saved
network/certificate configuration, as for current RCF1. UART is 57600 8N1.
The Room service must support the existing four-seat snapshot lobby profile.
This game identifies as `JNBBOT01`, compatibility 1, lobby width flag 33.
It does not use the old `JUMPNBMP` Pair8 server profile.

**The ESP/browser endpoint needs all included repository changes in
`custom-firmware/include/un_snapshot.h`, `include/un_endpoint.h`,
`src/un_endpoint.c` and `src/un_oob.c`.** The `JB/1` match option enables
host-authoritative full-duplex state and input streams. See
[the stream contract](network/STREAM.md). `snapshot_tick()` must leave messages
on game-owned OOB channels for CHAT_READ/NEXT instead of silently acknowledging
them. Jump'n Bump uses channel `0xcb`; RCF1 snapshots retain channel `0xce`.
No new Room protocol or game-specific server patch is required. Rebuild the
ESP firmware using `custom-firmware/tools/build_firmware.py` or the applicable
C3 build workflow. A source change alone does not update a physical ESP or an
existing browser's embedded endpoint. Nothing is flashed, published or deployed
by this game build.

## Build and tests

From WSL, with AVR GCC, make, Python 3/Pillow and the Uzebox checkout present:

```sh
cd /mnt/c/uzenet-master/client-programs/JumpnBump/default
make uzenet
make host-test
make audio-test
make online-test
```

Outputs: `default/JUMPNBMP.UZE`, `default/JumpnBump.uze` and
`default/JumpnBump-uzenet.uze`. Use the uppercase filename on SD.
`make local` builds ordinary offline play. Cable targets explicitly disable
Uzenet; `make legacy-mode3` builds the offline legacy renderer. Use these
targets when changing configuration so their clean rebuild prevents stale
objects from a different mode. `UZEBOX_ROOT` can override the default sibling
`uzebox-master` checkout; networking sources come from `custom-firmware`.

The AVR build checks the 61,440-byte bootloader application limit, stack
reserve and absolute-CALL raster timing. The online build uses the full
36-tile/four-rabbit renderer, flash palettes, and size-optimized foreground
code. Invisible gib simulation is omitted when the particle renderer is off.
The default Mode 18 build includes full-rate ADPCM music and SFX.

To preserve SRAM, network state lives at SPI RAM bank 0, offset `0xd000`;
audio state is at `0xd100`. Both fit on a 128 KiB device. Bounded UART service temporarily
borrows sprite tile scratch under the SPI-free loading raster guard, saves its
state back, and rebuilds the compositor before releasing the guard. No network
wait blocks rendering. Online Mode 18 therefore requires the loading guard.

Validation completed:

- Existing game physics, cable transport, four-rabbit game, UART and renderer
  tests; 20,000-scene compositor equivalence; exact background and edge checks.
- Snapshot validation, stale epoch rejection, atomic invalid-state rejection,
  remote rendering without local physics, bot takeover, input expiry and pause
  tests, including AddressSanitizer and UndefinedBehaviorSanitizer.
- Actual Jump'n Bump scheduler and game against the real ESP endpoint and a
  temporary local certificate-authenticated TLS/UDP Room: waiting, solo start,
  successive two/three/four-human admissions, retained scores and remote input.
- Shared firmware endpoint/minimal transport regressions and sanitizers,
  including preservation of game-owned OOB messages in snapshot lobbies.

- Live uzenet.us browser AVR emulation: delayed connection at the title,
  offline local selection, failed handshake and START retry, waiting area,
  solo START with bots, two-human late admission and input. Rendered title
  and gameplay screenshots inspected.
- All four linked UART RX/TX/idle paths preserve the clock-59 sync decision;
  the bufferless Mode 18 mixer now services UART without changing raster timing.

Physical ESP multiplayer and hardware latency have not been validated.
Historical Pair8 test files remain as reference; the current
host test runner uses `net_harness.c` and `test_online_e2e.py`.

## Build 6 (2026-10-26)

The title uses the original lettering at native size, centered on black,
with the forest omitted. LOCAL and UZENET
appear on separate lines with an empty line between them. A walking rabbit
marks the selected choice; title instructions and audio-status text are gone.
Up selects Local and Down selects UzeNet. B cancels connection attempts or
returns from LINK ERROR to the menu, where Local remains available. START
still retries directly from an error. B retains its jump action in gameplay.

- AVR application: 57,942 / 61,440 bytes; static SRAM 3,823 / 4,096 bytes.
- ROM SHA-256: `87c44a3d1a0f267704ef85f56e6ea9e627e6646b3c5f0521bc7b9b122f3d12dd`.
- Host tests cover cancellation, failed connection back to Local, Local start,
  and direct retry. Browser tests check both walking cursor positions and
  animation, cancellation and failure recovery. Raster timing checks pass.
- Startup renders one active scanline centered vertically. A white 240-pixel
  track fills red as SD sectors decode into SPI RAM. It borrows the idle audio
  ring, uses no SPI inside the raster, and restores 168 lines before the title.
- The occasional gameplay blank fields described below remain.

## Build 4 (2026-10-26)

The original forest-and-log title now has a Local/UzeNet menu. Its scene is
adapted to the 240-pixel display with a reduced forest palette and a separately
scaled logo. No rabbits need to cross the log. START confirms the selection.

- AVR application: 60,784 / 61,440 bytes; static SRAM 3,823 / 4,096 bytes,
  leaving 273 bytes for stack. The complete SD cartridge is 1,127,424 bytes.
- ROM SHA-256: `4ca6ace64667534b2c96b5ad11a561462b303accbbc3237dc122be694a0aa8e1`.
- BTN_B shares Up's press/hold/release jump physics locally, through the cable
  link and over UzeNet's existing compact jump bit.
- Respawns grant 120 simulation ticks of protection. Rabbits blink two video
  fields on/two off. Protected victims bounce attackers without a death or
  score. Initial match spawns remain normal. The existing timer is reused;
  the protection flag travels in the existing snapshot state byte.
- The original `mask.pcx` now preserves foreground scenery above sprites,
  including scrolling, horizontal/vertical flips and overlapping rabbits.
- The direct row compositor is now enabled in the default build. AVR assembly
  handles material spans, background row restoration and packed edge-cache
  restoration. Foreground-mask reads and flipped-mask bit reversal now run
  in assembly too. Interrupts stay enabled; scanline timing is unchanged.
- Independent foreground pixel comparisons cover 20,000 random scenes; the
  assembly routines pass 265,868 AVR cases including real emulated SPI.
  A generated flash occupancy map now lets the assembly foreground lookup
  skip SPI wherever the original scenery mask is guaranteed empty. Each
  32x8 cell conservatively includes the cell to its right, covering every
  <=16-pixel span and bit shift. This costs 410 ROM bytes and no SRAM.
  Over all world positions and both directions, using a patterned mask with
  the original mask's occupied cells, lookup took 20,028,416 clocks versus
  39,604,224 for the previous assembly (49.4% fewer clocks). Both entries run
  the same exact SPI/bit-reversal body where needed. The baseline entry is
  compiled only into the test cartridge. The real-mask host oracle verifies
  every output pixel and verifies that empty cells issue no SPI reads.
  Loader/mask/SFX tests cover 128 KiB through 4 MiB with sanitizers.
- SFX mixing now pipelines SPI reads with assembly volume scaling and
  saturation. Its signed division matches C's truncation toward zero exactly.
  Exhaustive testing of all 65,536 PCM pairs took 1,973,056 clocks versus
  3,820,319 for the C loop (48.4% fewer clocks). Tests also cover every chunk
  length 0..64, unaligned output, buffer guards and SPI bank crossings.
  It adds no SRAM, keeps interrupts enabled and retains 15,180 Hz output.
  This measures the mixer routine, not the whole frame. Browser audio passes
  at 128 KiB, 2 MiB and 4 MiB; browser title, retry and late admission pass.
- Snapshot bounds now accept the fractional right-edge positions and negative
  jump heights produced by physics. Collision pushes are clamped before a
  complete world is transmitted. A 255-seed/10,000-frame-per-seed gameplay
  stress test validated every snapshot; edge regressions are in host tests.
- The 9,000-field native run showed no new audio underruns after entering play,
  but startup underruns and occasional blank fields remain. This is not a
  flicker-free release. Reports are in `tests/build/`.
  The new mixer also completed a 4,000-tick native run without new underruns;
  61 of its 4,159 gameplay fields were blank. Before/after game-state hashes
  differ, so these native runs do not establish an identical-scene speedup.
  A subsequent paired test of the foreground optimization held identical
  neutral input for 4,000 completed simulation ticks with three bots. Both
  finished with player-state hash `cbf02520`; blank fields decreased from
  27/4,050 to 15/4,036, with zero new underruns in either run. This is one
  workload, not a guarantee that all scenes are flicker-free. See
  `tests/build/foreground-asm-benchmark.json` and the associated native logs.

## Withdrawn build 3

Build 3 was withdrawn after rendered gameplay was found to be black despite
passing state-based checks. The public catalog was restored to build 2.
Pixel visibility checks now accompany browser gameplay checks.

## Historical build 2 artifacts (2026-10-25)

- AVR application: 61,344 / 61,440 bytes; static SRAM 3,825 / 4,096 bytes,
  leaving 271 bytes for stack. The packed ROM is 61,856 bytes including header.
- ROM SHA-256: `5c075cc9546e84c76b80b76839f9eaef44c10070a66459f208ee71d254613e55`.
- Patched ESP8266 application-only bundle:
  `C:/uzenet-master/custom-firmware/build/dist/uzebox-pa7/`.
  Read its `README.txt` and `manifest.json` for the matching device/partition
  profile. `esp-at-un.bin` is 854,368 bytes and passed bundle verification.
  This is the ESP8266 WROOM-02 build, not an ESP32-C3 or 1 MiB firmware build.
- Build logs: `tests/build/avr-build.log` and
  `custom-firmware/build/jumpnbump-firmware-build.log` in the Uzenet repository.


