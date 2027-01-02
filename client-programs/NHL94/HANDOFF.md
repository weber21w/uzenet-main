# Gameplay parity handoff — tracked Build46 baseline

**Publication status observed during the renderer-workload investigation:** the
public [browser report](https://uzenet.us/try/nhl94/browser-release.json) now reports
Build47, runtime `nhl94-build47-fe74e96a0a04`, cartridge SHA256
`badbad4bba488959fc4f69b971fc21dc05a3bdc326cda9559d19eb02f56c5757`.
That is a separate publication from this checkout, whose 279 frozen source hashes
and cartridge still match Build46. The report says full gameplay parity certification
and physical hardware verification remain false. This investigation did not
publish or validate that runtime. Preserve it; do not downgrade it using this
checkout. Deployment values below describe the historical Build46 baseline,
not the newly observed public version. The pinned timing47 draft also differs
from the current local Build47 source, so its rejection is not a fresh test of
that public release. See [renderer-workload](experiments/renderer-workload/README.md).

Start here when continuing gameplay work. Build46 is a native Uzebox/ESP8266
development port, **not certified 1:1**. Its strongest continuous original-game
comparison supplies recorded timing. This baseline model does not yet predict
that timing. This distinction is the main remaining engineering problem.

This handoff describes the gameplay source in commit
`5fa6303a4272a6f852b061c3b0a97ef5a82216ad`. Documentation added after that commit
does not change the cartridge, compatibility checksum, or corresponding Build46
source ZIP.
Earlier paragraphs in [docs/FIDELITY.md](docs/FIDELITY.md) describe historical
investigations; read its Build44–46 sections and this document for current status.

The next investigation is now preserved in
[experiments/timing47](experiments/timing47/README.md). A local unpublished beam
timing draft passes coarse mean-cadence checks but fails the new exact-state
comparison at update2. It has not replaced this checkout's Build46 gameplay
source. That folder includes a pinned
candidate patch, strict reproduction command, exact sprite-header ablation,
and new original CPU/raster measurements. Its pinned snapshot differs from the
newer `work/native-port` Build47 source; preserve and evaluate those separately.

The next exact building block is now in
[experiments/transfer-timing](experiments/transfer-timing/README.md): whole-entry
queue budgeting, deferred OAM, and phase-local master-cycle/refresh timing match
20,406 independently initialized original observations with zero state or clock
mismatches. This is not continuous gameplay evidence. It must be integrated with
the virtual renderer's ordered workload and the remaining NMI work before it can
replace this checkout's earlier aggregate approximation.

The ordered sprite part of that workload is now implemented in
[experiments/renderer-workload](experiments/renderer-workload/README.md).
Given original numeric renderer views, it generates 147,816 requests over 8,343
updates and maintains the cache continuously from one initial state per corpus.
Request order, cache/allocator state and 16,653 separate upload rows match with
zero differences; normal and address/undefined sanitizer checks pass. Peak cache
occupancy of 28/26 exceeds the old 24-entry limit. Renderer views are still supplied
per update, so this is not a full predictive gameplay run. An ordered-request
ablation of the old approximate clock still diverges at update2. Crowd, rink-row
and dirty-text descriptors, plus the surrounding interrupt clock, remain to be
connected before the strict timing gate can pass. These experiments do not replace the tracked gameplay source.

## User priorities and constraints

- Prioritize original gameplay, timing, RNG, rules, AI, goalie behavior, ratings,
  and statistics. Menus, pregame, title screens, and names are secondary.
- Use compiled native C on the ESP8266, with the AVR handling input and video.
  Do not replace the port with runtime SNES emulation. SPI RAM and ESP RAM/flash
  are available within the existing design.
- Preserve up to four-console Uzenet play, deterministic shared simulation, and
  matching cartridge/firmware/browser compatibility.
- Distribute **one padded `NHL94.UZE`** with its concatenated asset/data payload
  using packrom `dependency=`. Never require runtime SD data sidecars.
- Sprite style A is default; retain style B. Keep the faceoff referee body/drop
  layer, icing/offside and penalty details, flashing player/pass indicators,
  highlighted puck/airborne shadow, and hold-L + B/A/Y/X icon passing.
- Preserve original numeric rosters and statistics. Do not tune goalie speed,
  saves, shooting, or scoring to compensate for unexplained timing differences.
- The current application is silent. Silent resource bookkeeping has causal
  gameplay effects; its presence does not mean samples or playback are needed.
- Hardware is unavailable. Do not claim physical ESP8266 performance, physical
  four-player validation, or whole-match original equivalence from software tests.

## Identify the baseline

| Item | Build46 value |
| --- | --- |
| Cartridge | `NHL94.UZE`, 469,688 bytes |
| SHA-256 | `a0076e808ba71916c677e7b3ae16538df096388d7127d25020ee2b0bed60795c` |
| Native model / compatibility | `0x3439484e` / `1091857283` |
| Room ID / public catalog | `NH94UZ02` / `142` |
| Browser | <https://uzenet.us/try/nhl94/> |
| Isolated browser runtime | `nhl94-build46-28a855b4ffb6.{js,wasm}` |
| Published corresponding source | <https://uzenet.us/try/nhl94/source.zip> |
| Published browser-emulator source | <https://uzenet.us/try/nhl94/emulator-source.tar.gz> |

[release.json](release.json) pins the cartridge. [validation.json](validation.json)
contains current checks plus explicitly inherited historical results.
[source-manifest.json](source-manifest.json) covers the frozen published source
snapshot, not every later GitHub addition. Preserve that distinction when adding
documentation; regenerate a release manifest when changing production inputs.

Normal configuration is home team11 versus away team10, five-minute periods,
penalty option1, line option2, automatic goalies. The long Build46 reference
uses penalty option2, line option2, goalie option0. Do not silently mix them.
All 28 teams' numeric rosters are retained: 653 players, original attributes,
line lists, goalie odds, hot/cold calculations, energy, and team adjustments.

## Source and test map

| Location | Role |
| --- | --- |
| `src/native/game.c` | Native bridge/scheduler followed by retained gameplay routines; silent control/resource logic and mapped-memory helpers |
| `src/native/ram.h`, `symbols_gen.h` | C state layout and original symbol addresses; original RAM offsets are not interchangeable with C struct offsets |
| `firmware/nhl94_native.c` | Namespaced ESP callback compiling the same model |
| `src/main.c`, `src/presentation.inc` | AVR input, Local/Uzenet lifecycle, renderer, presentation |
| `src/native/presentation.h` | Snapshot/presentation fields and control extension |
| `tests/check_native_vm.c` | C/VM and private causal-state comparisons |
| `tools/check_stream_timing.py`, `tests/check_stream_timing.c` | Strongest continuous recorded-schedule reference gate |
| `tests/fixtures/*-reference.json` | Fixture provenance, hashes, exclusions, and injection scope |
| `tests/evidence/`, `validation.json` | Stored results; inspect scope before generalizing |
| `tools/capture_stream_reference.cpp`, `input_reference_offsets.h` | Reference-only original-game capture helper; never linked into the cartridge |

## What the tests establish

These are different proof categories. A model matching itself on another engine
does not establish the original transcription, and independently restored phases
do not establish continuous timing.

| Category | Current result | Limit |
| --- | --- | --- |
| Build46 stream/controller/resource replay | 10,270 consecutive updates after one restoration; 238 fields; 45,588,530 bytes; zero mismatches | Recorded clocks and raw input sampling supplied; final non-returning period transition excluded |
| Build45 active-input replay | 6,640 consecutive updates; 152 fields; zero mismatches | Recorded cadence, read boundaries, interrupts, and control clocks supplied |
| Build44 idle replay | 6,805 consecutive updates; 146 fields; zero mismatches | Recorded timing supplied |
| Earlier continuous active replay | 1,000 updates; 142 fields; zero mismatches | Older, narrower recorded-schedule gate |
| Original restored phases | 17,630 historical phases; 124 fields, zero mismatches | State restored before every phase |
| Targeted rules / live goalie | 15,033 / 2,547 restored phases; 124 fields | Controlled scenarios; not complete matches |
| Penalty-shot continuity | 1,000 deployed packets across even/odd timer cases; zero mismatches | Controlled segments; no cadence injection after initial restoration |
| NMI transfer component | 20,406 independent queue outcomes and phase-clock endpoints; zero mismatches | Queue and starting state supplied per case; experimental component, not deployed scheduling |
| C/VM and firmware adapter | 21,000 packets per configuration, icons off/on; zero state mismatches | Execution equivalence of this model |
| Native stress and memory | 128 seeds / 3.2M calls; captured recovery + 50,000 sanitizer calls | Robustness and time-budget invariants, not original equivalence |
| Four native AVR peers | Four matching checkpoints at packets119/239/359/479, icon passing exercised | Private software/emulator integration, not four browsers or hardware |

The final C/VM workload contains three goals, one penalty, three period
transitions, and 105 paused calls. Actual AVR soak covers 36,000 fields and
300 input changes with no model/UART/video/stack faults or stack-floor hits.
Twenty-four presentation captures match an independent compositor. Fresh public
browser checks cover Local skating/pause and a connected guest Uzenet match;
four-browser synchronization has not been tested.

**Performance gate still fails:** 54 presented pictures in 240 fields, about
13.5 fps, against the existing 60-picture budget. There are 120 model calls,
zero sampled black fields, and zero model/UART/video errors in that window.
The assumed native latency is 8,000 microseconds, not a hardware measurement.
Do not report all checks passing or infer a renderer improvement from timing fixes.

## Timing model and recent causal fixes

Each confirmed input packet owns two video fields. `native_frame` spends any
`native_wait_fields` credit before running more gameplay. Ordinary live play
normally calls `native_game_step(2)`; stopped play and active penalty shots use
one-field steps within that packet budget. Blocking fades/waits can advance
virtual fields internally. `native_sim_fields` is monotonic accounting state;
`native_field_phase` survives original `Vcount` resets. Keep both distinct from
the original wrapping counters.

`native_game_step` advances fields, performs the original RNG work, samples
elapsed time with `frame_steps`, and commits `OldVcount` **before** `ReadPads`.
An original NMI during controller reads therefore contributes to the next step.
Normal runtime input is serialized; the reference driver can supply the 20
observed raw-read boundaries to reproduce a mid-read interrupt.

Important fixes already made:

1. RNG zero branches install `$A5A5` / `$B4B4` directly, without the erroneous
   extra shift. The 576-call fixture covers edge combinations and an uninterrupted
   zero-seed sequence, including carry.
2. Removed crowd drawing also removed animation-duration/fan-state updates and
   high-puck trigger windows. Restoring these side effects restores later RNG
   ordering. Four 512-update crowd cases compare 133,120 words exactly.
3. Stopped play and penalty shots need one-field updates. In particular, an odd
   shot timer otherwise skips a zero-only expiry test forever. Do not collapse
   two one-field updates into one two-field call.
4. Original fades change brightness on alternating fields while advancing delay
   every field. A separate persistent field phase and wait credit fixed fade and
   double-counted elapsed time in Build44.
5. Build45 fixed time sampling before `ReadPads`. At original phase1077/frame4618,
   an NMI can change remembered/held input without producing a new-button edge.
   This now matches when observed reads and interrupts are supplied.
6. `assnearest` intentionally reads residual direct-page `d2`. `updateplayers`
   leaves the moved x coordinate there and `checkcoll` preserves it, swapping axes
   for horizontal view. Replacing this causal state with only C locals changed
   the chase timer despite equal RNG seeds. The original residual is now retained.
7. Build46 balances `StreamSfx`'s `SoundLock` on every exit and tracks silent
   stream completion using a private 16-bit remainder. Numeric lengths are
   2475,4482,8712,8424,3105,4230 bytes; initial NTSC transfer138, subsequent115
   bytes per field. The old shortcut completed every stream in three fields.
   Already-loaded immediate-start behavior is retained. The remainder resets
   with a new game, is compared against VM, and is included in the state hash.

Do not discard apparently incidental residual registers or silent resource
state without checking callers. `puckgoalie` uses Y left by `PuckSfx` to select
a rating. Earlier contact work also had to propagate the residual Y from
stick/glue/pad routines rather than reuse the goalie's object index.

Build44 also added deliberate recovery for a corrupt assignment-ring index:
`assreplace` normalizes it to the eight-slot ring instead of writing outside
the C array. This is a documented safety deviation, **not original glitch
equivalence**. Sentinel energy and puck/body aliases use mapped original RAM
and 16-bit wrapping instead of C out-of-bounds accesses.

## Strongest replay: exact scope and diagnostic landmarks

The fixture is `tests/fixtures/stream-timing.zlib`, format `NH94IP46`, with
provenance in `stream-timing-reference.json`. It starts at original phase2,
display frame2745, and ends at frame21172. The first-period clock goes600→0.
The period-ending call at frame21173 does not return to the recorded phase
boundary, so this is **not** a completed period-transition or whole-match proof.
The captured input plan supplies active input until frame14965, then neutral.

External observations supplied by the test:

- Original per-step cadence and initial field phase/control lifetime.
- 205,380 controller-read boundaries and 18,428 NMI raw-pad samples.
- 457 resource-call clocks, including main-code versus NMI classification.
- 18 locked interrupts and 500 marked arithmetic boundaries.
- 22 fade/control-start/stream-request boundary clocks.

After initial restoration, it does not inject gameplay state, derived input
(`padnew`, `padchange`, `padlast`), RNG, allocated resource slots, goalie outcomes,
or stream remainders. These are computed and compared. The 238 fields cover
player/puck movement, ownership, assignments, human control, world camera,
rules, statistics, RNG, stream/control-slot state, and the private byte remainder.
Scratch state, visual handles/native faceoff pixel anchors, unused pitch fields,
and the omitted replay-ring `sfwrap` are outside comparison. Unused initial pitch
state is cleared. Extending the comparison requires reviewing those exclusions,
not treating them as universal permission to mask new differences.

Landmarks useful for regression diagnosis:

- Without correct resource clocks, slot age/length first drifted at update181,
  long before retained player/RNG fields diverged.
- A goalie catch/rebound first differed at relative update9019, original
  phase9021/frame19084. Restoring that phase in isolation passed. The carried
  allocation/rotor state changed Y returned by `PuckSfx`, then the rating lookup.
- The resource callback must advance to the observed main-call clock first so
  preceding NMI allocations consume their own ordinals. It must not search past
  another main call or inject the desired allocated slot.
- The new clocks and lifecycle fix close that observed event **under recorded
  scheduling**. This does not prove deployed goalie behavior is corrected.
- The targeted negative control replaces only the old `UpdateStreamSfx` body in
  the new test ABI. It fails at zero-based relative update3315, processed3316:
  remainder0 versus original4344, two mismatched bytes, no model fault. It is
  not a byte-identical old Build45 executable. Evidence is packaged in
  `tests/evidence/stream-negative-control.json`.

## Unresolved user observations

**Controlled goalie too fast after a catch while holding a direction:** not
separately established or fixed. Original controlled captures also allow a
carrying goalie to leave the crease. The carry/catch-held/catch-release corpora
match 2,547 independently restored phases, but cannot establish continuous
scheduler equivalence. The stopped-goalie cadence fix is narrower than this
live held-direction complaint. Do not apply a blanket speed clamp.

**Scoreless play when the user does nothing:** a scoreless original game is
possible. Two original example matches gave setup-seed1:0–0 after overtime,
31 visiting shots; setup-seed42:0–1 after regulation,22 visiting shots. Thirty-five
native idle matches produced nine scoreless ties and26 opponent-scoring matches.
These are not a calibrated scoring-rate study. Equal numeric setup seeds are
injected at different setup points because omitted menus consume RNG, so they
are not paired original/native matches. Local Start now seeds from accepted
field/timer timing rather than always seed1; online uses the shared room seed.
That fixes repeated sessions, not proven goalie balance or menu-RNG parity.

## Reproduce the useful checks

From `client-programs/NHL94` in a fresh checkout, this gate needs Python3 and a
host C compiler; it does not need an AVR toolchain, ROM, network, or full build:

```sh
python3 tools/check_stream_timing.py --build build/parity
```

Expected: `passed:true`,10,270 updates, one restoration,238 fields, zero byte
mismatches, zero model faults, and `runtime_schedule_prediction:false` in
`build/parity/stream-timing-check.json`.

For related regressions, each script builds its host harness:

```sh
python3 tools/check_input_timing.py --build build/parity
python3 tools/check_idle_timing.py --build build/parity
python3 tools/check_shot_continuous.py --build build/parity
python3 tools/check_rules_reference.py --build build/parity
python3 tools/check_goalie_live.py --build build/parity
python3 tools/check_goalie_stoppage.py --build build/parity
python3 tools/check_rng.py --build build/parity
python3 tools/check_crowd_rng.py --build build/parity
python3 tools/check_native_memory.py --build build/parity
python3 tools/check_native_soak.py --build build/parity
```

For cartridge/model execution changes, install the README's AVR toolchain and
run the full build before checks that need generated VM code/configuration:

```sh
python3 tools/build.py --out build
python3 tools/check_model.py --build build
python3 tools/check_native_profile.py --build build
python3 tools/check_native_profile.py --build build --icon-passing
```

README lists presentation/emulator/four-peer commands. Those require a matching
CUzeBox native profile and, for four-peer checks, a private server checkout.
Set `CU_NHL94_NATIVE_US=8000` explicitly and report that assumption. Physical
ESP preparation is separate; see `docs/FIRMWARE.md`. Its size examples include
older builds: current Build46 app is893648/917504 bytes, margin23856; AVR uses
53832 flash/3277 SRAM with819 stack bytes. Reference VM is148084 code/9632 data
and is not shipped in the cartridge.

## Next investigation, in order

1. Reproduce the strongest gate unchanged. Preserve it as the known recorded
   schedule oracle. Use a separate experimental driver for inferred timing.
2. Start replacing externally supplied clocks with a deterministic, measured
   native timing model. Find the **first** clock/resource/private-state difference
   before looking at later player symptoms. Account for omitted drawing,
   resource transfer, and intermission CPU work without adding runtime SNES
   emulation or an arbitrary fixed delay. `hal_cost_mark` is currently a no-op
   in production; reference wrappers instrument it at observed boundaries.
3. Compare both an isolated restored failing phase and uninterrupted replay.
   If only uninterrupted replay fails, inspect carried state: `OldVcount`,
   field phase/wait credit, locks, resource rotor/ages/lifetimes/stream remainder,
   residual registers, and raw-controller read ordering. Do not assume physics.
4. Capture a non-returning period transition with an additional boundary, then
   continue through intermission and later periods/overtime. Current completed
   phase capture cannot certify the final transition. Preserve RNG/counter state
   across omitted UI rather than restoring a convenient next-period snapshot.
5. Extend deterministic paired workloads: neutral play, held/released controlled
   goalie after catch, delayed/coincidental penalties, faceoffs with four pads,
   injuries, unusual penalty-shot endings, pause/timeouts, and period transitions.
   Keep numeric setup/input/NMI conditions and exclusions in fixture provenance.
6. Recheck native/VM/firmware causal state, four-peer hashes, sanitizers, field
   budget, and presentation after changing production timing. All peers must
   derive schedule from synchronized state; renderer or network jitter cannot
   decide gameplay timing. Rebuild matching firmware/browser artifacts and
   regenerate compatibility when production inputs change.

Success must be stated per workload and proof category. Remaining work also
includes unexposed team/rule selection, standalone shootout setup, playoff
progression and line editing. Physical stack/heap, initialization, worst-call
latency, flash cache and Wi-Fi behavior require real hardware later.

## Local workspace recovery (not required for packaged gates)

These paths are specific to the original machine and are **not all on GitHub**:

```text
/home/datastream/Documents/Codex/2026-12-29/i-w/
  work/native-port/                  separate evolving source, now local Build47
  work/PARITY_STATUS.md              current checkpoint then historical notes
  work/native-build46/               final gate results and generated build
  work/native-build46-b/             alternate sprite build
  work/native-rebuild46/             byte-for-byte rebuild evidence
  work/timing46/                     latest capture/export/diagnostic work
  work/timing46/final-original/      final raw reference traces
  work/timing46/export_replay.py     local NH94IP46 exporter
  work/timing46/old-stream-shortcut.c targeted negative-control source
  work/input45/                     controller/residual investigation
  work/timing44/                    fade/wait investigation and layout helper
  work/idle44/                      idle original/native match experiments
  work/reference/clock-input.csv    original rules-full input plan
  work/reference/cport/             original C reference layout
  work/fidelity-native/proof/       older original clock fixtures
  work/web46/                      isolated runtime/release manifests/HTTP proof
  work/github-uzenet-main/          GitHub checkout used for publication
  outputs/                         cartridge, source ZIP and validation
```

The reference helper links a locally instrumented Snes9x core with an instruction
hook calling `sfa_instruction_cpp`. That core/its object files are not bundled in
this project. `tools/capture_stream_reference.cpp` and offsets are bundled for
reference, but there is no portable one-command recapture setup. The local
`work/timing46/build_capture.py` depends on the earlier input45 capture and an
external SFA2 reference-core build; inspect its paths before running it.

`work/timing46/export_replay.py` is also local-only. It depends on the original
C RAM layout, timing44 layout executable, earlier timing fixtures, and raw traces.
With those existing inputs, the exporter invocation from workspace root is:

```sh
python3 work/timing46/export_replay.py --resource-clocks \
  --capture work/timing46/final-original --start 2 --count 10270 \
  --out work/timing46/reexport
```

Treat that as an investigation path, not a standalone GitHub reproduction claim.
Porting the capture/export pipeline is useful follow-up work. Original-ROM
recapture requires the user's local supplied material; it is not bundled in GitHub.
Provenance pins ROM SHA256
`5132e1c0d466963e6adc09e8a608ebd90619ab94f7fc908d626bbaf6a99dfa19`.
Existing numeric fixture gates run without it.

For release maintenance, the GitHub source snapshot and the live server are
separate destinations. A source push does not rebuild/publish the browser or ESP
firmware. Build46 browser checks and manifests are in `work/web46`; subsequent
agents should explicitly decide which artifacts their change requires. The local
isolated SDK has earlier UART/heap/lwIP/mDNS modifications; it is not stock-clean.
Do not copy SDKs, credentials or factory images into this project.
